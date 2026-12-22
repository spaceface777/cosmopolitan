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
#include "libc/intrin/atomic.h"
#include "libc/dce.h"
#include "libc/dlopen/dlfcn.h"
#include "libc/mem/mem.h"
#include "libc/runtime/runtime.h"
#include "libc/str/str.h"
#include "libc/testlib/subprocess.h"
#include "libc/testlib/testlib.h"

// malloc() must be safe on threads that foreign code creates, even when
// the program never calls pthread_create(), which activates our locks,
// and on linux too, where such threads aren't registered with rseq. so
// this must be the only test here, and it mustn't create cosmo threads

#define THREADS 8
#define SLOTS   64

typedef int foreign_pthread_create_f(void *, const void *, void *(*)(void *),
                                     void *);
typedef int foreign_pthread_join_f(unsigned long, void **);

static atomic_int bad;
static _Atomic(char *) slots[SLOTS];

static size_t GetSize(unsigned x) {
  return x & 1 ? 9 + (x >> 1 & 127)    // rseq allocator
               : 300 + (x >> 1 & 511);  // threaded allocator
}

// each block holds its size and its bytes have one value, until a thread
// takes it out of its slot, checks that and frees it
static void *Worker(void *arg) {
  unsigned x = (uintptr_t)arg * 2654435761u;
  for (int i = 0; i < 20000; ++i) {
    x = x * 1103515245 + 12345;
    size_t n = GetSize(x >> 8);
    char *p = malloc(n);
    if (!p) {
      ++bad;
      continue;
    }
    memset(p, n, n);
    memcpy(p, &n, sizeof(n));
    if ((p = atomic_exchange(slots + (x >> 20) % SLOTS, p))) {
      memcpy(&n, p, sizeof(n));
      if (n < 9 || n > 811) {
        ++bad;
        continue;
      }
      for (size_t j = sizeof(n); j < n; ++j)
        if (p[j] != (char)n) {
          ++bad;
          break;
        }
      free(p);
    }
  }
  return 0;
}

static foreign_pthread_create_f *create;
static foreign_pthread_join_f *join;

static void RunWorkers(void) {
  unsigned long th[THREADS];
  for (int i = 0; i < THREADS; ++i)
    ASSERT_EQ(0, create(&th[i], 0, Worker, (void *)(long)(i + 1)));
  for (int i = 0; i < THREADS; ++i)
    ASSERT_EQ(0, join(th[i], 0));
  ASSERT_EQ(0, bad);
}

TEST(foreign_malloc, test) {
  void *libc;
  if (IsXnuSilicon()) {
    libc = cosmo_dlopen("/usr/lib/libSystem.B.dylib", RTLD_LAZY);
  } else if (IsLinux()) {
    libc = cosmo_dlopen(0, RTLD_LAZY);
  } else {
    return;
  }
  if (!libc)
    return;  // e.g. no c compiler to build the helper with
  create = cosmo_dlsym(libc, "pthread_create");
  join = cosmo_dlsym(libc, "pthread_join");
  ASSERT_NE(NULL, create);
  ASSERT_NE(NULL, join);
  // fork() forgets that we had threads, but the library is still there
  SPAWN(fork);
  RunWorkers();
  EXITS(0);
  RunWorkers();
  for (int i = 0; i < SLOTS; ++i)
    free(slots[i]);
}
