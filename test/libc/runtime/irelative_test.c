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
#include "libc/str/locale.h"
#include "libc/testlib/testlib.h"

// The linker leaves the PLT slots of ifuncs, such as __target_clones__
// makes, to the program: _init_irelative (libc/runtime/irelative.S)
// applies their IRELATIVE relocations, which ape.lds keeps.

#ifdef __x86_64__

__attribute__((__target_clones__("avx2", "default"))) int Twice(int x) {
  return 2 * x;
}

// a local ifunc, which calls reach through a pc32 relocation
__attribute__((__target_clones__("avx2", "default"))) static int Thrice(int x) {
  return 3 * x;
}

int (*volatile twice)(int) = Twice;

__attribute__((__weak__)) extern const char __rela_iplt_start[], __rela_iplt_end[];

TEST(irelative, calls) {
  EXPECT_EQ(20, Twice(10));
  EXPECT_EQ(30, Thrice(10));
}

TEST(irelative, addressTaken) {
  EXPECT_EQ(8, twice(4));
  EXPECT_TRUE(twice == Twice);
}

TEST(irelative, linkerKeepsTheRelocations) {
  EXPECT_GE((__rela_iplt_end - __rela_iplt_start) / 24, 2);
}

#endif /* __x86_64__ */
