#include "libc/nt/ntdllimport.h"
.ntimp	NtCancelIoFile,NtCancelIoFile

	.text.windows
	.ftrace1
NtCancelIoFile:
	.ftrace2
#ifdef __x86_64__
	push	%rbp
	mov	%rsp,%rbp
	mov	__imp_NtCancelIoFile(%rip),%rax
	jmp	__sysv2nt
#elif defined(__aarch64__)
	ldr	x16,=__imp_NtCancelIoFile
	ldr	x16,[x16]
	br	x16
#endif
	.endfn	NtCancelIoFile,globl
	.previous
