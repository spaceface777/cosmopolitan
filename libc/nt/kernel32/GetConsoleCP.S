#include "libc/nt/codegen.h"
.imp	kernel32,__imp_GetConsoleCP,GetConsoleCP

	.text.windows
	.ftrace1
GetConsoleCP:
	.ftrace2
#ifdef __x86_64__
	push	%rbp
	mov	%rsp,%rbp
	sub	$32,%rsp
	call	*__imp_GetConsoleCP(%rip)
	leave
	ret
#elif defined(__aarch64__)
	ldr	x16,=__imp_GetConsoleCP
	ldr	x16,[x16]
	br	x16
#endif
	.endfn	GetConsoleCP,globl
	.previous
