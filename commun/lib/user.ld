ENTRY(_start)
PHDRS { code PT_LOAD FLAGS(5); donnees PT_LOAD FLAGS(6); }
SECTIONS {
    . = 0x40000000;
    .text : { *(.text.start) *(.text*) } :code
    .rodata : { *(.rodata*) } :code
    . = ALIGN(4096);
    .data : { *(.data*) } :donnees
    .bss : { *(.bss*) *(COMMON) } :donnees
    /DISCARD/ : { *(.eh_frame) *(.note*) *(.comment) }
}
