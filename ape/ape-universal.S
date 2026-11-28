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

//	The macOS loader of x86-64 APEs: a universal Mach-O, in lipo's
//	layout, of this build's x86-64 loader (ape.macho) and the prebuilt
//	Apple Silicon one (build/bootstrap/ape-arm64.macho, from ape-m1.c).
//	XNU runs the slice for the CPU, and Rosetta the x86-64 one in a
//	process that it translates, so APEs of either CPU can share it as
//	$TMPDIR/.ape-<version>. ape.S embeds it, gzipped, in the prologue.
//
//	@see	o/$(MODE)/ape/ape.universal (objcopy -O binary of this)

#define BE32(X) .byte ((X)>>24)&255,((X)>>16)&255,((X)>>8)&255,(X)&255

	.section .data.universal,"a",@progbits
	.balign	16384			// so .balign is relative to fat
fat:	BE32(0xcafebabe)		// FAT_MAGIC
	BE32(2)				// nfat_arch
	BE32(0x01000007)		// CPU_TYPE_X86_64
	BE32(3)				// CPU_SUBTYPE_X86_64_ALL
	BE32(x86 - fat)
	BE32(x86_end - x86)
	BE32(12)
	BE32(0x0100000c)		// CPU_TYPE_ARM64
	BE32(0)				// CPU_SUBTYPE_ARM64_ALL
	BE32(arm - fat)
	BE32(arm_end - arm)
	BE32(14)			// 16 KiB pages
	.balign	4096
x86:	.incbin	APE_MACHO_X86_64
x86_end:
	.balign	16384
arm:	.incbin	APE_MACHO_ARM64
arm_end:
