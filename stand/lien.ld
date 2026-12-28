/* le chargeur se place a 16 Mo : les noyaux, eux, vont a 1 Mo */
ENTRY(_start)
SECTIONS {
    . = 16M;
    .text : { KEEP(*(.multiboot)) *(.text*) }
    .rodata : { *(.rodata*) }
    .data : { *(.data*) }
    .bss : { *(COMMON) *(.bss*) }
}
