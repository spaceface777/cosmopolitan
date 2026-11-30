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
#include "libc/fmt/conv.h"
#include "libc/mem/mem.h"
#include "libc/runtime/runtime.h"
#include "libc/stdio/internal.h"
#include "libc/str/str.h"

/**
 * Buffers a standard stream as stdbuf asks.
 *
 * stdbuf (GNU's or FreeBSD's) runs a program with `_STDBUF_I`,
 * `_STDBUF_O` and `_STDBUF_E` set, and a library that it preloads makes
 * the C library obey them. A static program loads no library, so the C
 * library reads them itself, at startup: `0` unbuffers the stream, `L`
 * buffers it by line, `B` fully, and a size, in bytes or with a `k`, `M`
 * or `G` suffix, fully with a buffer of that size.
 *
 * @param var is the variable's name
 */
void __stdio_stdbuf(FILE *f, const char *var) {
  int mode;
  char *end;
  const char *s;
  size_t size = 0;
  if (!(s = getenv(var)) || !*s)
    return;
  if (!strcmp(s, "0")) {
    setvbuf(f, 0, _IONBF, 0);
    return;
  } else if (!strcmp(s, "L")) {
    mode = _IOLBF;
  } else if (!strcmp(s, "B")) {
    mode = _IOFBF;
  } else {
    mode = _IOFBF;
    size = strtoul(s, &end, 10);
    switch (*end) {
      case 'k':
      case 'K':
        size <<= 10, ++end;
        break;
      case 'M':
        size <<= 20, ++end;
        break;
      case 'G':
        size <<= 30, ++end;
        break;
      default:
        break;
    }
    if (*end || !size)
      return;  // not a request we understand
  }
  if (!size)
    size = f->buf ? f->size : BUFSIZ;
  if (f->buf && size <= f->size) {
    char freebuf = f->freebuf;  // setvbuf() takes a buffer as the caller's
    setvbuf(f, f->buf, mode, size);
    f->freebuf = freebuf;
  } else {
    char *buf;
    if (!(buf = malloc(size + 1)))
      return;
    buf[size] = 0;
    setvbuf(f, buf, mode, size);
    f->freebuf = 1;
  }
}
