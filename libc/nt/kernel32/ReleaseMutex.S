#include "libc/nt/codegen.h"
.imp	kernel32,__imp_ReleaseMutex,ReleaseMutex

	.text.windows
	.ftrace1
ReleaseMutex:
	.ftrace2
#ifdef __x86_64__
	push	%rbp
	mov	%rsp,%rbp
	mov	%rdi,%rcx
	sub	$32,%rsp
	call	*__imp_ReleaseMutex(%rip)
	leave
	ret
#elif defined(__aarch64__)
	ldr	x16,=__imp_ReleaseMutex
	ldr	x16,[x16]
	br	x16
#endif
	.endfn	ReleaseMutex,globl
	.previous
