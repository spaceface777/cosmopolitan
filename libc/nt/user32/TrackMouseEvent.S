#include "libc/nt/codegen.h"
.imp	user32,__imp_TrackMouseEvent,TrackMouseEvent

	.text.windows
	.ftrace1
TrackMouseEvent:
	.ftrace2
#ifdef __x86_64__
	push	%rbp
	mov	%rsp,%rbp
	mov	%rdi,%rcx
	sub	$32,%rsp
	call	*__imp_TrackMouseEvent(%rip)
	leave
	ret
#elif defined(__aarch64__)
	ldr	x16,=__imp_TrackMouseEvent
	ldr	x16,[x16]
	br	x16
#endif
	.endfn	TrackMouseEvent,globl
	.previous
