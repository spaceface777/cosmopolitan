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
#include "ape/sections.internal.h"
#include "libc/calls/flocks.h"
#include "libc/calls/internal.h"
#include "libc/calls/sig.internal.h"
#include "libc/calls/state.internal.h"
#include "libc/calls/syscall-nt.internal.h"
#include "libc/calls/syscall_support-nt.internal.h"
#include "libc/dce.h"
#include "libc/errno.h"
#include "libc/intrin/atomic.h"
#include "libc/intrin/directmap.h"
#include "libc/intrin/dll.h"
#include "libc/intrin/fds.h"
#include "libc/intrin/kprintf.h"
#include "libc/intrin/maps.h"
#include "libc/intrin/strace.h"
#include "libc/intrin/weaken.h"
#include "libc/limits.h"
#include "libc/macros.h"
#include "libc/mem/alloca.h"
#include "libc/nt/enum/context.h"
#include "libc/nt/enum/creationdisposition.h"
#include "libc/nt/enum/filemapflags.h"
#include "libc/nt/enum/memflags.h"
#include "libc/nt/enum/pageflags.h"
#include "libc/nt/enum/processcreationflags.h"
#include "libc/nt/enum/startf.h"
#include "libc/nt/errors.h"
#include "libc/nt/events.h"
#include "libc/nt/files.h"
#include "libc/nt/memory.h"
#include "libc/nt/nt/loader.h"
#include "libc/nt/ntdll.h"
#include "libc/nt/process.h"
#include "libc/nt/runtime.h"
#include "libc/nt/struct/context.h"
#include "libc/nt/struct/ldr.h"
#include "libc/nt/struct/ldrdatatableentry.h"
#include "libc/nt/struct/memorybasicinformation.h"
#include "libc/nt/struct/processinformation.h"
#include "libc/nt/struct/startupinfo.h"
#include "libc/nt/thread.h"
#include "libc/nt/thunk/msabi.h"
#include "libc/nt/winsock.h"
#include "libc/proc/ntspawn.h"
#include "libc/proc/proc.h"
#include "libc/runtime/internal.h"
#include "libc/runtime/runtime.h"
#include "libc/runtime/symbols.internal.h"
#include "libc/runtime/winarm.internal.h"
#include "libc/str/str.h"
#include "libc/sysv/consts/map.h"
#include "libc/sysv/consts/prot.h"
#include "libc/sysv/consts/sig.h"
#include "libc/sysv/errfuns.h"
#include "libc/sysv/pib.h"
#include "libc/thread/tls.h"
#if SupportsWindows()

extern long __klog_handle;
extern bool __winmain_isfork;
extern intptr_t __winmain_jmpbuf[5];
extern struct CosmoTib *__winmain_tib;

__msabi extern typeof(MapViewOfFileEx) *const __imp_MapViewOfFileEx;
__msabi extern typeof(TerminateProcess) *const __imp_TerminateProcess;
__msabi extern typeof(TlsAlloc) *const __imp_TlsAlloc;
__msabi extern typeof(VirtualProtectEx) *const __imp_VirtualProtectEx;

static textwindows void *sys_fork_nt_malloc(size_t size) {
  return HeapAlloc(GetProcessHeap(), 0, size);
}

static textwindows void sys_fork_nt_free(void *ptr) {
  HeapFree(GetProcessHeap(), 0, ptr);
}

textwindows wontreturn static void AbortFork(const char *func, void *addr) {
#if SYSDEBUG
  kprintf("fork() %!s(%lx) failed with win32 error %u\n", func, addr,
          GetLastError());
#endif
  __imp_TerminateProcess(-1, __nt_exit_code(0, SIGURG));
  __builtin_unreachable();
}

textwindows static void ViewOrDie(int64_t h, uint32_t access, size_t pos,
                                  size_t size, void *base) {
TryAgain:
  if (!__imp_MapViewOfFileEx(h, access, pos >> 32, pos, size, base)) {
    if ((access & kNtFileMapExecute) &&
        GetLastError() == kNtErrorAccessDenied) {
      access &= ~kNtFileMapExecute;
      goto TryAgain;
    }
    AbortFork("ViewOrDie", base);
  }
}

