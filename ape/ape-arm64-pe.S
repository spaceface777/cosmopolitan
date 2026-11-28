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

//	PE headers and imports of the APE loader for Windows on ARM64.
//
//	The loader (ape-arm64.c) is a native ARM64 PE that gcc builds as an
//	ELF: ape-arm64.lds puts these headers at the start of the image and
//	each section on a 4096-byte boundary in the file and in memory, so
//	that RVAs are file offsets, and objcopy -O binary makes the PE.
//
//	ape-arm64.lds defines the __*_start, __*_vsize (in memory) and
//	__*_rawsize (in the file) symbols of the sections.
//
//	The image has no base relocations: the code only uses pc-relative
//	addresses, and the header only holds RVAs. Windows on ARM64 wants a
//	DYNAMIC_BASE image, and it may load one without relocations anywhere.
//
//	Every import gets a slot __imp_NAME in the import address table that
//	Windows fills in, and a thunk NAME that jumps through it, so the C
//	code calls Windows functions like any other function.

//	We link at IMAGE_BASE, below 4 GiB, so that gas can fit RVA() into
//	32-bit fields. The PE says it wants PE_BASE: Windows on ARM64 won't
//	run an image whose ImageBase is below 4 GiB. Neither matters to the
//	code, which doesn't depend on where it's loaded.
#define IMAGE_BASE 0x400000     // must match ape-arm64.lds
#define PE_BASE    0x140000000  // what link.exe uses
#define RVA(x) ((x) - IMAGE_BASE)

//	Functions we import, by dll.
#define KERNEL32						\
	AddVectoredExceptionHandler, AssignProcessToJobObject,	\
	CloseHandle, CreateFileMappingW, CreateFileW,		\
	CreateJobObjectW, CreateProcessW, ExitProcess,		\
	FlushInstructionCache, FreeEnvironmentStringsW,	\
	GetCommandLineW, GetEnvironmentStringsW,		\
	GetEnvironmentVariableW, GetExitCodeProcess,		\
	GetFileSizeEx, GetModuleFileNameW, GetModuleHandleW,	\
	GetProcAddress, GetStdHandle, IsProcessorFeaturePresent,	\
	LoadLibraryExW, MultiByteToWideChar, ReadFile,		\
	ResumeThread, SetConsoleCtrlHandler,			\
	SetEnvironmentVariableW, SetHandleInformation,		\
	SetInformationJobObject, VirtualAlloc, VirtualFree,	\
	VirtualProtect, VirtualQuery, WaitForSingleObject,	\
	WideCharToMultiByte, WriteFile
//	Placeholder memory functions, in Windows 10 1803 and newer
#define MEMORY VirtualAlloc2, MapViewOfFile3

	.section .head,"a",@progbits
//	DOS header: only the magic and the offset of the PE header matter
	.ascii	"MZ"
	.org	0x3c
	.long	RVA(pe)

//	COFF file header
pe:	.ascii	"PE\0\0"
	.short	0xaa64			// IMAGE_FILE_MACHINE_ARM64
	.short	3			// NumberOfSections
	.long	0			// TimeDateStamp
	.long	0			// PointerToSymbolTable
	.long	0			// NumberOfSymbols
	.short	opt_end - opt		// SizeOfOptionalHeader
	.short	0x22			// EXECUTABLE_IMAGE | LARGE_ADDRESS_AWARE

//	PE32+ optional header
opt:	.short	0x20b			// Magic
	.byte	14, 0			// linker version
	.long	__text_rawsize		// SizeOfCode
	.long	__idata_rawsize		// SizeOfInitializedData
	.long	0			// SizeOfUninitializedData
	.long	RVA(mainCRTStartup)	// AddressOfEntryPoint
	.long	RVA(__text_start)	// BaseOfCode
	.quad	PE_BASE			// ImageBase
	.long	4096			// SectionAlignment
	.long	4096			// FileAlignment
	.short	6, 0			// operating system version
	.short	0, 0			// image version
	.short	6, 0			// subsystem version
	.long	0			// Win32VersionValue
	.long	RVA(__image_end)	// SizeOfImage
	.long	RVA(__text_start)	// SizeOfHeaders
	.long	0			// CheckSum
	.short	3			// IMAGE_SUBSYSTEM_WINDOWS_CUI
	.short	0x8160			// DYNAMIC_BASE | HIGH_ENTROPY_VA |
					// NX_COMPAT | TERMINAL_SERVER_AWARE
	.quad	1024 * 1024		// SizeOfStackReserve
	.quad	4096			// SizeOfStackCommit
	.quad	1024 * 1024		// SizeOfHeapReserve
	.quad	4096			// SizeOfHeapCommit
	.long	0			// LoaderFlags
	.long	16			// NumberOfRvaAndSizes
	.quad	0			// export table
	.long	RVA(idt), idt_end - idt	// import table
	.fill	10, 8, 0		// resource .. bound import
	.long	RVA(iat), iat_end - iat	// import address table
	.fill	3, 8, 0			// delay import .. reserved
