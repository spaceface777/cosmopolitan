#include "libc/nt/codegen.h"
.imp	kernel32,__imp_GlobalUnlock,GlobalUnlock

	.text.windows
	.ftrace1
GlobalUnlock:
	.ftrace2
#ifdef __x86_64__
	push	%rbp
	mov	%rsp,%rbp
	mov	%rdi,%rcx
	sub	$32,%rsp
	call	*__imp_GlobalUnlock(%rip)
	leave
	ret
#elif defined(__aarch64__)
	ldr	x16,=__imp_GlobalUnlock
	ldr	x16,[x16]
	br	x16
#endif
	.endfn	GlobalUnlock,globl
	.previous
