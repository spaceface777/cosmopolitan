#include "libc/nt/ntdllimport.h"
.ntimp	NtQueryDirectoryFile,NtQueryDirectoryFile

	.text.windows
	.ftrace1
NtQueryDirectoryFile:
	.ftrace2
#ifdef __x86_64__
	push	%rbp
	mov	%rsp,%rbp
	mov	__imp_NtQueryDirectoryFile(%rip),%rax
	jmp	__sysv2nt12
#elif defined(__aarch64__)
	ldr	x16,=__imp_NtQueryDirectoryFile
	ldr	x16,[x16]
	br	x16
#endif
	.endfn	NtQueryDirectoryFile,globl
	.previous
