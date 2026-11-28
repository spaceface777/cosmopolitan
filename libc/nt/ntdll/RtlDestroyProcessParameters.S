#include "libc/nt/ntdllimport.h"
.ntimp	RtlDestroyProcessParameters,RtlDestroyProcessParameters

	.text.windows
	.ftrace1
RtlDestroyProcessParameters:
	.ftrace2
#ifdef __x86_64__
	push	%rbp
	mov	%rsp,%rbp
	mov	%rdi,%rcx
	sub	$32,%rsp
	call	*__imp_RtlDestroyProcessParameters(%rip)
	leave
	ret
#elif defined(__aarch64__)
	ldr	x16,=__imp_RtlDestroyProcessParameters
	ldr	x16,[x16]
	br	x16
#endif
	.endfn	RtlDestroyProcessParameters,globl
	.previous
