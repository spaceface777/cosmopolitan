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
#include "libc/assert.h"
#include "libc/atomic.h"
#include "libc/calls/internal.h"
#include "libc/calls/sig.internal.h"
#include "libc/calls/struct/rlimit.h"
#include "libc/calls/syscall-nt.internal.h"
#include "libc/calls/syscall_support-nt.internal.h"
#include "libc/intrin/dll.h"
#include "libc/intrin/maps.h"
#include "libc/intrin/nomultics.h"
#include "libc/intrin/weaken.h"
#include "libc/limits.h"
#include "libc/macros.h"
#include "libc/nexgen32e/rdtsc.h"
#include "libc/nt/accounting.h"
#include "libc/nt/console.h"
#include "libc/nt/enum/consolemodeflags.h"
#include "libc/nt/enum/creationdisposition.h"
#include "libc/nt/enum/filemapflags.h"
#include "libc/nt/enum/memflags.h"
#include "libc/nt/enum/pageflags.h"
#include "libc/nt/files.h"
#include "libc/nt/memory.h"
#include "libc/nt/pedef.internal.h"
#include "libc/nt/process.h"
#include "libc/nt/runtime.h"
#include "libc/nt/signals.h"
#include "libc/nt/struct/systeminfo.h"
#include "libc/nt/systeminfo.h"
#include "libc/nt/thread.h"
#include "libc/nt/thunk/msabi.h"
#include "libc/runtime/internal.h"
#include "libc/runtime/runtime.h"
#include "libc/runtime/stack.h"
#include "libc/runtime/winargs.internal.h"
#include "libc/runtime/winarm.internal.h"
#include "libc/serialize.h"
#include "libc/sock/internal.h"
#include "libc/str/str.h"
#include "libc/sysv/consts/map.h"
#include "libc/sysv/consts/prot.h"
#include "libc/sysv/consts/sig.h"
#include "libc/sysv/pib.h"
#include "libc/thread/tls.h"
#if SupportsWindows()

__static_yoink("__rlimit_init");

#define abi __msabi textwindows dontinstrument

// clang-format off
__msabi extern typeof(AddVectoredExceptionHandler) *const __imp_AddVectoredExceptionHandler;
__msabi extern typeof(DuplicateHandle) *const __imp_DuplicateHandle;
__msabi extern typeof(FreeEnvironmentStrings) *const __imp_FreeEnvironmentStringsW;
__msabi extern typeof(GetCommandLine) *const __imp_GetCommandLineW;
__msabi extern typeof(GetConsoleMode) *const __imp_GetConsoleMode;
__msabi extern typeof(GetCurrentDirectory) *const __imp_GetCurrentDirectoryW;
__msabi extern typeof(GetCurrentDirectory) *const __imp_GetCurrentDirectoryW;
__msabi extern typeof(GetCurrentProcessId) *const __imp_GetCurrentProcessId;
__msabi extern typeof(GetEnvironmentStrings) *const __imp_GetEnvironmentStringsW;
__msabi extern typeof(GetEnvironmentVariable) *const __imp_GetEnvironmentVariableW;
__msabi extern typeof(GetFileAttributes) *const __imp_GetFileAttributesW;
__msabi extern typeof(GetStdHandle) *const __imp_GetStdHandle;
__msabi extern typeof(GetSystemInfo) *const __imp_GetSystemInfo;
__msabi extern typeof(GetSystemInfo) *const __imp_GetSystemInfo;
__msabi extern typeof(GetUserName) *const __imp_GetUserNameW;
__msabi extern typeof(SetConsoleCP) *const __imp_SetConsoleCP;
__msabi extern typeof(SetConsoleCtrlHandler) *const __imp_SetConsoleCtrlHandler;
__msabi extern typeof(SetConsoleMode) *const __imp_SetConsoleMode;
__msabi extern typeof(SetConsoleOutputCP) *const __imp_SetConsoleOutputCP;
__msabi extern typeof(SetEnvironmentVariable) *const __imp_SetEnvironmentVariableW;
__msabi extern typeof(SetStdHandle) *const __imp_SetStdHandle;
__msabi extern typeof(TerminateProcess) *const __imp_TerminateProcess;
__msabi extern typeof(TlsAlloc) *const __imp_TlsAlloc;
__msabi extern typeof(VirtualAllocEx) *const __imp_VirtualAllocEx;
__msabi extern typeof(VirtualProtectEx) *const __imp_VirtualProtectEx;
__msabi extern typeof(WriteFile) *const __imp_WriteFile;
// clang-format on

#ifdef __x86_64__
void cosmo(int, char **, char **, long (*)[2]) wontreturn;
void __stack_call(int, char **, char **, long (*)[2],
                  void (*)(int, char **, char **, long (*)[2]),
                  void *) wontreturn;
#endif

