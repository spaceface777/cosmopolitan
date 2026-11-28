/*-*- mode:unix-assembly; indent-tabs-mode:t; tab-width:8; coding:utf-8     -*-│
│ vi: set noet ft=asm ts=8 sw=8 fenc=utf-8                                 :vi │
╞══════════════════════════════════════════════════════════════════════════════╡
│ Permission to use, copy, modify, and/or distribute this software for         │
│ any purpose with or without fee is hereby granted, provided that the         │
│ above copyright notice and this permission notice appear in all copies.      │
│                                                                              │
│ THE SOFTWARE IS PROVIDED "AS IS" AND THE AUTHOR DISCLAIMS ALL                │
│ WARRANTIES WITH REGARD TO THIS SOFTWARE INCLUDING ALL IMPLIED                │
│ WARRANTIES OF MERCHANTABILITY AND FITNESS. IN NO EVENT SHALL THE             │
│ AUTHOR BE LIABLE FOR ANY SPECIAL, DIRECT, INDIRECT, OR CONSEQUENTIAL         │
│ DAMAGES OR ANY DAMAGES WHATSOEVER RESULTING FROM LOSS OF USE, DATA OR        │
│ PROFITS, WHETHER IN AN ACTION OF CONTRACT, NEGLIGENCE OR OTHER               │
│ TORTIOUS ACTION, ARISING OUT OF OR IN CONNECTION WITH THE USE OR             │
│ PERFORMANCE OF THIS SOFTWARE.                                                │
╚─────────────────────────────────────────────────────────────────────────────*/
#include "libc/macros.h"
#ifdef __aarch64__

//	Resolves a Windows import on first use (AArch64).
//
//	An AArch64 program has no import table: on Windows its PE image is
//	the APE loader, which hands us its GetProcAddress and LoadLibraryExW
//	in struct WinArmLib (see __winarm). Every import slot __imp_Foo
//	starts out pointing at a stub that jumps here; we look the function
//	up, store it in the slot, and tail call it with the caller's args.
//	A function that doesn't exist resolves to __nt_missing, which fails.
//	Two threads may resolve the same import; they store the same value.
//
//	@param	x16 is the address of the import slot
//	@param	x17 points to { dll record, function name }, where the dll
//		record is { cached module handle, "name.dll" }
//	@param	x0-x7, v0-v7 and x8 are the arguments for the function
//	@note	x18 is the TEB on Windows; it's never touched
	.text.windows
	.balign	16
__nt_lazy:
	stp	x29,x30,[sp,#-368]!
	mov	x29,sp
	stp	x0,x1,[sp,#16]
	stp	x2,x3,[sp,#32]
	stp	x4,x5,[sp,#48]
	stp	x6,x7,[sp,#64]
	stp	x8,x19,[sp,#80]
	stp	x20,x21,[sp,#96]
	stp	q0,q1,[sp,#112]
	stp	q2,q3,[sp,#144]
	stp	q4,q5,[sp,#176]
	stp	q6,q7,[sp,#208]
	mov	x19,x16				// slot
	mov	x20,x17				// record
	adrp	x21,__winarm
	ldr	x21,[x21,#:lo12:__winarm]	// struct WinArmLib *
	cbz	x21,8f

//	load the dll the first time one of its imports is used
	ldr	x9,[x20]			// dll record
	ldr	x0,[x9]				// cached handle
	cbnz	x0,2f
	add	x10,x9,#8			// "name.dll"
	add	x11,sp,#240			// utf-16 copy, 64 characters
	mov	x12,#63
1:	ldrb	w13,[x10],#1
	strh	w13,[x11],#2
	cbz	w13,0f
	subs	x12,x12,#1
	b.ne	1b
	strh	wzr,[x11]
0:	add	x0,sp,#240
	mov	x1,#0
	mov	w2,#0x800			// LOAD_LIBRARY_SEARCH_SYSTEM32
	ldr	x9,[x21,#24]			// LoadLibraryExW
	blr	x9
	cbz	x0,8f
	ldr	x9,[x20]
	str	x0,[x9]

//	look up the function
2:	ldr	x1,[x20,#8]			// name
	ldr	x9,[x21,#16]			// GetProcAddress
	blr	x9
	cbnz	x0,9f
8:	adr	x0,__nt_missing
9:	str	x0,[x19]
	mov	x16,x0
	ldp	x0,x1,[sp,#16]
	ldp	x2,x3,[sp,#32]
	ldp	x4,x5,[sp,#48]
	ldp	x6,x7,[sp,#64]
	ldp	x8,x19,[sp,#80]
	ldp	x20,x21,[sp,#96]
	ldp	q0,q1,[sp,#112]
	ldp	q2,q3,[sp,#144]
	ldp	q4,q5,[sp,#176]
	ldp	q6,q7,[sp,#208]
	ldp	x29,x30,[sp],#368
	br	x16
	.endfn	__nt_lazy,globl,hidden

//	Stands in for a Windows function that this system doesn't have.
//	Fails like most of them do, returning zero (FALSE or NULL).
__nt_missing:
	mov	x0,#0
	ret
	.endfn	__nt_missing,globl,hidden

//	struct WinArmLib * from the APE loader, set by cosmo() at startup
	.bss
	.balign	8
__winarm:
	.quad	0
	.endobj	__winarm,globl
	.previous

#endif /* __aarch64__ */
