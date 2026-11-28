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
#include "libc/calls/syscall-nt.internal.h"
#include "libc/dce.h"
#include "libc/nt/thunk/msabi.h"
#if SupportsWindows()

// Finds the APE loader for Windows on ARM64 in a fat APE.
//
// apelink -W stores the loader (ape/ape-arm64.exe) uncompressed at
// .ape/ape-arm64.exe in the zip of a fat APE. On an ARM64 machine, the
// x86-64 program starts it instead of running emulated (see WinMain),
// and so does ntspawn() for a fat APE that it's asked to run. Windows
// can't run the loader out of the APE, so it's copied once per loader
// to %LOCALAPPDATA%\cosmo\ape-arm64-CRC-SIZE\ape.exe and hard linked
// as ...\bin\NAME, where NAME is the APE's file name, extension too:
// Windows names the process after the file it runs.
//
// This runs before the runtime is set up, so it only calls Windows,
// through the import slots, and keeps its memory to itself.

#define kEntryName    ".ape/ape-arm64.exe"
#define kMachineArm64 0xaa64

__msabi extern bool32 (*const __imp_IsWow64Process2)(int64_t, uint16_t *,
                                                       uint16_t *);
__msabi extern int64_t (*const __imp_CreateFileW)(const char16_t *, uint32_t,
                                                  uint32_t, void *, uint32_t,
                                                  uint32_t, int64_t);
__msabi extern bool32 (*const __imp_ReadFile)(int64_t, void *, uint32_t,
                                              uint32_t *, void *);
__msabi extern bool32 (*const __imp_WriteFile)(int64_t, const void *, uint32_t,
                                               uint32_t *, void *);
__msabi extern bool32 (*const __imp_SetFilePointerEx)(int64_t, int64_t,
                                                      int64_t *, uint32_t);
__msabi extern bool32 (*const __imp_GetFileSizeEx)(int64_t, int64_t *);
__msabi extern bool32 (*const __imp_CloseHandle)(int64_t);
__msabi extern bool32 (*const __imp_CreateDirectoryW)(const char16_t *, void *);
__msabi extern bool32 (*const __imp_MoveFileExW)(const char16_t *,
                                                 const char16_t *, uint32_t);
__msabi extern bool32 (*const __imp_DeleteFileW)(const char16_t *);
__msabi extern bool32 (*const __imp_CreateHardLinkW)(const char16_t *,
                                                     const char16_t *, void *);
__msabi extern uint32_t (*const __imp_GetEnvironmentVariableW)(
    const char16_t *, char16_t *, uint32_t);
__msabi extern uint32_t (*const __imp_GetCurrentProcessId)(void);
__msabi extern void *(*const __imp_VirtualAllocEx)(int64_t, void *, uint64_t,
                                                   uint32_t, uint32_t);
__msabi extern bool32 (*const __imp_VirtualFreeEx)(int64_t, void *, uint64_t,
                                                   uint32_t);

struct Payload {
  uint64_t offset;  // file offset of the stored data
  uint32_t size;
  uint32_t crc;
};

struct Scratch {
  char16_t canon[1024];  // extracted loader
  char16_t tmp[1100];    // temporary name while extracting
  unsigned char cmp[65536];
  unsigned char buf[65536 + 22];
};

static textwindows uint32_t Rd16(const unsigned char *p) {
  return p[0] | p[1] << 8;
}

static textwindows uint32_t Rd32(const unsigned char *p) {
  return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24;
}

static textwindows uint64_t Rd64(const unsigned char *p) {
  return Rd32(p) | (uint64_t)Rd32(p + 4) << 32;
}

static textwindows char16_t *Cat16(char16_t *d, const char16_t *s) {
  while (*s)
    *d++ = *s++;
  *d = 0;
  return d;
}

static textwindows char16_t *CatHex(char16_t *d, uint32_t x) {
  for (int i = 28; i >= 0; i -= 4)
    *d++ = u"0123456789abcdef"[(x >> i) & 15];
  *d = 0;
  return d;
}

static textwindows char16_t *CatDec(char16_t *d, uint64_t x) {
  char16_t t[24];
  int n = 0;
  do
    t[n++] = '0' + x % 10;
  while ((x /= 10));
  while (n)
    *d++ = t[--n];
  *d = 0;
  return d;
}

static textwindows bool ReadAt(int64_t h, uint64_t off, void *p, uint32_t n) {
  uint32_t got;
  return __imp_SetFilePointerEx(h, off, 0, 0) &&
         __imp_ReadFile(h, p, n, &got, 0) && got == n;
}

static textwindows int64_t OpenRead(const char16_t *path) {
  // GENERIC_READ, FILE_SHARE_READ|WRITE|DELETE, OPEN_EXISTING
  return __imp_CreateFileW(path, 0x80000000u, 7, 0, 3, 0x80, 0);
}