// fork() takes these to the child (see fork-nt.c)
bool __winmain_isfork;
intptr_t __winmain_jmpbuf[5];
struct CosmoTib *__winmain_tib;
extern atomic_ulong __fake_process_signals;

__funline int IsAlpha(int c) {
  return ('A' <= c && c <= 'Z') || ('a' <= c && c <= 'z');
}

abi static char16_t *StrStr(const char16_t *haystack, const char16_t *needle) {
  size_t i;
  for (;;) {
    for (i = 0;; ++i) {
      if (!needle[i])
        return (/*unconst*/ char16_t *)haystack;
      if (!haystack[i])
        break;
      if (needle[i] != haystack[i])
        break;
    }
    if (!*haystack++)
      break;
  }
  return 0;
}

abi static void PrintError(const char *s, size_t n) {
#define PrintError(s) PrintError(s, sizeof(s) - 1)
  __imp_WriteFile(__imp_GetStdHandle(kNtStdErrorHandle), s, n, 0, 0);
}

// detect the unholiest of environments
abi static bool32 IsWslChimera(void) {
  char16_t path[PATH_MAX];
  return __imp_GetCurrentDirectoryW(PATH_MAX, path) &&  //
         path[0] == '\\' &&                             //
         path[1] == '\\' &&                             //
         path[2] == 'w' &&                              //
         path[3] == 's' &&                              //
         path[4] == 'l';
}

// this ensures close(1) won't accidentally close(2) for example
abi static void DeduplicateStdioHandles(void) {
  for (long i = 0; i < 3; ++i) {
    int64_t h1 = __imp_GetStdHandle(kNtStdio[i]);
    for (long j = i + 1; j < 3; ++j) {
      int64_t h2 = __imp_GetStdHandle(kNtStdio[j]);
      if (h1 == h2) {
        int64_t h3;
        __imp_DuplicateHandle(-1, h2, -1, &h3, 0, false,
                              kNtDuplicateSameAccess);
        __imp_SetStdHandle(kNtStdio[j], h3);
      }
    }
  }
}

abi static bool32 HasEnvironmentVariable(const char16_t *name) {
  char16_t buf[4];
  return __imp_GetEnvironmentVariableW(name, buf, ARRAYLEN(buf));
}

// if the program links sigaction() then __sig_crash() replaces this
abi static unsigned OnEarlyWinCrash(struct NtExceptionPointers *ep) {
  int code, sig = __sig_crash_sig(ep->ExceptionRecord->ExceptionCode, &code);
  __imp_TerminateProcess(-1, sig);
  __builtin_unreachable();
}

// makes console into utf-8 ansi/xterm style tty
abi static void WinInitConsole(bool cui) {
  __imp_SetConsoleOutputCP(kNtCpUtf8);
  if (cui) {
    __imp_SetConsoleCP(kNtCpUtf8);
    for (int i = 0; i <= 2; ++i) {
      uint32_t m;
      intptr_t h = __imp_GetStdHandle(kNtStdio[i]);
      if (__imp_GetConsoleMode(h, &m)) {
        if (!i) {
          m |= kNtEnableMouseInput | kNtEnableWindowInput |
               kNtEnableProcessedInput;
        } else {
          m &= ~kNtDisableNewlineAutoReturn;
          m |= kNtEnableProcessedOutput | kNtEnableVirtualTerminalProcessing;
        }
        __imp_SetConsoleMode(h, m);
      }
    }
  }
}

// defines the environment variables unix programs expect
abi static void WinInitEnviron(char16_t (*buf)[257]) {
  char16_t *tmp16 = *buf;

  // define $TERM if it's not already present
  // programs like emacs will stop the world and nag if it's not set
  if (!HasEnvironmentVariable(u"TERM"))
    __imp_SetEnvironmentVariableW(u"TERM", u"xterm-256color");

  // define $USER as GetUserName() if not set
  // Windows doesn't define this environment variable by default
  uint32_t vsize = 257;
  if (!HasEnvironmentVariable(u"USER") && __imp_GetUserNameW(buf, &vsize))
    __imp_SetEnvironmentVariableW(u"USER", tmp16);

  // define $HOME as $HOMEDRIVE$HOMEPATH if not set
  // Windows doesn't define this environment variable by default
  uint32_t vlen;
  if (!HasEnvironmentVariable(u"HOME") &&
      (vlen = __imp_GetEnvironmentVariableW(u"HOMEDRIVE", tmp16, 257)) < 257 &&
      (vlen += __imp_GetEnvironmentVariableW(u"HOMEPATH", tmp16 + vlen,
                                             257 - vlen)) < 257 &&
      vlen) {
    __imp_SetEnvironmentVariableW(u"HOME", tmp16);
  }
}

