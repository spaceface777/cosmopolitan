#include "libc/nt/codegen.h"
.imp	kernel32,__imp_VirtualFreeEx,VirtualFreeEx

	.text.windows
	.ftrace1
VirtualFreeEx:
	.ftrace2
#ifdef __x86_64__
	push	%rbp
	mov	%rsp,%rbp
	mov	__imp_VirtualFreeEx(%rip),%rax
	jmp	__sysv2nt
#elif defined(__aarch64__)
	ldr	x16,=__imp_VirtualFreeEx
	ldr	x16,[x16]
	br	x16
#endif
	.endfn	VirtualFreeEx,globl
	.previous
