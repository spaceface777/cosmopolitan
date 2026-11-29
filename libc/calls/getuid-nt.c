/*-*- mode:c;indent-tabs-mode:nil;c-basic-offset:2;tab-width:8;coding:utf-8 -*-│
│ vi: set et ft=c ts=2 sts=2 sw=2 fenc=utf-8                               :vi │
╞══════════════════════════════════════════════════════════════════════════════╡
│ Copyright 2023 Justine Alexandra Roberts Tunney                              │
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
#include "libc/calls/internal.h"
#include "libc/nt/enum/accessmask.h"
#include "libc/nt/enum/tokeninformationclass.h"
#include "libc/nt/ntdll.h"
#include "libc/nt/runtime.h"
#include "libc/str/str.h"

// hashes the user sid of our access token. ntdll has everything needed,
// so unlike GetUserName() this loads no dlls and doesn't call the lsa,
// which made the first getuid() or stat() cost each process a few ms
textwindows uint32_t sys_getuid_nt(void) {
  uint32_t tmp;
  static unsigned uid;
  if (!(tmp = uid)) {
    int64_t tok;
    if (!NtOpenProcessToken(-1, kNtTokenQuery, &tok)) {
      uint32_t size;
      uint64_t buf[16];  // TOKEN_USER: a SID_AND_ATTRIBUTES, then the sid
      if (!NtQueryInformationToken(tok, kNtTokenUser, buf, sizeof(buf),
                                   &size)) {
        const unsigned char *sid = (const unsigned char *)buf[0];
        tmp = __fnv(sid, 8 + 4 * sid[1]) & 32767;  // sid[1]: subauthorities
      }
      CloseHandle(tok);
    }
    if (!tmp)
      ++tmp;
    uid = tmp;
  }
  return tmp;
}
