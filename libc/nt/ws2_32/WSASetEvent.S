#include "libc/nt/codegen.h"
.imp	ws2_32,__imp_WSASetEvent,WSASetEvent

	.text.windows
	.ftrace1
WSASetEvent:
	.ftrace2
#ifdef __x86_64__
	push	%rbp
	mov	%rsp,%rbp
	mov	%rdi,%rcx
	sub	$32,%rsp
	call	*__imp_WSASetEvent(%rip)
	leave
	ret
#elif defined(__aarch64__)
	ldr	x16,=__imp_WSASetEvent
	ldr	x16,[x16]
	br	x16
#endif
	.endfn	WSASetEvent,globl
	.previous
