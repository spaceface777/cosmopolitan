#include "libc/nt/ntdllimport.h"
.ntimp	NtQuerySystemTime,NtQuerySystemTime

	.text.windows
	.ftrace1
NtQuerySystemTime:
	.ftrace2
#ifdef __x86_64__
	push	%rbp
	mov	%rsp,%rbp
	mov	%rdi,%rcx
	sub	$32,%rsp
	call	*__imp_NtQuerySystemTime(%rip)
	leave
	ret
#elif defined(__aarch64__)
	ldr	x16,=__imp_NtQuerySystemTime
	ldr	x16,[x16]
	br	x16
#endif
	.endfn	NtQuerySystemTime,globl
	.previous
