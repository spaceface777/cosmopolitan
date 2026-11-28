#include "libc/nt/codegen.h"
.imp	kernel32,__imp_FreeConsole,FreeConsole

	.text.windows
	.ftrace1
FreeConsole:
	.ftrace2
#ifdef __x86_64__
	push	%rbp
	mov	%rsp,%rbp
	sub	$32,%rsp
	call	*__imp_FreeConsole(%rip)
	leave
	ret
#elif defined(__aarch64__)
	ldr	x16,=__imp_FreeConsole
	ldr	x16,[x16]
	br	x16
#endif
	.endfn	FreeConsole,globl
	.previous
