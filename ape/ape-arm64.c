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

// APE loader for Windows on ARM64. Native ARM64 PE, freestanding, kernel32
// only. It plays the role ape-m1.c plays on Apple Silicon: it maps the AArch64
// ELF image of a fat APE and enters it with the ape-m1 register convention:
//
//   sp   Linux-style block: argc, argv[], 0, envp[], 0, auxv pairs, AT_NULL
//   x0   0
//   x2   path of the APE (UTF-8)        -> cosmo()'s exename argument
//   x3   _HOSTWINDOWS (4)               -> cosmo()'s os argument
//   x15  struct WinArmLib *             -> cosmo()'s syslib argument
//   x18  untouched: the TEB, which kernel32 needs; cosmo builds -ffixed-x18
//
// Which program to load:
//   1. _COSMO_APE_ORIGIN, set by the x86-64 stub of a fat APE (or by a
//      spawning parent), which starts this loader through a hard link named
//      exactly like the program. The variable is removed again.
//   2. Our own image file, when it is an APE: mkpe.py embeds this loader as
//      the PE image of AArch64-only APEs, so they load themselves in-process.
//   3. Otherwise argv[1], like `ape PROG ARGS`.
//
// The AArch64 image always lands at its link address, as with ape-m1.c and
// the Linux loader. If something else already holds part of that range, the
// loader starts again in a fresh process (see Retry). Read-only segments are mapped copy-on-write from the file
// (shared between processes) using placeholder views, which only need 4 KiB
// alignment, so any stock-layout image works; writable segments are read.
// Requires Windows 10 1803 or later.
//
// Built with the tree's gcc as an ELF that ape-arm64.lds lays out like a
// PE image; ape-arm64-pe.S has the PE headers and imports. The code must be
// position independent and hold no absolute addresses in its data: the
// image has no base relocations.

typedef unsigned short U16;
typedef unsigned char u8;
typedef unsigned int u32;
typedef unsigned long long u64;
typedef long long i64;
typedef u64 size_t;

// Windows functions. ape-arm64-pe.S imports them and has a thunk for each,
// which jumps through its slot __imp_NAME in the import address table.
#define API
API U16 *GetCommandLineW(void);
API u32 GetEnvironmentVariableW(const U16 *, U16 *, u32);
API int SetEnvironmentVariableW(const U16 *, const U16 *);
API U16 *GetEnvironmentStringsW(void);
API int FreeEnvironmentStringsW(U16 *);
API int WideCharToMultiByte(u32, u32, const U16 *, int, char *, int,
                            const char *, int *);
API int MultiByteToWideChar(u32, u32, const char *, int, U16 *, int);
API i64 CreateFileW(const U16 *, u32, u32, void *, u32, u32, i64);
API int ReadFile(i64, void *, u32, u32 *, void *);
API int CloseHandle(i64);
API void *VirtualAlloc(void *, size_t, u32, u32);
API int VirtualProtect(void *, size_t, u32, u32 *);
API int FlushInstructionCache(i64, const void *, size_t);
API i64 GetStdHandle(u32);
API int WriteFile(i64, const void *, u32, u32 *, void *);
API void ExitProcess(u32);
API void *GetModuleHandleW(const U16 *);
API void *GetProcAddress(void *, const char *);
API void *LoadLibraryExW(const U16 *, void *, u32);
API int IsProcessorFeaturePresent(u32);
API i64 CreateFileMappingW(i64, void *, u32, u32, u32, const U16 *);
API int GetFileSizeEx(i64, i64 *);
API int VirtualFree(void *, size_t, u32);
API size_t VirtualQuery(const void *, void *, size_t);
API int CreateProcessW(const U16 *, U16 *, void *, void *, int, u32, void *,
                       const U16 *, void *, void *);
