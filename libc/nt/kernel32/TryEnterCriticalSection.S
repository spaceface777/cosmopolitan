#include "libc/nt/codegen.h"
.imp	kernel32,__imp_TryEnterCriticalSection,TryEnterCriticalSection

	.text.windows
	.ftrace1
TryEnterCriticalSection:
	.ftrace2
#ifdef __x86_64__
	push	%rbp
	mov	%rsp,%rbp
	mov	%rdi,%rcx
	sub	$32,%rsp
	call	*__imp_TryEnterCriticalSection(%rip)
	leave
	ret
#elif defined(__aarch64__)
	ldr	x16,=__imp_TryEnterCriticalSection
	ldr	x16,[x16]
	br	x16
#endif
	.endfn	TryEnterCriticalSection,globl
	.previous
