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
#include "tool/build/lib/zipfinish.h"
#include "libc/calls/calls.h"
#include "libc/limits.h"
#include "libc/runtime/runtime.h"
#include "libc/serialize.h"
#include "libc/str/str.h"
#include "libc/zip.h"

[[noreturn]] static void Die(const char *path, const char *reason) {
  tinyprint(2, path, ": ", reason, "\n", NULL);
  exit(1);
}

/**
 * Finishes the zip archive that a linked program carries.
 *
 * zipobj's objects give a program the local file records of its assets
 * and central directory records whose offsets are relative to themselves,
 * and zip.S an end record whose magic says that it's unfinished. This
 * makes each offset the local file's position in the file, and appends
 * the central directory and a real end record to the file, where zip
 * readers look, including the program's own zip file system.
 *
 * @param path is the file's name, for messages
 * @param fd is the file, open for writing, which grows
 * @param map is the file's contents, whose central directory records
 *     get their offsets here too
 * @param size is the file's size
 * @return true if there was a zip to finish, or false if there's none
 */
bool FinishZip(const char *path, int fd, unsigned char *map, size_t size) {
  int rela, recs;
  unsigned long cdsize, cdoffset;
  unsigned char foot[kZipCdirHdrMinSize];
  unsigned char *base, *xeof, *stop, *eocd, *cdir, *lfile, *cfile;
  if (size < kZipCdirHdrMinSize)
    return false;
  base = map;
  xeof = map + size;
  eocd = xeof - kZipCdirHdrMinSize;
  stop = base;
  // scan backwards for the unfinished end record of libc/nexgen32e/zip.S
  for (;;) {
    if (eocd < stop)
      return false;
    if (READ32LE(eocd) == kZipCdirHdrMagicTodo &&  //
        ZIP_CDIR_SIZE(eocd) &&                     //
        !ZIP_CDIR_OFFSET(eocd) &&                  //
        !ZIP_CDIR_RECORDS(eocd) &&                 //
        !ZIP_CDIR_RECORDSONDISK(eocd)) {
      break;
    }
    if (!(eocd = memrchr(stop, 'P', eocd - base)))
      return false;
  }
  // make the central directory's offsets file offsets
  recs = 0;
  cdir = (stop = eocd) - (cdsize = ZIP_CDIR_SIZE(eocd));
  if (cdir < base)
    Die(path, "zip central directory begins before the file");
  for (cfile = cdir; cfile < stop; cfile += ZIP_CFILE_HDRSIZE(cfile)) {
    if (++recs >= 65536)
      Die(path, "too many zip central directory records");
    if (cfile + kZipCfileHdrMinSize > xeof ||  //
        cfile + ZIP_CFILE_HDRSIZE(cfile) > xeof)
      Die(path, "zip central directory entry overflows image");
    if (READ32LE(cfile) != kZipCfileHdrMagic)
      Die(path, "bad __zip_cdir_size or zip central directory corrupted");
    if ((rela = ZIP_CFILE_OFFSET(cfile)) < 0) {
      lfile = cfile + kZipCfileOffsetOffset + rela;
    } else {
      lfile = base + rela;  // an earlier run stopped partway?
    }
    if (lfile < base ||                        //
        lfile + kZipLfileHdrMinSize > xeof ||  //
        lfile + ZIP_LFILE_SIZE(lfile) > xeof)
      Die(path, "zip local file overflows image");
    if (READ32LE(lfile) != kZipLfileHdrMagic)
      Die(path, "zip central directory offset to local file corrupted");
    if (rela < 0)
      WRITE32LE(cfile + kZipCfileOffsetOffset, lfile - base);
  }
  // the records in place too, then a copy and an end record at the end
  if (size > INT_MAX - cdsize - sizeof(foot))
    Die(path, "the time has come to adopt zip64");
  cdoffset = size;
  bzero(foot, sizeof(foot));
  WRITE32LE(foot, kZipCdirHdrMagic);
  WRITE32LE(foot + kZipCdirSizeOffset, cdsize);
  WRITE16LE(foot + kZipCdirRecordsOffset, recs);
  WRITE32LE(foot + kZipCdirOffsetOffset, cdoffset);
  WRITE16LE(foot + kZipCdirRecordsOnDiskOffset, recs);
  if (pwrite(fd, cdir, cdsize, cdir - base) != cdsize ||
      pwrite(fd, cdir, cdsize, cdoffset) != cdsize ||
      pwrite(fd, foot, sizeof(foot), cdoffset + cdsize) != sizeof(foot))
    Die(path, "pwrite failed while finishing the zip");
  return true;
}