textwindows static void sys_fork_nt_child(void) {

  // setup runtime
  __klog_handle = 0;
#ifdef __x86_64__
  // aarch64 did this first thing (__winarm_fork_child)
  __tls_index = __imp_TlsAlloc();
  __set_tls_win32(__winmain_tib);
#endif
  __tls_enabled_set(true);

  // forget posix advisory locks
  if (_weaken(__flocks_wipe))
    _weaken(__flocks_wipe)();

  // resurrect shared memory mappings
  struct Map *next;
  for (struct Map *map = __maps_first(); map; map = next) {
    next = __maps_next(map);

    // cleanup nofork mappings
    if (map->flags & MAP_NOFORK) {
      if ((map->flags & MAP_TYPE) != MAP_FILE) {
        tree_remove(&__maps.maps, &map->tree);
        __maps.pages -= (map->size + __pagesize - 1) / __pagesize;
        __maps.count -= 1;
        __maps_free(map);
      }
#ifdef __aarch64__
      // our image is private memory now (see sys_fork_nt_image)
      map->iscow = false;
#endif
      continue;
    }

    // parent recreated our placeholder memory already, except views of
    // shared sections, for which it left us a placeholder of their size
    if (map->placed) {
      if (!map->isview || (map->flags & MAP_TYPE) != MAP_SHARED) {
        // private memory and copy-on-write views became private memory
        map->isview = false;
        map->iscow = false;
        map->hand = MAPS_VIRTUAL;
      } else if (map->hand != MAPS_SUBREGION) {
        struct Map *last = map, *m2;
        while ((m2 = __maps_next(last)) && m2->isview &&
               m2->hand == MAPS_SUBREGION)
          last = m2;
        // a file's section may end before the page does
        char *end = last->addr + last->size;
        // like ViewOrDie(), the inherited handle may not grant execute
        while (!MapViewOfFile3(map->hand, -1, map->addr, map->off,
                               end - map->addr, kNtMemReplacePlaceholder,
                               map->viewprot, 0, 0)) {
          if (GetLastError() != kNtErrorAccessDenied)
            AbortFork("MapViewOfFile3", map->addr);
          if (map->viewprot == kNtPageExecuteReadwrite)
            map->viewprot = kNtPageReadwrite;
          else if (map->viewprot == kNtPageExecuteRead)
            map->viewprot = kNtPageReadonly;
          else
            AbortFork("MapViewOfFile3", map->addr);
        }
        for (m2 = map;; m2 = __maps_next(m2)) {
          unsigned old_protect;
          if (!VirtualProtect(m2->addr, (m2->size + __pagesize - 1) & -__pagesize,
                              __prot2nt(m2->prot, false), &old_protect))
            AbortFork("VirtualProtect", m2->addr);
          if (m2 == last)
            break;
        }
      }
      continue;
    }

    // private maps already copied/protected to child by parent
    if ((map->flags & MAP_TYPE) != MAP_SHARED) {
      // it's not copy-on-write anymore
      map->iscow = false;
      // but it used VirtualAlloc() so munmap() must VirtualFree()
      if (map->hand > 0) {
        CloseHandle(map->hand);
        map->hand = MAPS_VIRTUAL;
      }
      continue;
    }

    // handle granularity aligned shared mapping
    if (__maps_isalloc(map)) {

      // get true size of win32 allocation
      size_t allocsize = map->size;
      for (struct Map *map2 = next; map2; map2 = __maps_next(map2)) {
        if (!__maps_isalloc(map2) && map->addr + allocsize == map2->addr) {
          allocsize += map2->size;
        } else {
          break;
        }
      }

      // create allocation with most permissive access possible
      // if we don't create as rwx then we can't mprotect(rwx) later
      unsigned access;
      if (map->readonlyfile) {
        access = kNtFileMapRead | kNtFileMapExecute;
      } else {
        access = kNtFileMapWrite | kNtFileMapExecute;
      }

      // resurrect copyless memory via inherited win32 handle
      ViewOrDie(map->hand, access, map->off, allocsize, map->addr);
    }

    // restore memory protection status on pages
    unsigned old_protect;
    if (!__imp_VirtualProtectEx(GetCurrentProcess(), map->addr, map->size,
                                __prot2nt(map->prot, false), &old_protect))
      AbortFork("VirtualProtectEx", map->addr);
  }

  // function tracing is now safe
  ftrace_enabled(+1);

  // initialize winsock
  void WinSockFork(void);
  if (_weaken(WinSockFork))
    _weaken(WinSockFork)();

  // rewrap the stdin named pipe hack
  // since the handles closed on fork
  __get_pib()->fds.p[0].handle = GetStdHandle(kNtStdInputHandle);
  __get_pib()->fds.p[1].handle = GetStdHandle(kNtStdOutputHandle);
  __get_pib()->fds.p[2].handle = GetStdHandle(kNtStdErrorHandle);
}

