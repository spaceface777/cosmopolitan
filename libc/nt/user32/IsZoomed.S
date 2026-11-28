#include "libc/nt/codegen.h"
.imp	user32,__imp_IsZoomed,IsZoomed

	.text.windows
	.ftrace1
IsZoomed:
	.ftrace2
#ifdef __x86_64__
	push	%rbp
	mov	%rsp,%rbp
	mov	%rdi,%rcx
	sub	$32,%rsp
	call	*__imp_IsZoomed(%rip)
	leave
	ret
#elif defined(__aarch64__)
	ldr	x16,=__imp_IsZoomed
	ldr	x16,[x16]
	br	x16
#endif
	.endfn	IsZoomed,globl
	.previous