API u32 ResumeThread(i64);
API u32 WaitForSingleObject(i64, u32);
API int GetExitCodeProcess(i64, u32 *);
API i64 CreateJobObjectW(void *, const U16 *);
API int SetInformationJobObject(i64, int, void *, u32);
API int AssignProcessToJobObject(i64, i64);
API int SetConsoleCtrlHandler(void *, int);
API int SetHandleInformation(i64, u32, u32);
// Windows 10 1803+ (api-ms-win-core-memory-l1-1-6, in kernelbase.dll)
API void *VirtualAlloc2(i64, void *, size_t, u32, u32, void *, u32);
API void *MapViewOfFile3(i64, i64, void *, u64, size_t, u32, u32, void *, u32);
API u32 GetModuleFileNameW(void *, U16 *, u32);
API void *AddVectoredExceptionHandler(u32, long (*)(void *));

#define MEM_COMMIT  0x1000
#define MEM_RESERVE 0x2000
#define MEM_RELEASE 0x8000
#define MEM_PRESERVE_PLACEHOLDER 0x2
#define MEM_REPLACE_PLACEHOLDER 0x4000
#define MEM_RESERVE_PLACEHOLDER 0x40000
#define MEM_FREE 0x10000
#define MEM_TOP_DOWN 0x100000
#define PAGE_NOACCESS 1
#define PAGE_READONLY 2
#define PAGE_READWRITE 4
#define PAGE_EXECUTE_READ 0x20
#define PAGE_EXECUTE_READWRITE 0x40
#define PAGE_GUARD 0x100
#define PAGESZ 4096ull
#define GRANSZ 65536ull
#define STACKSZ (8ull << 20)

#define PT_LOAD 1
#define PT_DYNAMIC 2
#define PT_INTERP 3
#define PF_X 1
#define PF_W 2
#define PF_R 4
#define EM_AARCH64 183
#define ET_EXEC 2

#define AT_NULL 0
#define AT_PHDR 3
#define AT_PHENT 4
#define AT_PHNUM 5
#define AT_PAGESZ 6
#define AT_ENTRY 9
#define AT_HWCAP 16
#define AT_RANDOM 25
#define AT_EXECFN 31

#define WINARMLIB_MAGIC ('w' | 'a' << 8 | 'r' << 16 | 'm' << 24)
#define WINARMLIB_VERSION 1

// Handed to the program in x15. Everything else is resolved by the program
// through GetProcAddress, much like the x86-64 build's PE import table.
struct WinArmLib {
  u32 magic;
  u32 version;
  void *kernel32;
  void *(*GetProcAddress)(void *, const char *);
  void *(*LoadLibraryExW)(const U16 *, void *, u32);
  const U16 *path16;  // the APE path as UTF-16
};

struct Ehdr {
  u8 ident[16];
  unsigned short type, machine;
  u32 version;
  u64 entry, phoff, shoff;
  u32 flags;
  unsigned short ehsize, phentsize, phnum, shentsize, shnum, shstrndx;
};

struct Phdr {
  u32 type, flags;
  u64 offset, vaddr, paddr, filesz, memsz, align;
};

struct Overlapped {
  u64 internal, internalhigh;
  u32 offset, offsethigh;
  i64 event;
};

void *memset(void *p, int c, size_t n) {
  volatile u8 *d = p;
  while (n--) *d++ = c;
  return p;
}
void *memcpy(void *p, const void *q, size_t n) {
  volatile u8 *d = p;
  const u8 *s = q;
  while (n--) *d++ = *s++;
  return p;
}

static int g_tries;   // this start's retries so far (_COSMO_APE_RETRY)
static int g_origin;  // the path came from _COSMO_APE_ORIGIN
static U16 g_path16[1024];
static char g_path[3072];
static u8 g_head[8192];
static struct Ehdr g_ehdr;
static struct Phdr g_phdr[32];
static struct WinArmLib g_lib;
static u8 g_random[16];

static void WriteHex(const char *, u64);

static size_t StrLen(const char *s) {
  size_t n = 0;
  while (s[n]) ++n;
  return n;
}

static void Write(const char *s) {
  u32 w;
  WriteFile(GetStdHandle(-12), s, StrLen(s), &w, 0);
}

__attribute__((noreturn)) static void Die(const char *why) {
  Write("ape: ");
  Write(g_path[0] ? g_path : "loader");
  Write(": ");
  Write(why);
  Write("\n");
  ExitProcess(127);
  __builtin_unreachable();
}

