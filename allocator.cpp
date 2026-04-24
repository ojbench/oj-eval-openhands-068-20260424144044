#include "allocator.hpp"
#include <cstring>
#include <cmath>
#include <algorithm>

static inline int fls(std::size_t x) {
    if (x == 0) return -1;
    int n = 0;
    while (x > 1) {
        x >>= 1;
        n++;
    }
    return n;
}

static inline int ffs(std::uint32_t x) {
    if (x == 0) return -1;
    int n = 0;
    while (!(x & 1)) {
        x >>= 1;
        n++;
    }
    return n;
}

TLSFAllocator::TLSFAllocator(std::size_t memoryPoolSize) : poolSize(memoryPoolSize) {
    memoryPool = ::operator new(memoryPoolSize);
    initializeMemoryPool(memoryPoolSize);
}

TLSFAllocator::~TLSFAllocator() {
    if (memoryPool) {
        ::operator delete(memoryPool);
    }
}

void TLSFAllocator::initializeMemoryPool(std::size_t size) {
    index.fliBitmap = 0;
    for (int i = 0; i < FLI_SIZE; i++) {
        index.sliBitmaps[i] = 0;
        for (int j = 0; j < SLI_SIZE; j++) {
            index.freeLists[i][j] = nullptr;
        }
    }
    
    FreeBlock* initialBlock = reinterpret_cast<FreeBlock*>(memoryPool);
    initialBlock->data = reinterpret_cast<char*>(memoryPool) + sizeof(FreeBlock);
    initialBlock->size = size;
    initialBlock->isFree = true;
    initialBlock->prevPhysBlock = nullptr;
    initialBlock->nextPhysBlock = nullptr;
    initialBlock->prevFree = nullptr;
    initialBlock->nextFree = nullptr;
    
    insertFreeBlock(initialBlock);
}

void TLSFAllocator::mappingFunction(std::size_t size, int& fli, int& sli) {
    if (size < 256) {
        fli = 0;
        sli = static_cast<int>(size) / 16;
        if (sli >= SLI_SIZE) sli = SLI_SIZE - 1;
    } else {
        fli = fls(size);
        std::size_t base = 1ULL << fli;
        int divisions = std::min(static_cast<int>(base), 16);
        sli = static_cast<int>((size - base) * divisions / base);
        if (sli >= SLI_SIZE) sli = SLI_SIZE - 1;
    }
    
    if (fli >= FLI_SIZE) fli = FLI_SIZE - 1;
    if (sli < 0) sli = 0;
}

void TLSFAllocator::insertFreeBlock(FreeBlock* block) {
    int fli, sli;
    mappingFunction(block->size, fli, sli);
    
    block->prevFree = nullptr;
    block->nextFree = index.freeLists[fli][sli];
    if (index.freeLists[fli][sli]) {
        index.freeLists[fli][sli]->prevFree = block;
    }
    index.freeLists[fli][sli] = block;
    
    index.fliBitmap |= (1U << fli);
    index.sliBitmaps[fli] |= (1U << sli);
}

void TLSFAllocator::removeFreeBlock(FreeBlock* block) {
    int fli, sli;
    mappingFunction(block->size, fli, sli);
    
    if (block->prevFree) {
        block->prevFree->nextFree = block->nextFree;
    } else {
        index.freeLists[fli][sli] = block->nextFree;
    }
    
    if (block->nextFree) {
        block->nextFree->prevFree = block->prevFree;
    }
    
    if (index.freeLists[fli][sli] == nullptr) {
        index.sliBitmaps[fli] &= ~(1U << sli);
        if (index.sliBitmaps[fli] == 0) {
            index.fliBitmap &= ~(1U << fli);
        }
    }
}

TLSFAllocator::FreeBlock* TLSFAllocator::findSuitableBlock(std::size_t size) {
    int fli, sli;
    mappingFunction(size, fli, sli);
    
    std::uint32_t slBitmap = index.sliBitmaps[fli] & (~0U << sli);
    if (slBitmap) {
        int foundSli = ffs(slBitmap);
        return index.freeLists[fli][foundSli];
    }
    
    std::uint32_t flBitmap = index.fliBitmap & (~0U << (fli + 1));
    if (flBitmap) {
        int foundFli = ffs(flBitmap);
        slBitmap = index.sliBitmaps[foundFli];
        if (slBitmap) {
            int foundSli = ffs(slBitmap);
            return index.freeLists[foundFli][foundSli];
        }
    }
    
    return nullptr;
}

