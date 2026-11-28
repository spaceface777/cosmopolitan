#include "libc/nt/ntdllimport.h"
.ntimp	NtYieldExecution,NtYieldExecution

	.text.windows
	.ftrace1
NtYieldExecution:
	.ftrace2
#ifdef __x86_64__
	push	%rbp
	mov	%rsp,%rbp
	sub	$32,%rsp
	call	*__imp_NtYieldExecution(%rip)
	leave
	ret
#elif defined(__aarch64__)
	ldr	x16,=__imp_NtYieldExecution
	ldr	x16,[x16]
	br	x16
#endif
	.endfn	NtYieldExecution,globl
	.previous
