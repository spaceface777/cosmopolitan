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
#include "libc/runtime/runtime.h"
#include "libc/stdio/internal.h"
#include "libc/stdio/stdio.h"
#include "libc/testlib/subprocess.h"
#include "libc/testlib/testlib.h"

// How the C library buffers streams: stdout by line for a terminal and
// fully otherwise, what stdbuf asks for, and freopen() onto a new file.

void SetUpOnce(void) {
  testlib_enable_tmp_setup_teardown();
}

TEST(stdout, bufferedByLineForTerminalOnly) {
  if (getenv("_STDBUF_O"))
    return;  // run under stdbuf
  ASSERT_EQ(__stdio_interactive(1) ? _IOLBF : _IOFBF, stdout->bufmode);
}

static FILE *Stdbuf(const char *value) {
  FILE *f;
  ASSERT_NE(NULL, (f = fopen("x", "w")));
  ASSERT_EQ(0, setenv("_STDBUF_T", value, true));
  __stdio_stdbuf(f, "_STDBUF_T");
  return f;
}

TEST(__stdio_stdbuf, modes) {
  FILE *f;
  f = Stdbuf("0");
  EXPECT_EQ(_IONBF, f->bufmode);
  fclose(f);
  f = Stdbuf("L");
  EXPECT_EQ(_IOLBF, f->bufmode);
  EXPECT_EQ(BUFSIZ, f->size);
  fclose(f);
  f = Stdbuf("B");
  EXPECT_EQ(_IOFBF, f->bufmode);
  fclose(f);
  f = Stdbuf("64");  // GNU stdbuf passes bytes
  EXPECT_EQ(_IOFBF, f->bufmode);
  EXPECT_EQ(64, f->size);
  fclose(f);
  f = Stdbuf("16k");  // FreeBSD's passes what it's given
  EXPECT_EQ(_IOFBF, f->bufmode);
  EXPECT_EQ(16384, f->size);
  fputs("hello\n", f);
  fclose(f);
  f = Stdbuf("lots");  // ignored
  EXPECT_EQ(BUFSIZ, f->size);
  fclose(f);
}

TEST(__stdio_stdbuf, lineBuffersUnbufferedStream) {
  // stderr has no buffer: stdbuf -eL gives it one
  SPAWN(fork);
  ASSERT_EQ(0, setenv("_STDBUF_T", "L", true));
  __stdio_stdbuf(stderr, "_STDBUF_T");
  ASSERT_EQ(_IOLBF, stderr->bufmode);
  ASSERT_NE(NULL, stderr->buf);
  EXITS(0);
}
TEST(freopen, fromCharacterDeviceToFile_buffersFully) {
  // coreutils' uniq FILE reopens stdin onto FILE: stdin started on
  // /dev/null (unbuffered) and must read the file in blocks
  SPAWN(fork);
  ASSERT_NE(NULL, freopen("/dev/null", "r", stdin));
  ASSERT_EQ(_IONBF, stdin->bufmode);
  FILE *f = fopen("x", "w");
  fputs("a\nb\n", f);
  fclose(f);
  ASSERT_NE(NULL, freopen("x", "r", stdin));
  ASSERT_EQ(_IOFBF, stdin->bufmode);
  char line[8];
  ASSERT_STREQ("a\n", fgets(line, sizeof(line), stdin));
  EXITS(0);
}
