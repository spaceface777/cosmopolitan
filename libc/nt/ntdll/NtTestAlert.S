#include "libc/nt/ntdllimport.h"
.ntimp	NtTestAlert,NtTestAlert

	.text.windows
	.ftrace1
NtTestAlert:
	.ftrace2
#ifdef __x86_64__
	push	%rbp
	mov	%rsp,%rbp
	sub	$32,%rsp
	call	*__imp_NtTestAlert(%rip)
	leave
	ret
#elif defined(__aarch64__)
	ldr	x16,=__imp_NtTestAlert
	ldr	x16,[x16]
	br	x16
#endif
	.endfn	NtTestAlert,globl
	.previous
