#include "libc/nt/codegen.h"
.imp	ws2_32,__imp_GetAddrInfoExOverlappedResult,GetAddrInfoExOverlappedResult

	.text.windows
	.ftrace1
GetAddrInfoExOverlappedResult:
	.ftrace2
#ifdef __x86_64__
	push	%rbp
	mov	%rsp,%rbp
	mov	%rdi,%rcx
	sub	$32,%rsp
	call	*__imp_GetAddrInfoExOverlappedResult(%rip)
	leave
	ret
#elif defined(__aarch64__)
	ldr	x16,=__imp_GetAddrInfoExOverlappedResult
	ldr	x16,[x16]
	br	x16
#endif
	.endfn	GetAddrInfoExOverlappedResult,globl
	.previous
