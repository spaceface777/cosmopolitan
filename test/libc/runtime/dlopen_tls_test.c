/*-*- mode:c;indent-tabs-mode:nil;c-basic-offset:2;tab-width:8;coding:utf-8 -*-│
│ vi: set et ft=c ts=2 sts=2 sw=2 fenc=utf-8                               :vi │
╞══════════════════════════════════════════════════════════════════════════════╡
│ Copyright 2026 Justine Alexandra Roberts Tunney                              │
│                                                                              │
│ Permission to use, copy, modify, and/or distribute this software for         │
│ any purpose with or without fee is hereby granted, provided that the         │
│ above copyright notice and this permission notice appear in all copies.      │
│                                                                              │
│ THE SOFTWARE IS PROVIDED "AS IS" AND THE AUTHOR DISCLAIMS ALL                │
│ WARRANTIES WITH REGARD TO THIS SOFTWARE INCLUDING ALL IMPLIED                │
│ WARRANTIES OF MERCHANTABILITY AND FITNESS. IN NO EVENT SHALL THE             │
│ AUTHOR BE LIABLE FOR ANY SPECIAL, DIRECT, INDIRECT, OR CONSEQUENTIAL         │
│ DAMAGES OR ANY DAMAGES WHATSOEVER RESULTING FROM LOSS OF USE, DATA OR        │
│ PROFITS, WHETHER IN AN ACTION OF CONTRACT, NEGLIGENCE OR OTHER               │
│ TORTIOUS ACTION, ARISING OUT OF OR IN CONNECTION WITH THE USE OR             │
│ PERFORMANCE OF THIS SOFTWARE.                                                │
╚─────────────────────────────────────────────────────────────────────────────*/
#include "libc/calls/calls.h"
#include "libc/dce.h"
#include "libc/dlopen/dlfcn.h"
#include "libc/stdio/stdio.h"
#include "libc/testlib/testlib.h"
#include "libc/thread/thread.h"
#include "libc/thread/tls.h"
#ifdef __aarch64__

// host code must leave the thread pointer that __get_tls_xN() find
// (libc/sysv/tlsasm.S) as it was, on every thread: on linux the host
// libc takes over tpidr_el0 as the dlopen helper starts, so ours moves
// to a __thread variable of the helper; on xnu, libSystem keeps its own
// thread specific data next to our slot; on windows, so does the TEB

static int (*host_pid)(void);
static void *(*host_malloc)(size_t);
static void (*host_free)(void *);

static long CosmoTp(void) {
  register long x0 __asm__("x0");
  __asm__ volatile("bl\t__get_tls_x0" : "=r"(x0) : : "x16", "x17", "x30");
  return x0;
}

static long ExpectedTp(void) {
  long tp;  // libc sets it on every thread
  __asm__ volatile("mov\t%0,x28" : "=r"(tp));
  return tp;
}

void SetUpOnce(void) {
  void *host;
  const char *lib = IsXnu()       ? "/usr/lib/libSystem.B.dylib"
                    : IsWindows() ? "/C/Windows/System32/kernel32.dll"
                                  : 0;  // linux: the host's libc
  if (!(host = cosmo_dlopen(lib, RTLD_LAZY))) {
    // e.g. no c compiler on the host to build the helper with
    fprintf(stderr, "skipping: %s\n", cosmo_dlerror());
    return;
  }
  host_pid = cosmo_dltramp(
      cosmo_dlsym(host, IsWindows() ? "GetCurrentProcessId" : "getpid"));
  if (!IsWindows()) {
    host_malloc = cosmo_dltramp(cosmo_dlsym(host, "malloc"));
    host_free = cosmo_dltramp(cosmo_dlsym(host, "free"));
  }
}

// calls host code, which uses its own per-thread state
static int CallHost(void) {
  int bad = !host_pid || host_pid() <= 0;
  if (host_malloc) {
    void *p = host_malloc(100);
    bad += !p;
    host_free(p);
  }
  return bad;
}

TEST(cosmo_dlopen, keepsOurThreadPointerOnMainThread) {
  if (!host_pid)
    return;
  ASSERT_EQ(ExpectedTp(), CosmoTp());  // right after dlopen
  ASSERT_EQ(0, CallHost());
  ASSERT_EQ(ExpectedTp(), CosmoTp());  // and after host calls
}

static void *Worker(void *arg) {
  long *bad = arg;
  *bad += ExpectedTp() != CosmoTp();
  *bad += CallHost();  // on linux, this gets the thread a host thread
  *bad += ExpectedTp() != CosmoTp();
  return 0;
}

TEST(cosmo_dlopen, keepsOurThreadPointerOnNewThread) {
  pthread_t th;
  long bad = 0;
  if (!host_pid)
    return;
  ASSERT_EQ(0, pthread_create(&th, 0, Worker, &bad));
  ASSERT_EQ(0, pthread_join(th, 0));
  ASSERT_EQ(0, bad);
}

#endif /* __aarch64__ */
