#include "libc/nt/codegen.h"
.imp	advapi32,__imp_RegQueryValueW,RegQueryValueW

	.text.windows
	.ftrace1
RegQueryValue:
	.ftrace2
#ifdef __x86_64__
	push	%rbp
	mov	%rsp,%rbp
	mov	__imp_RegQueryValueW(%rip),%rax
	jmp	__sysv2nt
#elif defined(__aarch64__)
	ldr	x16,=__imp_RegQueryValueW
	ldr	x16,[x16]
	br	x16
#endif
	.endfn	RegQueryValue,globl
	.previous
