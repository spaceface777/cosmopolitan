#include "libc/nt/ntdllimport.h"
.ntimp	NtFreeVirtualMemory,NtFreeVirtualMemory

	.text.windows
	.ftrace1
NtFreeVirtualMemory:
	.ftrace2
#ifdef __x86_64__
	push	%rbp
	mov	%rsp,%rbp
	mov	__imp_NtFreeVirtualMemory(%rip),%rax
	jmp	__sysv2nt
#elif defined(__aarch64__)
	ldr	x16,=__imp_NtFreeVirtualMemory
	ldr	x16,[x16]
	br	x16
#endif
	.endfn	NtFreeVirtualMemory,globl
	.previous
