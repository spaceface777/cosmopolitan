#include "libc/nt/codegen.h"
.imp	user32,__imp_CreateMenu,CreateMenu

	.text.windows
	.ftrace1
CreateMenu:
	.ftrace2
#ifdef __x86_64__
	push	%rbp
	mov	%rsp,%rbp
	sub	$32,%rsp
	call	*__imp_CreateMenu(%rip)
	leave
	ret
#elif defined(__aarch64__)
	ldr	x16,=__imp_CreateMenu
	ldr	x16,[x16]
	br	x16
#endif
	.endfn	CreateMenu,globl
	.previous
