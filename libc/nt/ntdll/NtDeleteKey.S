#include "libc/nt/ntdllimport.h"
.ntimp	NtDeleteKey,NtDeleteKey

	.text.windows
	.ftrace1
NtDeleteKey:
	.ftrace2
#ifdef __x86_64__
	push	%rbp
	mov	%rsp,%rbp
	mov	%rdi,%rcx
	sub	$32,%rsp
	call	*__imp_NtDeleteKey(%rip)
	leave
	ret
#elif defined(__aarch64__)
	ldr	x16,=__imp_NtDeleteKey
	ldr	x16,[x16]
	br	x16
#endif
	.endfn	NtDeleteKey,globl
	.previous
