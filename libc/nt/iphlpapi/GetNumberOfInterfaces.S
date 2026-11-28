#include "libc/nt/codegen.h"
.imp	iphlpapi,__imp_GetNumberOfInterfaces,GetNumberOfInterfaces

	.text.windows
	.ftrace1
GetNumberOfInterfaces:
	.ftrace2
#ifdef __x86_64__
	push	%rbp
	mov	%rsp,%rbp
	mov	%rdi,%rcx
	sub	$32,%rsp
	call	*__imp_GetNumberOfInterfaces(%rip)
	leave
	ret
#elif defined(__aarch64__)
	ldr	x16,=__imp_GetNumberOfInterfaces
	ldr	x16,[x16]
	br	x16
#endif
	.endfn	GetNumberOfInterfaces,globl
	.previous
