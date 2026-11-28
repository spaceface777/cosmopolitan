#include "libc/nt/ntdllimport.h"
.ntimp	RtlTryEnterCriticalSection,RtlTryEnterCriticalSection

	.text.windows
	.ftrace1
RtlTryEnterCriticalSection:
	.ftrace2
#ifdef __x86_64__
	push	%rbp
	mov	%rsp,%rbp
	mov	%rdi,%rcx
	sub	$32,%rsp
	call	*__imp_RtlTryEnterCriticalSection(%rip)
	leave
	ret
#elif defined(__aarch64__)
	ldr	x16,=__imp_RtlTryEnterCriticalSection
	ldr	x16,[x16]
	br	x16
#endif
	.endfn	RtlTryEnterCriticalSection,globl
	.previous
