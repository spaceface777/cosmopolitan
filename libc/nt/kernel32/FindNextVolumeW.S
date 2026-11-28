#include "libc/nt/codegen.h"
.imp	kernel32,__imp_FindNextVolumeW,FindNextVolumeW

	.text.windows
	.ftrace1
FindNextVolume:
	.ftrace2
#ifdef __x86_64__
	push	%rbp
	mov	%rsp,%rbp
	mov	__imp_FindNextVolumeW(%rip),%rax
	jmp	__sysv2nt
#elif defined(__aarch64__)
	ldr	x16,=__imp_FindNextVolumeW
	ldr	x16,[x16]
	br	x16
#endif
	.endfn	FindNextVolume,globl
	.previous
