/*-*- mode:c;indent-tabs-mode:nil;c-basic-offset:2;tab-width:8;coding:utf-8 -*-│
│ vi: set et ft=c ts=2 sts=2 sw=2 fenc=utf-8                               :vi │
╞══════════════════════════════════════════════════════════════════════════════╡
│ Copyright 2024 Justine Alexandra Roberts Tunney                              │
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
#include "ape/sections.internal.h"
#include "libc/assert.h"
#include "libc/calls/calls.h"
#include "libc/calls/internal.h"
#include "libc/calls/state.internal.h"
#include "libc/calls/struct/rlimit.h"
#include "libc/calls/struct/sigset.internal.h"
#include "libc/calls/syscall-sysv.internal.h"
#include "libc/calls/syscall_support-nt.internal.h"
#include "libc/cosmo.h"
#include "libc/dce.h"
#include "libc/errno.h"
#include "libc/intrin/atomic.h"
#include "libc/intrin/bsr.h"
#include "libc/intrin/describebacktrace.h"
#include "libc/intrin/describeflags.h"
#include "libc/intrin/directmap.h"
#include "libc/intrin/kprintf.h"
#include "libc/intrin/maps.h"
#include "libc/intrin/strace.h"
#include "libc/intrin/tree.h"
#include "libc/intrin/weaken.h"
#include "libc/inttypes.h"
#include "libc/limits.h"
#include "libc/macros.h"
#include "libc/nt/enum/filemapflags.h"
#include "libc/nt/enum/memflags.h"
#include "libc/nt/enum/pageflags.h"
#include "libc/nt/errors.h"
#include "libc/nt/files.h"
#include "libc/nt/memory.h"
#include "libc/nt/runtime.h"
#include "libc/nt/struct/byhandlefileinformation.h"
#include "libc/runtime/runtime.h"
#include "libc/runtime/syslib.internal.h"
#include "libc/runtime/zipos.internal.h"
#include "libc/stdckdint.h"
#include "libc/stdio/sysparam.h"
#include "libc/str/str.h"
#include "libc/sysv/consts/map.h"
#include "libc/sysv/consts/mremap.h"
#include "libc/sysv/consts/o.h"
#include "libc/sysv/consts/prot.h"
#include "libc/sysv/errfuns.h"
#include "libc/sysv/pib.h"
#include "libc/thread/lock.h"
#include "libc/thread/posixthread.internal.h"
#include "libc/thread/thread.h"
#include "libc/thread/tls.h"
#include "third_party/nsync/common.internal.h"

#define MAX_SIZE 0x0ff800000000ul

#define SPARSE_GROWTH  8
#define SPARSE_MINIMUM 2097152
#define SPARSE_RANDPAD 2097152

#define MAP_EXCL_freebsd 0x4000

#define MAP_FIXED_NOREPLACE_linux 0x100000

#define PGUP(x) (((x) + __pagesize - 1) & -__pagesize)
#define GRUP(x) (((x) + __gransize - 1) & -__gransize)

struct DirectMap {
  void *addr;
  int64_t hand;
};

static bool __maps_overlaps(const char *addr, size_t size) {
  struct Map *map;
  if (!(map = __maps_floor(addr)))
    map = __maps_first();
  for (; map && map->addr <= addr + size; map = __maps_next(map))
    if (MAX(addr, map->addr) <
        MIN(addr + PGUP(size), map->addr + PGUP(map->size)))
      return true;
  return false;
}

#if MMAP_DEBUG
void __maps_check(void) {
  MAPS_ASSERT(!__tls_enabled || __maps_held());
  size_t maps = 0;
  size_t pages = 0;
  static unsigned mono;
  unsigned id = ++mono;
  for (struct Map *map = __maps_first(); map; map = __maps_next(map)) {
    MAPS_ASSERT(map->addr != MAP_FAILED);
    MAPS_ASSERT(map->visited != id);
    MAPS_ASSERT(map->size);  // todo: how did this fail
    map->visited = id;
    pages += (map->size + __pagesize - 1) / __pagesize;
    maps += 1;
    struct Map *next;
    if ((next = __maps_next(map))) {
      MAPS_ASSERT(map->addr < next->addr);
      MAPS_ASSERT(
          MAX(map->addr, next->addr) >=
          MIN(map->addr + PGUP(map->size), next->addr + PGUP(next->size)));
    }
  }
  MAPS_ASSERT(maps = __maps.count);
  MAPS_ASSERT(pages == __maps.pages);
}
#endif

#if MMAP_DEBUG
static void __maps_ok(void) {
  __maps_lock();
  __maps_check();
  __maps_unlock();
}
__attribute__((__constructor__)) static void __maps_ctor(void) {
  atexit(__maps_ok);
  __maps_ok();
}
__attribute__((__destructor__)) static void __maps_dtor(void) {
  __maps_ok();
}
#endif

static int __muntrack(char *addr, size_t size, struct Map **deleted,
                      struct Map **untracked, struct Map temp[2]) {
  int rc = 0;
  size_t ti = 0;
  struct Map *map;
  struct Map *next;
  size = PGUP(size);
  if (!(map = __maps_floor(addr)))
    map = __maps_first();
  for (; map && map->addr <= addr + size; map = next) {
    next = __maps_next(map);
    char *map_addr = map->addr;
    size_t map_size = map->size;
    if (MAX(addr, map_addr) >= MIN(addr + size, map_addr + PGUP(map_size)))
      continue;
    if (addr <= map_addr && addr + size >= map_addr + PGUP(map_size)) {
      if (map->hand == MAPS_RESERVATION)
        continue;
      // remove mapping completely
      tree_remove(&__maps.maps, &map->tree);
      map->freed = *deleted;
      *deleted = map;
      __maps.pages -= (map_size + __pagesize - 1) / __pagesize;
      __maps.count -= 1;
      __maps_check();
    } else if (addr <= map_addr) {
      // shave off lefthand side of mapping
      MAPS_ASSERT(addr + size < map_addr + PGUP(map_size));
      size_t left = addr + size - map_addr;
      size_t right = map_size - left;
      MAPS_ASSERT(right > 0);
      MAPS_ASSERT(left > 0);
      map->addr += left;
      map->size = right;
      MAPS_ASSERT(map->size);
      if (!(map->flags & MAP_ANONYMOUS))
        map->off += left;
      __maps.pages -= (left + __pagesize - 1) / __pagesize;
      if (untracked) {
        MAPS_ASSERT(ti < 2);
        temp[ti].addr = map_addr;
        temp[ti].size = left;
        MAPS_ASSERT(temp[ti].size);
        temp[ti].freed = *untracked;
        *untracked = temp;
        ++ti;
      }
      __maps_check();
    } else if (addr + size >= map_addr + PGUP(map_size)) {
      // shave off righthand side of mapping
      size_t left = addr - map_addr;
      size_t right = map_addr + map_size - addr;
      map->size = left;
      MAPS_ASSERT(map->size);
      __maps.pages -= (right + __pagesize - 1) / __pagesize;
      if (untracked) {
        MAPS_ASSERT(ti < 2);
        temp[ti].addr = addr;
        temp[ti].size = right;
        MAPS_ASSERT(temp[ti].size);
        temp[ti].freed = *untracked;
        *untracked = temp;
        ++ti;
      }
      __maps_check();
    } else {
      // punch hole in mapping
      size_t left = addr - map_addr;
      size_t middle = size;
      size_t right = map_size - middle - left;
      struct Map *leftmap;
      if ((leftmap = __maps_alloc())) {
        leftmap->addr = map_addr;
        leftmap->size = left;
        MAPS_ASSERT(leftmap->size);
        leftmap->off = map->off;
        leftmap->prot = map->prot;
        leftmap->flags = map->flags;
        leftmap->hand = map->hand;
        leftmap->iscow = map->iscow;
        leftmap->readonlyfile = map->readonlyfile;
        leftmap->placed = map->placed;
        leftmap->isview = map->isview;
        leftmap->written = map->written;
        leftmap->viewprot = map->viewprot;
        map->addr += left + middle;
        map->size = right;
        MAPS_ASSERT(map->size);
        if (!(map->flags & MAP_ANONYMOUS))
          map->off += left + middle;
        tree_insert(&__maps.maps, &leftmap->tree, __maps_compare);
        __maps.pages -= (middle + __pagesize - 1) / __pagesize;
        __maps.count += 1;
        if (untracked) {
          MAPS_ASSERT(ti < 2);
          temp[ti].addr = addr;
          temp[ti].size = size;
          MAPS_ASSERT(temp[ti].size);
          temp[ti].freed = *untracked;
          *untracked = temp;
          ++ti;
        }
        __maps_check();
      } else {
        rc = -1;
      }
    }
  }
  return rc;
}

static void __maps_free_all(struct Map *list) {
  struct Map *next;
  for (struct Map *map = list; map; map = next) {
    next = map->freed;
    __maps_free(map);
  }
}

static int __maps_destroy_all(struct Map *list) {
  int rc = 0;
  for (struct Map *map = list; map; map = map->freed) {
    if (!IsWindows()) {
      if (sys_munmap(map->addr, map->size))
        rc = -1;
    } else if (!map->placed) {
      switch (map->hand) {
        case MAPS_SUBREGION:
        case MAPS_RESERVATION:
          break;
        case MAPS_VIRTUAL:
          if (!VirtualFree(map->addr, 0, kNtMemRelease))
            rc = __winerr();
          break;
        default:
          MAPS_ASSERT(map->hand > 0);
          if (!UnmapViewOfFile(map->addr))
            rc = __winerr();
          if (!CloseHandle(map->hand))
            rc = __winerr();
          break;
      }
    }
  }
  return rc;
}

static int __maps_funge_flags(int flags) {
  flags &= ~MAP_FIXED;
  flags &= ~MAP_FIXED_NOREPLACE;
  if ((flags & MAP_TYPE) == MAP_SHARED_VALIDATE) {
    flags &= ~MAP_TYPE;
    flags |= MAP_SHARED;
  }
  return flags;
}

static bool __maps_fungible(const struct Map *map) {
  // anonymous memory is fungible on unix, so we may coalesce such
  // mappings in the rbtree to have fewer objects. on windows even
  // anonymous memory has unique win32 handles we need to preserve
  return !IsWindows() && (map->flags & MAP_ANONYMOUS);
}

static bool __maps_adjacent(const struct Map *x, const struct Map *y) {
  char *a = x->addr + PGUP(x->size);
  char *b = y->addr;
  MAPS_ASSERT(a <= b);
  return a == b;
}

static bool __maps_mergeable(const struct Map *x, const struct Map *y) {
  if (!__maps_adjacent(x, y))
    return false;
  if (!__maps_fungible(x))
    return false;
  if (!__maps_fungible(y))
    return false;
  if (x->prot != y->prot)
    return false;
  if (__maps_funge_flags(x->flags) != __maps_funge_flags(y->flags))
    return false;
  return true;
}

void __maps_insert(struct Map *map) {
  struct Map *left, *right;
  MAPS_ASSERT(map->size);
  MAPS_ASSERT(!__tls_enabled || __maps_held());
  MAPS_ASSERT(!__maps_overlaps(map->addr, map->size));
  __maps.pages += (map->size + __pagesize - 1) / __pagesize;

  // find adjacent mappings
  if ((left = __maps_floor(map->addr))) {
    right = __maps_next(left);
  } else {
    right = __maps_first();
  }

  // avoid insert by making mapping on left bigger
  if (left)
    if (__maps_mergeable(left, map)) {
      left->size = PGUP(left->size);
      MAPS_ASSERT(left->size);
      left->size += map->size;
      MAPS_ASSERT(left->size);
      __maps_free(map);
      map = 0;
    }

  // avoid insert by making mapping on right bigger
  if (map && right)
    if (__maps_mergeable(map, right)) {
      map->size = PGUP(map->size);
      MAPS_ASSERT(map->size);
      right->addr -= map->size;
      right->size += map->size;
      MAPS_ASSERT(right->size);
      __maps_free(map);
      map = 0;
    }

  // check if we filled a hole
  if (!map && left && right)
    if (__maps_mergeable(left, right)) {
      left->size = PGUP(left->size);
      MAPS_ASSERT(left->size);
      left->size += right->size;
      MAPS_ASSERT(left->size);
      tree_remove(&__maps.maps, &right->tree);
      __maps_free(right);
      __maps.count -= 1;
    }

  // otherwise just insert
  if (map)
    __maps_add(map);

  // sanity check
  __maps_check();
}

// removes interval from rbtree (no sys_munmap)
int __maps_untrack(char *addr, size_t size) {
  struct Map *deleted = 0;
  int rc = __muntrack(addr, size, &deleted, 0, 0);
  __maps_free_all(deleted);
  __maps_unmark(addr, size);
  return rc;
}

// windows memory is managed with placeholders (windows 10 1803+)
//
// win32 normally maps views at addresses and file offsets aligned on its
// 64kb allocation granularity, and it can only unmap whole allocations.
// address space that's reserved as a placeholder can be split, though,
// and any page aligned piece of it may be replaced by private memory or
// by a view of a section at any page aligned offset. so we reserve the
// address space we hand out as placeholders, and manage it on the page
// size, like unix does:
//
// - every map we place lies in one reservation. it's either private
//   memory (MAPS_VIRTUAL) or a view of a section. a view may have many
//   fragments (MAPS_SUBREGION) if mprotect() split it
// - every maximal run of free pages in a reservation is one placeholder
// - private memory can be released back into a placeholder piecemeal
// - views can only be unmapped whole, so we remap what's left of them
//
// most memory goes in the arena: reservations of 64gb we place one under
// another beneath 64tb, which also keeps windows from putting its own
// memory amid ours. mappings bigger than that get a reservation of their
// own. we don't reserve more at once since wine's placeholder operations
// take time proportional to the size of the reservation.
// mappings at fixed addresses elsewhere get reservations of their own.

#define NT_GRAN      65536
// the arena is beneath 64tb: fork() needs the same addresses free in the
// child, so they must be clear of what win32 and wine place at random,
// e.g. wine's own image which linux loads near 0x555555554000 if it's pie
#define NT_ARENA_TOP 0x400000000000ul
#define NT_CHUNK     0x1000000000ul

#define kNtPlaceholderSplit (kNtMemRelease | kNtMemPreservePlaceholder)
#define kNtPlaceholderMerge (kNtMemRelease | kNtMemCoalescePlaceholders)

#define NTUP(x) (((uintptr_t)(x) + NT_GRAN - 1) & -NT_GRAN)

// returns reservation containing address, or null
textwindows struct MapsResv *__maps_resv(const char *p) {
  for (int i = 0; i < __maps.resvs; ++i)
    if (__maps.resv[i].addr <= p &&
        p < __maps.resv[i].addr + __maps.resv[i].size)
      return __maps.resv + i;
  return 0;
}

// returns start of the lowest reservation above p, or null
textwindows static char *__maps_resv_next(const char *p) {
  char *s = 0;
  for (int i = 0; i < __maps.resvs; ++i)
    if (__maps.resv[i].addr > p && (!s || __maps.resv[i].addr < s))
      s = __maps.resv[i].addr;
  return s;
}

// returns where memory at addr of need bytes leaves the reservation that
// has addr, or meets the next one if none has it, or else addr + need
textwindows static char *__maps_resv_cut(char *addr, size_t need) {
  char *s;
  struct MapsResv *r;
  if ((r = __maps_resv(addr)))
    return MIN(addr + need, r->addr + r->size);
  if ((s = __maps_resv_next(addr)))
    return MIN(addr + need, s);
  return addr + need;
}

textwindows static bool __maps_resv_overlaps(const char *p, size_t n) {
  for (int i = 0; i < __maps.resvs; ++i)
    if (MAX(p, __maps.resv[i].addr) <
        MIN(p + n, __maps.resv[i].addr + __maps.resv[i].size))
      return true;
  return false;
}

// reserves address space as one placeholder; addr may be null
textwindows static struct MapsResv *__maps_resv_new(char *addr, size_t size,
                                                    bool keep) {
  char *p;
  if (__maps.resvs == MAPS_RESV_MAX) {
    enomem();
    return 0;
  }
  if (!(p = VirtualAlloc2(0, addr, size,
                          kNtMemReserve | kNtMemReservePlaceholder,
                          kNtPageNoaccess, 0, 0))) {
    __winerr();
    return 0;
  }
  struct MapsResv *r = __maps.resv + __maps.resvs++;
  r->addr = p;
  r->size = size;
  r->keep = keep;
  return r;
}

// reserves more of the arena: a chunk of at least `need` bytes beneath
// the chunks we have, otherwise wherever win32 wants to put it
textwindows static struct MapsResv *__maps_arena(size_t need) {
  int e = errno;
  struct MapsResv *r;
  size_t size = MAX(NT_CHUNK, NTUP(need));
  char *s0 = __maps.room.size    ? __maps.room.addr
             : __maps.guard.size ? __maps.guard.addr
                                 : __maps.stack.addr;
  char *s1 = __maps.stack.addr + __maps.stack.size;
  char *top = __maps.arena_low ? __maps.arena_low : (char *)NT_ARENA_TOP;
  for (int tries = 0; tries < 16 && (uintptr_t)top > size; ++tries) {
    char *lo = top - size;
    if (__maps.stack.size && s0 < top && lo < s1) {
      top = (char *)((uintptr_t)s0 & -NT_GRAN);  // skip the main stack
      continue;
    }
    if ((r = __maps_resv_new(lo, size, true))) {
      __maps.arena_low = lo;
      errno = e;
      return r;
    }
    top = lo;  // win32 or a dll is using it
  }
  r = __maps_resv_new(0, size, true);
  errno = e;
  return r;
}

// finds the run of free pages around free address p in reservation r
textwindows static void __maps_freerun(struct MapsResv *r, char *p,
                                       char **out_lo, char **out_hi) {
  struct Map *m, *n;
  char *lo = r->addr;
  char *hi = r->addr + r->size;
  if ((m = __maps_floor(p))) {
    char *e = m->addr + PGUP(m->size);
    if (e > lo)
      lo = e;
    n = __maps_next(m);
  } else {
    n = __maps_first();
  }
  if (n && n->addr < hi)
    hi = n->addr;
  *out_lo = lo;
  *out_hi = hi;
}

// turns free interval of reservation into a placeholder of its own
textwindows static int __maps_carve(struct MapsResv *r, char *a, size_t n) {
  char *lo, *hi;
  __maps_freerun(r, a, &lo, &hi);
  if (a < lo || a + n > hi)
    return eexist();
  if (lo < a && !VirtualFree(lo, a - lo, kNtPlaceholderSplit))
    return __winerr();
  if (a + n < hi && !VirtualFree(a, n, kNtPlaceholderSplit)) {
    __winerr();
    if (lo < a)
      VirtualFree(lo, hi - lo, kNtPlaceholderMerge);
    return -1;
  }
  return 0;
}

// coalesces run of free pages around free address p into one placeholder
// and gives a reservation of a fixed mapping back once it's all free
textwindows static void __maps_merge(struct MapsResv *r, char *p) {
  char *lo, *hi;
  __maps_freerun(r, p, &lo, &hi);
  if (lo >= hi)
    return;
  // this fails if the run is one placeholder already, which is fine
  VirtualFree(lo, hi - lo, kNtPlaceholderMerge);
  if (!r->keep && lo == r->addr && hi == r->addr + r->size) {
    VirtualFree(r->addr, 0, kNtMemRelease);
    *r = __maps.resv[--__maps.resvs];
  }
}

// merges free runs left by removing maps from [addr,addr+size)
textwindows static void __maps_merge_all(char *addr, size_t size) {
  for (int i = __maps.resvs; i--;) {
    struct MapsResv *r = __maps.resv + i;
    char *lo = MAX(addr, r->addr);
    char *hi = MIN(addr + size, r->addr + r->size);
    if (lo < hi)
      __maps_merge(r, lo);
  }
}

// picks free interval at the top of reservation
textwindows static char *__maps_pick_in(struct MapsResv *r, size_t size) {
  char *bot = r->addr;
  char *top = r->addr + r->size;
  if (size > r->size)
    return 0;
  struct Map *m = __maps_floor(top - 1);
  for (;;) {
    char *lo = bot;
    if (m && m->addr + PGUP(m->size) > lo)
      lo = m->addr + PGUP(m->size);
    if (lo < top && (size_t)(top - lo) >= size)
      return top - size;
    if (!m || m->addr <= bot)
      return 0;
    if (m->addr < top)
      top = m->addr;
    m = __maps_prev(m);
  }
}

textwindows static char *__maps_pick_nt(size_t size, struct MapsResv **out) {
  for (int i = 0; i < __maps.resvs; ++i) {
    char *p;
    if ((p = __maps_pick_in(__maps.resv + i, size))) {
      *out = __maps.resv + i;
      return p;
    }
  }
  return 0;
}

textwindows static struct Map *__maps_view_head(struct Map *map) {
  while (map->hand == MAPS_SUBREGION)
    map = __maps_prev(map);
  return map;
}

textwindows static struct Map *__maps_view_last(struct Map *map) {
  struct Map *next;
  while ((next = __maps_next(map)) && next->isview &&
         next->hand == MAPS_SUBREGION &&
         next->addr == map->addr + PGUP(map->size))
    map = next;
  return map;
}

// creates memory in a placeholder that __maps_carve() made
textwindows static struct DirectMap sys_mmap_nt(void *addr, size_t size,
                                                int prot, int flags, int fd,
                                                int64_t off,
                                                unsigned *out_viewprot) {
  struct DirectMap dm;
  dm.addr = MAP_FAILED;
  dm.hand = -1;

  // private anonymous memory; it must fill the placeholder exactly
  if ((flags & MAP_ANONYMOUS) && (flags & MAP_TYPE) != MAP_SHARED) {
    if (VirtualAlloc2(0, addr, PGUP(size),
                      kNtMemReserve | kNtMemCommit | kNtMemReplacePlaceholder,
                      __prot2nt(prot, false), 0, 0)) {
      dm.addr = addr;
      dm.hand = MAPS_VIRTUAL;
    } else {
      __winerr();
    }
    return dm;
  }

  int64_t file_handle;
  if (flags & MAP_ANONYMOUS) {
    file_handle = -1;
  } else {
    file_handle = __get_pib()->fds.p[fd].handle;
  }

  // mark map handle as inheritable if fork might need it
  const struct NtSecurityAttributes *mapsec;
  if ((flags & MAP_TYPE) == MAP_SHARED) {
    mapsec = &kNtIsInheritable;
  } else {
    mapsec = 0;
  }

  // nt will whine under many circumstances if we change the execute bit
  // later using mprotect(). the workaround is to always request execute
  // and then virtualprotect() it away until we actually need it. please
  // note that open-nt.c always requests an kNtGenericExecute accessmask
  int iscow = 0;
  int page_flags;
  if (file_handle != -1) {
    if ((flags & MAP_TYPE) != MAP_SHARED) {
      // windows has cow pages but they can't propagate across fork()
      // that means we only get copy-on-write for the root process :(
      page_flags = kNtPageExecuteWritecopy;
      iscow = 1;
    } else {
      if ((__get_pib()->fds.p[fd].flags & O_ACCMODE) == O_RDONLY) {
        page_flags = kNtPageExecuteRead;
      } else {
        page_flags = kNtPageExecuteReadwrite;
      }
    }
  } else {
    page_flags = kNtPageExecuteReadwrite;
  }

  int e = errno;
TryAgain:
  // a private mapping's section is the whole file, which we mustn't grow
  uint64_t secsize = iscow ? 0 : size + off;
  if ((dm.hand = CreateFileMapping(file_handle, mapsec, page_flags,
                                   secsize >> 32, secsize, 0))) {
    if (MapViewOfFile3(dm.hand, -1, addr, off, size, kNtMemReplacePlaceholder,
                       page_flags, 0, 0)) {
      uint32_t oldprot;
      if (VirtualProtect(addr, size, __prot2nt(prot, iscow), &oldprot)) {
        dm.addr = addr;
        *out_viewprot = page_flags;
        return dm;
      }
      UnmapViewOfFile2(-1, addr, kNtMemPreservePlaceholder);
    } else {
      __winerr();
    }
    CloseHandle(dm.hand);
  } else if (!(prot & PROT_EXEC) &&                     //
             (page_flags == kNtPageExecuteWritecopy ||  //
              page_flags == kNtPageExecuteReadwrite ||  //
              page_flags == kNtPageExecuteRead) &&      //
             GetLastError() == kNtErrorAccessDenied) {
    // your file needs to have been O_CREAT'd with exec `mode` bits in
    // order to be mapped with executable permission. we always try to
    // get execute permission if the kernel will give it to us because
    // win32 would otherwise forbid mprotect() from elevating later on
    switch (page_flags) {
      case kNtPageExecuteWritecopy:
        page_flags = kNtPageWritecopy;
        break;
      case kNtPageExecuteReadwrite:
        page_flags = kNtPageReadwrite;
        break;
      case kNtPageExecuteRead:
        page_flags = kNtPageReadonly;
        break;
      default:
        __builtin_unreachable();
    }
    errno = e;
    goto TryAgain;
  }

  dm.hand = -1;
  dm.addr = MAP_FAILED;
  return dm;
}

// what's left of a view that munmap() cuts into
struct ViewCut {
  char *vb, *ub, *ue, *ve;  // view [vb,ve) loses [ub,ue)
  char *vend;               // end of view's section, maybe before ve
  intptr_t hand;            // handle of view
  intptr_t hand2;           // handle for right side if both sides remain
  int64_t off;              // section offset of vb
  unsigned viewprot;
  bool copy;  // private file pages may have been written: keep a copy
  bool left_ok;
  bool right_ok;
  char *save;
};

// returns true if all fragments of all allocations which overlap
// [addr,addr+size) are completely contained by [addr,addr+size),
// ignoring memory in placeholder reservations
textwindows static bool __maps_envelops_nt(const char *addr, size_t size) {
  struct Map *map;
  size = PGUP(size);
  if (!(map = __maps_floor(addr)))
    map = __maps_first();
  while (map && map->addr <= addr + size) {
    if (!map->placed &&
        MAX(addr, map->addr) < MIN(addr + size, map->addr + map->size)) {
      if (!__maps_isalloc(map))
        return false;  // didn't include first fragment of alloc
      if (addr > map->addr)
        return false;    // excluded leading pages of first fragment
      struct Map *next;  // set map to last fragment in allocation
      for (; (next = __maps_next(map)) && !__maps_isalloc(next); map = next)
        MAPS_ASSERT(map->addr + map->size == next->addr);  // contiguous
      if (addr + size < map->addr + PGUP(map->size))
        return false;  // excluded trailing pages of allocation
      map = next;
    } else {
      map = __maps_next(map);
    }
  }
  return true;
}

// sets protection of maps in interval, which are all placed
textwindows static void __maps_reprotect(char *lo, char *hi) {
  uint32_t old;
  struct Map *map;
  for (map = __maps_floor(lo); map && map->addr < hi; map = __maps_next(map))
    if (map->addr >= lo)
      VirtualProtect(map->addr, PGUP(map->size),
                     __prot2nt(map->prot, map->iscow), &old);
}

// turns the maps of a view remnant into private memory
textwindows static void __maps_privatize(char *lo, char *hi) {
  struct Map *map;
  for (map = __maps_floor(lo); map && map->addr < hi; map = __maps_next(map)) {
    if (map->addr >= lo) {
      map->isview = false;
      map->iscow = false;
      map->hand = MAPS_VIRTUAL;
    }
  }
}

// removes memory from [addr,addr+size) on windows
//
// it's how munmap() and mmap(MAP_FIXED) work. memory in placeholder
// reservations may be removed at any page. other memory, like the main
// stack and memory win32 allocated, needs to be removed whole.
textwindows static int __maps_unmap_nt(char *addr, size_t size) {
  int rc = 0;
  int ncut = 0;
  struct ViewCut cut[2];
  struct Map *map, *next;
  size = PGUP(size);
  char *end = addr + size;

  // on windows we can only unmap whole allocations outside placeholders
  if (!__maps_envelops_nt(addr, size))
    return enotsup();

  // find views we must cut and get what we need to keep their remnants
  // at most two views can be partially overlapped: first one and last
  if (!(map = __maps_floor(addr)))
    map = __maps_first();
  for (; map && map->addr < end; map = next) {
    next = __maps_next(map);
    if (MAX(addr, map->addr) >= MIN(end, map->addr + PGUP(map->size)))
      continue;
    if (!map->placed || !map->isview)
      continue;
    struct Map *head = __maps_view_head(map);
    struct Map *last = __maps_view_last(map);
    next = __maps_next(last);
    char *vb = head->addr;
    char *ve = last->addr + PGUP(last->size);
    if (addr <= vb && ve <= end)
      continue;  // whole view goes away
    MAPS_ASSERT(ncut < 2);
    struct ViewCut *c = cut + ncut;
    c->vb = vb;
    c->ve = ve;
    c->vend = last->addr + last->size;
    c->ub = MAX(addr, vb);
    c->ue = MIN(end, ve);
    c->hand = head->hand;
    c->hand2 = 0;
    c->off = head->off;
    c->viewprot = head->viewprot;
    c->copy = false;
    c->left_ok = false;
    c->right_ok = false;
    c->save = 0;
    if (head->iscow)
      for (struct Map *m = head;; m = __maps_next(m)) {
        c->copy |= m->written;
        if (m == last)
          break;
      }
    if (c->copy) {
      // the copy-on-write pages that were written exist only in the view
      size_t n = (c->ub - vb) + (ve - c->ue);
      if (!(c->save = VirtualAlloc(0, n, kNtMemReserve | kNtMemCommit,
                                   kNtPageReadwrite)))
        rc = enomem();
    } else if (c->ub > vb && c->ue < ve) {
      // each view needs a handle of its own
      if (!DuplicateHandle(-1, c->hand, -1, &c->hand2, 0,
                           (head->flags & MAP_TYPE) == MAP_SHARED,
                           kNtDuplicateSameAccess))
        rc = __winerr();
    }
    ++ncut;
    if (rc)
      break;
  }
  if (rc) {
    for (int i = 0; i < ncut; ++i) {
      if (cut[i].save)
        VirtualFree(cut[i].save, 0, kNtMemRelease);
      if (cut[i].hand2)
        CloseHandle(cut[i].hand2);
    }
    return rc;
  }

  // make this interval dangerous
  __maps_unmark(addr, size);

  // remove placed memory from address space
  if (!(map = __maps_floor(addr)))
    map = __maps_first();
  for (; map && map->addr < end; map = next) {
    next = __maps_next(map);
    char *beg = MAX(addr, map->addr);
    char *fin = MIN(end, map->addr + PGUP(map->size));
    if (beg >= fin || !map->placed)
      continue;
    if (!map->isview) {
      // private memory goes back to being a placeholder
      if (!VirtualFree(beg, fin - beg, kNtPlaceholderSplit))
        rc = __winerr();
      continue;
    }
    struct Map *head = __maps_view_head(map);
    struct Map *last = __maps_view_last(map);
    next = __maps_next(last);
    char *vb = head->addr;
    char *ve = last->addr + PGUP(last->size);
    struct ViewCut *c = 0;
    for (int i = 0; i < ncut; ++i)
      if (cut[i].vb == vb)
        c = cut + i;
    if (c && c->copy) {
      uint32_t old;
      VirtualProtect(vb, ve - vb, kNtPageReadonly, &old);
      memcpy(c->save, vb, c->ub - vb);
      memcpy(c->save + (c->ub - vb), c->ue, ve - c->ue);
    }
    if (!UnmapViewOfFile2(-1, vb, kNtMemPreservePlaceholder)) {
      rc = __winerr();
      continue;
    }
    if (!c) {
      CloseHandle(head->hand);
      continue;
    }
    // split placeholder [vb,ve) into what's kept and what's not
    if (c->ub > vb && !VirtualFree(vb, c->ub - vb, kNtPlaceholderSplit))
      rc = __winerr();
    if (c->ue < ve && !VirtualFree(c->ub, c->ue - c->ub, kNtPlaceholderSplit))
      rc = __winerr();
    // recreate what's kept
    if (c->copy) {
      if (c->ub > vb) {
        if (VirtualAlloc2(0, vb, c->ub - vb,
                          kNtMemReserve | kNtMemCommit |
                              kNtMemReplacePlaceholder,
                          kNtPageReadwrite, 0, 0)) {
          memcpy(vb, c->save, c->ub - vb);
          c->left_ok = true;
        } else {
          rc = __winerr();
        }
      }
      if (c->ue < ve) {
        if (VirtualAlloc2(0, c->ue, ve - c->ue,
                          kNtMemReserve | kNtMemCommit |
                              kNtMemReplacePlaceholder,
                          kNtPageReadwrite, 0, 0)) {
          memcpy(c->ue, c->save + (c->ub - vb), ve - c->ue);
          c->right_ok = true;
        } else {
          rc = __winerr();
        }
      }
      VirtualFree(c->save, 0, kNtMemRelease);
      CloseHandle(c->hand);
    } else {
      bool hand_used = false;
      if (c->ub > vb) {
        if (MapViewOfFile3(c->hand, -1, vb, c->off, c->ub - vb,
                           kNtMemReplacePlaceholder, c->viewprot, 0, 0)) {
          c->left_ok = true;
          hand_used = true;
        } else {
          rc = __winerr();
        }
      }
      if (c->ue < ve) {
        intptr_t h = c->ub > vb ? c->hand2 : c->hand;
        // a file's section may end before the page does, and win32 won't
        // let a view of a read-only file go past its end
        if (MapViewOfFile3(h, -1, c->ue, c->off + (c->ue - vb),
                           c->vend - c->ue, kNtMemReplacePlaceholder,
                           c->viewprot, 0, 0)) {
          c->right_ok = true;
          hand_used |= h == c->hand;
        } else {
          rc = __winerr();
          if (h != c->hand)
            CloseHandle(h);
        }
      }
      if (!hand_used)
        CloseHandle(c->hand);
    }
  }

  // untrack mappings
  struct Map *deleted = 0;
  if (__muntrack(addr, size, &deleted, 0, 0))
    rc = -1;

  // fix the remnants of views we cut
  for (int i = 0; i < ncut; ++i) {
    struct ViewCut *c = cut + i;
    if (c->ub > c->vb) {
      if (!c->left_ok) {
        __muntrack(c->vb, c->ub - c->vb, &deleted, 0, 0);
        __maps_unmark(c->vb, c->ub - c->vb);
      } else {
        if (c->copy)
          __maps_privatize(c->vb, c->ub);
        __maps_reprotect(c->vb, c->ub);
      }
    }
    if (c->ue < c->ve) {
      if (!c->right_ok) {
        __muntrack(c->ue, c->ve - c->ue, &deleted, 0, 0);
        __maps_unmark(c->ue, c->ve - c->ue);
      } else {
        if (c->copy) {
          __maps_privatize(c->ue, c->ve);
        } else if ((map = __maps_floor(c->ue)) && map->addr == c->ue) {
          map->hand = c->ub > c->vb ? c->hand2 : c->hand;
          map->off = c->off + (c->ue - c->vb);
        }
        __maps_reprotect(c->ue, c->ve);
      }
    }
  }

  // ask win32 to remove memory outside placeholders
  rc |= __maps_destroy_all(deleted);
  __maps_free_all(deleted);

  // coalesce the free runs in placeholder reservations
  // remnants we failed to recreate are next to [addr,addr+size) so the
  // runs found from there include them too
  __maps_merge_all(addr, size);

  return rc;
}

static struct DirectMap sys_mmap(void *addr, size_t size, int prot, int flags,
                                 int fd, int64_t off) {
  struct DirectMap d;
  if (IsXnuSilicon()) {
    long p = _sysret(__syslib->__mmap(addr, size, prot, flags, fd, off));
    d.hand = -1;
    d.addr = (void *)p;
  } else if (IsMetal()) {
    d.addr = sys_mmap_metal(addr, size, prot, flags, fd, off);
    d.hand = -1;
  } else {
    d.addr = __sys_mmap(addr, size, prot, flags, fd, off, off);
    d.hand = -1;
  }
  return d;
}

static int __munmap(char *addr, size_t size) {

  // validate arguments
  if (((uintptr_t)addr & (__gransize - 1)) ||  //
      !size || (uintptr_t)addr + size < size)
    return einval();

  // lock the memory manager
  __maps_lock();
  __maps_check();

  // windows has its own way
  if (IsWindows()) {
    int rc = __maps_unmap_nt(addr, size);
    __maps_unlock();
    return rc;
  }

  // make this interval dangerous
  __maps_unmark(addr, size);

  // untrack mappings
  int rc;
  struct Map temp[2];
  struct Map *deleted = 0;
  struct Map *untracked = 0;
  rc = __muntrack(addr, size, &deleted, &untracked, temp);
  __maps_unlock();

  // ask operating system to remove mappings
  rc |= __maps_destroy_all(untracked);
  rc |= __maps_destroy_all(deleted);
  __maps_free_all(deleted);

  return rc;
}

// on platforms without sys_mremap() our mremap() polyfill makes the
// assumption that mmap() will auto-assign sparse addresses, so that
// mappings can grow in place. this is essential for realloc() speed
static size_t __maps_sparse(size_t size) {
  MAPS_ASSERT(!__tls_enabled || __maps_held());
  size *= SPARSE_GROWTH;
  if (size < SPARSE_MINIMUM)
    size = SPARSE_MINIMUM;
  if (SPARSE_RANDPAD)
    size += __maps_rand() % SPARSE_RANDPAD;
  size &= -__gransize;
  return size;
}

static void *__maps_pickaddr(size_t size) {
  MAPS_ASSERT(!__tls_enabled || __maps_held());
  char *addr = 0;
  struct Map *map, *prev;
  size = GRUP(size);
  if (!(map = __maps_last()))
    notpossible;
  // choose address beneath higher mapping
  for (; map; map = prev) {
    char *min = (char *)(intptr_t)__gransize;
    if ((prev = __maps_prev(map)))
      min = prev->addr + GRUP(prev->size);
    if (map->addr > min &&  //
        map->addr - min >= size) {
      addr = map->addr - size;
      break;
    }
  }
  // append if existing maps are too dense
  if (!addr) {
    map = __maps_last();
    addr = map->addr + GRUP(map->size);
    intptr_t end = (intptr_t)addr;
    if (ckd_add(&end, end, size))
      return 0;
  }
  return addr;
}

// creates memory mapping on windows
//
// we hold the lock throughout, since the memory we pick has to remain
// free until it's been carved out of its placeholder and replaced
textwindows static void *__mmap_nt_locked(char *, size_t, int, int, int,
                                          int64_t, bool, bool, struct Map *);

textwindows static void *__mmap_nt(char *addr, size_t size, int prot,
                                   int flags, int fd, int64_t off,
                                   bool fixedmode, bool noreplace,
                                   struct Map *map) {
  void *res;
  __maps_lock();

  // remove existing mappings, or decide if the address hint can be used
  if (fixedmode) {
    if (__maps_unmap_nt(addr, size)) {
      __maps_unlock();
      __maps_free(map);
      return MAP_FAILED;
    }
  } else if (addr && __maps_overlaps(addr, size)) {
    if (noreplace) {
      __maps_unlock();
      __maps_free(map);
      return (void *)eexist();
    }
    addr = 0;
  }

  res = __mmap_nt_locked(addr, size, prot, flags, fd, off, fixedmode,
                         noreplace, map);
  __maps_unlock();
  return res;
}

// creates the mapping for __mmap_nt(), with the lock held, once nothing
// else is mapped at addr; frees map if it fails
textwindows static void *__mmap_nt_locked(char *addr, size_t size, int prot,
                                          int flags, int fd, int64_t off,
                                          bool fixedmode, bool noreplace,
                                          struct Map *map) {
  int e = errno;
  size_t need = PGUP(size);
  struct MapsResv *r = 0;
  struct Map *tail = 0;

  // a fixed mapping that leaves the reservation at its address, or meets
  // one from memory that has none, is made in pieces, a map in each: a
  // view can't span two reservations, and windows can't grow one. e.g.
  // elfwriter grows its file by mapping more of it after its first view
  if (addr && (fixedmode || noreplace)) {
    char *cut = __maps_resv_cut(addr, need);
    if (cut < addr + need) {
      struct Map *rest;
      size_t skip = cut - addr;
      if (!(rest = __maps_alloc())) {
        __maps_free(map);
        return (void *)enomem();
      }
      if (__mmap_nt_locked(addr, skip, prot, flags, fd, off, fixedmode,
                           noreplace, map) == MAP_FAILED) {
        __maps_free(rest);
        return MAP_FAILED;
      }
      if (__mmap_nt_locked(cut, size - skip, prot, flags, fd,
                           flags & MAP_ANONYMOUS ? 0 : off + skip, fixedmode,
                           noreplace, rest) == MAP_FAILED) {
        e = errno;
        __maps_unmap_nt(addr, skip);
        errno = e;
        return MAP_FAILED;
      }
      return addr;
    }
  }

  // a specific address needs to be in a placeholder reservation
  if (addr) {
    if (!(r = __maps_resv(addr)) || addr + need > r->addr + r->size) {
      char *s, *lo = (char *)((uintptr_t)addr & -NT_GRAN);
      size_t n = NTUP(addr + need) - (uintptr_t)lo;
      // stop short of a reservation that starts in the rounding
      if (!r && (s = __maps_resv_next(addr)) && s >= addr + need &&
          s < lo + n)
        n = s - lo;
      r = 0;
      if (__maps_resv_overlaps(lo, n)) {
        // interval straddles a reservation
        if (fixedmode || noreplace) {
          enotsup();
          goto Fail;
        }
      } else if (!(r = __maps_resv_new(lo, n, false))) {
        // win32 or a dll is using the memory we don't track
        if (fixedmode) {
          enomem();
          goto Fail;
        } else if (noreplace) {
          eexist();
          goto Fail;
        }
      }
      if (!r) {
        errno = e;
        addr = 0;  // ignore hint
      }
    }
  }

  // otherwise pick free memory in a reservation
  if (!addr) {
    if (!(addr = __maps_pick_nt(__maps_sparse(need), &r)) &&
        !(addr = __maps_pick_nt(need, &r))) {
      if (!(r = __maps_arena(__maps_sparse(need))) &&
          !(r = __maps_arena(need))) {
        enomem();
        goto Fail;
      }
      addr = __maps_pick_in(r, need);
    }
  }

  // a private file mapping can't have a view past the end of the file,
  // where posix gives zeroes in the last page, and sigbus after it. so
  // we map that part as anonymous memory, which is tracked separately
  size_t vsize = size;
  int vflags = flags;
  if (!(flags & MAP_ANONYMOUS) && (flags & MAP_TYPE) != MAP_SHARED) {
    struct NtByHandleFileInformation wst;
    if (!GetFileInformationByHandle(__get_pib()->fds.p[fd].handle, &wst)) {
      __winerr();
      goto Fail;
    }
    int64_t fsize = (wst.nFileSizeHigh + 0ull) << 32 | wst.nFileSizeLow;
    if (off >= fsize) {
      vflags |= MAP_ANONYMOUS;
    } else if (off + size > (uint64_t)fsize) {
      vsize = fsize - off;
      if (PGUP(vsize) < need && !tail) {
        if (!(tail = __maps_alloc())) {
          enomem();
          goto Fail;
        }
      }
    }
  }

  // carve out placeholder and replace it with memory
  unsigned viewprot = 0;
  struct DirectMap dm;
  if (__maps_carve(r, addr, need)) {
    __maps_merge(r, addr);
    goto Fail;
  }
  if (PGUP(vsize) < need) {
    if (!VirtualFree(addr, PGUP(vsize), kNtPlaceholderSplit)) {
      __winerr();
      __maps_merge(r, addr);
      goto Fail;
    }
    if (!VirtualAlloc2(0, addr + PGUP(vsize), need - PGUP(vsize),
                       kNtMemReserve | kNtMemCommit | kNtMemReplacePlaceholder,
                       __prot2nt(prot, false), 0, 0)) {
      __winerr();
      __maps_merge(r, addr);
      goto Fail;
    }
  }
  // the section must have the exact size, or win32 would try to grow
  // files to the page size, which fails if they're read-only
  dm = sys_mmap_nt(addr, vsize, prot, vflags, fd, off, &viewprot);
  if (dm.addr == MAP_FAILED) {
    if (PGUP(vsize) < need)
      VirtualFree(addr + PGUP(vsize), need - PGUP(vsize), kNtPlaceholderSplit);
    __maps_merge(r, addr);
    goto Fail;
  }

  // track map object
  map->addr = addr;
  map->size = size;
  map->off = off;
  map->prot = prot;
  map->flags = flags;
  map->hand = dm.hand;
  map->placed = true;
  map->isview = dm.hand != MAPS_VIRTUAL;
  map->viewprot = viewprot;
  map->written = !!(prot & PROT_WRITE);
  map->iscow = map->isview && (flags & MAP_TYPE) != MAP_SHARED;
  map->readonlyfile = (flags & MAP_TYPE) == MAP_SHARED && fd != -1 &&
                      (__get_pib()->fds.p[fd].flags & O_ACCMODE) == O_RDONLY;
  if (PGUP(vsize) < need) {
    map->size = vsize;
    tail->addr = addr + PGUP(vsize);
    tail->size = size - PGUP(vsize);
    tail->off = off + PGUP(vsize);
    tail->prot = prot;
    tail->flags = flags;
    tail->hand = MAPS_VIRTUAL;
    tail->placed = true;
    tail->written = map->written;
    __maps_insert(tail);
    tail = 0;
  }
  __maps_insert(map);
  return addr;

Fail:
  __maps_free(map);
  if (tail)
    __maps_free(tail);
  return MAP_FAILED;
}

static void *__mmap_impl(char *addr, size_t size, int prot, int flags, int fd,
                         int64_t off) {

  // validate file map args
  if (flags & MAP_ANONYMOUS) {
    // some operating systems will complain unless we do this
    fd = -1;
    off = 0;
  } else {
    // validate arguments for file mapping
    if (off & (__pagesize - 1))
      return (void *)einval();
    if (IsWindows()) {
      if (!__isfdkind(fd, kFdFile))
        return (void *)eacces();
      if ((__get_pib()->fds.p[fd].flags & O_ACCMODE) == O_WRONLY)
        return (void *)eacces();
    }
  }

  // allocate Map object
  struct Map *map;
  if (!(map = __maps_alloc()))
    return MAP_FAILED;

  // polyfill nuances of fixed mappings
  int sysflags = flags;
  bool hintmode = false;
  bool noreplace = false;
  bool fixedmode = false;
  if (flags & MAP_FIXED_NOREPLACE) {
    if (flags & MAP_FIXED) {
      __maps_free(map);
      return (void *)einval();
    }
    sysflags &= ~MAP_FIXED_NOREPLACE;
    if (IsLinux()) {
      sysflags |= MAP_FIXED_NOREPLACE_linux;
    } else if (IsFreebsd()) {
      sysflags |= MAP_FIXED | MAP_EXCL_freebsd;
    }
    noreplace = true;
  } else if (flags & MAP_FIXED) {
    fixedmode = true;
  } else if (addr && IsFreebsd()) {
    // POSIX says addr is a hint when MAP_FIXED isn't used, but behavior
    // is implementation defined. In practice, every kernel will give us
    // addr if it's available. The only exception is FreeBSD, which goes
    // its own way. Cosmo believes mmap() should give you want you want.
    sysflags |= MAP_FIXED | MAP_EXCL_freebsd;
    hintmode = true;
  }

  // windows has its own way
  if (IsWindows())
    return __mmap_nt(addr, size, prot, flags, fd, off, fixedmode, noreplace,
                     map);

  // loop for memory
  int olderr = errno;
  struct DirectMap res;
  for (;;) {

    if (MMAP_IS_SPARSE && !fixedmode && !addr) {
      __maps_lock();
      addr = __maps_pickaddr(__maps_sparse(size));
      __maps_unlock();
    }

    // ask operating system for our memory
    // notice how we're not holding the lock
  TryAgain:
    res = sys_mmap(addr, size, prot, sysflags, fd, off);
    if (res.addr != MAP_FAILED)
      break;

    // handle failure
    if (IsFreebsd() && (errno == EINVAL || errno == ENOMEM)) {
      // FreeBSD documents many reasons EINVAL can happen, e.g. size
      // being zero. We've already checked every single one of those
      // except for MAP_EXCL, which is the only possible reason now.
      // However, in practice, FreeBSD 14.1 seems to raise ENOMEM if
      // this fails instead. Wow MAP_EXCL is such total a trainwreck
      if (noreplace) {
        errno = EEXIST;
      } else if (hintmode) {
        errno = olderr;
        hintmode = false;
        sysflags &= ~(MAP_FIXED | MAP_EXCL_freebsd);
        goto TryAgain;
      }
    }
    __maps_free(map);
    return MAP_FAILED;
  }

  // polyfill map fixed noreplace
  if (noreplace && res.addr != addr) {
    sys_munmap(res.addr, size);
    __maps_free(map);
    return (void *)eexist();
  }

  // setup map object
  map->addr = res.addr;
  map->size = size;
  MAPS_ASSERT(map->size);
  map->off = off;
  map->prot = prot;
  map->flags = flags;
  map->hand = res.hand;

  // track map object
  struct Map *deleted = 0;
  __maps_lock();
  if (fixedmode)
    if (__muntrack(res.addr, size, &deleted, 0, 0))
      STRACE("memtrack compromised by hole punch oom");
  __maps_insert(map);
  __maps_unlock();
  __maps_free_all(deleted);

  return res.addr;
}

static void *__mmap(char *addr, size_t size, int prot, int flags, int fd,
                    int64_t off) {
  char *res;

  // validate arguments
  if ((uintptr_t)addr & (__gransize - 1))
    addr = NULL;
  if (!addr && (flags & (MAP_FIXED | MAP_FIXED_NOREPLACE)))
    return (void *)eperm();
  if ((intptr_t)addr < 0)
    return (void *)enomem();
  if (!size || (uintptr_t)addr + size < size)
    return (void *)einval();
  if (size > MAX_SIZE)
    return (void *)enomem();
  if (__maps.count * __pagesize + size >
      ~__get_pib()->rlimit[RLIMIT_AS].rlim_cur)
    return (void *)enomem();

  // create memory mappping
  if (!__isfdkind(fd, kFdZip)) {
    res = __mmap_impl(addr, size, prot, flags, fd, off);
  } else {
    res = _weaken(__zipos_mmap)(
        addr, size, prot, flags,
        (struct ZiposHandle *)(uintptr_t)__get_pib()->fds.p[fd].handle, off);
  }

  return res;
}

static long __mremap_polyfill_check(char *addr, size_t old_size) {

  // we support anon maps
  struct Map *base, *map, *next;
  if (!(base = map = __maps_floor(addr)))
    return efault();
  if (!(map->addr <= addr && addr < map->addr + map->size))
    return efault();
  if (!(map->flags & MAP_ANONYMOUS) || (map->flags & MAP_TYPE) == MAP_SHARED)
    return einval();
  if (!__maps_isalloc(base))
    return efault();

  // make sure old range fully covers existing mappings
  int prot;
  int flags;
  char *end = addr + old_size;
  for (;; map = next) {
    prot = map->prot;
    flags = map->flags & MAP_TYPE;
    if (map->addr + map->size == end)
      break;
    if (map->addr + map->size > end)
      return enomem();
    if (!(next = __maps_next(map)))
      return efault();
    if (map->addr + map->size != next->addr)
      return efault();
  }

  return (unsigned long)flags << 32 | prot;
}

static void *__mremap_polyfill_impl(char *addr, size_t old_size,
                                    size_t new_size) {

  __maps_lock();
  long rc = __mremap_polyfill_check(addr, old_size);
  __maps_unlock();
  if (rc == -1)
    return MAP_FAILED;
  int flags = rc >> 32;
  int prot = rc;

  // request system memory and create entry
  if (__mmap_impl(addr + old_size, new_size - old_size, prot,
                  flags | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1,
                  0) == MAP_FAILED)
    return (void *)enomem();

  return addr;
}

static void *__mremap_polyfill(char *addr, size_t old_size, size_t new_size,
                               int flags) {

  // round up new size
  new_size = PGUP(new_size);

  // we only support enough features to make dlrealloc happy
  if (flags & ~MREMAP_MAYMOVE)
    return (void *)einval();
  if (old_size & (__gransize - 1))
    return (void *)einval();
  if (new_size & (__gransize - 1))
    return (void *)einval();
  if (new_size < old_size) {
    if (__munmap(addr + new_size, old_size - new_size))
      return MAP_FAILED;
    return addr;
  }

  return __mremap_polyfill_impl(addr, old_size, new_size);
}

static void *__mremap_impl(char *old_addr, size_t old_size, size_t new_size,
                           int flags, char *new_addr) {

  // allocate object for tracking new mapping
  struct Map *map;
  if (!(map = __maps_alloc()))
    return (void *)enomem();

  // check old interval is fully contained within one mapping
  __maps_lock();
  struct Map *old_map;
  if (!(old_map = __maps_floor(old_addr)) ||
      old_addr + PGUP(old_size) > old_map->addr + PGUP(old_map->size) ||
      old_addr < old_map->addr) {
    __maps_unlock();
    __maps_free(map);
    return (void *)efault();
  }

  // save old properties
  int old_off = old_map->off;
  int old_prot = old_map->prot;
  int old_flags = old_map->flags;
  __maps_unlock();

  // netbsd mremap fixed returns enoent rather than unmapping old pages
  if (IsNetbsd() && (flags & MREMAP_FIXED))
    if (__munmap(new_addr, new_size)) {
      __maps_free(map);
      return MAP_FAILED;
    }

  // the time has come
  char *res;
  if (IsNetbsd()) {
    int sysfl = (flags & MREMAP_FIXED) ? MAP_FIXED : 0;
    res = sys_mremap(old_addr, old_size, (uintptr_t)new_addr, new_size, sysfl);
  } else {
    res = sys_mremap(old_addr, old_size, new_size, flags, (uintptr_t)new_addr);
  }

  if (res == MAP_FAILED) {
    __maps_free(map);
    return MAP_FAILED;
  }

  if (!(flags & MREMAP_MAYMOVE))
    MAPS_ASSERT(res == old_addr);

  __maps_lock();

  // untrack old mapping
  struct Map *deleted = 0;
  __muntrack(old_addr, old_size, &deleted, 0, 0);
  __maps_free_all(deleted);

  // track map object
  map->addr = res;
  map->size = new_size;
  MAPS_ASSERT(map->size);
  map->off = old_off;
  map->prot = old_prot;
  map->flags = old_flags;
  map->hand = -1;
  __maps_insert(map);

  __maps_unlock();

  return res;
}

static void *__mremap(char *old_addr, size_t old_size, size_t new_size,
                      int flags, char *new_addr) {

  // sizes must not be zero
  if (!old_size)
    return (void *)einval();
  if (!new_size)
    return (void *)einval();

  // check for big size
  if (old_size > MAX_SIZE)
    return (void *)enomem();
  if (new_size > MAX_SIZE)
    return (void *)enomem();

  // round up old size
  old_size = PGUP(old_size);

  // it is not needed
  if (new_size <= old_size)
    if (!(flags & MREMAP_FIXED))
      if (flags & MREMAP_MAYMOVE)
        flags &= ~MREMAP_MAYMOVE;

  // we support these flags
  if (flags & ~(MREMAP_MAYMOVE | MREMAP_FIXED))
    return (void *)einval();
  if ((flags & MREMAP_FIXED) && !(flags & MREMAP_MAYMOVE))
    return (void *)einval();

  // addresses must be granularity aligned
  if ((uintptr_t)old_addr & (__gransize - 1))
    return (void *)einval();
  if (flags & MREMAP_FIXED)
    if ((uintptr_t)new_addr & (__gransize - 1))
      return (void *)einval();

  // check for overflow
  if ((uintptr_t)old_addr + old_size < old_size)
    return (void *)enomem();
  if (flags & MREMAP_FIXED)
    if ((uintptr_t)new_addr + new_size < new_size)
      return (void *)enomem();

  // old and new intervals must not overlap
  if (flags & MREMAP_FIXED)
    if (MAX(old_addr, new_addr) <
        MIN(old_addr + old_size, new_addr + PGUP(new_size)))
      return (void *)einval();

  // handle no-op case
  if (PGUP(new_size) == old_size)
    return old_addr;

  // memory increase must not exceed RLIMIT_AS
  if (PGUP(new_size) > old_size)
    if (__maps.count * __pagesize - old_size + PGUP(new_size) >
        ~__get_pib()->rlimit[RLIMIT_AS].rlim_cur)
      return (void *)enomem();

  // use polyfill if needed
  if (IsNetbsd() && !(flags & MREMAP_MAYMOVE) && PGUP(new_size) > old_size)
    return __mremap_polyfill(old_addr, old_size, new_size, flags);
  if (!IsLinux() && !IsNetbsd())
    return __mremap_polyfill(old_addr, old_size, new_size, flags);

  // perform operation
  return __mremap_impl(old_addr, old_size, new_size, flags, new_addr);
}

static void __mmap_expand_memory_space(void) {
  // kludge to ensure address picking algorithm has plenty of room
  uintptr_t addr = 0x7e0000000000;
  for (;;) {
    if (__mmap((void *)addr, 1, PROT_NONE,
               MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1,
               0) != MAP_FAILED)
      break;
    addr >>= 1;
  }
}

/**
 * Creates memory mapping.
 *
 * The mmap() function is used by Cosmopolitan's malloc() implementation
 * to obtain new memory from the operating system. This function is also
 * useful for establishing a mapping between a file on disk and a memory
 * address, which avoids most need to call read() and write(). It is how
 * executables are loaded into memory, for instance, in which case pages
 * are loaded lazily from disk by the operating system.
 *
 * The `addr` parameter may be zero. This lets the implementation choose
 * an available address in memory. OSes normally pick something randomly
 * assigned, for security. Most OSes try to make sure subsequent mapping
 * requests will be adjacent to one another. More paranoid OSes may have
 * different mappings be sparse, with unmapped content between them. You
 * may not use the `MAP_FIXED` parameter to create a memory map at NULL.
 *
 * The `addr` parameter may be non-zero, in which case Cosmopolitan will
 * give you a mapping at that specific address if it's available. When a
 * mapping already exists at the requested address then another one will
 * be chosen automatically. On most OSes the newly selected address will
 * be as close-by as possible, but that's not guaranteed. If `MAP_FIXED`
 * is also supplied in `flags` then this hint is taken as mandatory, and
 * existing mappings at the requested interval will be auto-unmapped. If
 * the OS allows cheaply relocating pages via mremap() then the assigned
 * addresses will be dense. Otherwise assigned addresses will be sparse.
 *
 * The `size` parameter is implicitly rounded up to the system page size
 * reported by getpagesize() and sysconf(_SC_PAGESIZE). Your extra bytes
 * will be zero-initialized.
 *
 * The returned address will always be aligned, on the system allocation
 * granularity. This value may be obtained from getgransize() or calling
 * sysconf(_SC_GRANSIZE). Granularity is always greater than or equal to
 * the page size.
 *
 * The `prot` value specifies the memory protection of the mapping. This
 * may be `PROT_NONE` to disallow all access otherwise it's a bitwise or
 * of the following constants:
 *
 * - `PROT_READ` allows read access
 * - `PROT_WRITE` allows write access
 * - `PROT_EXEC` allows execute access
 *
 * Some OSes (i.e. OpenBSD) will raise an error if both `PROT_WRITE` and
 * `PROT_EXEC` are requested. You may still modify executable memory but
 * you must use mprotect() to transition between the two states. On some
 * OSes like MacOS ARM64, you need to pass the `MAP_JIT` flag to get RWX
 * memory, which is considered zero on other OSes.
 *
 * The lower bits of the `flags` parameter specify the `MAP_TYPE`, which
 * may be:
 *
 * - `MAP_PRIVATE` for non-shared and copy-on-write mappings
 * - `MAP_SHARED` for memory that may be shared between processes
 *
 * Your `fd` argument specifies the file descriptor of the open file you
 * want to map. This parameter is ignored when `MAP_ANONYMOUS` is passed
 * via `flags`.
 *
 * Your `off` argument specifies the offset into a, file at which mapped
 * memory shall begin. It must be aligned to the system page size.
 *
 * The `MAP_FIXED_NOREPLACE` flag may be passed in `flags` which has the
 * same behavior as `MAP_FIXED` except it raises `EEXIST` when a mapping
 * already exists on the requested interval.
 *
 * The `MAP_CONCEAL` flag may be passed to prevent a memory mapping from
 * appearing in core dumps. This is currently supported on BSD OSes, and
 * is ignored on everything else.
 *
 * POSIX does not require mmap() to be asynchronous signal safe. But you
 * should be able to call this from a signal handler safely, if you know
 * that your signal will never interrupt the cosmopolitan memory manager
 * and the only way you can ensure that, is by blocking signals whenever
 * you call mmap(), munmap(), mprotect(), etc.
 *
 * @raise ENOMEM if `RUSAGE_AS` or similar limits are exceeded
 * @raise EEXIST if `flags` has `MAP_FIXED_NOREPLACE` and `addr` is used
 * @raise ENOTSUP if interval overlapped without enveloping win32 alloc
 * @raise ENOTSUP if interval straddles a placeholder reservation on nt
 * @raise EPERM if `addr` is null and `flags` has `MAP_FIXED`
 * @raise EINVAL if `addr` isn't granularity aligned with `MAP_FIXED`
 * @raise EINVAL if `size` is zero
 * @raise EINVAL if `flags` or `prot` hold invalid values
 * @raise EACCESS if `fd` isn't a regular file
 * @raise EACCESS if `fd` was opened in write-only mode
 * @raise EINVAL if `off` isn't getpagesize() aligned
 */
