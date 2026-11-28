ENTRY(Reset_Handler)
MEMORY {
    FLASH (rx) : ORIGIN = 0x08000000, LENGTH = 8K
    RAM (rwx) : ORIGIN = 0x20000000, LENGTH = 1K
}
_estack = ORIGIN(RAM) + LENGTH(RAM);
SECTIONS {
    .isr_vector : { KEEP(*(.isr_vector)) } > FLASH
    .text : {
        *(.text*) *(.rodata*) KEEP(*(.version)) . = ALIGN(4);
    } > FLASH
    .ARM.exidx : { *(.ARM.exidx*) } > FLASH
    .boot_status ORIGIN(RAM) (NOLOAD) : { KEEP(*(.boot_status)) } > RAM
    .pump_status ORIGIN(RAM) + 32 (NOLOAD) : { KEEP(*(.pump_status)) } > RAM
    .data : { *(.data*) } > RAM AT > FLASH
    .bss (NOLOAD) : { *(.bss*) *(COMMON) } > RAM
    ASSERT(SIZEOF(.boot_status) == 32, "Boot status must be exactly 32 bytes")
    ASSERT(SIZEOF(.pump_status) == 64, "Pump status must be exactly 64 bytes")
    ASSERT(SIZEOF(.data) == 0, "Minimal boot cannot depend on initialized RAM")
    ASSERT(SIZEOF(.bss) == 0, "All diagnostic RAM must be initialized explicitly")
    /DISCARD/ : { *(.comment) *(.note*) }
}
