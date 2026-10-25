#include "memory.hpp"
#include "memdetect.h"
#include "dbg_stdio.h"

inline void* operator new(size_t, void* p) noexcept { return p; }

using ptr_t = void*;

extern "C" char _kernel_start[];
extern "C" char _kernel_end[];

alignas(LinkedListAllocator) static char g_AllocatorStorage[sizeof(LinkedListAllocator)];
static LinkedListAllocator* alloc = nullptr;
BootParams* g_BootParams;

LinkedListAllocator* get_alloc() {
    return alloc;
}

extern "C" {
    void* malloc(uint32_t blocks) {
        return alloc->Allocate(blocks);
    }

    ptr_t realloc(ptr_t base, uint32_t blocks) {
        return alloc->Reallocate(base, blocks);
    }

    void free(ptr_t base) {
        alloc->Free(base);
    }
}

bool mem_Initialize(struct multiboot_info* mbi) {
    LinkedListAllocator* a = new (g_AllocatorStorage) LinkedListAllocator();
    init_memory_info(mbi, g_BootParams);

    MemoryRegion* regions = memdetect_getMemRegions();
    int region_count = count_memory_regions(mbi);

    Region new_regions[128];
    if (region_count + 1 > 128) {
        printf("Error: Exceeded maximum number of memory regions (128).\n");
        return false;
    }

    for (int i = 0; i < region_count; i++) {
        new_regions[i].Base = (void*)regions[i].Begin;
        new_regions[i].Size = regions[i].Length;
        new_regions[i].Type = (RegionType)(regions[i].Type-1);
    }

    new_regions[region_count].Base = (void*)_kernel_start;
    new_regions[region_count].Size = (size_t)(_kernel_end - _kernel_start);
    new_regions[region_count].Type = RegionType::Reserved;
    region_count += 1;

    bool res = a->Initialize(4096, new_regions, region_count);
    alloc = a;

    return res;
}
