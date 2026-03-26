#pragma once
// 防止头文件重复包含
#include <atomic>

// 内存对齐，向上取整到 8 的倍数
// 目的：提高 CPU 读取速度
static inline size_t align8(size_t bytes)
{
    return (bytes + 7) & ~7;
}

// 一页内存 = 4096 字节（Linux & Windows 统一标准）
const size_t PAGE_SIZE = 4096;

// 最大支持 64KB 小内存分配（避免过度放大）
const size_t MAX_BYTES = 64 * 1024;

// 内存块自由节点
// 用于在自由链表中连接内存块以便管理
struct FreeNode
{
    FreeNode* next;
};

// ==========================
// 自旋锁
// ==========================
class SpinLock
{
private:
    std::atomic<bool> _locked{false};

public:
    void lock()
    {
        while (_locked.exchange(true, std::memory_order_acquire))
        {
            // 自旋等待直到获取锁
        }
    }

    void unlock()
    {
        _locked.store(false, std::memory_order_release);
    }
};

// ==========================
// 用于SpinLock的lock_guard
// ==========================
template<typename Lock>
class SpinLockGuard
{
private:
    Lock& _lock;

public:
    explicit SpinLockGuard(Lock& lock) : _lock(lock)
    {
        _lock.lock();
    }

    ~SpinLockGuard()
    {
        _lock.unlock();
    }

    SpinLockGuard(const SpinLockGuard&) = delete;
    SpinLockGuard& operator=(const SpinLockGuard&) = delete;
};

// ==========================
// 伙伴系统的页块
// ==========================
struct PageBlock
{
    PageBlock* next;  // 指向下一个页块
    size_t pageCount; // 页数量
    bool isFree;      // 是否为空闲

    // 获取内存起始地址
    void* GetMemory()
    {
        return this + 1; // 跳过头部信息后的地址即为实际内存地址
    }
};