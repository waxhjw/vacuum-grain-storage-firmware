ENTRY(reset_handler)
MEMORY {
    FLASH (rx) : ORIGIN = 0x08000000, LENGTH = 16K
    RAM (rwx) : ORIGIN = 0x20000000, LENGTH = 2K
}

c1_stack_top = ORIGIN(RAM) + LENGTH(RAM);
SECTIONS {
    .vectors : { KEEP(*(.vectors)) } > FLASH
    .text : {
        *(.text*) *(.rodata*)
        . = ALIGN(4);
    } > FLASH
    .ARM.exidx : { *(.ARM.exidx*) } > FLASH
    .data : ALIGN(4) {
        c1_data_start = .; *(.data*) . = ALIGN(4); c1_data_end = .;
    } > RAM AT > FLASH
    c1_data_load = LOADADDR(.data);
    .bss (NOLOAD) : ALIGN(4) {
        c1_bss_start = .;
        KEEP(*(.diag))
        *(.bss*) *(COMMON)
        . = ALIGN(4); c1_bss_end = .;
    } > RAM
    ASSERT(c1_stack_top - c1_bss_end >= 512, "Expected at least a 512 byte stack")
    /DISCARD/ : { *(.comment) *(.note*) }
}
