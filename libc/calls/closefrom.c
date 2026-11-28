/*-*- mode:c;indent-tabs-mode:nil;c-basic-offset:2;tab-width:8;coding:utf-8 -*-│
│ vi: set et ft=c ts=2 sts=2 sw=2 fenc=utf-8                               :vi │
╞══════════════════════════════════════════════════════════════════════════════╡
│ Copyright 2022 Justine Alexandra Roberts Tunney                              │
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
#include "libc/calls/blockcancel.internal.h"
#include "libc/calls/calls.h"
#include "libc/calls/struct/rlimit.h"
#include "libc/calls/syscall-sysv.internal.h"
#include "libc/dce.h"
#include "libc/errno.h"
#include "libc/intrin/strace.h"
#include "libc/sysv/consts/at.h"
#include "libc/sysv/consts/o.h"
#include "libc/sysv/pib.h"

int sys_getdents(unsigned, void *, unsigned, long *);

// XNU has neither closefrom() nor close_range(). Close only what /dev/fd lists, as Apple's libc
// does, rather than every number below RLIMIT_NOFILE (a million in a login shell: 140 ms per
// call). System calls and a stack buffer only, since a vfork() child calls this (CPython's
// _posixsubprocess). Descriptors that only the C library knows, such as zip files', hold a
// kernel descriptor too, which close() releases with them. Returns -1 if /dev/fd can't be read.
static int closefrom_xnu(int minfd) {
  int dirfd, rc;
  long basep = 0;
  _Alignas(8) char buf[2048];  // under the 4096-byte frame limit, with room to spare
  if ((dirfd = sys_openat(AT_FDCWD, "/dev/fd", O_RDONLY | O_DIRECTORY | O_CLOEXEC, 0)) == -1)
    return -1;
  // fdesc lists descriptors by number and reads on from an index, so closing as we go is safe
  while ((rc = sys_getdents(dirfd, buf, sizeof(buf), &basep)) > 0) {
    for (int off = 0; off + 21 <= rc;) {
      // getdirentries64() record: d_ino, d_seekoff (8 bytes each), d_reclen, d_namlen, d_type
      unsigned short reclen, namlen;
      __builtin_memcpy(&reclen, buf + off + 16, 2);
      __builtin_memcpy(&namlen, buf + off + 18, 2);
      const char *name = buf + off + 21;
      if (!reclen)
        break;
      off += reclen;
      long fd = 0;
      unsigned i = 0;
      for (; i < namlen && i < 10 && '0' <= name[i] && name[i] <= '9'; ++i)
        fd = fd * 10 + (name[i] - '0');
      if (i && i == namlen && fd >= minfd && fd != dirfd)
        close(fd);
    }
  }
  sys_close(dirfd);
  return rc;
}

/**
 * Closes extra file descriptors.
 *
 * This system call is always successful.
 */
void closefrom(int minfd) {
  BLOCK_CANCELATION;

  // fix arg
  if (minfd < 0)
    minfd = 0;

  // try syscall
  int rc;
  int olderr = errno;
  if (IsFreebsd() || IsOpenbsd()) {
    rc = sys_closefrom(minfd);
  } else if (IsLinux()) {
    rc = sys_close_range(minfd, 0xffffffffu, 0);
  } else if (IsNetbsd()) {
    rc = __sys_fcntl(minfd, 10 /*F_CLOSEM*/, minfd);
  } else if (IsXnu()) {
    rc = closefrom_xnu(minfd);
    errno = olderr;
  } else {
    rc = -1;
  }

  // try polyfill
  if (rc == -1) {
    long maxfd = 1024;
    if (IsWindows() || IsMetal()) {
      maxfd = __get_pib()->fds.n;
    } else {
      struct rlimit rl;
      if (!getrlimit(RLIMIT_NOFILE, &rl))
        if (rl.rlim_cur <= 0x7fffffffu)
          maxfd = rl.rlim_cur;
    }
    for (long fd = minfd; fd < maxfd; ++fd)
      close(fd);
    errno = olderr;
  }

  ALLOW_CANCELATION;
  STRACE("closefrom(%d)", minfd);
}
