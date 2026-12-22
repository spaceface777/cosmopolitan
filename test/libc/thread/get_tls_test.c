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
#include "libc/macros.h"
#include "libc/sysv/consts/sig.h"
#include "libc/testlib/subprocess.h"
#include "libc/testlib/testlib.h"
#include "libc/thread/thread.h"
#include "libc/thread/tls.h"
#ifdef __aarch64__

// __get_tls_xN() (libc/sysv/tlsasm.S) return the thread pointer in xN
// from what each system keeps per thread, and tlscc and the compilers
// rely on them changing nothing but xN and x30. check both, with junk
// in x28, in every thread, across context switches, in signal handlers
// and after fork

// tp_call(regs, getter) loads x0-x15, x19-x29 from regs[n] and the
// flags from regs[30], calls getter, then stores them back to regs. it
// passes regs in x16 and getter in x17
void tp_call(long regs[31], void *getter);
__asm__(".text\n"
        ".balign\t16\n"
        "tp_call:\n\t"
        "stp\tx29,x30,[sp,#-128]!\n\t"
        "mov\tx29,sp\n\t"
        "stp\tx19,x20,[sp,#16]\n\t"
        "stp\tx21,x22,[sp,#32]\n\t"
        "stp\tx23,x24,[sp,#48]\n\t"
        "stp\tx25,x26,[sp,#64]\n\t"
        "stp\tx27,x28,[sp,#80]\n\t"
        "str\tx0,[sp,#96]\n\t"
        "mov\tx16,x0\n\t"
        "mov\tx17,x1\n\t"
        "ldr\tx0,[x16,#240]\n\t"
        "msr\tnzcv,x0\n\t"
        "ldp\tx0,x1,[x16,#0]\n\t"
        "ldp\tx2,x3,[x16,#16]\n\t"
        "ldp\tx4,x5,[x16,#32]\n\t"
        "ldp\tx6,x7,[x16,#48]\n\t"
        "ldp\tx8,x9,[x16,#64]\n\t"
        "ldp\tx10,x11,[x16,#80]\n\t"
        "ldp\tx12,x13,[x16,#96]\n\t"
        "ldp\tx14,x15,[x16,#112]\n\t"
        "ldp\tx19,x20,[x16,#152]\n\t"
        "ldp\tx21,x22,[x16,#168]\n\t"
        "ldp\tx23,x24,[x16,#184]\n\t"
        "ldp\tx25,x26,[x16,#200]\n\t"
        "ldp\tx27,x28,[x16,#216]\n\t"
        "ldr\tx29,[x16,#232]\n\t"
        "blr\tx17\n\t"
        "stp\tx16,x17,[sp,#104]\n\t"
        "ldr\tx16,[sp,#96]\n\t"
        "stp\tx0,x1,[x16,#0]\n\t"
        "stp\tx2,x3,[x16,#16]\n\t"
        "stp\tx4,x5,[x16,#32]\n\t"
        "stp\tx6,x7,[x16,#48]\n\t"
        "stp\tx8,x9,[x16,#64]\n\t"
        "stp\tx10,x11,[x16,#80]\n\t"
        "stp\tx12,x13,[x16,#96]\n\t"
        "stp\tx14,x15,[x16,#112]\n\t"
        "stp\tx19,x20,[x16,#152]\n\t"
        "stp\tx21,x22,[x16,#168]\n\t"
        "stp\tx23,x24,[x16,#184]\n\t"
        "stp\tx25,x26,[x16,#200]\n\t"
        "stp\tx27,x28,[x16,#216]\n\t"
        "str\tx29,[x16,#232]\n\t"
        "mrs\tx0,nzcv\n\t"
        "str\tx0,[x16,#240]\n\t"
        "ldp\tx0,x1,[sp,#104]\n\t"
        "stp\tx0,x1,[x16,#128]\n\t"
        "ldp\tx19,x20,[sp,#16]\n\t"
        "ldp\tx21,x22,[sp,#32]\n\t"
        "ldp\tx23,x24,[sp,#48]\n\t"
        "ldp\tx25,x26,[sp,#64]\n\t"
        "ldp\tx27,x28,[sp,#80]\n\t"
        "ldp\tx29,x30,[sp],#128\n\t"
        "ret\n\t"
        ".previous");

