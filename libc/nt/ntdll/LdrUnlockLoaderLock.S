#include "libc/nt/ntdllimport.h"
.ntimp	LdrUnlockLoaderLock,LdrUnlockLoaderLock

	.text.windows
	.ftrace1
LdrUnlockLoaderLock:
	.ftrace2
#ifdef __x86_64__
	push	%rbp
	mov	%rsp,%rbp
	mov	__imp_LdrUnlockLoaderLock(%rip),%rax
	jmp	__sysv2nt
#elif defined(__aarch64__)
	ldr	x16,=__imp_LdrUnlockLoaderLock
	ldr	x16,[x16]
	br	x16
#endif
	.endfn	LdrUnlockLoaderLock,globl
	.previous
