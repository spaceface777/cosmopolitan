#include "libc/nt/codegen.h"
.imp	comdlg32,__imp_ReplaceTextW,ReplaceTextW

	.text.windows
	.ftrace1
ReplaceText:
	.ftrace2
#ifdef __x86_64__
	push	%rbp
	mov	%rsp,%rbp
	mov	%rdi,%rcx
	sub	$32,%rsp
	call	*__imp_ReplaceTextW(%rip)
	leave
	ret
#elif defined(__aarch64__)
	ldr	x16,=__imp_ReplaceTextW
	ldr	x16,[x16]
	br	x16
#endif
	.endfn	ReplaceText,globl
	.previous
