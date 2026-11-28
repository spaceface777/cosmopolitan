#include "libc/nt/codegen.h"
.imp	ws2_32,__imp_FreeAddrInfoW,FreeAddrInfoW

	.text.windows
	.ftrace1
FreeAddrInfo:
	.ftrace2
#ifdef __x86_64__
	push	%rbp
	mov	%rsp,%rbp
	mov	%rdi,%rcx
	sub	$32,%rsp
	call	*__imp_FreeAddrInfoW(%rip)
	leave
	ret
#elif defined(__aarch64__)
	ldr	x16,=__imp_FreeAddrInfoW
	ldr	x16,[x16]
	br	x16
#endif
	.endfn	FreeAddrInfo,globl
	.previous
