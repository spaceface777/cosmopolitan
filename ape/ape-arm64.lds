/*-*- mode: ld-script; indent-tabs-mode: nil; tab-width: 2; coding: utf-8   -*-│
│ vi: set et sts=2 sw=2 fenc=utf-8                                         :vi │
╚─────────────────────────────────────────────────────────────────────────────*/

/* Links the APE loader for Windows on ARM64 (ape-arm64-pe.S, ape-arm64.c)
   into the layout of its PE image: the headers at the image base, then
   .text, .rdata and .data, each on a 4096-byte boundary in memory and in
   the file, so that RVAs are file offsets. objcopy -O binary makes the
   PE; .bss is part of .data in memory only. */

OUTPUT_FORMAT("elf64-littleaarch64")
OUTPUT_ARCH(aarch64)
ENTRY(mainCRTStartup)

SECTIONS {
  . = 0x400000;  /* IMAGE_BASE in ape-arm64-pe.S */
  .head : { KEEP(*(.head)) }

  . = ALIGN(4096);
  __text_start = .;
  .text : { *(.text .text.*) }
  __text_end = .;
  . = ALIGN(4096);
  /* .rdata and .data are padded, so that the file holds all of the raw
     data that the section table says it does */
  __rdata_start = .;
  .rdata : { *(.rodata .rodata.* .rdata .rdata.*) . = ALIGN(4096); }
  __rdata_end = .;
  . = ALIGN(4096);
  __data_start = .;
  .data : { *(.data .data.*) . = ALIGN(4096); }
  __data_end = .;
  .bss : { *(.bss .bss.* COMMON) }
  __bss_end = .;
  __image_end = ALIGN(4096);

  /DISCARD/ : {
    *(.comment .note .note.* .eh_frame .eh_frame_hdr .interp .dynamic
      .dynsym .dynstr .hash .gnu.hash .rela.* .got .got.plt .igot.*)
  }
}

__text_vsize = __text_end - __text_start;
__rdata_vsize = __rdata_end - __rdata_start;
__data_vsize = __bss_end - __data_start;
__text_rawsize = ALIGN(__text_vsize, 4096);
__rdata_rawsize = ALIGN(__rdata_vsize, 4096);
__data_rawsize = ALIGN(__data_end - __data_start, 4096);
__data_rawptr = __data_rawsize ? __data_start - 0x400000 : 0;
__idata_rawsize = __rdata_rawsize + __data_rawsize;

/* the image must need no base relocations (see ape-arm64-pe.S) */
ASSERT(SIZEOF(.head) <= 4096, "pe headers too big")
