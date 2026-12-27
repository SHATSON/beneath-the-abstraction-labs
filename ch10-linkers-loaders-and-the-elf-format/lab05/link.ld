/* link.ld - a complete linker script for a tiny static program. */
ENTRY(_start)
SECTIONS
{
  . = 0x400000 + SIZEOF_HEADERS;        /* where the first byte of code goes */
  .text   : { *(.text .text.*) }
  .rodata : {
      *(.rodata .rodata.*)
      banner_start = .;                 /* a symbol defined by the script... */
      KEEP(*(.banner))
      banner_end = .;                   /* ...and its end */
  }
  registry : { KEEP(*(registry)) }      /* name is a C identifier: ld adds __start_/__stop_ */
  /DISCARD/ : { *(.comment) *(.note.*) *(.eh_frame) }
}