// finds the loader in the zip central directory at the end of the file.
// it must be stored (method 0), and needs no zip64 fields of its own
static textwindows bool FindPayload(int64_t h, struct Payload *out,
                                    unsigned char buf[65536 + 22]) {
  int64_t fsize;
  if (!__imp_GetFileSizeEx(h, &fsize))
    return false;
  uint32_t n = fsize < 65536 + 22 ? fsize : 65536 + 22;
  if (n < 22 || !ReadAt(h, fsize - n, buf, n))
    return false;
  int64_t eocd = -1;
  for (int64_t i = n - 22; i >= 0; --i)
    if (Rd32(buf + i) == 0x06054b50) {
      eocd = i;
      break;
    }
  if (eocd < 0)
    return false;
  uint64_t cdsize = Rd32(buf + eocd + 12);
  uint64_t cdoff = Rd32(buf + eocd + 16);
  if (cdoff == 0xffffffff || cdsize == 0xffffffff) {
    // zip64 end of central directory locator precedes the eocd record
    if (eocd < 20 || Rd32(buf + eocd - 20) != 0x07064b50)
      return false;
    unsigned char z[56];
    if (!ReadAt(h, Rd64(buf + eocd - 20 + 8), z, 56) ||
        Rd32(z) != 0x06064b50)
      return false;
    cdsize = Rd64(z + 40);
    cdoff = Rd64(z + 48);
  }
  // walk the central directory in buffer-sized windows
  uint64_t pos = cdoff, end = cdoff + cdsize;
  const uint32_t nlen = sizeof(kEntryName) - 1;
  while (pos + 46 <= end) {
    uint32_t want = end - pos < 65536 + 22 ? end - pos : 65536 + 22;
    if (!ReadAt(h, pos, buf, want))
      return false;
    uint32_t i = 0;
    while (i + 46 <= want) {
      const unsigned char *e = buf + i;
      if (Rd32(e) != 0x02014b50)
        return false;
      uint32_t len = 46 + Rd16(e + 28) + Rd16(e + 30) + Rd16(e + 32);
      if (i + len > want)
        break;  // straddles the window; reread from here
      if (Rd16(e + 28) == nlen) {
        bool eq = true;
        for (uint32_t k = 0; k < nlen; ++k)
          if (e[46 + k] != kEntryName[k])
            eq = false;
        if (eq) {
          if (Rd16(e + 10))
            return false;  // must be stored
          uint32_t size = Rd32(e + 24), lho = Rd32(e + 42);
          if (size == 0xffffffff || lho == 0xffffffff)
            return false;
          unsigned char lh[30];
          if (!ReadAt(h, lho, lh, 30) || Rd32(lh) != 0x04034b50)
            return false;
          out->offset = lho + 30 + Rd16(lh + 26) + Rd16(lh + 28);
          out->size = size;
          out->crc = Rd32(e + 16);
          return true;
        }
      }
      i += len;
    }
    if (!i)
      return false;  // a single entry larger than the window
    pos += i;
  }
  return false;
}

// tells if the pe image of the ape is x86-64 code, as in a fat ape
static textwindows bool IsX86Pe(int64_t h) {
  unsigned char hdr[64], pe[6];
  return ReadAt(h, 0, hdr, 64) && hdr[0] == 'M' && hdr[1] == 'Z' &&
         ReadAt(h, Rd32(hdr + 60), pe, 6) && Rd32(pe) == 0x00004550 &&
         Rd16(pe + 4) == 0x8664;
}

static textwindows bool IsArm64Pe(int64_t h, const struct Payload *p) {
  unsigned char hdr[64], pe[6];
  if (p->size < 512 || !ReadAt(h, p->offset, hdr, 64))
    return false;
  if (hdr[0] != 'M' || hdr[1] != 'Z')
    return false;
  uint32_t lfanew = Rd32(hdr + 60);
  if (lfanew > p->size - 6 || !ReadAt(h, p->offset + lfanew, pe, 6))
    return false;
  return Rd32(pe) == 0x00004550 && Rd16(pe + 4) == kMachineArm64;
}

// makes canon and out the cached loader and its link named like the
// ape, and *skip the length of %LOCALAPPDATA%. returns false if it's
// unusable
static textwindows bool CachePaths(const char16_t *ape,
                                   const struct Payload *p, char16_t *canon,
                                   char16_t out[1024], size_t *skip) {
  uint32_t n = __imp_GetEnvironmentVariableW(u"LOCALAPPDATA", canon, 600);
  if (!n || n >= 600)
    return false;
  *skip = n;
  char16_t *d = Cat16(canon + n, u"\\cosmo\\ape-arm64-");
  d = CatHex(d, p->crc);
  *d++ = '-';
  d = CatDec(d, p->size);
  Cat16(out, canon);
  char16_t *e = Cat16(out + (d - canon), u"\\bin");
  Cat16(d, u"\\ape.exe");
  // exactly the ape's file name, extension included
  const char16_t *base = ape;
  size_t len = 0;
  for (const char16_t *s = ape; *s; ++s)
    if (*s == '\\' || *s == '/')
      base = s + 1;
  for (const char16_t *s = base; *s; ++s)
    ++len;
  if (!len || len > 255)
    return false;
  *e++ = '\\';
  Cat16(e, base);
  return true;
}

