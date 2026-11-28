#include "libc/nt/ntdllimport.h"
.ntimp	RtlCreateProcessParameters,RtlCreateProcessParameters

	.text.windows
	.ftrace1
RtlCreateProcessParameters:
	.ftrace2
#ifdef __x86_64__
	push	%rbp
	mov	%rsp,%rbp
	mov	__imp_RtlCreateProcessParameters(%rip),%rax
	jmp	__sysv2nt10
#elif defined(__aarch64__)
	ldr	x16,=__imp_RtlCreateProcessParameters
	ldr	x16,[x16]
	br	x16
#endif
	.endfn	RtlCreateProcessParameters,globl
	.previous
