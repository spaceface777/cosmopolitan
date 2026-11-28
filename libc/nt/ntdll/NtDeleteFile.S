#include "libc/nt/ntdllimport.h"
.ntimp	NtDeleteFile,NtDeleteFile

	.text.windows
	.ftrace1
NtDeleteFile:
	.ftrace2
#ifdef __x86_64__
	push	%rbp
	mov	%rsp,%rbp
	mov	%rdi,%rcx
	sub	$32,%rsp
	call	*__imp_NtDeleteFile(%rip)
	leave
	ret
#elif defined(__aarch64__)
	ldr	x16,=__imp_NtDeleteFile
	ldr	x16,[x16]
	br	x16
#endif
	.endfn	NtDeleteFile,globl
	.previous