// recreates our placeholder reservations in the child
//
// the child gets the same reservations and the same pieces in them. the
// free runs stay placeholders, private memory is copied, and views of
// shared sections are mapped into the child from here. copy-on-write
// views become private memory, since windows can't share those pages
static textwindows bool sys_fork_nt_placed_fail(int line, void *addr,
                                                size_t size) {
  STRACE("fork() placeholder copy failed at fork-nt.c:%d for %p+%#zx w/ win32 "
         "error %u",
         line, addr, size, GetLastError());
  return false;
}

// the stack pointer of the thread that forks. the child returns from
// fork() into the frames above it, so what's below it is dead
static textwindows char *sys_fork_nt_sp(void) {
  char *sp;
#ifdef __x86_64__
  __asm__ volatile("mov\t%%rsp,%0" : "=r"(sp));
#else
  __asm__ volatile("mov\t%0,sp" : "=r"(sp));
#endif
  return sp;
}

// where the child's copy of [p,q) has to start: the forking thread's
// stack is copied from sp up, which saves copying the whole of it,
// typically megabytes, mostly never used
static textwindows char *sys_fork_nt_live(char *p, char *q, char *sp) {
  if (p <= sp && sp < q)
    return (char *)((uintptr_t)sp & -__pagesize);
  return p;
}

