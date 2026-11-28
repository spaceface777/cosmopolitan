#include "libc/nt/codegen.h"
.imp	ws2_32,__imp_WSACreateEvent,WSACreateEvent

	.text.windows
	.ftrace1
WSACreateEvent:
	.ftrace2
#ifdef __x86_64__
	push	%rbp
	mov	%rsp,%rbp
	sub	$32,%rsp
	call	*__imp_WSACreateEvent(%rip)
	leave
	ret
#elif defined(__aarch64__)
	ldr	x16,=__imp_WSACreateEvent
	ldr	x16,[x16]
	br	x16
#endif
	.endfn	WSACreateEvent,globl
	.previous
