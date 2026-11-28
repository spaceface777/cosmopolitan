#include "libc/nt/ntdllimport.h"
.ntimp	NtStopProfile,NtStopProfile

	.text.windows
	.ftrace1
NtStopProfile:
	.ftrace2
#ifdef __x86_64__
	push	%rbp
	mov	%rsp,%rbp
	mov	%rdi,%rcx
	sub	$32,%rsp
	call	*__imp_NtStopProfile(%rip)
	leave
	ret
#elif defined(__aarch64__)
	ldr	x16,=__imp_NtStopProfile
	ldr	x16,[x16]
	br	x16
#endif
	.endfn	NtStopProfile,globl
	.previous
