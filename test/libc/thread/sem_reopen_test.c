/*-*- mode:c;indent-tabs-mode:nil;c-basic-offset:2;tab-width:8;coding:utf-8 -*-│
│ vi: set et ft=c ts=2 sts=2 sw=2 fenc=utf-8                               :vi │
╞══════════════════════════════════════════════════════════════════════════════╡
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
#include "libc/errno.h"
#include "libc/runtime/runtime.h"
#include "libc/stdio/stdio.h"
#include "libc/str/str.h"
#include "libc/sysv/consts/o.h"
#include "libc/testlib/subprocess.h"
#include "libc/testlib/testlib.h"
#include "libc/thread/semaphore.h"

// A named semaphore keeps its value when a process that hasn't opened it
// yet opens it, with or without O_CREAT: only its creator initializes it.

char name[64];

void SetUp(void) {
  static int n;
  snprintf(name, sizeof(name), "/sem_reopen_test.%d.%d", getpid(), n++);
}

int Value(sem_t *s) {
  int v;
  ASSERT_SYS(0, 0, sem_getvalue(s, &v));
  return v;
}

TEST(sem_open, existingFromAnotherProcess_keepsItsValue) {
  sem_t *s;
  // a child creates it with 100, and leaves it
  SPAWN(fork);
  ASSERT_NE(SEM_FAILED, (s = sem_open(name, O_CREAT | O_EXCL, 0600, 100)));
  ASSERT_EQ(0, sem_close(s));
  EXITS(0);
  // another, which hasn't opened it, opens it with O_CREAT and a value
  SPAWN(fork);
  ASSERT_NE(SEM_FAILED, (s = sem_open(name, O_CREAT, 0600, 5)));
  ASSERT_EQ(100, Value(s));
  ASSERT_SYS(0, 0, sem_trywait(s));
  ASSERT_EQ(0, sem_close(s));
  EXITS(0);
  // this process opens it without O_CREAT, with no further arguments
  ASSERT_NE(SEM_FAILED, (s = sem_open(name, 0)));
  ASSERT_EQ(99, Value(s));
  ASSERT_EQ(0, sem_close(s));
  ASSERT_EQ(0, sem_unlink(name));
}

TEST(sem_open, exclusiveOnExisting_eexist) {
  sem_t *s;
  ASSERT_NE(SEM_FAILED, (s = sem_open(name, O_CREAT | O_EXCL, 0600, 1)));
  SPAWN(fork);
  ASSERT_EQ(SEM_FAILED, sem_open(name, O_CREAT | O_EXCL, 0600, 2));
  ASSERT_EQ(EEXIST, errno);
  EXITS(0);
  ASSERT_EQ(1, Value(s));
  ASSERT_EQ(0, sem_close(s));
  ASSERT_EQ(0, sem_unlink(name));
}