void TLSFAllocator::splitBlock(FreeBlock* block, std::size_t size) {
    std::size_t remainingSize = block->size - size;
    
    if (remainingSize >= sizeof(FreeBlock) + 16) {
        block->size = size;
        
        FreeBlock* newBlock = reinterpret_cast<FreeBlock*>(
            reinterpret_cast<char*>(block) + size
        );
        newBlock->data = reinterpret_cast<char*>(newBlock) + sizeof(FreeBlock);
        newBlock->size = remainingSize;
        newBlock->isFree = true;
        newBlock->prevPhysBlock = block;
        newBlock->nextPhysBlock = block->nextPhysBlock;
        
        if (block->nextPhysBlock) {
            block->nextPhysBlock->prevPhysBlock = newBlock;
        }
        block->nextPhysBlock = newBlock;
        
        insertFreeBlock(newBlock);
    }
}

void TLSFAllocator::mergeAdjacentFreeBlocks(FreeBlock* block) {
    if (block->nextPhysBlock && block->nextPhysBlock->isFree) {
        FreeBlock* nextBlock = static_cast<FreeBlock*>(block->nextPhysBlock);
        removeFreeBlock(nextBlock);
        
        block->size += nextBlock->size;
        block->nextPhysBlock = nextBlock->nextPhysBlock;
        if (block->nextPhysBlock) {
            block->nextPhysBlock->prevPhysBlock = block;
        }
    }
    
    if (block->prevPhysBlock && block->prevPhysBlock->isFree) {
        FreeBlock* prevBlock = static_cast<FreeBlock*>(block->prevPhysBlock);
        removeFreeBlock(prevBlock);
        removeFreeBlock(block);
        
        prevBlock->size += block->size;
        prevBlock->nextPhysBlock = block->nextPhysBlock;
        if (prevBlock->nextPhysBlock) {
            prevBlock->nextPhysBlock->prevPhysBlock = prevBlock;
        }
        
        block = prevBlock;
        insertFreeBlock(block);
    }
}

void* TLSFAllocator::allocate(std::size_t size) {
    if (size == 0) return nullptr;
    
    std::size_t totalSize = size + sizeof(FreeBlock);
    totalSize = (totalSize + 15) & ~15;
    
    FreeBlock* block = findSuitableBlock(totalSize);
    if (!block) return nullptr;
    
    removeFreeBlock(block);
    
    splitBlock(block, totalSize);
    
    block->isFree = false;
    return block->data;
}

void TLSFAllocator::deallocate(void* ptr) {
    if (!ptr) return;
    
    FreeBlock* block = reinterpret_cast<FreeBlock*>(
        reinterpret_cast<char*>(ptr) - sizeof(FreeBlock)
    );
    
    if (block->isFree) return;
    
    block->isFree = true;
    insertFreeBlock(block);
    mergeAdjacentFreeBlocks(block);
}

void* TLSFAllocator::getMemoryPoolStart() const {
    return memoryPool;
}

std::size_t TLSFAllocator::getMemoryPoolSize() const {
    return poolSize;
}

std::size_t TLSFAllocator::getMaxAvailableBlockSize() const {
    for (int fli = FLI_SIZE - 1; fli >= 0; fli--) {
        if (index.fliBitmap & (1U << fli)) {
            for (int sli = SLI_SIZE - 1; sli >= 0; sli--) {
                if (index.sliBitmaps[fli] & (1U << sli)) {
                    FreeBlock* block = index.freeLists[fli][sli];
                    std::size_t maxSize = 0;
                    while (block) {
                        if (block->size > maxSize) {
                            maxSize = block->size;
                        }
                        block = block->nextFree;
                    }
                    if (maxSize > sizeof(FreeBlock)) {
                        return maxSize - sizeof(FreeBlock);
                    }
                }
            }
        }
    }
    return 0;
}
