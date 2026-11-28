#include "libc/nt/ntdllimport.h"
.ntimp	LdrGetDllHandle,LdrGetDllHandle

	.text.windows
	.ftrace1
LdrGetDllHandle:
	.ftrace2
#ifdef __x86_64__
	push	%rbp
	mov	%rsp,%rbp
	mov	__imp_LdrGetDllHandle(%rip),%rax
	jmp	__sysv2nt
#elif defined(__aarch64__)
	ldr	x16,=__imp_LdrGetDllHandle
	ldr	x16,[x16]
	br	x16
#endif
	.endfn	LdrGetDllHandle,globl
	.previous
