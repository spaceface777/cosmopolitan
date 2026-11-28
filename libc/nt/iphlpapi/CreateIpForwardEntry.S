#include "libc/nt/codegen.h"
.imp	iphlpapi,__imp_CreateIpForwardEntry,CreateIpForwardEntry

	.text.windows
	.ftrace1
CreateIpForwardEntry:
	.ftrace2
#ifdef __x86_64__
	push	%rbp
	mov	%rsp,%rbp
	mov	%rdi,%rcx
	sub	$32,%rsp
	call	*__imp_CreateIpForwardEntry(%rip)
	leave
	ret
#elif defined(__aarch64__)
	ldr	x16,=__imp_CreateIpForwardEntry
	ldr	x16,[x16]
	br	x16
#endif
	.endfn	CreateIpForwardEntry,globl
	.previous
