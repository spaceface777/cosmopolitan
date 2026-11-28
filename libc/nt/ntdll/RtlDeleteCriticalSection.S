#include "libc/nt/ntdllimport.h"
.ntimp	RtlDeleteCriticalSection,RtlDeleteCriticalSection

	.text.windows
	.ftrace1
RtlDeleteCriticalSection:
	.ftrace2
#ifdef __x86_64__
	push	%rbp
	mov	%rsp,%rbp
	mov	%rdi,%rcx
	sub	$32,%rsp
	call	*__imp_RtlDeleteCriticalSection(%rip)
	leave
	ret
#elif defined(__aarch64__)
	ldr	x16,=__imp_RtlDeleteCriticalSection
	ldr	x16,[x16]
	br	x16
#endif
	.endfn	RtlDeleteCriticalSection,globl
	.previous
