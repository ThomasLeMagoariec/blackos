BITS 32

SECTION .multiboot
ALIGN 4
    MULTIBOOT_MAGIC     equ 0x1BADB002
    MULTIBOOT_FLAGS     equ 0x00000003
    MULTIBOOT_CHECKSUM  equ -(MULTIBOOT_MAGIC + MULTIBOOT_FLAGS)

    dd MULTIBOOT_MAGIC
    dd MULTIBOOT_FLAGS
    dd MULTIBOOT_CHECKSUM

SECTION .bss
ALIGN 16
stack_bottom:
    resb 65536
stack_top:

SECTION .text
global start
extern kernel_main

start:
    cli
    mov esp, stack_top
    mov al, 0xFF
    out 0x21, al
    out 0xA1, al
    push ebx
    push eax
    call kernel_main
    hlt
