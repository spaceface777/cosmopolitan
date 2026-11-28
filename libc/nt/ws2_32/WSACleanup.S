#include "libc/nt/codegen.h"
.imp	ws2_32,__imp_WSACleanup,WSACleanup

	.text.windows
	.ftrace1
WSACleanup:
	.ftrace2
#ifdef __x86_64__
	push	%rbp
	mov	%rsp,%rbp
	sub	$32,%rsp
	call	*__imp_WSACleanup(%rip)
	leave
	ret
#elif defined(__aarch64__)
	ldr	x16,=__imp_WSACleanup
	ldr	x16,[x16]
	br	x16
#endif
	.endfn	WSACleanup,globl
	.previous
