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
#include "libc/str/str.h"
#include "libc/testlib/testlib.h"

// wchar_t holds Unicode code points, as __STDC_ISO_10646__ says: UTF-32,
// beyond the Basic Multilingual Plane too, and in a UTF-8 locale mbrtowc()
// decodes characters so. (The C locale's bytes above 0x7f aren't characters:
// each is a wchar_t of its own, 0xdf00 + the byte, as in musl, which defines
// __STDC_ISO_10646__ too.)

#ifndef __STDC_ISO_10646__
#error "__STDC_ISO_10646__ is not defined"
#endif
_Static_assert(__STDC_ISO_10646__ >= 201706L, "an ISO 10646 of 2017 or later");
_Static_assert(sizeof(wchar_t) == 4, "a wchar_t holds any code point");

TEST(iso10646, wideCharactersAreCodePoints) {
  EXPECT_EQ(0x1F600, L'\U0001F600');
  EXPECT_EQ(0xE9, L'é');
}

TEST(iso10646, mbrtowcDecodesUtf8ToCodePoints) {
  wchar_t wc = 0;
  mbstate_t ps = {0};
  ASSERT_NE(NULL, setlocale(LC_CTYPE, "C.UTF-8"));
  EXPECT_EQ(4, mbrtowc(&wc, "\xF0\x9F\x98\x80", 4, &ps));
  EXPECT_EQ(0x1F600, wc);
  EXPECT_EQ(2, mbrtowc(&wc, "\xC3\xA9", 2, &ps));
  EXPECT_EQ(0xE9, wc);
}