textwindows static bool sys_fork_nt_placed(int64_t proc, char *sp) {
  for (int i = 0; i < __maps.resvs; ++i) {
    struct MapsResv *r = __maps.resv + i;
    char *rend = r->addr + r->size;
    if (!VirtualAlloc2(proc, r->addr, r->size,
                       kNtMemReserve | kNtMemReservePlaceholder,
                       kNtPageNoaccess, 0, 0))
      return sys_fork_nt_placed_fail(__LINE__, r->addr, r->size);
    char *cur = r->addr;  // child's last placeholder is [cur,rend)
    struct Map *map, *next;
    if (!(map = __maps_floor(r->addr)))
      map = __maps_first();
    for (; map && map->addr < rend; map = next) {
      next = __maps_next(map);
      if (!map->placed || map->addr < r->addr)
        continue;
      if ((map->flags & MAP_NOFORK) && (map->flags & MAP_TYPE) != MAP_FILE)
        continue;  // stays a placeholder in the child
      bool shared = map->isview && (map->flags & MAP_TYPE) == MAP_SHARED;
      struct Map *last = map;
      if (shared) {
        while ((next = __maps_next(last)) && next->isview &&
               next->hand == MAPS_SUBREGION &&
               next->addr == last->addr + ((last->size + __pagesize - 1) &
                                           -__pagesize))
          last = next;
        next = __maps_next(last);
      }
      char *p = map->addr;
      char *q = last->addr + ((last->size + __pagesize - 1) & -__pagesize);
      if (p > cur && !VirtualFreeEx(proc, cur, p - cur,
                                    kNtMemRelease | kNtMemPreservePlaceholder))
        return sys_fork_nt_placed_fail(__LINE__, cur, p - cur);
      if (q < rend && !VirtualFreeEx(proc, p, q - p,
                                     kNtMemRelease | kNtMemPreservePlaceholder))
        return sys_fork_nt_placed_fail(__LINE__, p, q - p);
      cur = q;
      uint32_t old;
      if (shared) {
        // the child maps it from its inherited handle, since win32 won't
        // let us map executable views into another process from here
      } else {
        if (!VirtualAlloc2(proc, p, q - p,
                           kNtMemReserve | kNtMemCommit |
                               kNtMemReplacePlaceholder,
                           kNtPageReadwrite, 0, 0))
          return sys_fork_nt_placed_fail(__LINE__, p, q - p);
        bool hidden = !(map->prot & PROT_READ);
        if (hidden && !VirtualProtect(p, q - p, kNtPageReadonly, &old))
          return sys_fork_nt_placed_fail(__LINE__, p, q - p);
        char *live = sys_fork_nt_live(p, q, sp);
        bool ok = !!WriteProcessMemory(proc, live, live, q - live, 0);
        if (hidden)
          VirtualProtect(p, q - p, old, &old);
        if (!ok)
          return sys_fork_nt_placed_fail(__LINE__, p, q - p);
        if (!VirtualProtectEx(proc, p, q - p, __prot2nt(map->prot, false),
                              &old))
          return sys_fork_nt_placed_fail(__LINE__, p, q - p);
      }
    }
  }
  return true;
}

#ifdef __aarch64__

// an aarch64 program's pe image is the ape loader, which maps the
// program and starts it. the parent copies the program's image into the
// child along with the rest of its memory, and starts the child at
// __winarm_fork_child() instead of the loader's entry. the child needs
// none of the loader's memory, since cosmo() copied what it handed us

static textwindows bool sys_fork_nt_arm_fail(const char *what, void *addr) {
  STRACE("fork() %s(%p) failed w/ win32 error %u", what, addr, GetLastError());
  return false;
}

static textwindows char *sys_fork_nt_peb(void) {
  char *teb;
  __asm__("mov\t%0,x18" : "=r"(teb));
  return *(char **)(teb + 0x60);  // ProcessEnvironmentBlock
}

// records the dlls we've loaded, which the child loads again, since our
// import slots point into them (see __winarm_fork_child). the caller
// holds the loader lock until our memory is copied, so no thread loads
// a dll that the child wouldn't know about
static textwindows bool sys_fork_nt_dlls(void) {
  struct WinArmForkDlls *d = &__winarm_fork_dlls;
  char *peb = sys_fork_nt_peb();
  char *exe = *(char **)(peb + 0x10);  // ImageBaseAddress, the ape loader
  struct NtLdr *ldr = *(struct NtLdr **)(peb + 0x18);
  struct NtLinkedList *head = &ldr->InLoadOrderModuleList;
  size_t used = 0;
  d->n = 0;
  for (struct NtLinkedList *e = head->Next; e != head; e = e->Next) {
    struct NtLdrDataTableEntry *m = (struct NtLdrDataTableEntry *)e;
    if (m->DllBase == exe)
      continue;
    size_t n = m->FullDllName.Length / sizeof(char16_t);
    if (d->n == ARRAYLEN(d->base) || used + n + 1 > ARRAYLEN(d->paths))
      return false;
    memcpy(d->paths + used, m->FullDllName.Data, n * sizeof(char16_t));
    d->paths[used + n] = 0;
    d->base[d->n] = m->DllBase;
    d->path[d->n++] = used;
    used += n + 1;
  }
  return true;
}

