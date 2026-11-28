#include "libc/nt/codegen.h"
.imp	kernel32,__imp_GetSystemTimePreciseAsFileTime,GetSystemTimePreciseAsFileTime

	.text.windows
	.ftrace1
GetSystemTimePreciseAsFileTime:
	.ftrace2
#ifdef __x86_64__
	push	%rbp
	mov	%rsp,%rbp
	mov	%rdi,%rcx
	sub	$32,%rsp
	call	*__imp_GetSystemTimePreciseAsFileTime(%rip)
	leave
	ret
#elif defined(__aarch64__)
	ldr	x16,=__imp_GetSystemTimePreciseAsFileTime
	ldr	x16,[x16]
	br	x16
#endif
	.endfn	GetSystemTimePreciseAsFileTime,globl
	.previous
