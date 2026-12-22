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

#ifdef __x86_64__
//	Applies the IRELATIVE relocations of a static link: each ifunc's
//	PLT slot gets the address that its resolver returns. The linker
//	keeps them between __rela_iplt_start and __rela_iplt_end (ape.lds).
//	This runs once the CPU is known (kCpuids, .init.201), which is what
//	the resolvers of __target_clones__ ask, and before any code that
//	might call an ifunc.
//
//	@note	rdi and rsi belong to _init
	.weak	__rela_iplt_start,__rela_iplt_end  // the linker's, or none
	.init.start 202,_init_irelative
	push	%rdi
	push	%rsi
	push	%rbx
	push	%rbx
	lea	__rela_iplt_start(%rip),%rbx
1:	lea	__rela_iplt_end(%rip),%rax
	cmp	%rax,%rbx
	jae	3f
	cmpl	$37,8(%rbx)		// R_X86_64_IRELATIVE
	jne	2f
	call	*16(%rbx)		// r_addend: the resolver
	mov	(%rbx),%rdx		// r_offset: the slot
	mov	%rax,(%rdx)
2:	add	$24,%rbx		// sizeof(Elf64_Rela)
	jmp	1b
3:	pop	%rbx
	pop	%rbx
	pop	%rsi
	pop	%rdi
	.init.end 202,_init_irelative
#endif /* __x86_64__ */
