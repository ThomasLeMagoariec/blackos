#include "buddy.hpp"
#include "../math/math.hpp"
#include "../string.h"
#include "../dbg_stdio.h"

BuddyAllocator::BuddyAllocator()
    : Allocator(),
      m_SmallBlockSize(),
      m_BigBlockSize(),
	  m_Bitmap(nullptr),
	  m_BitmapSize(),
	  m_BlocksLayer0(),
      m_LastAllocatedBlock(0),
	  m_LastAllocatedCount(0),
      m_LastAllocatedLayer(-1),
      m_Waste(0)
{
}

void BuddyAllocator::GetMemMap(Region regions[], size_t regionCount) {
    for (int i = 0; i < regionCount; i++) {
        printf("MEM(%d): base=0x%llx\tlen=%llu\ttype=0x%x\n", i,
                regions[i].Base,
                regions[i].Size,
                regions[i].Type);
    }
}

bool BuddyAllocator::InitializeImpl(RegionBlocks regions[], size_t regionCount)
{

    m_SmallBlockSize = m_BlockSize;
    m_BigBlockSize = m_BlockSize * BIG_BLOCK_MULTIPLIER;
    m_BlocksLayer0 = DivRoundUp(m_MemSizeBytes, m_BigBlockSize);
    m_BitmapSize = IndexOfLayer(LAYER_COUNT);


    // Find free region to fit BitmapSize
    uint64_t biggest = 0;
    RegionBlocks *freeRegion = nullptr;
    for (size_t i = 0; i < regionCount; i++)
    {
        if (regions[i].Type == RegionType::Free && regions[i].Size * m_BlockSize >= m_BitmapSize) {
            freeRegion = &regions[i];
        }

        if (regions[i].Type == RegionType::Free) {
            if (regions[i].Size * m_BlockSize >= m_BitmapSize) {
                freeRegion = &regions[i];
            } else {
                dbg_printf("size was: %llu but needed: %llu diff: %llu\n", regions[i].Size * m_BlockSize, m_BitmapSize, m_BitmapSize - regions[i].Size * m_BlockSize);
            }
        }

    }

    // no free space :(
    if (freeRegion == nullptr)
    {
        dbg_printf("no free space! needed: %llu regionCount: %d\n", m_BitmapSize, regionCount);
        return false;
    }

    m_Bitmap = reinterpret_cast<uint8_t*>(ToPtr(freeRegion->Base));

    // initialize bitmap with everything marked as "used"
    memset(m_Bitmap, 0xFF, m_BitmapSize);

    // process free regions first
    for (size_t i = 0; i < regionCount; i++)
    {
        if (regions[i].Type == RegionType::Free)
            MarkBlocks(regions[i].Base, regions[i].Size, false);
    }
    for (size_t i = 0; i < regionCount; i++)
    {
        if (regions[i].Type != RegionType::Free)
            MarkBlocks(regions[i].Base, regions[i].Size, true);
    }

    // mark region used by bitmap as used
    MarkRegion(m_Bitmap, m_BitmapSize, true);

    return true;
}

ptr_t BuddyAllocator::AllocateImpl(uint32_t blocks) 
{
    if (blocks == 0)
        return nullptr;

    // number of blocks is larger than any block size we store in the bitmaps
    // so we need to search using the same tactic as in the bitmap allocator
    // but on the last layer (with the biggest blocks)
    if (blocks > BIG_BLOCK_MULTIPLIER)
    {
        size_t currentRegionCount = 0;
        uint64_t currentRegionStart = 0;

        for (uint64_t i = 0; i < BlocksOnLayer(0); i++)
        {
            // used
            if (Get(0, i))
            {
                currentRegionCount = 0;
                currentRegionStart = i + 1;
            }
            else
            {
                currentRegionCount++;
                if (currentRegionCount * BIG_BLOCK_MULTIPLIER >= blocks)
                {
                    m_LastAllocatedBlock = currentRegionStart;
                    m_LastAllocatedCount = currentRegionCount;
                    m_LastAllocatedLayer = 0;

                    uint64_t base = currentRegionStart * BIG_BLOCK_MULTIPLIER;
                    MarkBlocks(base, blocks, true);
                    return ToPtr(base);
                }
            }
        }
    }
    else
    {
        int layer = GetNearestLayer(blocks);
        int layerFound = layer;
        uint64_t iFound = FindFreeBlock(layerFound);

        // out of memory
		if (iFound == (uint64_t)-1)
            return nullptr;

        // if we are on a lower level than "layer", we need to split all the blocks all the way to "layer"
        // always split on the left side
	    uint64_t i = iFound;
        for (int l = layerFound; l < layer; l++, i <<= 1)
            Set(l, i, true);

        // bubble down - mark blocks below as used
        uint64_t iBubble = i << 1;
        int countBubble = 2;
        for (int l = layer + 1; l < LAYER_COUNT; l++, iBubble <<= 1, countBubble <<= 1)
        {
            SetBulk(l, iBubble, countBubble, true);
        }

        // i points to index of block we want to return
        Set(layer, i, true);
        m_LastAllocatedBlock = i;
        m_LastAllocatedCount = 1;
        m_LastAllocatedLayer = layer;

#ifdef MEASURE_WASTE
        m_Waste += RoundToPowerOf2(blocks) - blocks;
#endif

        uint64_t base = i * (1ull << (LAYER_COUNT - 1 - layer));
        return ToPtr(base);
    }

    // nothing found
    return nullptr;
}

uint64_t BuddyAllocator::FindFreeBlock(int& layer)
{
    // search for free blocks on lower levels
    for(; layer > 0; layer--)
    {
        auto layerIndex = IndexOfLayer(layer);
        auto layerCount = BlocksOnLayer(layer);

        for (uint64_t i = 0; i < layerCount / BitmapUnit; i++)
        {
            // a block is considered free if its buddy is used (e.g. 01 or 10)
            auto value = m_Bitmap[layerIndex + i];
            auto pairs = ((value & 0xAA) >> 1) ^ (value & 0x55);
            if (pairs != 0)
            {
                auto index = Log2(pairs);
                if ((value & (1 << index)) == 0)
                    return (i * BitmapUnit) + index;
                else
                    return (i * BitmapUnit) + index + 1;
            }
        }
    }

    // haven't found any free block, so we split a block from level 0
    auto count = BlocksOnLayer(layer);
    for (uint64_t i = 0; i < count; i++)
    {
        if (!Get(layer, i))
            return i;
    }

    // out of memory
    return (uint64_t)-1;
}

void BuddyAllocator::FreeImpl(void* base, uint32_t blocks)
{
    // figure out closest layer
    if (blocks <= BIG_BLOCK_MULTIPLIER)
    {
#ifdef MEASURE_WASTE
        m_Waste -= RoundToPowerOf2(blocks) - blocks;
#endif
        MarkBlocks(ToBlock(base), RoundToPowerOf2(blocks), false);
    }
    else 
    {
        MarkBlocks(ToBlock(base), blocks, false);
    }
}

// We don't have a specialized realloc strategy for the buddy allocator; use
// the default generic algorithm provided by Allocator.
ptr_t BuddyAllocator::ReallocateImpl(ptr_t base, uint32_t oldBlocks, uint32_t newBlocks)
{
    // simply fall back to base implementation
    return Allocator::ReallocateImpl(base, oldBlocks, newBlocks);
}

void BuddyAllocator::MarkRegion(void* basePtr, size_t sizeBytes, bool isUsed)
{
    uint64_t base = ToBlock(basePtr);
    size_t size = DivRoundUp((long long unsigned int)sizeBytes, m_SmallBlockSize);
    MarkBlocks(base, size, isUsed);
}

void BuddyAllocator::MarkBlocks(uint64_t block, size_t count, bool isUsed)
{
    // start by marking everything on the last layer
    SetBulk(LAYER_COUNT - 1, block, count, isUsed);

    // bubble up all the way to layer 0
    for (int layer = LAYER_COUNT - 2; layer >= 0; layer--)
    {
        block /= 2;
        count = DivRoundUp((unsigned long int)count, 2UL);
        for (uint64_t i = block; i < block + count; i++)
        {
            bool val = Get(layer + 1, i * 2) || Get(layer + 1, i * 2 + 1);
            Set(layer, i, val);
        }
    }
}

void BuddyAllocator::SetBulk(int layer, uint64_t base, uint64_t count, bool isUsed)
{
    // partial byte at the beginning
    for (; base % 8 && count > 0; ++base, --count)
        Set(layer, base, isUsed);

    // entire bytes in the middle
    if (count >= 8)
    {
        memset(reinterpret_cast<uint8_t*>(m_Bitmap) + IndexOfLayer(layer) + base / 8, isUsed ? 0xFF : 0, count / 8);
        base += (count - count % 8);
        count = count % 8;
    }

    // partial byte at the end
    for (; count > 0; ++base, --count)
        Set(layer, base, isUsed);
}


// for statistics
/*
RegionType BuddyAllocator::GetState(void* address)
{
    if (address >= m_Bitmap && address < m_Bitmap + m_BitmapSize)
        return RegionType::Allocator;

    uint64_t base = ToBlock(address);
    if (base >= BlocksOnLayer(LAYER_COUNT - 1))
        return RegionType::Unmapped;

    return Get(LAYER_COUNT - 1, base) ? RegionType::Reserved : RegionType::Free;
}*/