// The loader's own memory comes from the top of the address space, away from
// the images' link addresses, which are low.
static void *Alloc(size_t n) {
  void *p = VirtualAlloc(0, n, MEM_RESERVE | MEM_COMMIT | MEM_TOP_DOWN,
                         PAGE_READWRITE);
  if (!p) Die("out of memory");
  return p;
}

static int ReadAt(i64 h, u64 off, void *p, u64 n) {
  while (n) {
    struct Overlapped o = {0};
    u32 want = n > (1u << 30) ? 1u << 30 : n, got;
    o.offset = off;
    o.offsethigh = off >> 32;
    if (!ReadFile(h, p, want, &got, &o) || !got) return 0;
    p = (u8 *)p + got;
    off += got;
    n -= got;
  }
  return 1;
}

// Splits a UTF-8 copy of the command line exactly like Cosmopolitan's
// GetDosArgv() (libc/runtime/getdosargv.c), so both halves of a fat APE see
// the same argv. ASCII delimiters are the same bytes in UTF-8 and UTF-16.
static int ParseArgs(const char *s, char *dst, char **argv, int max) {
  int argc = 0;
  while (*s) {
    while (*s == ' ' || *s == '\t') ++s;
    if (!*s) break;
    if (argc + 1 < max) argv[argc] = dst;
    ++argc;
    int inq = 0;
    while (*s) {
      if (!inq && (*s == ' ' || *s == '\t')) break;
      if (*s == '"' || *s == '\\') {
        int slashes = 0, quotes = 0;
        while (*s == '\\') ++slashes, ++s;
        while (*s == '"') ++quotes, ++s;
        if (!quotes) {
          while (slashes--) *dst++ = '\\';
        } else {
          for (; slashes >= 2; slashes -= 2) *dst++ = '\\';
          if (slashes) {
            *dst++ = '"';
            quotes--;
          }
          if (quotes > 0) {
            if (!inq) quotes--;
            for (int i = 3; i <= quotes + 1; i += 3) *dst++ = '"';
            inq = quotes % 3 == 0;
          }
        }
      } else {
        *dst++ = *s++;
      }
    }
    *dst++ = 0;
  }
  if (argc >= max) argc = max - 1;
  argv[argc] = 0;
  return argc;
}

static int memcmp8(const void *a, const char *b) {
  const u8 *p = a;
  for (int i = 0; i < 8; ++i)
    if (p[i] != (u8)b[i]) return 1;
  return 0;
}

static int IsArm64Elf(const struct Ehdr *e) {
  return e->ident[0] == 0x7f && e->ident[1] == 'E' && e->ident[2] == 'L' &&
         e->ident[3] == 'F' && e->ident[4] == 2 && e->machine == EM_AARCH64;
}

// Finds the AArch64 ELF header in the APE shell script's printf statements,
// exactly as ape/ape-m1.c does, or takes the file as an ELF if it is one,
// like the AArch64 programs that the build makes besides the APEs.
static int FindElf(u64 n) {
  static u8 buf[sizeof(struct Ehdr)];
  if (n >= sizeof(struct Ehdr) && IsArm64Elf((struct Ehdr *)g_head)) {
    memcpy(&g_ehdr, g_head, sizeof(g_ehdr));
    return 1;
  }
  if (n < 8) return 0;
  if (memcmp8(g_head, "MZqFpD='") && memcmp8(g_head, "jartsr='") &&
      memcmp8(g_head, "APEDBG='"))
    return 0;
  for (u8 *p = g_head, *pe = g_head + n; p + 8 < pe; ++p) {
    if (memcmp8(p, "printf '")) continue;
    u32 i = 0;
    int c;
    for (p += 8; p + 3 < pe && (c = *p++) != '\'';) {
      if (c == '\\' && '0' <= *p && *p <= '7') {
        c = *p++ - '0';
        if ('0' <= *p && *p <= '7') {
          c = c * 8 + (*p++ - '0');
          if ('0' <= *p && *p <= '7') c = c * 8 + (*p++ - '0');
        }
      }
      buf[i++] = c;
      if (i >= sizeof(buf)) break;
    }
    if (i < sizeof(buf)) continue;
    struct Ehdr *e = (struct Ehdr *)buf;
    if (e->ident[0] == 0x7f && e->ident[1] == 'E' && e->ident[2] == 'L' &&
        e->ident[3] == 'F' && e->ident[4] == 2 && e->machine == EM_AARCH64) {
      memcpy(&g_ehdr, e, sizeof(g_ehdr));
      return 1;
    }
  }
  return 0;
}

