#ifndef COSMOPOLITAN_LIBC_ELF_COSMOABI_H_
#define COSMOPOLITAN_LIBC_ELF_COSMOABI_H_

/*
 * Cosmopolitan's object ABI: what the code of the compilers and of this
 * libc agree on, beyond the psABI (how code finds the thread pointer, the
 * registers that it may not use, ...), with a version for each
 * architecture, which a change of it bumps, with no compatibility.
 *
 * A cosmo toolchain says which one it has: its compilers predefine
 * __COSMO_ABI__ (libc/elf/cosmoabi.c fails the libc's build with another),
 * and its assemblers put a note of it in each object, in a section
 * .note.cosmo.abi (SHT_NOTE, SHF_EXCLUDE: it stays through ld -r and leaves
 * a program): name "Cosmo", type NT_COSMO_ABI, its 4-byte version. Its
 * linkers refuse an object without it (ld.bfd for a cosmo target, lld with
 * -z cosmo-abi, as the cosmo clang passes it), and clang's bitcode has the
 * module flag "cosmo-abi" in its place. Objects that the build writes
 * itself (zipobj, tool/build/lib/elfwriter.c) carry it too.
 */
#define COSMO_ABI_X86_64  1
#define COSMO_ABI_AARCH64 1

#define NT_COSMO_ABI 1

#endif /* COSMOPOLITAN_LIBC_ELF_COSMOABI_H_ */
