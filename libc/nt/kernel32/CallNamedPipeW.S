#include "libc/nt/codegen.h"
.imp	kernel32,__imp_CallNamedPipeW,CallNamedPipeW

	.text.windows
	.ftrace1
CallNamedPipe:
	.ftrace2
#ifdef __x86_64__
	push	%rbp
	mov	%rsp,%rbp
	mov	__imp_CallNamedPipeW(%rip),%rax
	jmp	__sysv2nt8
#elif defined(__aarch64__)
	ldr	x16,=__imp_CallNamedPipeW
	ldr	x16,[x16]
	br	x16
#endif
	.endfn	CallNamedPipe,globl
	.previous