// unixifies dos absolute paths in argv
abi static void WinFixArgv(char **argv) {
  for (int i = 0; argv[i]; ++i) {
    if (IsAlpha(argv[i][0]) &&  //
        argv[i][1] == ':' &&    //
        (argv[i][2] == '\\' ||  //
         // the program name is always a path
         (!i && argv[i][2] == '/'))) {
      // turn c:/... into /c/...
      argv[i][1] = argv[i][0];
      argv[i][0] = '/';
      // use forward slashes
      for (int j = 0; argv[i][j]; ++j)
        if (argv[i][j] == '\\')
          argv[i][j] = '/';
    }
  }
}

#ifdef __x86_64__
// main function of windows init process
// i.e. first process spawned that isn't forked
abi wontreturn static void WinInit(const char16_t *cmdline) {
  __oldstack = (intptr_t)__builtin_frame_address(0);

  WinInitConsole((intptr_t)v_ntsubsystem == kNtImageSubsystemWindowsCui);

  // allocate memory for stack and argument block
  char *stackaddr = (char *)GetStaticStackAddr(0);
  size_t stacksize = GetStaticStackSize();
  __imp_VirtualAllocEx(
      GetCurrentProcess(), stackaddr, stacksize, kNtMemReserve | kNtMemCommit,
      ((intptr_t)ape_stack_prot & PROT_EXEC) ? kNtPageExecuteReadwrite
                                             : kNtPageReadwrite);
  uint32_t oldattr;  // the guard page, above room for its exception
  __imp_VirtualProtectEx(GetCurrentProcess(), stackaddr + GetStackRoom(),
                         GetGuardSize(), kNtPageReadwrite | kNtPageGuard,
                         &oldattr);
  if (_weaken(__maps_init))
    _weaken(__maps_init)();
  if (_weaken(__maps_stack)) {
    struct NtSystemInfo si;
    __imp_GetSystemInfo(&si);
    _weaken(__maps_stack)(stackaddr, si.dwPageSize,
                          GetStackRoom() + GetGuardSize(), stacksize,
                          (intptr_t)ape_stack_prot);
  }
  struct WinArgs *wa =
      (struct WinArgs *)(stackaddr + (stacksize - sizeof(struct WinArgs)));

  WinInitEnviron(&wa->tmp16);

  // parse utf-16 command into utf-8 argv array in argument block
  int count = GetDosArgv(cmdline, wa->argblock, ARRAYLEN(wa->argblock),
                         wa->argv, ARRAYLEN(wa->argv));
  WinFixArgv(wa->argv);

  // translate utf-16 win32 environment into utf-8 environment variables
  char16_t *env16 = __imp_GetEnvironmentStringsW();
  GetDosEnviron(env16, wa->envblock, ARRAYLEN(wa->envblock) - 8, wa->envp,
                ARRAYLEN(wa->envp) - 1);
  __imp_FreeEnvironmentStringsW(env16);
  __envp = &wa->envp[0];

  // handover control to cosmopolitan runtime
  __stack_call(count, wa->argv, wa->envp, wa->auxv, cosmo, wa);
}
#endif /* __x86_64__ */

static int Atoi(const char16_t *str) {
  int c;
  unsigned x = 0;
  while ((c = *str++)) {
    if ('0' <= c && c <= '9') {
      x *= 10;
      x += c - '0';
    } else {
      return -1;
    }
  }
  return x;
}

abi static int WinGetPid(const char16_t *var) {
  uint32_t len;
  char16_t val[12];
  if ((len = __imp_GetEnvironmentVariableW(var, val, ARRAYLEN(val)))) {
    int pid = -1;
    if (len < ARRAYLEN(val))
      pid = Atoi(val);
    __imp_SetEnvironmentVariableW(var, NULL);
    if (pid > 0)
      return pid;
  }
  return 0;
}

abi dontinline static bool WinMainCwd(struct CosmoPib *pib) {
  char16_t cwd[PATH_MAX];
  uint32_t len = __imp_GetCurrentDirectoryW(PATH_MAX, cwd);
  if (!len || len + 1 >= PATH_MAX)
    return false;
  if (__mkunixpath(cwd, pib->cwd) == -1)
    return false;
  return true;
}

__msabi void sys_clock_nanosleep_nt_init(void);

// first steps of every windows process, including fork children
// returns nonzero exit code if the program can't run
abi static int WinStartEarly(void) {
  __sig_wipe();
  struct NtSystemInfo si;
  __imp_GetSystemInfo(&si);
  __pagesize = si.dwPageSize;
  // mmap() places memory in placeholders, which are page granular
  __gransize = si.dwPageSize;
  __imp_AddVectoredExceptionHandler(true, (void *)OnEarlyWinCrash);
  if (_weaken(sys_clock_nanosleep_nt_init))
    _weaken(sys_clock_nanosleep_nt_init)();
  if (!IsTiny() && IsWslChimera()) {
    PrintError("error: APE is running on WIN32 inside WSL. You need to run: "
               "sudo sh -c 'echo -1 > /proc/sys/fs/binfmt_misc/WSLInterop'\n");
    return 77 << 8;  // exit(77)
  }
  return 0;
}

