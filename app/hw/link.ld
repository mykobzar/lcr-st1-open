/* LCR-ST1. 0x08000000..0x08005FFF FNIRSI bootloader (never written), application from 0x08006000.
 * With EOPB0 = 0xFE (set by the bootloader) the SRAM is 224 KB and the zero-wait flash is the first 128 KB.
 * Everything that runs or is read while a flash sector is erased must be below 0x08020000 (errata ES0002 1.12.2),
 * so code and small constants go to FLASH_ZW and bulky assets (fonts, pictures) to FLASH_NZW. */
ENTRY(Reset_Handler)
MEMORY
{
    FLASH_ZW  (rx) : ORIGIN = 0x08006000, LENGTH = 0x08020000 - 0x08006000    /* 104 KB */
    FLASH_NZW (r)  : ORIGIN = 0x08020000, LENGTH = 0x08060000 - 0x08020000    /* 256 KB, up to the FAT disk of the factory firmware */
    RAM (rwx)      : ORIGIN = 0x20000000, LENGTH = 224K
}
_estack = 0x20037FF0;                 /* the bootloader starts the app only if (SP & 0xFFFFF) < 0x38000 */
_stack_min = 4K;
SECTIONS
{
    /* first, so that the font data is taken here and not by .text */
    .assets : ALIGN(4) { *fonts*/*.o(.rodata .rodata.*) KEEP(*(.assets .assets.*)) . = ALIGN(4); } > FLASH_NZW
    .text : {
        KEEP(*(.vectors))
        *(.text .text.* .rodata .rodata.*)
        . = ALIGN(4);
    } > FLASH_ZW
    .ARM.exidx : { *(.ARM.exidx* .gnu.linkonce.armexidx.*) } > FLASH_ZW
    .data : ALIGN(4) { _sdata = .; *(.ramfunc .ramfunc.*) *(.data .data.*) . = ALIGN(4); _edata = .; } > RAM AT > FLASH_ZW
    _sidata = LOADADDR(.data);
    .bss (NOLOAD) : ALIGN(4) { _sbss = .; *(.bss .bss.* COMMON) . = ALIGN(4); _ebss = .; } > RAM
    .noinit (NOLOAD) : ALIGN(4) { *(.noinit .noinit.*) } > RAM
    ASSERT(. + _stack_min <= _estack, "not enough room for the stack")
    /DISCARD/ : { *(.init .fini .init_array* .fini_array* .preinit_array* .comment) }
}
