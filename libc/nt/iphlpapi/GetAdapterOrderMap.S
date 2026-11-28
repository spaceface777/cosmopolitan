#include "libc/nt/codegen.h"
.imp	iphlpapi,__imp_GetAdapterOrderMap,GetAdapterOrderMap

	.text.windows
	.ftrace1
GetAdapterOrderMap:
	.ftrace2
#ifdef __x86_64__
	push	%rbp
	mov	%rsp,%rbp
	sub	$32,%rsp
	call	*__imp_GetAdapterOrderMap(%rip)
	leave
	ret
#elif defined(__aarch64__)
	ldr	x16,=__imp_GetAdapterOrderMap
	ldr	x16,[x16]
	br	x16
#endif
	.endfn	GetAdapterOrderMap,globl
	.previous
