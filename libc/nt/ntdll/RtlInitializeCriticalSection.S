#include "libc/nt/ntdllimport.h"
.ntimp	RtlInitializeCriticalSection,RtlInitializeCriticalSection

	.text.windows
	.ftrace1
RtlInitializeCriticalSection:
	.ftrace2
#ifdef __x86_64__
	push	%rbp
	mov	%rsp,%rbp
	mov	%rdi,%rcx
	sub	$32,%rsp
	call	*__imp_RtlInitializeCriticalSection(%rip)
	leave
	ret
#elif defined(__aarch64__)
	ldr	x16,=__imp_RtlInitializeCriticalSection
	ldr	x16,[x16]
	br	x16
#endif
	.endfn	RtlInitializeCriticalSection,globl
	.previous
