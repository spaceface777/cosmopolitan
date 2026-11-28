#include "libc/nt/codegen.h"
.imp	kernel32,__imp_ConnectNamedPipe,ConnectNamedPipe

	.text.windows
	.ftrace1
ConnectNamedPipe:
	.ftrace2
#ifdef __x86_64__
	push	%rbp
	mov	%rsp,%rbp
	mov	__imp_ConnectNamedPipe(%rip),%rax
	jmp	__sysv2nt
#elif defined(__aarch64__)
	ldr	x16,=__imp_ConnectNamedPipe
	ldr	x16,[x16]
	br	x16
#endif
	.endfn	ConnectNamedPipe,globl
	.previous
