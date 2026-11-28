#include "libc/nt/ntdllimport.h"
.ntimp	NtClose,NtClose

	.text.windows
	.ftrace1
NtClose:
	.ftrace2
#ifdef __x86_64__
	push	%rbp
	mov	%rsp,%rbp
	mov	%rdi,%rcx
	sub	$32,%rsp
	call	*__imp_NtClose(%rip)
	leave
	ret
#elif defined(__aarch64__)
	ldr	x16,=__imp_NtClose
	ldr	x16,[x16]
	br	x16
#endif
	.endfn	NtClose,globl
	.previous