void *mmap(void *addr, size_t size, int prot, int flags, int fd, int64_t off) {
  if (IsXnu() || IsFreebsd() || IsOpenbsd()) {
    __rarechange static atomic_uint once;
    cosmo_once(&once, __mmap_expand_memory_space);
  }
  void *res;
  BLOCK_SIGNALS;
  res = __mmap(addr, size, prot, flags, fd, off);
  ALLOW_SIGNALS;
  if (res != MAP_FAILED) {
    if (prot & (PROT_READ | PROT_WRITE)) {
      __maps_mark(res, size);
    } else {
      __maps_unmark(res, size);
    }
  }
  STRACE("mmap(%p, %'zu, %s, %s, %d, %'ld) → %p% m (%'zu bytes total)", addr,
         size, DescribeProtFlags(prot), DescribeMapFlags(flags), fd, off, res,
         __maps.pages * __pagesize);
  return res;
}

/**
 * Changes memory mapping.
 *
 * The `flags` parameter may have:
 *
 * - `MREMAP_MAYMOVE` to allow relocation
 *
 * - `MREMAP_FIXED` in which case, an additional parameter `new_addr` is
 *   taken. This flag is only supported on Linux and NetBSD. If you fail
 *   to also specify the `MREMAP_MAYMOVE` flag too, then EINVAL happens.
 *
 * This system call is intended to support the realloc() implementation.
 * As such, mremap() can be used to shrink mappings, grow mappings, then
 * finally if needed, relocate mappings. Cosmopolitan supports shrinking
 * and growing on every platform, however only Linux and NetBSD are able
 * to relocate memory without copying it. On other platforms, Cosmo will
 * try to auto-assign sparse addresses so that mappings may grow without
 * needing to be relocated. However this isn't guaranteed to work, based
 * on memory layout. So this function might return ENOMEM or EINVAL when
 * the system or process hasn't actually run out of memory. Callers need
 * to be prepared to ignore this, and fall back to another strategy like
 * explicit copying when this function fails. This function won't do any
 * work unless the operation can be fast.
 *
 * @return base address on success, or MAP_FAILED w/ errno
 * @raise EFAULT if pages in old address range didn't exist
 * @raise ENOMEM if the extra memory wasn't available
 * @raise ENOMEM if relocation was needed but not supported by system
 * @raise EINVAL if address isn't granularity aligned
 * @raise EINVAL if either size is zero
 * @raise EINVAL if flags has invalid or unsupported bits
 * @raise ENOTSUP if interval overlapped without enveloping win32 alloc
 */
