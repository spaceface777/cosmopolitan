#include "libc/nt/codegen.h"
.imp	user32,__imp_PostQuitMessage,PostQuitMessage

	.text.windows
	.ftrace1
PostQuitMessage:
	.ftrace2
#ifdef __x86_64__
	push	%rbp
	mov	%rsp,%rbp
	mov	%rdi,%rcx
	sub	$32,%rsp
	call	*__imp_PostQuitMessage(%rip)
	leave
	ret
#elif defined(__aarch64__)
	ldr	x16,=__imp_PostQuitMessage
	ldr	x16,[x16]
	br	x16
#endif
	.endfn	PostQuitMessage,globl
	.previous
