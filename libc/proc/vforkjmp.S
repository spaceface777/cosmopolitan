/*-*- mode:unix-assembly; indent-tabs-mode:t; tab-width:8; coding:utf-8     -*-│
│ vi: set noet ft=asm ts=8 sw=8 fenc=utf-8                                 :vi │
╞══════════════════════════════════════════════════════════════════════════════╡
│ Copyright 2025 Justine Alexandra Roberts Tunney                              │
│                                                                              │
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

//	Returns from vfork() on Windows (see vfork.S).
//
//	@param	jb has the registers vfork() saved
//	@param	rc is what vfork() returns
sys_vfork_nt_longjmp:
#ifdef __x86_64__
	beg
	mov	%esi,%eax
	mov	(%rdi),%rsp
	mov	8(%rdi),%rbx
	mov	16(%rdi),%rbp
	mov	24(%rdi),%r12
	mov	32(%rdi),%r13
	mov	40(%rdi),%r14
	mov	48(%rdi),%r15
	jmp	*56(%rdi)
	end
#elif defined(__aarch64__)
//	jb is { sp, x19-x27, x29, x30, d8-d15 }
	ldp	x2,x19,[x0]
	ldp	x20,x21,[x0,16]
	ldp	x22,x23,[x0,32]
	ldp	x24,x25,[x0,48]
	ldp	x26,x27,[x0,64]
	ldp	x29,x30,[x0,80]
	ldp	d8,d9,[x0,96]
	ldp	d10,d11,[x0,112]
	ldp	d12,d13,[x0,128]
	ldp	d14,d15,[x0,144]
	mov	sp,x2
	mov	w0,w1
	ret
#endif
	.endfn	sys_vfork_nt_longjmp,globl
