#include "libc/nt/codegen.h"
.imp	user32,__imp_GetShellWindow,GetShellWindow

	.text.windows
	.ftrace1
GetShellWindow:
	.ftrace2
#ifdef __x86_64__
	push	%rbp
	mov	%rsp,%rbp
	sub	$32,%rsp
	call	*__imp_GetShellWindow(%rip)
	leave
	ret
#elif defined(__aarch64__)
	ldr	x16,=__imp_GetShellWindow
	ldr	x16,[x16]
	br	x16
#endif
	.endfn	GetShellWindow,globl
	.previous
