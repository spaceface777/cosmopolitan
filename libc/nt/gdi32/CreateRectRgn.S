#include "libc/nt/codegen.h"
.imp	gdi32,__imp_CreateRectRgn,CreateRectRgn

	.text.windows
	.ftrace1
CreateRectRgn:
	.ftrace2
#ifdef __x86_64__
	push	%rbp
	mov	%rsp,%rbp
	mov	__imp_CreateRectRgn(%rip),%rax
	jmp	__sysv2nt
#elif defined(__aarch64__)
	ldr	x16,=__imp_CreateRectRgn
	ldr	x16,[x16]
	br	x16
#endif
	.endfn	CreateRectRgn,globl
	.previous
