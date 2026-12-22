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
#include "libc/calls/internal.h"
#include "libc/dce.h"
#include "libc/errno.h"
#include "libc/intrin/fds.h"
#include "libc/nt/enum/fileinfobyhandleclass.h"
#include "libc/nt/enum/filetype.h"
#include "libc/nt/files.h"
#include "libc/nt/struct/filenameinformation.h"
#include "libc/stdio/internal.h"
#include "libc/str/str.h"

// On Windows, the terminals of Cygwin and MSYS2 (mintty, as in Git Bash)
// give their programs named pipes, \cygwin-HEX-ptyN-to-master and
// \msys-HEX-ptyN-to-master for output, which isatty() doesn't call a
// terminal.
static bool __stdio_iscygpty(int fd) {
  union {
    struct NtFileNameInformation i;
    char b[sizeof(uint32_t) + 512];
  } u;
  if (!__isfdopen(fd) ||
      GetFileType(__get_pib()->fds.p[fd].handle) != kNtFileTypePipe ||
      !GetFileInformationByHandleEx(__get_pib()->fds.p[fd].handle, kNtFileNameInfo, &u,
                                    sizeof(u) - sizeof(char16_t)))
    return false;
  const char16_t *p = u.i.FileName;
  size_t n = u.i.FileNameLength / sizeof(char16_t);
  char s[256];
  if (n >= sizeof(s))
    return false;
  for (size_t i = 0; i < n; ++i)
    s[i] = p[i] < 128 ? p[i] : '?';
  s[n] = 0;
  return (startswith(s, "\\cygwin-") || startswith(s, "\\msys-")) &&
         strstr(s, "-pty") && endswith(s, "-to-master");
}

/**
 * Tells if output to `fd` goes to a terminal, which stdout is line
 * buffered for, as other C libraries do.
 */
bool __stdio_interactive(int fd) {
  int e = errno;
  bool res = isatty(fd) || (IsWindows() && __stdio_iscygpty(fd));
  errno = e;
  return res;
}
