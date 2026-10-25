OUTPUT_FORMAT(elf32-i386)
ENTRY(start)

SECTIONS
{
    . = 1M;
    _kernel_start = .;

    .text : {
        *(.multiboot)
        *(.text*)
    }

    .rodata : { *(.rodata*) }
    .data : { *(.data*) }
    .bss  : {
        *(.bss*)
        *(COMMON)
    }

    _kernel_end = .;
}