// copies our image, which the child's ape loader would have mapped, as
// private memory: the loader doesn't keep the file's section, which we
// would need to map views of it into the child. the loader leaves the
// pages between segments unmapped, so we only copy what's committed.
// reservations must be 64kb aligned, commits needn't
static textwindows bool sys_fork_nt_image(int64_t proc) {
  char *lo = (char *)__executable_start;
  char *hi = (char *)(((uintptr_t)_end + __pagesize - 1) & -__pagesize);
  if (!VirtualAllocEx(proc, lo, hi - lo, kNtMemReserve, kNtPageNoaccess))
    return sys_fork_nt_arm_fail("VirtualAllocEx", lo);
  struct Map *map;
  if (!(map = __maps_floor(lo)))
    map = __maps_first();
  for (; map && map->addr < hi; map = __maps_next(map)) {
    if (map->addr < lo)
      continue;
    char *p = map->addr;
    char *e = p + ((map->size + __pagesize - 1) & -__pagesize);
    while (p < e) {
      uint32_t old;
      struct NtMemoryBasicInformation mi;
      if (!VirtualQuery(p, &mi, sizeof(mi)))
        return sys_fork_nt_arm_fail("VirtualQuery", p);
      char *q = (char *)mi.BaseAddress + mi.RegionSize;
      if (q > e)
        q = e;
      if (mi.State == kNtMemCommit) {
        if (!VirtualAllocEx(proc, p, q - p, kNtMemCommit, kNtPageReadwrite))
          return sys_fork_nt_arm_fail("VirtualAllocEx", p);
        bool hidden = !(map->prot & PROT_READ);
        if (hidden && !VirtualProtect(p, q - p, kNtPageReadonly, &old))
          return sys_fork_nt_arm_fail("VirtualProtect", p);
        bool ok = !!WriteProcessMemory(proc, p, p, q - p, 0);
        if (hidden)
          VirtualProtect(p, q - p, old, &old);
        if (!ok)
          return sys_fork_nt_arm_fail("WriteProcessMemory", p);
        if (!VirtualProtectEx(proc, p, q - p, __prot2nt(map->prot, false),
                              &old))
          return sys_fork_nt_arm_fail("VirtualProtectEx", p);
        if (map->prot & PROT_EXEC)
          NtFlushInstructionCache(proc, p, q - p);
      }
      p = q;
    }
  }
  return true;
}

// RtlUserThreadStart() calls the function in x0 once kernel32 is loaded
static textwindows bool sys_fork_nt_entry(int64_t thread) {
  struct NtContext nc;
  nc.ContextFlags = kNtContextInteger;
  if (!GetThreadContext(thread, &nc))
    return sys_fork_nt_arm_fail("GetThreadContext", 0);
  nc.X0 = (uintptr_t)__winarm_fork_child;
  if (!SetThreadContext(thread, &nc))
    return sys_fork_nt_arm_fail("SetThreadContext", 0);
  return true;
}

#endif /* __aarch64__ */

