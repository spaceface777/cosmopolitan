#include "libc/nt/codegen.h"
.imp	shell32,__imp_DragFinish,DragFinish

	.text.windows
	.ftrace1
DragFinish:
	.ftrace2
#ifdef __x86_64__
	push	%rbp
	mov	%rsp,%rbp
	mov	%rdi,%rcx
	sub	$32,%rsp
	call	*__imp_DragFinish(%rip)
	leave
	ret
#elif defined(__aarch64__)
	ldr	x16,=__imp_DragFinish
	ldr	x16,[x16]
	br	x16
#endif
	.endfn	DragFinish,globl
	.previous
