#include "libc/nt/codegen.h"
.imp	iphlpapi,__imp_FlushIpNetTable,FlushIpNetTable

	.text.windows
	.ftrace1
FlushIpNetTable:
	.ftrace2
#ifdef __x86_64__
	push	%rbp
	mov	%rsp,%rbp
	mov	%rdi,%rcx
	sub	$32,%rsp
	call	*__imp_FlushIpNetTable(%rip)
	leave
	ret
#elif defined(__aarch64__)
	ldr	x16,=__imp_FlushIpNetTable
	ldr	x16,[x16]
	br	x16
#endif
	.endfn	FlushIpNetTable,globl
	.previous
