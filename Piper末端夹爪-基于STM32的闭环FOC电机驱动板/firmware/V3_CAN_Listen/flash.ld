ENTRY(Reset_Handler)
MEMORY {
    FLASH (rx) : ORIGIN = 0x08000000, LENGTH = 128K
}
SECTIONS {
    .vectors : { KEEP(*(.vectors)) } > FLASH
    .text : { *(.text .text.*) *(.rodata .rodata.*) } > FLASH
    .ARM.exidx : { *(.ARM.exidx*) } > FLASH
    .data : { *(.data .data.*) } > FLASH
    .bss : { *(.bss .bss.*) *(COMMON) } > FLASH
}
ASSERT(SIZEOF(.data) == 0 && SIZEOF(.bss) == 0, "Reset_Handler does not initialize RAM")
