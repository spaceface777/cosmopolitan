#include "libc/nt/codegen.h"
.imp	advapi32,__imp_AllocateAndInitializeSid,AllocateAndInitializeSid

	.text.windows
	.ftrace1
AllocateAndInitializeSid:
	.ftrace2
#ifdef __x86_64__
	push	%rbp
	mov	%rsp,%rbp
	mov	__imp_AllocateAndInitializeSid(%rip),%rax
	jmp	__sysv2nt12
#elif defined(__aarch64__)
	ldr	x16,=__imp_AllocateAndInitializeSid
	ldr	x16,[x16]
	br	x16
#endif
	.endfn	AllocateAndInitializeSid,globl
	.previous