static u32 WinProt(u32 f) {
  if (f & PF_X) return f & PF_W ? PAGE_EXECUTE_READWRITE : PAGE_EXECUTE_READ;
  return f & PF_W ? PAGE_READWRITE : PAGE_READONLY;
}

struct MemoryBasicInformation {
  u64 base, allocbase;
  u32 allocprotect, partition;
  u64 size;
  u32 state, protect, type, pad;
};

// Says what holds part of [lo, hi): the first region in it that isn't free,
// with its allocation's base, the region's size, state and type (MEM_IMAGE
// 0x1000000, MEM_MAPPED 0x40000, MEM_PRIVATE 0x20000).
static void WhatIsAt(u64 lo, u64 hi) {
  struct MemoryBasicInformation m;
  for (u64 a = lo; a < hi; a = m.base + m.size) {
    if (!VirtualQuery((void *)a, &m, sizeof(m)) || !m.size) break;
    if (m.state == MEM_FREE) continue;
    WriteHex("range=", lo);
    WriteHex("-", hi);
    WriteHex("in use: base=", m.base);
    WriteHex("allocbase=", m.allocbase);
    WriteHex("size=", m.size);
    WriteHex("state=", m.state);
    WriteHex("type=", m.type);
    Write("\n");
    return;
  }
}

// Splits [addr, addr + n) off the front of the placeholder that starts at
// addr, unless that piece is the whole rest of the image range.
static void Carve(u64 addr, u64 n, u64 hi) {
  if (addr + n < hi &&
      !VirtualFree((void *)addr, n, MEM_RELEASE | MEM_PRESERVE_PLACEHOLDER))
    Die("cannot split the image placeholder");
}

struct StartupInfo {
  u32 cb, pad0;
  void *reserved, *desktop, *title;
  u32 x, y, xsize, ysize, xchars, ychars, fill, flags;
  unsigned short show, reserved2size;
  u32 pad1;
  void *reserved2;
  i64 in, out, err;
};

struct ProcessInformation {
  i64 process, thread;
  u32 pid, tid;
};

// Something already holds part of the image's link-address range in this
// process: on GitHub's Windows 11 ARM64 runners, about once in 2000 starts
// (never in 20000 on a VM). Each process gets its address space laid out
// afresh, randomly, so start the loader again, with the same command line,
// environment and standard handles, wait for it, and exit with its exit
// code; at most three times. The new process is in a job that kills it if
// this one goes, and the console's Ctrl-C reaches it, which this one
// ignores. With APE_DEBUG set, each retry says what held the range.
__attribute__((noreturn)) static void Retry(u64 lo, u64 hi) {
  U16 b[4];
  if (g_tries >= 3) {
    WhatIsAt(lo, hi);
    Die("cannot reserve the image's fixed address range");
  }
  if (GetEnvironmentVariableW(u"APE_DEBUG", b, 4)) {
    WhatIsAt(lo, hi);
    Write("ape: starting again\n");
  }
  static U16 self[1024], tries[2];
  u32 n = GetModuleFileNameW(0, self, 1024);
  if (!n || n >= 1024) Die("cannot find the loader to start it again");
  tries[0] = '1' + g_tries;
  SetEnvironmentVariableW(u"_COSMO_APE_RETRY", tries);
  if (g_origin) SetEnvironmentVariableW(u"_COSMO_APE_ORIGIN", g_path16);
  U16 *cmd = GetCommandLineW();  // CreateProcessW() wants a writable copy
  size_t len = 0;
  while (cmd[len]) ++len;
  U16 *cmd2 = Alloc((len + 1) * 2);
  memcpy(cmd2, cmd, (len + 1) * 2);
  struct StartupInfo si = {0};
  si.cb = sizeof(si);
  si.flags = 0x100;  // STARTF_USESTDHANDLES
  si.in = GetStdHandle(-10);
  si.out = GetStdHandle(-11);
  si.err = GetStdHandle(-12);
  i64 std[3] = {si.in, si.out, si.err};
  for (int i = 0; i < 3; ++i)
    if (std[i] && std[i] != -1) SetHandleInformation(std[i], 1, 1);  // inherit
  struct ProcessInformation pi;
  if (!CreateProcessW(self, cmd2, 0, 0, 1, 4 /* CREATE_SUSPENDED */, 0, 0, &si,
                      &pi))
    Die("cannot start the loader again");
  i64 job = CreateJobObjectW(0, 0);
  if (job) {
    u64 info[18] = {0};  // JOBOBJECT_EXTENDED_LIMIT_INFORMATION
    ((u32 *)info)[4] = 0x2000 | 0x1000;  // KILL_ON_JOB_CLOSE | SILENT_BREAKAWAY_OK
    if (SetInformationJobObject(job, 9, info, sizeof(info)))
      AssignProcessToJobObject(job, pi.process);
  }
  ResumeThread(pi.thread);
  CloseHandle(pi.thread);
  SetConsoleCtrlHandler(0, 1);
  WaitForSingleObject(pi.process, 0xffffffff);
  u32 rc = 127;
  GetExitCodeProcess(pi.process, &rc);
  ExitProcess(rc);
  __builtin_unreachable();
}