#define GETTERS(X)                                                    \
  X(0) X(1) X(2) X(3) X(4) X(5) X(6) X(7) X(8) X(9) X(10) X(11) X(12) \
      X(13) X(14) X(15) X(19) X(20) X(21) X(22) X(23) X(24) X(25)     \
          X(26) X(27) X(28) X(29)
#define DECLARE(n) extern char __get_tls_x##n[];
#define ENTRY(n)   {n, __get_tls_x##n},
GETTERS(DECLARE)
static const struct {
  int reg;
  void *getter;
} kGetters[] = {GETTERS(ENTRY)};

// the thread pointer as libc sets it in x28, which our compilers leave
// alone. nothing else should be reading it once the program started
static long ExpectedTp(void) {
  long tp;  // libc sets it on every thread
  __asm__ volatile("mov\t%0,x28" : "=r"(tp));
  return tp;
}

// returns how many ways the getters broke their contract
static int CheckGetters(long tp) {
  int i, j, bad = 0;
  long regs[31], want[31];
  for (i = 0; i < ARRAYLEN(kGetters); ++i) {
    for (j = 0; j < 30; ++j)
      want[j] = regs[j] = 0x5ca1ab1e00000000 | i << 8 | j;
    want[30] = regs[30] = i & 1 ? 0xa0000000 : 0x50000000;  // NZCV
    tp_call(regs, kGetters[i].getter);
    want[16] = (long)regs;
    want[17] = (long)kGetters[i].getter;
    want[kGetters[i].reg] = tp;
    for (j = 0; j < 31; ++j)
      if (j != 18)
        bad += regs[j] != want[j];
  }
  return bad;
}

TEST(get_tls, mainThread) {
  ASSERT_NE(TLS_FOREIGN_NONE, __tls_foreign);
  ASSERT_EQ((long)__get_tls(), (long)__get_tls()->tib_self);
  ASSERT_EQ(0, CheckGetters(ExpectedTp()));
}

static atomic_int g_bad;

static void *Worker(void *arg) {
  long tp = ExpectedTp();
  for (int i = 0; i < 50; ++i) {
    usleep(500);  // switch threads; xnu forgets tpidr_el0 then
    g_bad += CheckGetters(tp);
  }
  return arg;
}

TEST(get_tls, threadsAcrossContextSwitches) {
  pthread_t th[8];
  for (int i = 0; i < 8; ++i)
    ASSERT_EQ(0, pthread_create(th + i, 0, Worker, 0));
  for (int i = 0; i < 8; ++i)
    ASSERT_EQ(0, pthread_join(th[i], 0));
  ASSERT_EQ(0, g_bad);
}

static atomic_int g_sigs;

static void OnSig(int sig) {
  g_bad += CheckGetters(ExpectedTp());
  ++g_sigs;
}

static void *Raiser(void *arg) {
  pthread_kill(pthread_self(), SIGUSR1);
  return arg;
}

TEST(get_tls, signalHandlers) {
  pthread_t th;
  struct sigaction sa = {.sa_handler = OnSig}, old;
  g_bad = g_sigs = 0;
  ASSERT_SYS(0, 0, sigaction(SIGUSR1, &sa, &old));
  ASSERT_SYS(0, 0, raise(SIGUSR1));
  ASSERT_EQ(0, pthread_create(&th, 0, Raiser, 0));
  ASSERT_EQ(0, pthread_join(th, 0));
  ASSERT_SYS(0, 0, sigaction(SIGUSR1, &old, 0));
  ASSERT_EQ(2, g_sigs);
  ASSERT_EQ(0, g_bad);
}

TEST(get_tls, forkedChild) {
  SPAWN(fork);
  ASSERT_EQ(0, CheckGetters(ExpectedTp()));
  EXITS(0);
}

#endif /* __aarch64__ */
