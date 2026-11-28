#include "libc/nt/codegen.h"
.imp	kernel32,__imp_GetOEMCP,GetOEMCP

	.text.windows
	.ftrace1
GetOEMCP:
	.ftrace2
#ifdef __x86_64__
	push	%rbp
	mov	%rsp,%rbp
	sub	$32,%rsp
	call	*__imp_GetOEMCP(%rip)
	leave
	ret
#elif defined(__aarch64__)
	ldr	x16,=__imp_GetOEMCP
	ldr	x16,[x16]
	br	x16
#endif
	.endfn	GetOEMCP,globl
	.previous
