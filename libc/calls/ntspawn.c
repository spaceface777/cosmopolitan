/*-*- mode:c;indent-tabs-mode:nil;c-basic-offset:2;tab-width:8;coding:utf-8 -*-│
│ vi: set et ft=c ts=2 sts=2 sw=2 fenc=utf-8                               :vi │
╞══════════════════════════════════════════════════════════════════════════════╡
│ Copyright 2021 Justine Alexandra Roberts Tunney                              │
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
#include "libc/proc/ntspawn.h"
#include "libc/assert.h"
#include "libc/calls/calls.h"
#include "libc/calls/state.internal.h"
#include "libc/calls/struct/sigset.internal.h"
#include "libc/calls/syscall-nt.internal.h"
#include "libc/calls/syscall_support-nt.internal.h"
#include "libc/dce.h"
#include "libc/intrin/getenv.h"
#include "libc/intrin/strace.h"
#include "libc/macros.h"
#include "libc/nt/createfile.h"
#include "libc/nt/enum/accessmask.h"
#include "libc/nt/enum/creationdisposition.h"
#include "libc/nt/enum/fileflagandattributes.h"
#include "libc/nt/enum/filesharemode.h"
#include "libc/nt/enum/processaccess.h"
#include "libc/nt/enum/processcreationflags.h"
#include "libc/nt/errors.h"
#include "libc/nt/events.h"
#include "libc/nt/files.h"
#include "libc/nt/memory.h"
#include "libc/nt/process.h"
#include "libc/nt/runtime.h"
#include "libc/nt/startupinfo.h"
#include "libc/nt/struct/processinformation.h"
#include "libc/nt/struct/procthreadattributelist.h"
#include "libc/nt/struct/startupinfo.h"
#include "libc/nt/struct/startupinfoex.h"
#include "libc/nt/thunk/msabi.h"
#include "libc/proc/execve.internal.h"
#include "libc/proc/ntspawn.h"
#include "libc/serialize.h"
#include "libc/str/str.h"
#include "libc/sysv/consts/at.h"
#include "libc/sysv/errfuns.h"
#if SupportsWindows()

struct SpawnBlock {
  char16_t path[PATH_MAX];
  char16_t cmdline[32767];
  union {
    char16_t envblock[32767];
    char readbuf[4096];
  };
  char envbuf[32767];
  char16_t cwd[PATH_MAX];
  char prog[PATH_MAX];
  char interp[PATH_MAX];
  char16_t loader[1024];
  char *extravars[16];
  char origin[sizeof("_COSMO_APE_ORIGIN=") - 1 + PATH_MAX * 3];
};

textwindows static void *ntspawn_malloc(size_t size) {
  return HeapAlloc(GetProcessHeap(), 0, size);
}

textwindows static void ntspawn_free(void *ptr) {
  HeapFree(GetProcessHeap(), 0, ptr);
}

// finds a missing program in /bin/ or /usr/bin/ on $PATH
//
// windows has no /bin, so `/bin/sh` and `#!/usr/bin/env` name files
// that don't exist. when such a file is absent, look up its name on
// $PATH like execvp() does, and update *path and path16. other paths,
// and errors that don't mean absence, are left for the caller to report
textwindows static int ntspawn_bin(const char **path, char save[PATH_MAX],
                                   char16_t path16[PATH_MAX]) {
  char buf[PATH_MAX];  // not in sb: access() wants memory that mmap made
  const char *name;
  if (startswith(*path, "/bin/")) {
    name = *path + 5;
  } else if (startswith(*path, "/usr/bin/")) {
    name = *path + 9;
  } else {
    return 0;
  }
  if (!*name || strchr(name, '/'))
    return 0;
  if (GetFileAttributes(path16) != -1u ||
      (GetLastError() != kNtErrorFileNotFound &&
       GetLastError() != kNtErrorPathNotFound))
    return 0;
  if (!commandv(name, buf, sizeof(buf)))
    return -1;
  *path = strcpy(save, buf);
  return __mkntpathath(AT_FDCWD, buf, path16, false);
}

// tells if a program is an ape, which reads `/c/...` arguments as is
textwindows static bool ntspawn_isape(const char16_t *path16) {
  char buf[8];
  uint32_t got;
  intptr_t fh = CreateFile(
      path16, kNtFileGenericRead,
      kNtFileShareRead | kNtFileShareWrite | kNtFileShareDelete, 0,
      kNtOpenExisting, kNtFileAttributeNormal | kNtFileFlagBackupSemantics, 0);
  if (fh == -1)
    return false;
  bool32 ok = ReadFile(fh, buf, 8, &got, 0);
  CloseHandle(fh);
  return ok && got == 8 && IsApeMagic(buf);
}

// tells if a program is an arm64 elf, like those the build makes besides
// its apes, which windows can't run, but the loader for arm64 windows can
textwindows static bool ntspawn_iself(const char *p, size_t n) {
  return n >= 20 && p[0] == 0x7f && p[1] == 'E' && p[2] == 'L' &&
         p[3] == 'F' && p[4] == 2 && READ16LE(p + 18) == 183;  // EM_AARCH64
}

// gets the loader that this arm64 program runs in: our image is either
// the loader cached for a fat ape, or an arm64 ape, whose pe image it is
textwindows static bool ntspawn_ownloader(char16_t out[1024]) {
#ifdef __aarch64__
  uint32_t n = GetModuleFileName(0, out, 1024);
  return n && n < 1024;
#else
  return false;
#endif
}

// runs the arm64 program of a fat ape natively on an arm64 machine. its
// x86-64 program would start the loader for arm64 windows too, but only
// after windows has started it in the emulator, which takes much longer.
// returns the loader to create the process with, and adds the ape's path
// to the extra variables, or returns the ape if it must run emulated, or
// null if it's open for writing, which windows won't run as a program. an
// arm64 elf runs in the loader that we run in, if we're an arm64 program
textwindows static const char16_t *ntspawn_winarm(struct NtSpawnArgs *a,
                                                  struct SpawnBlock *sb,
                                                  char *const **extravars,
                                                  bool elf) {
  static int8_t host;
  if (!host)
    host = __winarm_host() ? 1 : -1;
  if (elf ? !ntspawn_ownloader(sb->loader)
          : host < 0 ||
                (a->envp && __getenv((char **)a->envp, "COSMO_EMULATE").s) ||
                (a->extravars &&
                 __getenv((char **)a->extravars, "COSMO_EMULATE").s) ||
                !__winarm_loader(sb->path, sb->loader))
    return sb->path;
  // windows won't start a program that a process has open for writing,
  // which it notices as it opens the image, but here the image is ours
  intptr_t fh = CreateFile(sb->path, kNtFileGenericRead,
                           kNtFileShareRead | kNtFileShareDelete, 0,
                           kNtOpenExisting, kNtFileAttributeNormal, 0);
  if (fh == -1 && GetLastError() == kNtErrorSharingViolation)
    return 0;  // ETXTBSY
  if (fh != -1)
    CloseHandle(fh);
  char *p = stpcpy(sb->origin, "_COSMO_APE_ORIGIN=");
  if (tprecode16to8(p, sb->origin + sizeof(sb->origin) - p, sb->path).ax >=
      sb->origin + sizeof(sb->origin) - p - 1)
    return sb->path;
  size_t n = 0;
  while (a->extravars && a->extravars[n])
    if (++n > ARRAYLEN(sb->extravars) - 2)
      return sb->path;
  for (size_t i = 0; i < n; ++i)
    sb->extravars[i] = a->extravars[i];
  sb->extravars[n] = sb->origin;
  sb->extravars[n + 1] = 0;
  *extravars = sb->extravars;
  return sb->loader;
}

textwindows static int ntspawn2(struct NtSpawnArgs *a, struct SpawnBlock *sb) {

  // make executable path
  if (__mkntpathath(a->dirhand, a->prog, sb->path, false) == -1 ||
      ntspawn_bin(&a->prog, sb->prog, sb->path) == -1)
    return -1;

  // open executable
  char *p = sb->readbuf;
  char *pe = p + sizeof(sb->readbuf);
  intptr_t fh = CreateFile(
      sb->path, kNtFileGenericRead,
      kNtFileShareRead | kNtFileShareWrite | kNtFileShareDelete, 0,
      kNtOpenExisting, kNtFileAttributeNormal | kNtFileFlagBackupSemantics, 0);
  if (fh == -1)
    return __fix_enotdir(__winerr(), sb->path);  // like CreateProcess below
  uint32_t got;
  bool32 ok = ReadFile(fh, p, pe - p, &got, 0);
  CloseHandle(fh);
  if (!ok)
    return enoexec();
  if (got < 3)
    return enoexec();
  pe = p + got;

  // handle shebang
  size_t i = 0;  // represents space of sb->cmdline consumed
  bool native = true;  // not a cosmo program
  bool elf = false;
  if (p[0] == 'M' && p[1] == 'Z') {
    // it's a windows executable
    native = !(got >= 8 && IsApeMagic(p));
  } else if (ntspawn_iself(p, got)) {
    // it's an arm64 cosmo program without the ape around it
    native = false;
    elf = true;
  } else if (p[0] == '#' && p[1] == '!') {
    p += 2;
    // make sure we got a complete first line
    pe = memchr(p, '\n', pe - p);
    if (!pe)
      return enoexec();
    *pe = 0;
    // drop trailing blanks like linux, and the \r of a crlf line
    while (pe > p && (pe[-1] == ' ' || pe[-1] == '\t' || pe[-1] == '\r'))
      *--pe = 0;
    int argc = 0;
    char *argv[4];
    // it's legal to say "#! /bin/sh"
    while (p < pe && (*p == ' ' || *p == '\t'))
      ++p;
    if (p == pe)
      return enoexec();
    argv[argc++] = p;
    // find the optional argument
    while (p < pe && !(*p == ' ' || *p == '\t'))
      ++p;
    if (p < pe) {
      *p++ = 0;
      while (p < pe && (*p == ' ' || *p == '\t'))
        ++p;
      if (p < pe) {
        argv[argc++] = p;
      }
    }
    // now add the prog
    argv[argc++] = (char *)a->prog;
    argv[argc] = 0;
    // ignore argv[0]
    if (*a->argv)
      ++a->argv;
    // setup the true executable path
    // which keeps argv[0] as it's written, like linux
    const char *interp = argv[0];
    if (__mkntpathath(a->dirhand, interp, sb->path, false) == -1 ||
        ntspawn_bin(&interp, sb->interp, sb->path) == -1)
      return -1;
    native = !ntspawn_isape(sb->path);
    // prepend arguments
    if ((i += __mkntcmdline(sb->cmdline + i, argv, 32767 - i, native)) >=
        32767 - 1)
      return e2big();
    sb->cmdline[i++] = ' ';
    sb->cmdline[i] = 0;
  } else {
    // it's something else
    return enoexec();
  }

  // setup arguments and environment
  if ((i += __mkntcmdline(sb->cmdline + i, a->argv, 32767 - i, native)) >=
      32767)
    return e2big();
  const char16_t *image = sb->path;
  char *const *extravars = a->extravars;
  if (!native && !(image = ntspawn_winarm(a, sb, &extravars, elf)))
    return etxtbsy();
  if (mkntenvblock(sb->envblock, a->envp, extravars, sb->envbuf) == -1)
    return -1;

  // create attribute list
  // this code won't call malloc in practice
  void *freeme = 0;
  alignas(16) char memory[128];
  size_t size = sizeof(memory);
  struct NtProcThreadAttributeList *alist = (void *)memory;
  uint32_t items = !!a->opt_hParentProcess + !!a->dwExplicitHandleCount;
  ok = InitializeProcThreadAttributeList(alist, items, 0, &size);
  if (!ok && GetLastError() == kNtErrorInsufficientBuffer) {
    ok = !!(alist = freeme = ntspawn_malloc(size));
    if (ok) {
      ok = InitializeProcThreadAttributeList(alist, items, 0, &size);
    }
  }
  if (ok && a->opt_hParentProcess) {
    ok = UpdateProcThreadAttribute(
        alist, 0, kNtProcThreadAttributeParentProcess, &a->opt_hParentProcess,
        sizeof(a->opt_hParentProcess), 0, 0);
  }
  if (ok && a->dwExplicitHandleCount) {
    ok = UpdateProcThreadAttribute(
        alist, 0, kNtProcThreadAttributeHandleList, a->opt_lpExplicitHandleList,
        a->dwExplicitHandleCount * sizeof(*a->opt_lpExplicitHandleList), 0, 0);
  }

  // figure out current directory for new process
  const char16_t *cwd = a->opt_lpCurrentDirectory;
  if (!cwd) {
    uint32_t len = GetCurrentDirectory(PATH_MAX, sb->cwd);
    unassert(len && len < PATH_MAX);
    cwd = sb->cwd;
  }

  // create the process
  int rc;
  if (ok) {
    struct NtStartupInfoEx info = {
        .StartupInfo = *a->lpStartupInfo,
        .lpAttributeList = alist,
    };
    info.StartupInfo.cb = sizeof(info);
    if (ok) {
      if (CreateProcess(image, sb->cmdline, 0, 0, true,
                        a->dwCreationFlags | kNtCreateUnicodeEnvironment |
                            kNtExtendedStartupinfoPresent |
                            kNtInheritParentAffinity |
                            GetPriorityClass(GetCurrentProcess()),
                        sb->envblock, cwd, &info.StartupInfo,
                        a->opt_out_lpProcessInformation)) {
        rc = 0;
      } else {
        rc = -1;
        STRACE("CreateProcess() failed w/ %d", GetLastError());
        if (GetLastError() == kNtErrorSharingViolation) {
          etxtbsy();
        } else if (GetLastError() == kNtErrorInvalidName) {
          enoent();
        }
      }
      rc = __fix_enotdir(rc, sb->path);
    }
  } else {
    rc = __winerr();
  }

  // clean up resources
  if (alist)
    DeleteProcThreadAttributeList(alist);
  if (freeme)
    ntspawn_free(freeme);
  return rc;
}

/**
 * Spawns process on Windows NT.
 *
 * This function delegates to CreateProcess() with UTF-8 → UTF-16
 * translation and argv escaping. Please note this will NOT escape
 * command interpreter syntax.
 *
 * @param prog won't be PATH searched
 * @param argv specifies prog arguments
 * @param envp[𝟶,m-2] specifies "foo=bar" environment variables, which
 *     don't need to be passed in sorted order; however, this function
 *     goes faster the closer they are to sorted
 * @param envp[m-1] is NULL
 * @param extravars is added to envp to avoid setenv() in caller
 * @param opt_out_lpProcessInformation can be used to return process and
 *     thread IDs to parent, as well as open handles that need close()
 * @return 0 on success, or -1 w/ errno
 * @see spawnve() which abstracts this function
 * @asyncsignalsafe
 */
textwindows int ntspawn(struct NtSpawnArgs *args) {
  int rc;
  struct SpawnBlock *sb;
  BLOCK_SIGNALS;
  if ((sb = ntspawn_malloc(sizeof(*sb)))) {
    rc = ntspawn2(args, sb);
    ntspawn_free(sb);
  } else {
    rc = -1;
  }
  ALLOW_SIGNALS;
  return rc;
}

#endif /* __x86_64__ */
