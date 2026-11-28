#include "libc/nt/codegen.h"
.imp	kernel32,__imp_FreeLibrary,FreeLibrary

	.text.windows
	.ftrace1
FreeLibrary:
	.ftrace2
#ifdef __x86_64__
	push	%rbp
	mov	%rsp,%rbp
	mov	%rdi,%rcx
	sub	$32,%rsp
	call	*__imp_FreeLibrary(%rip)
	leave
	ret
#elif defined(__aarch64__)
	ldr	x16,=__imp_FreeLibrary
	ldr	x16,[x16]
	br	x16
#endif
	.endfn	FreeLibrary,globl
	.previous
