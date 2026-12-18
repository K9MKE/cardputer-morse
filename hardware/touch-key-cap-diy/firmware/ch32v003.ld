/* CH32V003F4/A4/J4: 16 KB flash, 2 KB RAM. The last 64-byte flash page
   holds the saved settings, so code may not use it. */
MEMORY
{
    FLASH (rx)  : ORIGIN = 0x00000000, LENGTH = 16K - 64
    CFG   (r)   : ORIGIN = 0x00003FC0, LENGTH = 64
    RAM   (rwx) : ORIGIN = 0x20000000, LENGTH = 2K
}

ENTRY(_start)

SECTIONS
{
    .init : { KEEP(*(.init)) } > FLASH
    .text : ALIGN(4)
    {
        *(.text .text.*)
        *(.rodata .rodata.*)
        . = ALIGN(4);
    } > FLASH

    .data : ALIGN(4)
    {
        _data_lma = LOADADDR(.data);
        _data_vma = .;
        *(.ramfunc .ramfunc.*)
        *(.data .data.*)
        . = ALIGN(4);
        PROVIDE(__global_pointer$ = . + 0x800);
        *(.sdata .sdata.* .srodata .srodata.*)
        . = ALIGN(4);
        _edata = .;
    } > RAM AT > FLASH

    .bss (NOLOAD) : ALIGN(4)
    {
        _sbss = .;
        *(.sbss .sbss.* .bss .bss.* COMMON)
        . = ALIGN(4);
        _ebss = .;
    } > RAM

    _eusrstack = ORIGIN(RAM) + LENGTH(RAM);
    /DISCARD/ : { *(.comment) *(.riscv.attributes) }
}
