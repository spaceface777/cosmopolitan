#include "libc/nt/codegen.h"
.imp	advapi32,__imp_RegSetKeySecurity,RegSetKeySecurity

	.text.windows
	.ftrace1
RegSetKeySecurity:
	.ftrace2
#ifdef __x86_64__
	push	%rbp
	mov	%rsp,%rbp
	mov	__imp_RegSetKeySecurity(%rip),%rax
	jmp	__sysv2nt
#elif defined(__aarch64__)
	ldr	x16,=__imp_RegSetKeySecurity
	ldr	x16,[x16]
	br	x16
#endif
	.endfn	RegSetKeySecurity,globl
	.previous
