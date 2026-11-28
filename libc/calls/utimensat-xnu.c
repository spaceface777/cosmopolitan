/*-*- mode:c;indent-tabs-mode:nil;c-basic-offset:2;tab-width:8;coding:utf-8 -*-│
│ vi: set et ft=c ts=2 sts=2 sw=2 fenc=utf-8                               :vi │
╚─────────────────────────────────────────────────────────────────────────────*/
#include "libc/calls/struct/timespec.h"
#include "libc/calls/struct/timespec.internal.h"
#include "libc/sysv/consts/at.h"
#include "libc/sysv/consts/clock.h"
#include "libc/sysv/consts/utime.h"

// <sys/attr.h>
#define ATTR_BIT_MAP_COUNT 5
#define ATTR_CMN_MODTIME   0x00000400
#define ATTR_CMN_ACCTIME   0x00001000
#define FSOPT_NOFOLLOW     0x00000001
#define FSOPT_UTIMES_NULL  0x00000400  // private: only ask for write access

struct attrlist_xnu {
  uint16_t bitmapcount;
  uint16_t reserved;
  uint32_t commonattr;
  uint32_t volattr;
  uint32_t dirattr;
  uint32_t fileattr;
  uint32_t forkattr;
};

int sys_setattrlistat(int, const char *, struct attrlist_xnu *, void *, size_t,
                      uint32_t);
int sys_fsetattrlist(int, struct attrlist_xnu *, void *, size_t, uint32_t);

// XNU has no utimensat() system call. Apple's libc implements it, and
// futimens(), with setattrlistat() and fsetattrlist(): they take a dirfd
// and FSOPT_NOFOLLOW, which utimes() and futimes() lack, and nanoseconds.
// This does what Apple's does.
int sys_utimensat_xnu(int dirfd, const char *path, const struct timespec ts[2],
                      int flags) {
  size_t n = 0;
  uint32_t options = 0;
  struct timespec in[2], out[2];
  struct attrlist_xnu al = {.bitmapcount = ATTR_BIT_MAP_COUNT};
  if (ts) {
    in[0] = ts[0];
    in[1] = ts[1];
  } else {
    in[0].tv_nsec = UTIME_NOW;
    in[1].tv_nsec = UTIME_NOW;
  }
  if (in[0].tv_nsec == UTIME_NOW || in[1].tv_nsec == UTIME_NOW) {
    struct timespec now;
    clock_gettime(CLOCK_REALTIME, &now);
    if (in[0].tv_nsec == UTIME_NOW && in[1].tv_nsec == UTIME_NOW) {
      // like utimes(path, 0): the times may be set to now by anyone
      // who may write the file, not only by its owner
      options |= FSOPT_UTIMES_NULL;
    }
    if (in[0].tv_nsec == UTIME_NOW)
      in[0] = now;
    if (in[1].tv_nsec == UTIME_NOW)
      in[1] = now;
  }
  // the buffer holds the attributes in the order of their bits
  if (in[1].tv_nsec != UTIME_OMIT) {
    al.commonattr |= ATTR_CMN_MODTIME;
    out[n++] = in[1];
  }
  if (in[0].tv_nsec != UTIME_OMIT) {
    al.commonattr |= ATTR_CMN_ACCTIME;
    out[n++] = in[0];
  }
  if (flags & AT_SYMLINK_NOFOLLOW)
    options |= FSOPT_NOFOLLOW;
  if (path) {
    return sys_setattrlistat(dirfd, path, &al, out, n * sizeof(*out), options);
  } else {
    return sys_fsetattrlist(dirfd, &al, out, n * sizeof(*out), options);
  }
}