static void LoadElf(i64 fd) {
  struct Ehdr *e = &g_ehdr;
  if (e->type != ET_EXEC) Die("only ET_EXEC AArch64 images are supported");
  if (e->phentsize != sizeof(struct Phdr) || e->phnum > 32)
    Die("bad ELF program headers");
  if (!ReadAt(fd, e->phoff, g_phdr, e->phnum * sizeof(struct Phdr)))
    Die("cannot read ELF program headers");
  u64 lo = ~0ull, hi = 0;
  int entry_ok = 0;
  for (int i = 0; i < e->phnum; ++i) {
    struct Phdr *p = g_phdr + i;
    if (p->type == PT_INTERP || p->type == PT_DYNAMIC)
      Die("dynamic ELF isn't supported");
    if (p->type != PT_LOAD || !p->memsz) continue;
    if (p->filesz > p->memsz) Die("ELF p_filesz exceeds p_memsz");
    if ((p->vaddr & (PAGESZ - 1)) != (p->offset & (PAGESZ - 1)))
      Die("ELF p_vaddr incongruent with p_offset modulo 4096");
    u64 a = p->vaddr & -PAGESZ, b = (p->vaddr + p->memsz + PAGESZ - 1) & -PAGESZ;
    for (int j = 0; j < i; ++j) {
      struct Phdr *q = g_phdr + j;
      if (q->type != PT_LOAD || !q->memsz) continue;
      u64 c = q->vaddr & -PAGESZ, d = (q->vaddr + q->memsz + PAGESZ - 1) & -PAGESZ;
      if ((a > c ? a : c) < (b < d ? b : d))
        Die("ELF segments share a 4096-byte page");
    }
    if ((p->flags & PF_X) && p->vaddr <= e->entry &&
        e->entry < p->vaddr + p->memsz)
      entry_ok = 1;
    if (a < lo) lo = a;
    if (b > hi) hi = b;
  }
  if (!entry_ok) Die("ELF entrypoint not in an executable segment");

  // Reserve the image range as one placeholder, split it at the segments'
  // 4 KiB page bounds, and replace each piece with a copy-on-write view of
  // the file (read-only segments: pages shared between processes) or with
  // private memory (writable segments, read from the file). Placeholder
  // views only need 4 KiB-aligned file offsets and addresses, which every
  // ELF has, so any stock-layout image maps, wherever apelink put it.
  i64 sec = CreateFileMappingW(fd, 0, 0x80 /* PAGE_EXECUTE_WRITECOPY */, 0, 0, 0);
  if (!sec) Die("cannot create file mapping");
  i64 fsize = 0;
  GetFileSizeEx(fd, &fsize);
  u64 cur = lo & -GRANSZ;  // placeholders start on a 64 KiB boundary
#ifdef APE_TEST_RETRY  // the test build: the first APE_TEST_RETRY starts fail
  if (g_tries < APE_TEST_RETRY) Retry(cur, hi);
#endif
  if (VirtualAlloc2(0, (void *)cur, hi - cur, MEM_RESERVE | MEM_RESERVE_PLACEHOLDER,
                    PAGE_NOACCESS, 0, 0) != (void *)cur)
    Retry(cur, hi);
  for (int i = 0; i < e->phnum; ++i) {  // PT_LOADs are in address order
    struct Phdr *p = g_phdr + i;
    if (p->type != PT_LOAD || !p->memsz) continue;
    u64 page = p->vaddr & -PAGESZ;
    u64 fend = (p->vaddr + p->filesz + PAGESZ - 1) & -PAGESZ;
    u64 end = (p->vaddr + p->memsz + PAGESZ - 1) & -PAGESZ;
    if (page < cur) Die("ELF segments out of order");
    if (page > cur) {  // the gap before the segment stays unmapped
      Carve(cur, page - cur, hi);
      VirtualFree((void *)cur, 0, MEM_RELEASE);
    }
    u32 old;
    if (!(p->flags & PF_W) && p->filesz) {
      u64 off = p->offset & -PAGESZ;
      if (off + (fend - page) > (u64)fsize) Die("segment extends past the file");
      Carve(page, fend - page, hi);
      if (MapViewOfFile3(sec, -1, (void *)page, off, fend - page,
                         MEM_REPLACE_PLACEHOLDER, 0x80, 0, 0) != (void *)page)
        Die("cannot map segment at its link address");
      page = fend;  // any read-only bss follows as private memory
    }
    if (page < end) {
      Carve(page, end - page, hi);
      if (VirtualAlloc2(0, (void *)page, end - page,
                        MEM_RESERVE | MEM_COMMIT | MEM_REPLACE_PLACEHOLDER,
                        PAGE_READWRITE, 0, 0) != (void *)page)
        Die("cannot allocate segment at its link address");
      if ((p->flags & PF_W) && p->filesz &&
          !ReadAt(fd, p->offset, (void *)p->vaddr, p->filesz))
        Die("cannot read segment");
    }
    page = p->vaddr & -PAGESZ;
    if (!VirtualProtect((void *)page, end - page, WinProt(p->flags), &old))
      Die("cannot protect segment");
    if (p->flags & PF_X) FlushInstructionCache(-1, (void *)page, end - page);
    cur = end;
  }
  if (cur < hi) VirtualFree((void *)cur, 0, MEM_RELEASE);  // trailing piece
  CloseHandle(sec);  // the views keep the section alive
}

