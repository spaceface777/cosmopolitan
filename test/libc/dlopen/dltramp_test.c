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

// cosmo_dltramp() makes a host function callable from cosmo code. on
// linux, foreign_tramp() switches to the host libc's thread around the
// call, and x86-64 windows translates the calling convention; windows
// arm64 and macos call it as it is

static int (*host_pid)(void);

void SetUpOnce(void) {
  void *host;
  const char *lib = IsXnu()       ? "/usr/lib/libSystem.B.dylib"
                    : IsWindows() ? "/C/Windows/System32/kernel32.dll"
                                  : 0;  // the host's libc
  if (!(host = cosmo_dlopen(lib, RTLD_LAZY))) {
    // e.g. no c compiler on the host to build the helper with
    fprintf(stderr, "skipping: %s\n", cosmo_dlerror());
    return;
  }
  host_pid = cosmo_dltramp(
      cosmo_dlsym(host, IsWindows() ? "GetCurrentProcessId" : "getpid"));
}

// the host's idea of our process id: windows' differs from getpid()
static int WantPid(void) {
  return IsWindows() ? host_pid() : getpid();
}

TEST(cosmo_dltramp, callsHostFunction) {
  if (!host_pid)
    return;
  ASSERT_GT(host_pid(), 0);
  ASSERT_EQ(WantPid(), host_pid());
}

static void *Worker(void *arg) {
  *(int *)arg = host_pid();
  return 0;
}

TEST(cosmo_dltramp, callsHostFunctionFromNewThread) {
  int pid = 0;
  pthread_t th;
  if (!host_pid)
    return;
  ASSERT_EQ(0, pthread_create(&th, 0, Worker, &pid));
  ASSERT_EQ(0, pthread_join(th, 0));
  ASSERT_EQ(WantPid(), pid);
}
