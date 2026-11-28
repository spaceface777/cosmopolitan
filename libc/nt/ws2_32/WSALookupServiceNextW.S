#include "libc/nt/codegen.h"
.imp	ws2_32,__imp_WSALookupServiceNextW,WSALookupServiceNextW

	.text.windows
	.ftrace1
WSALookupServiceNext:
	.ftrace2
#ifdef __x86_64__
	push	%rbp
	mov	%rsp,%rbp
	mov	__imp_WSALookupServiceNextW(%rip),%rax
	jmp	__sysv2nt
#elif defined(__aarch64__)
	ldr	x16,=__imp_WSALookupServiceNextW
	ldr	x16,[x16]
	br	x16
#endif
	.endfn	WSALookupServiceNext,globl
	.previous
