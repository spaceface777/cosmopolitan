#include "libc/nt/ntdllimport.h"
.ntimp	RtlNtStatusToDosError,RtlNtStatusToDosError

	.text.windows
	.ftrace1
RtlNtStatusToDosError:
	.ftrace2
#ifdef __x86_64__
	push	%rbp
	mov	%rsp,%rbp
	mov	%rdi,%rcx
	sub	$32,%rsp
	call	*__imp_RtlNtStatusToDosError(%rip)
	leave
	ret
#elif defined(__aarch64__)
	ldr	x16,=__imp_RtlNtStatusToDosError
	ldr	x16,[x16]
	br	x16
#endif
	.endfn	RtlNtStatusToDosError,globl
	.previous
