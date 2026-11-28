#include "libc/nt/codegen.h"
.imp	kernel32,__imp_InitializeSRWLock,InitializeSRWLock

	.text.windows
	.ftrace1
InitializeSRWLock:
	.ftrace2
#ifdef __x86_64__
	push	%rbp
	mov	%rsp,%rbp
	mov	%rdi,%rcx
	sub	$32,%rsp
	call	*__imp_InitializeSRWLock(%rip)
	leave
	ret
#elif defined(__aarch64__)
	ldr	x16,=__imp_InitializeSRWLock
	ldr	x16,[x16]
	br	x16
#endif
	.endfn	InitializeSRWLock,globl
	.previous
