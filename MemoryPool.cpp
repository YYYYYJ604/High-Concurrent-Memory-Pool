#include "MemoryPool.h"

// 线程局部变量初始化
thread_local ThreadCache* ThreadCache::_tlsInst = nullptr;
CentralCache* CentralCache::_inst = nullptr;
PageCache* PageCache::_inst = nullptr;

// ==========================
// 线程层 申请内存
// ==========================
void* ThreadCache::Alloc(size_t size)
{
    size = align8(size);
    int idx = (size - 1) / 8;

    // 1. 线程自己有空闲内存 → 直接拿（无锁！超快！）
    if (_freeLists[idx] != nullptr)
    {
        FreeNode* node = _freeLists[idx];
        _freeLists[idx] = node->next;
        return node;
    }

    // 2. 自己没有 → 去中心层申请
    return CentralCache::GetInstance()->Alloc(size);
}

// ==========================
// 线程层 释放内存
// ==========================
void ThreadCache::Free(void* ptr, size_t size)
{
    size = align8(size);
    int idx = (size - 1) / 8;

    // 直接挂回线程链表（无锁！）
    FreeNode* node = (FreeNode*)ptr;
    node->next = _freeLists[idx];
    _freeLists[idx] = node;
}

// ==========================
// 中心层 申请内存
// ==========================
void* CentralCache::Alloc(size_t size)
{
    SpinLockGuard<SpinLock> lock(_lock);
    size = align8(size);
    int idx = (size - 1) / 8;

    if (_freeLists[idx] != nullptr)
    {
        FreeNode* node = _freeLists[idx];
        _freeLists[idx] = node->next;
        return node;
    }

    // 中心层也没有 → 去页层申请内存，切成小块
    size_t pageCount = (size * 16 + PAGE_SIZE - 1) / PAGE_SIZE; // 申请16个对象的内存
    void* page = PageCache::GetInstance()->AllocPage(pageCount);
    int num = (pageCount * PAGE_SIZE) / size;

    FreeNode* head = (FreeNode*)page;
    FreeNode* cur = head;

    // 把内存切成一串小内存
    for (int i = 0; i < num - 1; ++i)
    {
        cur->next = (FreeNode*)((char*)cur + size);
        cur = cur->next;
    }
    cur->next = nullptr;

    // 把切好的块挂到中心层链表
    _freeLists[idx] = head->next;
    return head;
}

// ==========================
// 中心层 回收
// ==========================
void CentralCache::Free(void* ptr, size_t size)
{
    SpinLockGuard<SpinLock> lock(_lock);
    size = align8(size);
    int idx = (size - 1) / 8;

    FreeNode* node = (FreeNode*)ptr;
    node->next = _freeLists[idx];
    _freeLists[idx] = node;
}

// ==========================
// 页缓存 申请内存
// ==========================
void* PageCache::AllocPage(size_t pageCount)
{
    SpinLockGuard<SpinLock> lock(_lock);
    size_t power = _PageCountToPower(pageCount);

    // 查找对应幂次的空闲页块
    if (_freeLists[power] != nullptr)
    {
        PageBlock* block = _freeLists[power];
        _freeLists[power] = block->next;
        block->isFree = false;
        return block->GetMemory();
    }

    // 向上查找更大的页块
    for (size_t i = power + 1; i < 11; ++i)
    {
        if (_freeLists[i] != nullptr)
        {
            PageBlock* block = _freeLists[i];
            _freeLists[i] = block->next;
            return _SplitPage(block, power);
        }
    }

    // 没有足够的空闲页块，向系统申请
    size_t allocSize = (1 << power) * PAGE_SIZE + sizeof(PageBlock);
    PageBlock* block = (PageBlock*)new char[allocSize];
    block->pageCount = 1 << power;
    block->isFree = false;
    block->next = nullptr;

    // 如果申请的页块大于需求，分割
    if (power < _PageCountToPower(block->pageCount))
    {
        return _SplitPage(block, power);
    }

    return block->GetMemory();
}

// ==========================
// 页缓存 释放内存
// ==========================
void PageCache::FreePage(void* ptr, size_t pageCount)
{
    SpinLockGuard<SpinLock> lock(_lock);
    PageBlock* block = (PageBlock*)((char*)ptr - sizeof(PageBlock));
    block->isFree = true;
    block->pageCount = pageCount;

    // 合并相邻的空闲页块
    _MergePage(block);

    // 找到对应幂次的链表，插入页块
    size_t power = _PageCountToPower(pageCount);
    block->next = _freeLists[power];
    _freeLists[power] = block;
}

// ==========================
// 页缓存 辅助方法
// ==========================
size_t PageCache::_PageCountToPower(size_t pageCount)
{
    size_t power = 0;
    while ((1 << power) < pageCount)
    {
        power++;
    }
    return power;
}

void* PageCache::_SplitPage(PageBlock* block, size_t power)
{
    size_t currentPower = _PageCountToPower(block->pageCount);
    
    while (currentPower > power)
    {
        currentPower--;
        size_t splitSize = (1 << currentPower) * PAGE_SIZE;
        PageBlock* newBlock = (PageBlock*)((char*)block + sizeof(PageBlock) + splitSize);
        newBlock->pageCount = 1 << currentPower;
        newBlock->isFree = true;
        newBlock->next = _freeLists[currentPower];
        _freeLists[currentPower] = newBlock;
    }

    block->pageCount = 1 << power;
    block->isFree = false;
    return block->GetMemory();
}

void PageCache::_MergePage(PageBlock* block)
{
    size_t power = _PageCountToPower(block->pageCount);
    
    // 尝试合并相邻的空闲页块
    while (power < 10) // 最大支持1024页
    {
        size_t blockSize = (1 << power) * PAGE_SIZE;
        char* blockAddr = (char*)block;
        size_t blockAddrValue = reinterpret_cast<size_t>(blockAddr);
        size_t buddyAddr = blockAddrValue ^ blockSize;
        PageBlock* buddy = (PageBlock*)(buddyAddr - sizeof(PageBlock));

        // 检查伙伴块是否存在且空闲
        if (buddy->isFree && buddy->pageCount == block->pageCount)
        {
            // 从链表中移除伙伴块
            PageBlock* prev = nullptr;
            PageBlock* current = _freeLists[power];
            while (current != nullptr && current != buddy)
            {
                prev = current;
                current = current->next;
            }

            if (current == buddy)
            {
                if (prev == nullptr)
                {
                    _freeLists[power] = buddy->next;
                }
                else
                {
                    prev->next = buddy->next;
                }

                // 合并两个块
                char* buddyAddrPtr = (char*)buddy;
                PageBlock* mergedBlock = (blockAddr < buddyAddrPtr) ? block : buddy;
                mergedBlock->pageCount *= 2;
                block = mergedBlock;
                power++;
            }
            else
            {
                break; // 伙伴块不在空闲链表中
            }
        }
        else
        {
            break; // 没有可合并的伙伴块
        }
    }
}
