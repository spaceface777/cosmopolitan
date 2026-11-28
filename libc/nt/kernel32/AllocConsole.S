#include "libc/nt/codegen.h"
.imp	kernel32,__imp_AllocConsole,AllocConsole

	.text.windows
	.ftrace1
AllocConsole:
	.ftrace2
#ifdef __x86_64__
	push	%rbp
	mov	%rsp,%rbp
	sub	$32,%rsp
	call	*__imp_AllocConsole(%rip)
	leave
	ret
#elif defined(__aarch64__)
	ldr	x16,=__imp_AllocConsole
	ldr	x16,[x16]
	br	x16
#endif
	.endfn	AllocConsole,globl
	.previous