static u64 HwCaps(void) {
  u64 h = 1 | 2;                                // FP, ASIMD
  if (IsProcessorFeaturePresent(30)) h |= 0x78;  // AES PMULL SHA1 SHA2
  if (IsProcessorFeaturePresent(31)) h |= 0x80;  // CRC32
  if (IsProcessorFeaturePresent(34)) h |= 0x100;  // ATOMICS (LSE)
  if (IsProcessorFeaturePresent(43)) h |= 1 << 20;  // ASIMDDP
  return h;
}

static void GetRandom(void) {
  void *m = LoadLibraryExW(u"bcryptprimitives.dll", 0, 0x800);
  int (*prng)(void *, size_t) =
      m ? (int (*)(void *, size_t))GetProcAddress(m, "ProcessPrng") : 0;
  if (!prng || !prng(g_random, sizeof(g_random))) Die("no ProcessPrng");
}

// With APE_DEBUG set, report crashes that happen before the program has
// its own handler: code, pc, lr, sp, x0, and the faulting address.
static void WriteHex(const char *k, u64 x) {
  char b[24], *p = b;
  while (*k) *p++ = *k++;
  for (int i = 60; i >= 0; i -= 4) *p++ = "0123456789abcdef"[(x >> i) & 15];
  *p++ = ' ', *p = 0;
  Write(b);
}
static long OnCrash(void *ep) {
  u32 *rec = ((u32 **)ep)[0];
  u64 *ctx = ((u64 **)ep)[1];  // ARM64 CONTEXT: X0 at 8, Fp 240, Lr 248, Sp 256, Pc 264
  WriteHex("code=", rec[0]);
  WriteHex("pc=", ctx[33]);
  WriteHex("lr=", ctx[31]);
  WriteHex("sp=", ctx[32]);
  WriteHex("x0=", ctx[1]);
  WriteHex("fp=", ctx[30]);
  if (rec[0] == 0xC0000005) WriteHex("addr=", ((u64 *)(rec + 8))[1]);
  Write("\n");
  return 0;  // EXCEPTION_CONTINUE_SEARCH
}

