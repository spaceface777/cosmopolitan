#include "libc/nt/ntdllimport.h"
.ntimp	NtFlushKey,NtFlushKey

	.text.windows
	.ftrace1
NtFlushKey:
	.ftrace2
#ifdef __x86_64__
	push	%rbp
	mov	%rsp,%rbp
	mov	%rdi,%rcx
	sub	$32,%rsp
	call	*__imp_NtFlushKey(%rip)
	leave
	ret
#elif defined(__aarch64__)
	ldr	x16,=__imp_NtFlushKey
	ldr	x16,[x16]
	br	x16
#endif
	.endfn	NtFlushKey,globl
	.previous
