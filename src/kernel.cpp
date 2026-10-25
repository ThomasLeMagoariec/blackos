#include "kernel.hpp"
#include "dbg_stdio.h"
#include "disk.h"
#include "fat.h"
#include "io.h"
#include "irq.h"
#include "isr.h"
#include "keyboard.hpp"
#include "memory.hpp"
#include "pic.h"
#include "shell.hpp"
#include "vga.h"
#include "video.h"

static void irq_keyboard(Registers* regs) {
    (void)regs;
    kb_handle_scancode(i686_IRQ_GetBuffer());
}

static void list_root(DISK* disk) {
    printf("Available files:\n");
    FAT_File* root = FAT_Open(disk, "/");
    if (!root) return;

    FAT_DirectoryEntry entry;
    while (FAT_ReadEntry(disk, root, &entry)) {
        if (entry.Name[0] == 0x00) break;
        if ((uint8_t)entry.Name[0] == 0xE5) continue;
        if ((entry.Attributes & FAT_ATTRIBUTE_LFN) == FAT_ATTRIBUTE_LFN) continue;
        if (entry.Attributes & FAT_ATTRIBUTE_VOLUME_ID) continue;

        printf("  ");
        for (int i = 0; i < 8 && entry.Name[i] != ' '; i++) putc(entry.Name[i]);
        if (entry.Name[8] != ' ') {
            putc('.');
            for (int i = 8; i < 11 && entry.Name[i] != ' '; i++) putc(entry.Name[i]);
        }
        if (entry.Attributes & FAT_ATTRIBUTE_DIRECTORY) putc('/');
        putc('\n');
    }
    FAT_Close(root);
}

void kernel_main(uint32_t magic, struct multiboot_info* mbi) {
	i686_disableInterrupts();
    HAL_Initialize();

	DISK disk;
	if (!DISK_initialize(&disk, 0x80))
	{
		printf("DISK INIT FAIL\n");
		i686_Panic();
	}

	if (!mem_Initialize(mbi))
		i686_Panic();
	if (!FAT_intialize(&disk))
		i686_Panic();
    vga_initialize();
    printf("ATA/FAT initialization complete\n");

    list_root(&disk);

    kb_init();
    i686_IRQ_RegisterHandler(1, irq_keyboard);
    register_kbevent(kb_main_event);
    register_kbevent(shell_kb_event);
    i686_PIC_Unmask(1);
    i686_enableInterrupts();
    printf("\n> ");

    while (1); // shell runs via IRQ
}
