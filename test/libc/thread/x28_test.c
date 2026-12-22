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
#include "libc/atomic.h"
#include "libc/calls/calls.h"
#include "libc/calls/struct/sigaction.h"
#include "libc/errno.h"
#include "libc/mem/mem.h"
#include "libc/sysv/consts/sig.h"
#include "libc/testlib/subprocess.h"
#include "libc/testlib/testlib.h"
#include "libc/thread/thread.h"
#include "libc/thread/tls.h"
#ifdef __aarch64__

// x28 is an ordinary callee-saved register: assembly that keeps its
// own value in it (OpenSSL's, GnuTLS's) and calls back into C, or that
// a signal interrupts, must not break the c library. the thread pointer
// comes from __get_tls_xN(), which never reads x28 once it started

// with_x28(value, fn, arg) runs fn(arg) with x28 set to value, saving
// and restoring the caller's x28, as any conforming function may
long with_x28(long value, long fn(void *), void *arg);
__asm__(".text\n"
        ".balign\t16\n"
        "with_x28:\n\t"
        "stp\tx29,x30,[sp,#-32]!\n\t"
        "mov\tx29,sp\n\t"
        "str\tx28,[sp,#16]\n\t"
        "mov\tx28,x0\n\t"
        "mov\tx0,x2\n\t"
        "blr\tx1\n\t"
        "ldr\tx28,[sp,#16]\n\t"
        "ldp\tx29,x30,[sp],#32\n\t"
        "ret\n\t"
        ".previous");

static const long kJunk[] = {0, -1, 0x5ca1ab1e5ca1ab1e, 4096};

static _Thread_local int g_tls = 7;
static atomic_int g_sigs;
static atomic_int g_bad;

static void OnSig(int sig) {
  int e = errno;
  errno = EINTR;
  g_bad += errno != EINTR;
  g_bad += __get_tls()->tib_self != __get_tls();
  g_bad += g_tls < 7;
  errno = e;
  ++g_sigs;
}

static void *Nothing(void *arg) {
  return arg;
}

// what the thread can do with any value in x28; returns its mistakes
static long UseTheLibrary(void *self) {
  int bad = 0;
  pthread_t th;
  void *p;
  errno = 0;
  bad += close(-1) != -1;
  bad += errno != EBADF;
  bad += pthread_self() != (pthread_t)self;
  bad += __get_tls()->tib_self != __get_tls();
  bad += g_tls++ < 7;
  bad += !(p = malloc(100));
  free(p);
  bad += raise(SIGUSR1) != 0;
  bad += errno != EBADF;  // the handler gave it back
  bad += pthread_create(&th, 0, Nothing, self) != 0;
  bad += pthread_join(th, &p) != 0;
  bad += p != self;
  usleep(100);  // switch threads
  bad += pthread_self() != (pthread_t)self;
  bad += g_tls < 8;
  return bad;
}

static long UseItWithJunkInX28(void) {
  long bad = 0;
  for (int i = 0; i < sizeof(kJunk) / sizeof(*kJunk); ++i)
    bad += with_x28(kJunk[i], UseTheLibrary, (void *)pthread_self());
  return bad;
}

static void *Worker(void *arg) {
  g_bad += UseItWithJunkInX28();
  return arg;
}

void SetUp(void) {
  struct sigaction sa = {.sa_handler = OnSig};
  errno = 0;  // the tests leave what close(-1) said
  ASSERT_SYS(0, 0, sigaction(SIGUSR1, &sa, 0));
  g_bad = g_sigs = 0;
}

TEST(x28, mainThread) {
  ASSERT_EQ(0, UseItWithJunkInX28());
  ASSERT_EQ(4, g_sigs);
  ASSERT_EQ(0, g_bad);
}

TEST(x28, threads) {
  pthread_t th[4];
  for (int i = 0; i < 4; ++i)
    ASSERT_EQ(0, pthread_create(th + i, 0, Worker, 0));
  for (int i = 0; i < 4; ++i)
    ASSERT_EQ(0, pthread_join(th[i], 0));
  ASSERT_EQ(16, g_sigs);
  ASSERT_EQ(0, g_bad);
}

TEST(x28, forkedChild) {
  SPAWN(fork);
  ASSERT_EQ(0, UseItWithJunkInX28());
  ASSERT_EQ(0, g_bad);
  EXITS(0);
}

#endif /* __aarch64__ */
