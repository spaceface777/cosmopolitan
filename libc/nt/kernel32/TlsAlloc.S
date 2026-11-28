#include "libc/nt/codegen.h"
.imp	kernel32,__imp_TlsAlloc,TlsAlloc

	.text.windows
	.ftrace1
TlsAlloc:
	.ftrace2
#ifdef __x86_64__
	push	%rbp
	mov	%rsp,%rbp
	sub	$32,%rsp
	call	*__imp_TlsAlloc(%rip)
	leave
	ret
#elif defined(__aarch64__)
	ldr	x16,=__imp_TlsAlloc
	ldr	x16,[x16]
	br	x16
#endif
	.endfn	TlsAlloc,globl
	.previous