// sets up the process information block and standard i/o
// returns nonzero exit code if the program can't run
abi static int WinStartProcess(void) {
  struct CosmoPib *pib = __get_pib();

  // TODO(jart): do something better to save/restore this
  pib->rlimit[RLIMIT_NOFILE].rlim_cur = ~1024L;

  if ((pib->pid = WinGetPid(u"_COSMO_PID"))) {
    // keeps the signals pending for our pid: execve() passes those that
    // it saw in $_SIGS, but more may come while we start
    if (!(pib->sigpending = __sig_map_process(pib->pid, kNtOpenAlways)))
      pib->sigpending = &__fake_process_signals;
  } else {
    pib->pid = __generate_pid(&pib->sigpending);
    atomic_store_explicit(pib->sigpending, 0, memory_order_release);
  }
  if (!WinMainCwd(pib))
    return 9;
  if (_weaken(WinSockInit))
    _weaken(WinSockInit)();
  DeduplicateStdioHandles();
  return 0;
}

#ifdef __x86_64__

abi int64_t WinMain(int64_t hInstance, int64_t hPrevInstance,
                    const char *lpCmdLine, int64_t nCmdShow) {
  int rc;
  extern char os asm("__hostos");
  os = _HOSTWINDOWS;  // madness https://news.ycombinator.com/item?id=21019722
  __tls_enabled = false;
  ftrace_enabled(-1);
  if ((rc = WinStartEarly()))
    return rc;
  if (__winmain_isfork)
    __builtin_longjmp(__winmain_jmpbuf, 1);
  kStartTsc = rdtsc();
  if ((rc = WinStartProcess()))
    return rc;
  ftrace_enabled(+1);
  WinInit(__imp_GetCommandLineW());
}

#else /* __aarch64__ */

/**
 * Prepares an AArch64 program for Windows, called early by cosmo().
 *
 * The APE loader has already built argv and the environment in the
 * Linux style. This does what WinMain() does on x86-64 besides that.
 *
 * @param argv is modified in place to unixify dos paths
 */
textwindows void __winarm_init(char **argv) {
  int rc;
  // windows code finds the tib through a tls slot, not just x28
  __tls_index = __imp_TlsAlloc();
  __set_tls_win32(__get_tls());
  ftrace_enabled(-1);
  if ((rc = WinStartEarly()) || (rc = WinStartProcess()))
    __imp_TerminateProcess(-1, rc);
  WinInitConsole(true);  // the loader is a console program
  WinFixArgv(argv);
  ftrace_enabled(+1);
}

/**
 * Starts a child process that fork() built (see fork-nt.c).
 *
 * The parent copied its memory into the child, which Windows started as
 * the APE loader. Windows calls this instead of the loader's entry, on
 * its own stack, once it has loaded kernel32. The other dlls the parent
 * had loaded have to be loaded again: the import slots point into them.
 */
textwindows wontreturn void __winarm_fork_child(void) {
  register long x28 asm("x28") = (long)__adj_tls(__winmain_tib);
  asm volatile("" : "+r"(x28));
  __tls_enabled_set(false);
  ftrace_enabled(-1);
  struct WinArmForkDlls *d = &__winarm_fork_dlls;
  for (int i = 0; i < d->n; ++i)
    if (__winarm->LoadLibraryExW(d->paths + d->path[i], 0, 0) !=
        (int64_t)d->base[i])
      __imp_TerminateProcess(-1, SIGURG);
  if (WinStartEarly())
    __imp_TerminateProcess(-1, SIGURG);
  __builtin_longjmp(__winmain_jmpbuf, 1);
}

struct WinArmForkDlls __winarm_fork_dlls;

/**
 * Builds the environment of an AArch64 program on Windows.
 *
 * This is the loader's environment plus $TERM, $USER and $HOME, as on
 * x86-64. It's called by cosmo() once mmap() works.
 */
textwindows char **__winarm_environ(void) {
  char16_t tmp16[257];
  WinInitEnviron(&tmp16);
  struct WinArgs *wa = mmap(0, sizeof(struct WinArgs), PROT_READ | PROT_WRITE,
                            MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
  if (wa == MAP_FAILED)
    __imp_TerminateProcess(-1, 12);
  char16_t *env16 = __imp_GetEnvironmentStringsW();
  GetDosEnviron(env16, wa->envblock, ARRAYLEN(wa->envblock) - 8, wa->envp,
                ARRAYLEN(wa->envp) - 1);
  __imp_FreeEnvironmentStringsW(env16);
  return wa->envp;
}

#endif /* __x86_64__ */

#endif /* SupportsWindows() */