opt_end:

//	Section table
	.ascii	".text\0\0\0"
	.long	__text_vsize		// VirtualSize
	.long	RVA(__text_start)	// VirtualAddress
	.long	__text_rawsize		// SizeOfRawData
	.long	RVA(__text_start)	// PointerToRawData
	.long	0, 0			// relocations, line numbers
	.short	0, 0
	.long	0x60000020		// CODE | MEM_EXECUTE | MEM_READ
	.ascii	".rdata\0\0"
	.long	__rdata_vsize
	.long	RVA(__rdata_start)
	.long	__rdata_rawsize
	.long	RVA(__rdata_start)
	.long	0, 0
	.short	0, 0
	.long	0x40000040		// INITIALIZED_DATA | MEM_READ
	.ascii	".data\0\0\0"
	.long	__data_vsize		// includes .bss
	.long	RVA(__data_start)
	.long	__data_rawsize
	.long	__data_rawptr		// zero if all of .data is .bss
	.long	0, 0
	.short	0, 0
	.long	0xc0000040		// INITIALIZED_DATA | MEM_READ | MEM_WRITE

//	Hint/name entries: a hint, which we leave zero, and the name.
	.section .rdata.idata,"a",@progbits
	.macro	hintname dll:req, fns:vararg
	.irp	fn,\fns
	.balign	2
.Lhn.\fn:
	.short	0
	.asciz	"\fn"
	.endr
	.endm
	hintname kernel32, KERNEL32
	hintname memory, MEMORY

//	Import lookup tables, which Windows leaves alone.
	.macro	lookup dll:req, fns:vararg
	.balign	8
.Lilt.\dll:
	.irp	fn,\fns
	.quad	RVA(.Lhn.\fn)
	.endr
	.quad	0
	.endm
	lookup	kernel32, KERNEL32
	lookup	memory, MEMORY

//	Import directory: one entry per dll, then a zero entry.
	.balign	4
idt:	.long	RVA(.Lilt.kernel32), 0, 0, RVA(.Lname.kernel32), RVA(.Liat.kernel32)
	.long	RVA(.Lilt.memory), 0, 0, RVA(.Lname.memory), RVA(.Liat.memory)
	.long	0, 0, 0, 0, 0
idt_end:
.Lname.kernel32:
	.asciz	"kernel32.dll"
.Lname.memory:
	.asciz	"api-ms-win-core-memory-l1-1-6.dll"

//	Import address tables: Windows writes each function's address over
//	the RVA of its name. They're read-only data like with link.exe: the
//	IAT data directory has Windows make them writable while it binds,
//	and our .data needs no room in the file, which keeps the loader in
//	the 16 KiB before an APE's first segment (see apelink).
	.macro	address dll:req, fns:vararg
	.balign	8
.Liat.\dll:
	.irp	fn,\fns
	.globl	__imp_\fn
__imp_\fn:
	.quad	RVA(.Lhn.\fn)
	.endr
	.quad	0
	.endm
	.balign	8
iat:	address	kernel32, KERNEL32
	address	memory, MEMORY
iat_end:

//	Thunks
	.text
	.macro	thunks fns:vararg
	.irp	fn,\fns
	.globl	\fn
	.type	\fn,@function
\fn:	adrp	x16,__imp_\fn
	ldr	x16,[x16,#:lo12:__imp_\fn]
	br	x16
	.size	\fn,.-\fn
	.endr
	.endm
	thunks	KERNEL32
	thunks	MEMORY