// tells if the file at path holds exactly the loader. it's a few kb, so
// checking it every time is cheap, and catches damaged or stale copies
static textwindows bool Matches(const char16_t *path, int64_t src,
                                const struct Payload *p, struct Scratch *s) {
  int64_t f = OpenRead(path);
  if (f == -1)
    return false;
  int64_t size = -1;
  bool ok = __imp_GetFileSizeEx(f, &size) && size == p->size;
  for (uint32_t done = 0; ok && done < p->size;) {
    uint32_t n = p->size - done < 65536 ? p->size - done : 65536;
    ok = ReadAt(f, done, s->cmp, n) && ReadAt(src, p->offset + done, s->buf, n);
    for (uint32_t i = 0; ok && i < n; ++i)
      ok = s->cmp[i] == s->buf[i];
    done += n;
  }
  __imp_CloseHandle(f);
  return ok;
}

static textwindows bool Extract(int64_t src, const struct Payload *p,
                                const char16_t *dest, struct Scratch *s) {
  char16_t *d = Cat16(s->tmp, dest);
  d = Cat16(d, u".");
  d = CatDec(d, __imp_GetCurrentProcessId());
  Cat16(d, u".tmp");
  // GENERIC_WRITE, no sharing, CREATE_ALWAYS
  int64_t dst = __imp_CreateFileW(s->tmp, 0x40000000u, 0, 0, 2, 0x80, 0);
  if (dst == -1)
    return false;
  bool ok = true;
  for (uint32_t done = 0; ok && done < p->size;) {
    uint32_t n = p->size - done < 65536 ? p->size - done : 65536, w;
    ok = ReadAt(src, p->offset + done, s->buf, n) &&
         __imp_WriteFile(dst, s->buf, n, &w, 0) && w == n;
    done += n;
  }
  __imp_CloseHandle(dst);
  // MOVEFILE_WRITE_THROUGH, not replacing: a racing process may have won
  if (ok && __imp_MoveFileExW(s->tmp, dest, 8))
    return true;
  __imp_DeleteFileW(s->tmp);
  return ok && Matches(dest, src, p, s);
}

// creates the directories above path, from the one below %LOCALAPPDATA%
static textwindows void MakeDirs(const char16_t *path, size_t skip,
                                 struct Scratch *s) {
  Cat16(s->tmp, path);
  for (char16_t *q = s->tmp + skip; *q; ++q)
    if (*q == '\\') {
      *q = 0;
      __imp_CreateDirectoryW(s->tmp, 0);
      *q = '\\';
    }
}

// makes out a verified copy of the loader, as a hard link to the cached
// one when the file system allows it
static textwindows bool Install(int64_t src, const struct Payload *p,
                                const char16_t *out, size_t skip,
                                struct Scratch *s) {
  if (Matches(out, src, p, s))
    return true;
  MakeDirs(out, skip, s);
  if (!Matches(s->canon, src, p, s)) {
    __imp_DeleteFileW(s->canon);  // stale or damaged
    if (!Extract(src, p, s->canon, s))
      return false;
  }
  __imp_DeleteFileW(out);  // stale or damaged
  if (!__imp_CreateHardLinkW(out, s->canon, 0))
    if (!Extract(src, p, out, s))
      return Matches(out, src, p, s);
  return Matches(out, src, p, s);
}

/**
 * Tells if Windows runs on an ARM64 machine (Windows 10 1709+).
 */
textwindows bool __winarm_host(void) {
  uint16_t process = 0, native = 0;
  return __imp_IsWow64Process2(-1, &process, &native) &&
         native == kMachineArm64;
}

/**
 * Gets the APE loader for Windows on ARM64 that a fat APE carries.
 *
 * @param ape is the path of the APE
 * @param out receives the path of the loader to run it with, named like
 *     the APE; it needs the APE's path in $_COSMO_APE_ORIGIN
 * @return true on success, or false if `ape` has no loader, or it can't
 *     be installed
 */
textwindows bool __winarm_loader(const char16_t *ape, char16_t out[1024]) {
  bool ok;
  int64_t h;
  size_t skip;
  struct Payload p;
  struct Scratch *s;
  if ((h = OpenRead(ape)) == -1)
    return false;
  if (!(s = __imp_VirtualAllocEx(-1, 0, sizeof(*s), 0x3000, 4))) {
    __imp_CloseHandle(h);
    return false;
  }
  ok = IsX86Pe(h) && FindPayload(h, &p, s->buf) && IsArm64Pe(h, &p) &&
       CachePaths(ape, &p, s->canon, out, &skip) &&
       Install(h, &p, out, skip, s);
  __imp_VirtualFreeEx(-1, s, 0, 0x8000);
  __imp_CloseHandle(h);
  return ok;
}

#endif /* SupportsWindows() */
