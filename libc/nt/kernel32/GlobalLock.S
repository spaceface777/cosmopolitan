#include "libc/nt/codegen.h"
.imp	kernel32,__imp_GlobalLock,GlobalLock

	.text.windows
	.ftrace1
GlobalLock:
	.ftrace2
#ifdef __x86_64__
	push	%rbp
	mov	%rsp,%rbp
	mov	%rdi,%rcx
	sub	$32,%rsp
	call	*__imp_GlobalLock(%rip)
	leave
	ret
#elif defined(__aarch64__)
	ldr	x16,=__imp_GlobalLock
	ldr	x16,[x16]
	br	x16
#endif
	.endfn	GlobalLock,globl
	.previous
