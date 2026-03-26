#pragma once
#include "common.h"
#include <thread>

// ==========================
// 第一层：线程缓存（无锁，最快）
// ==========================
class ThreadCache
{
private:
    // 哈希桶，存放不同大小的内存块，8*1024
    FreeNode* _freeLists[MAX_BYTES / 8] = { nullptr };

    // 线程局部存储，每个线程一份，无锁
    static thread_local ThreadCache* _tlsInst;

public:
    // 获取当前线程的内存池
    static ThreadCache* GetInstance()
    {
        if (_tlsInst == nullptr)
            _tlsInst = new ThreadCache();

        return _tlsInst;
    }

    // 申请内存
    void* Alloc(size_t size);

    // 释放内存
    void Free(void* ptr, size_t size);
};

// ==========================
// 第二层：中心缓存（全局共享）
// ==========================
class CentralCache
{
private:
    FreeNode* _freeLists[MAX_BYTES / 8] = { nullptr };
    SpinLock _lock;          // 自旋锁
    static CentralCache* _inst;

public:
    static CentralCache* GetInstance()
    {
        if (_inst == nullptr)
            _inst = new CentralCache();
        return _inst;
    }

    void* Alloc(size_t size);   // 申请
    void Free(void* ptr, size_t size); // 释放
};

// ==========================
// 第三层：页缓存（伙伴系统管理内存）
// ==========================
class PageCache
{
private:
    // 伙伴系统的页块链表，2^0到2^10页
    PageBlock* _freeLists[11] = { nullptr };
    SpinLock _lock;
    static PageCache* _inst;

public:
    static PageCache* GetInstance()
    {
        if (_inst == nullptr)
            _inst = new PageCache();
        return _inst;
    }

    // 申请内存
    void* AllocPage(size_t pageCount);
    // 释放内存
    void FreePage(void* ptr, size_t pageCount);

private:
    // 将页数量转换为2的幂次数
    size_t _PageCountToPower(size_t pageCount);
    // 分割页块
    void* _SplitPage(PageBlock* block, size_t power);
    // 合并页块
    void _MergePage(PageBlock* block);
};

// ==========================
// 统一使用接口，用户直接调用即可
// ==========================
class MemoryPool
{
public:
    static void* Allocate(size_t size)
    {
        return ThreadCache::GetInstance()->Alloc(size);
    }

    static void Free(void* ptr, size_t size)
    {
        ThreadCache::GetInstance()->Free(ptr, size);
    }
};
