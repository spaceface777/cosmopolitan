#include "libc/nt/codegen.h"
.imp	user32,__imp_SetCursor,SetCursor

	.text.windows
	.ftrace1
SetCursor:
	.ftrace2
#ifdef __x86_64__
	push	%rbp
	mov	%rsp,%rbp
	mov	%rdi,%rcx
	sub	$32,%rsp
	call	*__imp_SetCursor(%rip)
	leave
	ret
#elif defined(__aarch64__)
	ldr	x16,=__imp_SetCursor
	ldr	x16,[x16]
	br	x16
#endif
	.endfn	SetCursor,globl
	.previous
