#include "libc/nt/codegen.h"
.imp	user32,__imp_GetAsyncKeyState,GetAsyncKeyState

	.text.windows
	.ftrace1
GetAsyncKeyState:
	.ftrace2
#ifdef __x86_64__
	push	%rbp
	mov	%rsp,%rbp
	mov	%rdi,%rcx
	sub	$32,%rsp
	call	*__imp_GetAsyncKeyState(%rip)
	leave
	ret
#elif defined(__aarch64__)
	ldr	x16,=__imp_GetAsyncKeyState
	ldr	x16,[x16]
	br	x16
#endif
	.endfn	GetAsyncKeyState,globl
	.previous