textwindows static int sys_fork_nt_parent(int child_pid, intptr_t hStopEvent) {

  // allocate process object
  struct Proc *proc;
  if (!(proc = __proc_new()))
    return -1;
  proc->hStopEvent = hStopEvent;

  // get path of this executable
  char16_t prog[PATH_MAX];
  unsigned got = GetModuleFileName(0, prog, ARRAYLEN(prog));
  if (!got || got >= ARRAYLEN(prog)) {
    dll_make_first(&__proc.free, &proc->elem);
    enomem();
    return -1;
  }

  // taint all cursors so they can't be cached
  for (int fd = 0; fd < __get_pib()->fds.n; ++fd)
    if (__get_pib()->fds.p[fd].kind == kFdFile)
      if (__get_pib()->fds.p[fd].cursor)
        __get_pib()->fds.p[fd].cursor->is_multiprocess = true;

  // spawn new process in suspended state
  struct NtProcessInformation procinfo;
  struct NtStartupInfo startinfo = {
      .cb = sizeof(struct NtStartupInfo),
      .dwFlags = kNtStartfUsestdhandles,
      .hStdInput = __get_pib()->fds.p[0].handle,
      .hStdOutput = __get_pib()->fds.p[1].handle,
      .hStdError = __get_pib()->fds.p[2].handle,
  };
  char16_t *cwd = sys_fork_nt_malloc(PATH_MAX * sizeof(char16_t));
  GetCurrentDirectory(PATH_MAX, cwd);
  if (!CreateProcess(prog, 0, 0, 0, true,
                     __get_creation_flags_nt() | kNtCreateSuspended |
                         kNtInheritParentAffinity |
                         kNtCreateUnicodeEnvironment |
                         GetPriorityClass(GetCurrentProcess()),
                     0, cwd, &startinfo, &procinfo)) {
    sys_fork_nt_free(cwd);
    STRACE("fork() %s() failed w/ %m %d", "CreateProcess", GetLastError());
    dll_make_first(&__proc.free, &proc->elem);
    if (errno != ENOMEM)
      eagain();
    return -1;
  }
  sys_fork_nt_free(cwd);

  // let's go
  bool ok = true;

#ifdef __aarch64__
  uint32_t lockstate;
  uintptr_t lockcookie;
  ok = ok && !LdrLockLoaderLock(0, &lockstate, &lockcookie);
  bool locked = ok;
  ok = ok && sys_fork_nt_dlls();
  ok = ok && sys_fork_nt_image(procinfo.hProcess);
#endif

  // copy placeholder reservations
  char *sp = sys_fork_nt_sp();
  ok = ok && sys_fork_nt_placed(procinfo.hProcess, sp);

  // copy private memory maps
  int alloc_prot = -1;
  for (struct Map *map = __maps_first(); map; map = __maps_next(map)) {
    if (map->placed)
      continue;  // see sys_fork_nt_placed()
#ifdef __aarch64__
    if ((char *)__executable_start <= map->addr && map->addr < (char *)_end)
      continue;  // see sys_fork_nt_image()
#endif
    if ((map->flags & MAP_TYPE) == MAP_SHARED)
      continue;  // shared memory doesn't need to be copied to subprocess
    if ((map->flags & MAP_NOFORK) && (map->flags & MAP_TYPE) != MAP_FILE)
      continue;  // ignore things like signal worker stack memory
    if ((map->flags & MAP_NOFORK) && map->prot == PROT_READ)
      continue;  // we don't need to copy executable .rodata
    if (__maps_isalloc(map)) {
      size_t allocsize = map->size;
      for (struct Map *m2 = __maps_next(map); m2; m2 = __maps_next(m2)) {
        if (!__maps_isalloc(m2) && map->addr + allocsize == m2->addr) {
          allocsize += m2->size;
        } else {
          break;
        }
      }
      if ((map->flags & MAP_NOFORK) && (map->flags & MAP_TYPE) == MAP_FILE) {
        // portable executable segment
        if (map->prot & PROT_EXEC)
          // TODO(jart): write a __remorph_tls() function
          continue;
        if (!(map->prot & PROT_WRITE)) {
          uint32_t child_old_protect;
          ok = ok && !!VirtualProtectEx(procinfo.hProcess, map->addr, allocsize,
                                        kNtPageReadwrite, &child_old_protect);
          alloc_prot = PROT_READ | PROT_WRITE;
        } else {
          alloc_prot = map->prot;
        }
      } else {
        // private mapping
        uint32_t page_flags;
        if (!(alloc_prot & PROT_WRITE)) {
          page_flags = kNtPageReadwrite;
          alloc_prot = PROT_READ | PROT_WRITE;
        } else {
          page_flags = __prot2nt(alloc_prot, false);
        }
        ok = ok && !!VirtualAllocEx(procinfo.hProcess, map->addr, allocsize,
                                    kNtMemReserve | kNtMemCommit, page_flags);
      }
    }
    uint32_t parent_old_protect;
    if (!(map->prot & PROT_READ))
      ok = ok && !!VirtualProtect(map->addr, map->size, kNtPageReadwrite,
                                  &parent_old_protect);
    char *end = map->addr + ((map->size + __pagesize - 1) & -__pagesize);
    char *live = sys_fork_nt_live(map->addr, end, sp);
    ok = ok && !!WriteProcessMemory(procinfo.hProcess, live, live, end - live, 0);
    if (map->prot != alloc_prot) {
      uint32_t child_old_protect;
      ok = ok &&
           !!VirtualProtectEx(procinfo.hProcess, map->addr, map->size,
                              __prot2nt(map->prot, false), &child_old_protect);
    }
    if (!(map->prot & PROT_READ))
      ok = ok && !!VirtualProtect(map->addr, map->size, parent_old_protect,
                                  &parent_old_protect);
  }

  // copy the memory of __maps_balloc()
  //
  // this must come last. our signal worker still runs, and allocates an
  // nsync waiter if it needs to wait for one of the locks we hold. since
  // allocations are only added, slabs that are copied after everything
  // else have whatever the child's pointers refer to. in the other order
  // the child could have a waiter that its slab doesn't know about, whose
  // memory it'd then allocate a second time
  struct MapSlab *slabs =
      atomic_load_explicit(&__maps.slabs, memory_order_acquire);
  for (struct MapSlab *slab = slabs; slab; slab = slab->next) {
    if (slab->next)  // __maps.slab1 is static memory
      ok = ok &&
           !!VirtualAllocEx(procinfo.hProcess, slab, MAPS_SLAB_SIZE,
                            kNtMemReserve | kNtMemCommit, kNtPageReadwrite);
    ok = ok &&
         !!WriteProcessMemory(procinfo.hProcess, slab, slab, MAPS_SLAB_SIZE, 0);
  }
  ok = ok && !!WriteProcessMemory(procinfo.hProcess, &__maps.slabs, &slabs,
                                  sizeof(slabs), 0);

  // set process loose
#ifdef __aarch64__
  if (locked)
    LdrUnlockLoaderLock(0, lockcookie);
  ok = ok && sys_fork_nt_entry(procinfo.hThread);
#endif
  ok = ok && ResumeThread(procinfo.hThread) != -1u;
  ok &= !!CloseHandle(procinfo.hThread);

  // return pid of new process
  if (ok) {
    proc->hProcess = procinfo.hProcess;
    proc->pid = child_pid;
    __proc_add(proc);
    return child_pid;
  } else {
    if (errno != ENOMEM)
      eagain();  // posix fork() only specifies two errors
    TerminateProcess(procinfo.hProcess, __nt_exit_code(0, SIGKILL));
    CloseHandle(procinfo.hProcess);
    dll_make_first(&__proc.free, &proc->elem);
    return -1;
  }
}

textwindows int sys_fork_nt(void) {
  int rc;
  static int child_pid;
  static intptr_t hStopEvent;
  atomic_ulong *child_sigpending;
  if (!(hStopEvent = CreateEvent(&kNtIsInheritable, 1, 0, 0)))  // manual reset
    return enomem();
  child_pid = __generate_pid(&child_sigpending);
  UnmapViewOfFile(child_sigpending);
  __winmain_isfork = true;
  __winmain_tib = __get_tls_win32();
  if (!__builtin_setjmp(__winmain_jmpbuf)) {
    rc = sys_fork_nt_parent(child_pid, hStopEvent);
    if (rc == -1)
      DeleteFile(__sig_process_path(alloca(256), child_pid));
  } else {
    sys_fork_nt_child();
    __get_pib()->pid = child_pid;
    __get_pib()->sigpending = __sig_map_process(child_pid, kNtOpenAlways);
    __get_pib()->hStopEvent = hStopEvent;
    __get_pib()->hStopChurn = __proc.hStopChurn;
    rc = 0;
  }
  __winmain_isfork = false;
  return rc;
}

#endif /* SupportsWindows() */
