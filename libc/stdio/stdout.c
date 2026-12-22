/*-*- mode:c;indent-tabs-mode:nil;c-basic-offset:2;tab-width:8;coding:utf-8 -*-│
│ vi: set et ft=c ts=2 sts=2 sw=2 fenc=utf-8                               :vi │
╞══════════════════════════════════════════════════════════════════════════════╡
│ Copyright 2020 Justine Alexandra Roberts Tunney                              │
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
#include "libc/intrin/dll.h"
#include "libc/stdio/internal.h"
#include "libc/sysv/consts/fileno.h"
#include "libc/sysv/consts/o.h"

__static_yoink("fflush");

static char __stdout_buf[BUFSIZ];

static FILE __stdout = {
    .fd = STDOUT_FILENO,
    .oflags = O_WRONLY,
    .buf = __stdout_buf,
    .size = sizeof(__stdout_buf),
    .lock = PTHREAD_RECURSIVE_MUTEX_INITIALIZER_NP,
    .elem = {&__stdout.elem, &__stdout.elem},
    .bufmode = _IOLBF,  // until stdout_init() looks
};

/**
 * Pointer to standard output stream.
 */
FILE *stdout = &__stdout;

// Line buffered for a terminal, and fully buffered for anything else, as
// with other C libraries. stdbuf -oL or -o0 asks for less buffering: a
// static program obeys it too, since the C library reads its variable.
__attribute__((__constructor__(60))) static textstartup void stdout_init(void) {
  if (!__stdio_interactive(STDOUT_FILENO))
    stdout->bufmode = _IOFBF;
  __stdio_stdbuf(stdout, "_STDBUF_O");
  dll_make_last(&__stdio.files, &__stdout.elem);
}
