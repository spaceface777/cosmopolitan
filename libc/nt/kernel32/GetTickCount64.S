#include "libc/nt/codegen.h"
.imp	kernel32,__imp_GetTickCount64,GetTickCount64

	.text.windows
	.ftrace1
GetTickCount64:
	.ftrace2
#ifdef __x86_64__
	push	%rbp
	mov	%rsp,%rbp
	sub	$32,%rsp
	call	*__imp_GetTickCount64(%rip)
	leave
	ret
#elif defined(__aarch64__)
	ldr	x16,=__imp_GetTickCount64
	ldr	x16,[x16]
	br	x16
#endif
	.endfn	GetTickCount64,globl
	.previous
