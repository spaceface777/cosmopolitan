#include "libc/nt/codegen.h"
.imp	user32,__imp_CreateWindowExW,CreateWindowExW

	.text.windows
	.ftrace1
CreateWindowEx:
	.ftrace2
#ifdef __x86_64__
	push	%rbp
	mov	%rsp,%rbp
	mov	__imp_CreateWindowExW(%rip),%rax
	jmp	__sysv2nt12
#elif defined(__aarch64__)
	ldr	x16,=__imp_CreateWindowExW
	ldr	x16,[x16]
	br	x16
#endif
	.endfn	CreateWindowEx,globl
	.previous
