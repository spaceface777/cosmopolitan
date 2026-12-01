/*-*- mode:c;indent-tabs-mode:nil;c-basic-offset:2;tab-width:8;coding:utf-8 -*-│
│ vi: set et ft=c ts=2 sts=2 sw=2 fenc=utf-8                               :vi │
╞══════════════════════════════════════════════════════════════════════════════╡
│ Copyright 2021 Justine Alexandra Roberts Tunney                              │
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
#include "libc/nexgen32e/x86feature.h"
#include "libc/str/str.h"
#include "third_party/intel/immintrin.internal.h"
#ifndef __aarch64__

#if defined(__x86_64__) && !defined(__chibicc__)

// Both versions load aligned vectors, which never cross a page, from the
// one around s on: first that one, then four at a time while they're all
// within n, then one at a time. Four compares share one test, which glibc's
// unrolled loops do too, and which doubles the speed of a long search.

#pragma GCC push_options
#pragma GCC target("avx2")
static void *memchr_avx2(const char *p, int c, size_t n) {
  __m256i nv = _mm256_set1_epi8(c);
  long skew = (intptr_t)p & 31;
  unsigned m = _mm256_movemask_epi8(_mm256_cmpeq_epi8(
      _mm256_load_si256((const __m256i *)((intptr_t)p & -32)), nv));
  m >>= skew;
  m <<= skew;
  ssize_t i = -skew;
  if (!m) {
    i += 32;
    for (; (size_t)i + 128 <= n; i += 128) {
      __m256i a = _mm256_cmpeq_epi8(_mm256_load_si256((const __m256i *)(p + i)), nv);
      __m256i b = _mm256_cmpeq_epi8(_mm256_load_si256((const __m256i *)(p + i + 32)), nv);
      __m256i d = _mm256_cmpeq_epi8(_mm256_load_si256((const __m256i *)(p + i + 64)), nv);
      __m256i e = _mm256_cmpeq_epi8(_mm256_load_si256((const __m256i *)(p + i + 96)), nv);
      if (_mm256_movemask_epi8(
              _mm256_or_si256(_mm256_or_si256(a, b), _mm256_or_si256(d, e)))) {
        uint64_t lo = (uint32_t)_mm256_movemask_epi8(a) |
                      (uint64_t)(uint32_t)_mm256_movemask_epi8(b) << 32;
        uint64_t hi = (uint32_t)_mm256_movemask_epi8(d) |
                      (uint64_t)(uint32_t)_mm256_movemask_epi8(e) << 32;
        i += lo ? __builtin_ctzll(lo) : 64 + __builtin_ctzll(hi);
        return (size_t)i < n ? (char *)p + i : 0;
      }
    }
    for (;; i += 32) {
      if ((size_t)i >= n)
        return 0;
      if ((m = _mm256_movemask_epi8(_mm256_cmpeq_epi8(
               _mm256_load_si256((const __m256i *)(p + i)), nv))))
        break;
    }
  }
  i += __builtin_ctz(m);
  return (size_t)i < n ? (char *)p + i : 0;
}
#pragma GCC pop_options

#ifndef __AVX2__
static void *memchr_sse2(const char *p, int c, size_t n) {
  __m128i nv = _mm_set1_epi8(c);
  long skew = (intptr_t)p & 15;
  unsigned m = _mm_movemask_epi8(
      _mm_cmpeq_epi8(_mm_load_si128((const __m128i *)((intptr_t)p & -16)), nv));
  m >>= skew;
  m <<= skew;
  ssize_t i = -skew;
  if (!m) {
    i += 16;
    for (; (size_t)i + 64 <= n; i += 64) {
      __m128i a = _mm_cmpeq_epi8(_mm_load_si128((const __m128i *)(p + i)), nv);
      __m128i b = _mm_cmpeq_epi8(_mm_load_si128((const __m128i *)(p + i + 16)), nv);
      __m128i d = _mm_cmpeq_epi8(_mm_load_si128((const __m128i *)(p + i + 32)), nv);
      __m128i e = _mm_cmpeq_epi8(_mm_load_si128((const __m128i *)(p + i + 48)), nv);
      if (_mm_movemask_epi8(_mm_or_si128(_mm_or_si128(a, b), _mm_or_si128(d, e)))) {
        uint64_t mm = (uint64_t)_mm_movemask_epi8(a) |
                      (uint64_t)_mm_movemask_epi8(b) << 16 |
                      (uint64_t)_mm_movemask_epi8(d) << 32 |
                      (uint64_t)_mm_movemask_epi8(e) << 48;
        i += __builtin_ctzll(mm);
        return (size_t)i < n ? (char *)p + i : 0;
      }
    }
    for (;; i += 16) {
      if ((size_t)i >= n)
        return 0;
      if ((m = _mm_movemask_epi8(
               _mm_cmpeq_epi8(_mm_load_si128((const __m128i *)(p + i)), nv))))
        break;
    }
  }
  i += __builtin_ctz(m);
  return (size_t)i < n ? (char *)p + i : 0;
}
#endif

#endif /* __x86_64__ */

/**
 * Returns pointer to first instance of character.
 *
 * @param s is memory to search
 * @param c is search byte which is masked with 255
 * @param n is byte length of p
 * @return is pointer to first instance of c or NULL if not found
 * @asyncsignalsafe
 */
void *memchr(const void *s, int c, size_t n) {
  if (!n)
    return 0;
#if defined(__x86_64__) && !defined(__chibicc__)
#ifndef __AVX2__
  if (!X86_HAVE(AVX2))
    return memchr_sse2(s, c, n);
#endif
  return memchr_avx2(s, c, n);
#else
  const char *p = s;
  for (size_t i = 0; i < n; ++i)
    if ((p[i] & 255) == (c & 255))
      return (char *)p + i;
  return 0;
#endif
}

#endif /* __aarch64__ */
