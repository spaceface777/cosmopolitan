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
#include "libc/elf/cosmoabi.h"

// Fails the libc's build with a compiler of another object ABI than the
// libc's (see libc/elf/cosmoabi.h): its code would be wrong, and its
// toolchain's linker wouldn't notice, as its assembler marks the objects
// with its own version.

#ifndef __COSMO_ABI__
#error "the compiler doesn't say its Cosmopolitan object ABI (__COSMO_ABI__): use a cosmo toolchain that does"
#elif defined(__x86_64__) && __COSMO_ABI__ != COSMO_ABI_X86_64
#error "the compiler's Cosmopolitan object ABI (__COSMO_ABI__) isn't this libc's (COSMO_ABI_X86_64)"
#elif defined(__aarch64__) && __COSMO_ABI__ != COSMO_ABI_AARCH64
#error "the compiler's Cosmopolitan object ABI (__COSMO_ABI__) isn't this libc's (COSMO_ABI_AARCH64)"
#endif
