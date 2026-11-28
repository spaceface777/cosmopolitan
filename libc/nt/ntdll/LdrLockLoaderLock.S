#include "libc/nt/ntdllimport.h"
.ntimp	LdrLockLoaderLock,LdrLockLoaderLock

	.text.windows
	.ftrace1
LdrLockLoaderLock:
	.ftrace2
#ifdef __x86_64__
	push	%rbp
	mov	%rsp,%rbp
	mov	__imp_LdrLockLoaderLock(%rip),%rax
	jmp	__sysv2nt
#elif defined(__aarch64__)
	ldr	x16,=__imp_LdrLockLoaderLock
	ldr	x16,[x16]
	br	x16
#endif
	.endfn	LdrLockLoaderLock,globl
	.previous
