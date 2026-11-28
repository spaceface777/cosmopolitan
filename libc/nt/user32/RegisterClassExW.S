#include "libc/nt/codegen.h"
.imp	user32,__imp_RegisterClassExW,RegisterClassExW

	.text.windows
	.ftrace1
RegisterClassEx:
	.ftrace2
#ifdef __x86_64__
	push	%rbp
	mov	%rsp,%rbp
	mov	%rdi,%rcx
	sub	$32,%rsp
	call	*__imp_RegisterClassExW(%rip)
	leave
	ret
#elif defined(__aarch64__)
	ldr	x16,=__imp_RegisterClassExW
	ldr	x16,[x16]
	br	x16
#endif
	.endfn	RegisterClassEx,globl
	.previous
