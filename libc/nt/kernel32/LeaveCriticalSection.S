#include "libc/nt/codegen.h"
.imp	kernel32,__imp_LeaveCriticalSection,LeaveCriticalSection

	.text.windows
	.ftrace1
LeaveCriticalSection:
	.ftrace2
#ifdef __x86_64__
	push	%rbp
	mov	%rsp,%rbp
	mov	%rdi,%rcx
	sub	$32,%rsp
	call	*__imp_LeaveCriticalSection(%rip)
	leave
	ret
#elif defined(__aarch64__)
	ldr	x16,=__imp_LeaveCriticalSection
	ldr	x16,[x16]
	br	x16
#endif
	.endfn	LeaveCriticalSection,globl
	.previous
