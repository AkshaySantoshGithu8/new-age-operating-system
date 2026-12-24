ENTRY(start)
SECTIONS {
    . = 0x10000;
    .text : { *(.entry) *(.text*) }
    .rodata : { *(.rodata*) }
    . = ALIGN(4096);
    .data : { *(.data*) }
    .bss : { bss_start = .; *(.bss*) *(COMMON) bss_end = .; }
    ASSERT(. < 0x80000, "Kernel overlaps stack")
    /DISCARD/ : { *(.eh_frame*) *(.comment*) *(.note*) }
}
