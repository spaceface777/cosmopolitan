#include "libc/nt/codegen.h"
.imp	kernel32,__imp_SystemTimeToFileTime,SystemTimeToFileTime

	.text.windows
	.ftrace1
SystemTimeToFileTime:
	.ftrace2
#ifdef __x86_64__
	push	%rbp
	mov	%rsp,%rbp
	mov	__imp_SystemTimeToFileTime(%rip),%rax
	jmp	__sysv2nt
#elif defined(__aarch64__)
	ldr	x16,=__imp_SystemTimeToFileTime
	ldr	x16,[x16]
	br	x16
#endif
	.endfn	SystemTimeToFileTime,globl
	.previous
