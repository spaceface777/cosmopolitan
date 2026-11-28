#include "libc/nt/codegen.h"
.imp	advapi32,__imp_GetSecurityInfo,GetSecurityInfo

	.text.windows
	.ftrace1
GetSecurityInfo:
	.ftrace2
#ifdef __x86_64__
	push	%rbp
	mov	%rsp,%rbp
	mov	__imp_GetSecurityInfo(%rip),%rax
	jmp	__sysv2nt8
#elif defined(__aarch64__)
	ldr	x16,=__imp_GetSecurityInfo
	ldr	x16,[x16]
	br	x16
#endif
	.endfn	GetSecurityInfo,globl
	.previous
