#include "libc/nt/codegen.h"
.imp	ws2_32,__imp_WSARemoveServiceClass,WSARemoveServiceClass

	.text.windows
	.ftrace1
WSARemoveServiceClass:
	.ftrace2
#ifdef __x86_64__
	push	%rbp
	mov	%rsp,%rbp
	mov	%rdi,%rcx
	sub	$32,%rsp
	call	*__imp_WSARemoveServiceClass(%rip)
	leave
	ret
#elif defined(__aarch64__)
	ldr	x16,=__imp_WSARemoveServiceClass
	ldr	x16,[x16]
	br	x16
#endif
	.endfn	WSARemoveServiceClass,globl
	.previous
