#pragma once

#include <stddef.h>
#include <stdbool.h>
#include "mem/allocator.hpp"
#include "mem/LinkedList.hpp"

#ifdef __cplusplus
extern "C" {
#endif

bool mem_Initialize(struct multiboot_info* mbi);
LinkedListAllocator* get_alloc();

ptr_t malloc(uint32_t blocks);
ptr_t realloc(ptr_t base, uint32_t newBlocks);
void free(void* base);

#ifdef __cplusplus
}
#endif
