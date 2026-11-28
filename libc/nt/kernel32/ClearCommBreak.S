#include "libc/nt/codegen.h"
.imp	kernel32,__imp_ClearCommBreak,ClearCommBreak

	.text.windows
	.ftrace1
ClearCommBreak:
	.ftrace2
#ifdef __x86_64__
	push	%rbp
	mov	%rsp,%rbp
	mov	%rdi,%rcx
	sub	$32,%rsp
	call	*__imp_ClearCommBreak(%rip)
	leave
	ret
#elif defined(__aarch64__)
	ldr	x16,=__imp_ClearCommBreak
	ldr	x16,[x16]
	br	x16
#endif
	.endfn	ClearCommBreak,globl
	.previous
