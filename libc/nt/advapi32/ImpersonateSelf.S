#include "libc/nt/codegen.h"
.imp	advapi32,__imp_ImpersonateSelf,ImpersonateSelf

	.text.windows
	.ftrace1
ImpersonateSelf:
	.ftrace2
#ifdef __x86_64__
	push	%rbp
	mov	%rsp,%rbp
	mov	%rdi,%rcx
	sub	$32,%rsp
	call	*__imp_ImpersonateSelf(%rip)
	leave
	ret
#elif defined(__aarch64__)
	ldr	x16,=__imp_ImpersonateSelf
	ldr	x16,[x16]
	br	x16
#endif
	.endfn	ImpersonateSelf,globl
	.previous
