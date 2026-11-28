#include "libc/nt/ntdllimport.h"
.ntimp	RtlEnterCriticalSection,RtlEnterCriticalSection

	.text.windows
	.ftrace1
RtlEnterCriticalSection:
	.ftrace2
#ifdef __x86_64__
	push	%rbp
	mov	%rsp,%rbp
	mov	%rdi,%rcx
	sub	$32,%rsp
	call	*__imp_RtlEnterCriticalSection(%rip)
	leave
	ret
#elif defined(__aarch64__)
	ldr	x16,=__imp_RtlEnterCriticalSection
	ldr	x16,[x16]
	br	x16
#endif
	.endfn	RtlEnterCriticalSection,globl
	.previous
