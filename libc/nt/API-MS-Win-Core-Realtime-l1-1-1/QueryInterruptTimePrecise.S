#include "libc/nt/codegen.h"
.imp	API-MS-Win-Core-Realtime-l1-1-1,__imp_QueryInterruptTimePrecise,QueryInterruptTimePrecise

	.text.windows
	.ftrace1
QueryInterruptTimePrecise:
	.ftrace2
#ifdef __x86_64__
	push	%rbp
	mov	%rsp,%rbp
	mov	%rdi,%rcx
	sub	$32,%rsp
	call	*__imp_QueryInterruptTimePrecise(%rip)
	leave
	ret
#elif defined(__aarch64__)
	ldr	x16,=__imp_QueryInterruptTimePrecise
	ldr	x16,[x16]
	br	x16
#endif
	.endfn	QueryInterruptTimePrecise,globl
	.previous