void *cosmo_mremap(void *old_addr, size_t old_size, size_t new_size, int flags,
                   ...) {
  void *res;
  va_list ap;
  void *new_addr = 0;
  if (flags & MREMAP_FIXED) {
    va_start(ap, flags);
    new_addr = va_arg(ap, void *);
    va_end(ap);
  }
  // make the old interval dangerous before the system call, as munmap()
  // does: once mremap() returns, the kernel may already have handed its
  // pages to another thread, whose mmap() (or dlmalloc's rseq slab) has
  // marked them alive. unmarking them afterwards would leave live memory
  // that kisdangerous() calls unmapped, so every system call given a
  // pointer into it would fail with EFAULT
  bool aligned = !((uintptr_t)old_addr & (__pagesize - 1));
  bool was_alive = aligned && !kisdangerous(old_addr);
  if (aligned)
    __maps_unmark(old_addr, old_size);
  BLOCK_SIGNALS;
  res = __mremap(old_addr, old_size, new_size, flags, new_addr);
  ALLOW_SIGNALS;
  if (res != MAP_FAILED) {
    __maps_mark(res, new_size);
  } else if (was_alive) {
    __maps_mark(old_addr, old_size);
  }
  STRACE("mremap(%p, %'zu, %'zu, %s, %p) → %p% m (%'zu bytes total)", old_addr,
         old_size, new_size, DescribeMremapFlags(flags), new_addr, res,
         __maps.pages * __pagesize);
  return res;
}

/**
 * Removes memory mapping.
 *
 * The `size` parameter is implicitly rounded up to the page size.
 *
 * @return 0 on success, or -1 w/ errno.
 * @raise ENOMEM if OOM happened when punching hole in existing mapping
 * @raise ENOTSUP if interval overlapped without enveloping win32 alloc
 * @raise EINVAL if `addr` isn't granularity aligned
 */
int munmap(void *addr, size_t size) {
  int rc;
  BLOCK_SIGNALS;
  rc = __munmap(addr, size);
  ALLOW_SIGNALS;
  STRACE("munmap(%p, %'zu) → %d% m (%'zu bytes total)", addr, size, rc,
         __maps.pages * __pagesize);
  return rc;
}

__weak_reference(mmap, mmap64);
