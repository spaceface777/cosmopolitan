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
#include "libc/stdio/stdio.h"
#include "libc/str/str.h"
#include "libc/testlib/testlib.h"

// getc_unlocked() is inline when optimizing (libc/stdio/stdio.h): it takes a
// byte from the buffer, and calls fgetc_unlocked() to fill it. These mix it
// with the calls that move the buffer, as the function itself always did.

static char data[3 * BUFSIZ + 77];
static char buf[64];
FILE *f;

void SetUpOnce(void) {
  testlib_enable_tmp_setup_teardown();
}

void SetUp(void) {
  for (int i = 0; i < sizeof(data); ++i)
    data[i] = i * 7 + 3;
  ASSERT_NE(NULL, (f = fopen("data", "wb")));
  ASSERT_EQ(sizeof(data), fwrite(data, 1, sizeof(data), f));
  ASSERT_EQ(0, fclose(f));
}

TEST(getc_unlocked, readsEveryByteAcrossRefills_thenEof) {
  ASSERT_NE(NULL, (f = fopen("data", "rb")));
  for (int i = 0; i < sizeof(data); ++i)
    ASSERT_EQ(data[i] & 255, getc_unlocked(f));  // 255 isn't EOF
  EXPECT_EQ(EOF, getc_unlocked(f));
  EXPECT_TRUE(feof(f));
  EXPECT_FALSE(ferror(f));
  EXPECT_EQ(0, fclose(f));
}

TEST(getc_unlocked, mixesWithUngetcFreadFseekAndFgets) {
  ASSERT_NE(NULL, (f = fopen("data", "rb")));
  EXPECT_EQ(data[0] & 255, getc_unlocked(f));
  EXPECT_EQ('x', ungetc('x', f));
  EXPECT_EQ('x', getc_unlocked(f));
  EXPECT_EQ(10, fread(buf, 1, 10, f));
  EXPECT_EQ(0, memcmp(buf, data + 1, 10));
  EXPECT_EQ(data[11] & 255, getc_unlocked(f));
  EXPECT_EQ(0, fseek(f, BUFSIZ + 5, SEEK_SET));
  EXPECT_EQ(data[BUFSIZ + 5] & 255, getc_unlocked(f));
  EXPECT_EQ(BUFSIZ + 6, ftell(f));
  EXPECT_EQ(0, fseek(f, -2, SEEK_END));
  EXPECT_EQ(data[sizeof(data) - 2] & 255, getc_unlocked(f));
  EXPECT_EQ(data[sizeof(data) - 1] & 255, getc_unlocked(f));
  EXPECT_EQ(EOF, getc_unlocked(f));
  rewind(f);
  EXPECT_FALSE(feof(f));
  EXPECT_EQ(data[0] & 255, getc_unlocked(f));
  EXPECT_EQ(0, fclose(f));
  ASSERT_NE(NULL, (f = fmemopen("ab\ncd\n", 6, "r")));
  EXPECT_EQ('a', getc_unlocked(f));
  EXPECT_EQ(buf, fgets(buf, sizeof(buf), f));
  EXPECT_STREQ("b\n", buf);
  EXPECT_EQ('c', getc_unlocked(f));
  EXPECT_EQ(0, fclose(f));
}

TEST(getc_unlocked, readsWhatWasJustWritten) {
  ASSERT_NE(NULL, (f = fopen("rw", "w+")));
  EXPECT_NE(EOF, fputs("hello", f));
  EXPECT_EQ(EOF, getc_unlocked(f));  // at the end, after what was written
  rewind(f);
  EXPECT_EQ('h', getc_unlocked(f));
  EXPECT_EQ(0, fseek(f, 0, SEEK_CUR));
  EXPECT_EQ('E', fputc('E', f));
  rewind(f);
  EXPECT_EQ('h', getc_unlocked(f));
  EXPECT_EQ('E', getc_unlocked(f));
  EXPECT_EQ('l', getc_unlocked(f));
  EXPECT_EQ(0, fclose(f));
}

TEST(getc_unlocked, failsOnAWriteOnlyStream) {
  ASSERT_NE(NULL, (f = fopen("wo", "w")));
  EXPECT_EQ('a', fputc('a', f));
  EXPECT_EQ(EOF, getc_unlocked(f));
  EXPECT_NE(0, ferror(f));
  EXPECT_EQ(0, fclose(f));
}

TEST(getc_unlocked, isStillAFunction) {
  int (*g)(FILE *) = getc_unlocked;
  ASSERT_NE(NULL, (f = fmemopen("z", 1, "r")));
  EXPECT_EQ('z', g(f));
  EXPECT_EQ(EOF, (getc_unlocked)(f));
  EXPECT_EQ(0, fclose(f));
}
