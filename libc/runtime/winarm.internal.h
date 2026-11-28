#ifndef COSMOPOLITAN_LIBC_RUNTIME_WINARM_INTERNAL_H_
#define COSMOPOLITAN_LIBC_RUNTIME_WINARM_INTERNAL_H_
COSMOPOLITAN_C_START_

#define WINARM_MAGIC   0x6d726177 /* "warm" */
#define WINARM_VERSION 1

/**
 * What the APE loader for Windows on ARM64 hands to the program in x15.
 *
 * An AArch64 program has no PE import table. Its imports are resolved
 * on first use with these two functions (see libc/nt/ntlazy.S).
 */
struct WinArmLib {
  uint32_t magic;    /* WINARM_MAGIC */
  uint32_t version;  /* WINARM_VERSION */
  int64_t kernel32;  /* module handle */
  void *(*GetProcAddress)(int64_t, const char *);
  int64_t (*LoadLibraryExW)(const char16_t *, int64_t, uint32_t);
  const char16_t *path16; /* the program's path, which isn't the loader's */
};

/**
 * The dlls a process had loaded when it forked, which the child loads
 * again at the same addresses (see fork-nt.c).
 */
struct WinArmForkDlls {
  int n;
  void *base[128];
  uint16_t path[128]; /* offsets into paths */
  char16_t paths[8192];
};

extern struct WinArmLib *__winarm;
extern struct WinArmForkDlls __winarm_fork_dlls;

void __winarm_init(char **);
char **__winarm_environ(void);
void __winarm_fork_child(void) wontreturn;

COSMOPOLITAN_C_END_
#endif /* COSMOPOLITAN_LIBC_RUNTIME_WINARM_INTERNAL_H_ */
