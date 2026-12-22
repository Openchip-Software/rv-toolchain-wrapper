/* Bare-metal layout for the Sail model: RAM starts at 0x80000000. */
OUTPUT_ARCH(riscv)
ENTRY(_start)

SECTIONS
{
  . = 0x80000000;
  .text : { *(.text.init) *(.text .text.*) }
  .rodata : { *(.rodata .rodata.* .srodata .srodata.*) }

  /* HTIF mailboxes: the simulator finds them by the symbol names. */
  . = ALIGN(64);
  .tohost : { *(.tohost) }

  .data : { *(.data .data.*) }
  .sdata : {
    __global_pointer$ = . + 0x800;
    *(.sdata .sdata.*)
  }
  .bss (NOLOAD) : {
    . = ALIGN(8);
    __bss_start = .;
    *(.sbss .sbss.* .bss .bss.* COMMON)
    . = ALIGN(8);
    __bss_end = .;
  }

  . = ALIGN(16);
  . += 0x100000;                       /* 1 MiB stack */
  __stack_top = .;

  /DISCARD/ : { *(.eh_frame .eh_frame_hdr .note.* .comment) }
}