void mainCRTStartup(void) {
  // Where is the program? See the top of this file.
  int have_path = 0;
  U16 t[4];
  if (GetEnvironmentVariableW(u"_COSMO_APE_RETRY", t, 4) == 1 && '1' <= t[0] &&
      t[0] <= '3') {
    g_tries = t[0] - '0';
    SetEnvironmentVariableW(u"_COSMO_APE_RETRY", 0);  // not for the program
  }
  u32 n = GetEnvironmentVariableW(u"_COSMO_APE_ORIGIN", g_path16, 1024);
  if (n && n < 1024) {
    have_path = g_origin = 1;
    SetEnvironmentVariableW(u"_COSMO_APE_ORIGIN", 0);  // not for grandchildren
  } else if ((n = GetModuleFileNameW(0, g_path16, 1024)) && n < 1024) {
    i64 self = CreateFileW(g_path16, 0x80000000u, 7, 0, 3, 0x80, 0);
    u32 got = 0;
    if (self != -1 && ReadFile(self, g_head, 8, &got, 0) && got == 8 &&
        !memcmp8(g_head, "MZqFpD='"))
      have_path = 1;  // we are the PE image of an AArch64-only APE
    if (self != -1) CloseHandle(self);
  }

  {
    U16 b[4];
    if (GetEnvironmentVariableW(u"APE_DEBUG", b, 4))
      AddVectoredExceptionHandler(1, OnCrash);
  }

  // UTF-8 command line, then argv.
  U16 *cmd16 = GetCommandLineW();
  int clen = WideCharToMultiByte(65001, 0, cmd16, -1, 0, 0, 0, 0);
  char *cmd = Alloc(clen * 2 + 16);
  WideCharToMultiByte(65001, 0, cmd16, -1, cmd, clen, 0, 0);
  char **argv = Alloc(sizeof(char *) * (clen / 2 + 2));
  int argc = ParseArgs(cmd, cmd + clen, argv, clen / 2 + 2);
  if (!have_path) {
    if (argc < 2) {
      Write("usage: ape PROG [ARGV1,ARGV2,...]\n"
            "actually portable executable loader for windows on arm64\n");
      ExitProcess(1);
    }
    if (!MultiByteToWideChar(65001, 0, argv[1], -1, g_path16, 1024))
      Die("path too long");
    ++argv, --argc;  // the program sees itself as argv[0]
  }
  if (!WideCharToMultiByte(65001, 0, g_path16, -1, g_path, sizeof(g_path), 0, 0))
    Die("path too long");

  // Open the APE and find its AArch64 image.
  // GENERIC_READ | GENERIC_EXECUTE, for executable views
  i64 fd = CreateFileW(g_path16, 0xA0000000u, 7, 0, 3, 0x80, 0);
  if (fd == -1) Die("cannot open");
  u32 got = 0;
  if (!ReadFile(fd, g_head, sizeof(g_head), &got, 0)) Die("cannot read");
  if (!FindElf(got)) Die("no AArch64 ELF image in this APE");
  LoadElf(fd);
  CloseHandle(fd);

  // UTF-8 environment, without _COSMO_APE_ORIGIN.
  U16 *env16 = GetEnvironmentStringsW();
  int elen16 = 0;
  while (env16[elen16] || env16[elen16 + 1]) ++elen16;
  elen16 += 2;
  char *env = Alloc(elen16 * 3 + 16);
  int elen = WideCharToMultiByte(65001, 0, env16, elen16, env, elen16 * 3, 0, 0);
  FreeEnvironmentStringsW(env16);
  int envc = 0;
  for (int i = 0; i + 1 < elen && env[i]; i += StrLen(env + i) + 1) ++envc;

  g_lib.magic = WINARMLIB_MAGIC;
  g_lib.version = WINARMLIB_VERSION;
  // the functions themselves, not our thunks: a forked child copies
  // these, and our image needn't be at the same address in it
  extern void *__imp_GetProcAddress, *__imp_LoadLibraryExW;
  g_lib.kernel32 = GetModuleHandleW(u"kernel32.dll");
  g_lib.GetProcAddress = (void *(*)(void *, const char *))__imp_GetProcAddress;
  g_lib.LoadLibraryExW = (void *(*)(const U16 *, void *, u32))__imp_LoadLibraryExW;
  g_lib.path16 = g_path16;
  GetRandom();

  // Stack: committed (no __chkstk probes in ELF code), guard page at bottom.
  u8 *stack = Alloc(STACKSZ);
  u32 old;
  VirtualProtect(stack, PAGESZ, PAGE_READWRITE | PAGE_GUARD, &old);
  // The strings go at the top of the stack, as on Linux, so that they're
  // inside the stack mapping the program knows about.
  u8 *top = stack + STACKSZ;
  top -= sizeof(g_random);
  memcpy(top, g_random, sizeof(g_random));
  u8 *random = top;
  n = StrLen(g_path) + 1;
  top -= n;
  memcpy(top, g_path, n);
  char *execfn = (char *)top;
  top -= elen;
  memcpy(top, env, elen);
  env = (char *)top;
  for (int i = argc; i--;) {
    n = StrLen(argv[i]) + 1;
    top -= n;
    memcpy(top, argv[i], n);
    argv[i] = (char *)top;
  }
  u64 words = 1 + argc + 1 + envc + 1 + 2 * 9;
  u64 *sp = (u64 *)(((u64)top - words * 8) & -16ull);
  u64 *w = sp;
  *w++ = argc;
  for (int i = 0; i < argc; ++i) *w++ = (u64)argv[i];
  *w++ = 0;
  for (int i = 0; i + 1 < elen && env[i]; i += StrLen(env + i) + 1)
    *w++ = (u64)(env + i);
  *w++ = 0;
  u64 aux[] = {AT_PHDR,   (u64)g_phdr,  AT_PHENT, sizeof(struct Phdr),
               AT_PHNUM,  g_ehdr.phnum, AT_ENTRY, g_ehdr.entry,
               AT_PAGESZ, PAGESZ,       AT_HWCAP, HwCaps(),
               AT_RANDOM, (u64)random,  AT_EXECFN, (u64)execfn,
               AT_NULL,   0};
  for (u64 i = 0; i < sizeof(aux) / 8; ++i) *w++ = aux[i];

  register u64 *x0 __asm__("x0") = sp;
  register char *x2 __asm__("x2") = execfn;
  register u64 x3 __asm__("x3") = 4; /* _HOSTWINDOWS */
  register struct WinArmLib *x15 __asm__("x15") = &g_lib;
  register u64 x16 __asm__("x16") = g_ehdr.entry;
  __asm__ volatile("mov\tx1,#0\n\tmov\tx4,#0\n\tmov\tx5,#0\n\t"
                   "mov\tx6,#0\n\tmov\tx7,#0\n\tmov\tx8,#0\n\t"
                   "mov\tx9,#0\n\tmov\tx10,#0\n\tmov\tx11,#0\n\t"
                   "mov\tx12,#0\n\tmov\tx13,#0\n\tmov\tx14,#0\n\t"
                   "mov\tx17,#0\n\tmov\tx19,#0\n\tmov\tx20,#0\n\t"
                   "mov\tx21,#0\n\tmov\tx22,#0\n\tmov\tx23,#0\n\t"
                   "mov\tx24,#0\n\tmov\tx25,#0\n\tmov\tx26,#0\n\t"
                   "mov\tx27,#0\n\tmov\tx28,#0\n\tmov\tx29,#0\n\t"
                   "mov\tx30,#0\n\tmov\tsp,x0\n\tmov\tx0,#0\n\tbr\tx16"
                   :
                   : "r"(x0), "r"(x2), "r"(x3), "r"(x15), "r"(x16)
                   : "memory");
  __builtin_unreachable();
}
