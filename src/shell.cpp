#include "shell.hpp"
#include "fat.h"
#include "keyboard.hpp"
#include "string.h"
#include "io.h"
#include "stdio.h"


void kbtest() {
    printf("disabling keyboard ...\t");
    kb_disable();
    printf("%s", kb_state() ? "ENABLED\n" : "DISABLED\n");
    printf("enabling keyboard ... \t");
    kb_enable();
    printf("%s", kb_state() ? "ENABLED" : "DISABLED");
}

void shell_kb_event(uint8_t scancode) {
    int released = scancode & 0x80;

    if (scancode == 0x1C && !released) {
        printf("\n");
        shell_handle_input();
        return;
    }
    //if (scancode == 0x0E) return; // backspace (handled by kb driver directly)

    if (!released) {
        char c = kb_map_scancode(scancode);
        if (c != 0 && c != 8) printf("%c", c);
    }
}

void echo(shell_ctx* ctx) {
    for (int i = 1; i < ctx->count; i++) {
        if (i <= ctx->count - 2) printf("%s ", ctx->words[i]);
        else                     printf(ctx->words[i]);
    }

}

void tetris(shell_ctx* ctx) {
    ctx->active = false;
    tetris_init();
}

void reboot() {
	uint8_t good = 0x02;
	while (good & 0x02)
		good = i686_inb(0x64);
	i686_outb(0x64, 0xFE);
}

void ls() {
    FAT_File* root = FAT_Open("/");
    if (!root) { printf("ls: open / failed"); return; }

    FAT_DirectoryEntry entry;
    while (FAT_ReadEntry(root, &entry)) {
        if (entry.Name[0] == 0x00) break;
        if ((uint8_t)entry.Name[0] == 0xE5) continue;
        if ((entry.Attributes & FAT_ATTRIBUTE_LFN) == FAT_ATTRIBUTE_LFN) continue;
        if (entry.Attributes & FAT_ATTRIBUTE_VOLUME_ID) continue;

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

void cat(shell_ctx* ctx) {
    if (ctx->count < 2) { printf("cat: missing path"); return; }

	printf("word1: %s", ctx->words[1]);
    FAT_File* f = FAT_Open(ctx->words[1]);
    if (!f) return;

    char buf[128];
    uint32_t n;
    while ((n = FAT_Read(f, sizeof(buf), buf)) > 0) {
        for (uint32_t i = 0; i < n; i++) putc(buf[i]);
    }
    FAT_Close(f);
}

void exec(shell_ctx* ctx) {
    if (ctx->count == 0) return; 

    if (strcmp(ctx->words[0], "echo") == 0) {
        echo(ctx);
    } else if (strcmp(ctx->words[0], "kbtest") == 0) {
        kbtest();
    } else if (strcmp(ctx->words[0], "tetris") == 0) {
        tetris(ctx);
    } else if (strcmp(ctx->words[0], "reboot") == 0) {
		reboot();
    } else if (strcmp(ctx->words[0], "ls") == 0) {
        ls();
    } else if (strcmp(ctx->words[0], "cat") == 0) {
        cat(ctx);
	} else {
        printf("UNKNOWN\n");
    }
}

void get_tokens(shell_ctx* ctx, char* str) {
    ctx->words = (char**)malloc(ctx->capacity * sizeof(char *));

    char* word;

    word = strtok(str, " ");
    while (word != NULL) {
        if (ctx->count >= ctx->capacity) {
            ctx->capacity *= 2;
            ctx->words = (char **)realloc(ctx->words, ctx->capacity * sizeof(char *));

            if (!ctx->words) {
                printf("realloc error!!!!");
            }
        }

        ctx->words[ctx->count] = strdup(word);
        ctx->count++;
        word = strtok(NULL, " ");
    }

    ctx->words[ctx->count] = NULL;
}

void shell_handle_input() {
    char* buffer = kb_get_buffer();

    // init context
    shell_ctx ctx;
    ctx.capacity = 8;
    ctx.count = 0;
    ctx.active = true;

    get_tokens(&ctx, buffer);
    exec(&ctx);


    kb_clear_buffer();
    printf("\n> ");
}

