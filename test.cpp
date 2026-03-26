#include "MemoryPool.h"
#include <iostream>
#include <thread>
#include <vector>
#include <chrono>

// Test single-thread performance
void TestSingleThread()
{
    std::cout << "=== Single Thread Test ===" << std::endl;
    auto start = std::chrono::high_resolution_clock::now();

    for (int i = 0; i < 1000000; ++i)
    {
        void* ptr = MemoryPool::Allocate(16);
        MemoryPool::Free(ptr, 16);
    }

    auto end = std::chrono::high_resolution_clock::now();
    auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(end - start).count();
    std::cout << "Single thread 1,000,000 memory operations: " << duration << "ms" << std::endl;
}

// Test multi-thread performance
void ThreadFunc(int id, int count)
{
    std::cout << "Thread " << id << " starts road test data collection" << std::endl;

    for (int i = 0; i < count; ++i)
    {
        size_t size = (i % 10 + 1) * 8; // 8-80 bytes
        void* ptr = MemoryPool::Allocate(size);
        MemoryPool::Free(ptr, size);
    }
    
    std::cout << "Thread " << id << " road test completed!" << std::endl;
}

void TestMultiThread()
{
    std::cout << "\n===== Three-layer High Concurrency Memory Pool - Road Test Version =====" << std::endl;
    const int threadCount = 8;
    const int perThreadCount = 1000000 / threadCount;

    std::vector<std::thread> threads;
    auto start = std::chrono::high_resolution_clock::now();

    for (int i = 0; i < threadCount; ++i)
    {
        threads.emplace_back(ThreadFunc, i, perThreadCount);
    }

    for (auto& t : threads)
    {
        t.join();
    }

    auto end = std::chrono::high_resolution_clock::now();
    auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(end - start).count();
    std::cout << "\nAll road tests completed! Lock-free · High Concurrency · Extreme Efficiency!" << std::endl;
    std::cout << threadCount << " threads completed 1,000,000 memory operations in: " << duration << "ms" << std::endl;
}

// Test memory block merging
void TestMemoryMerge()
{
    std::cout << "\n=== Memory Block Merging Test ===" << std::endl;

    // Allocate different sizes of memory
    void* p1 = MemoryPool::Allocate(16);
    void* p2 = MemoryPool::Allocate(32);
    void* p3 = MemoryPool::Allocate(64);

    std::cout << "Allocated memory: p1=" << p1 << ", p2=" << p2 << ", p3=" << p3 << std::endl;

    // Free memory
    MemoryPool::Free(p1, 16);
    MemoryPool::Free(p2, 32);
    MemoryPool::Free(p3, 64);

    std::cout << "Memory freed, buddy system will automatically merge adjacent memory blocks" << std::endl;

}

// Test different sizes of memory allocation
void TestDifferentSizes()
{
    std::cout << "\n=== Different Sizes Memory Allocation Test ===" << std::endl;
    
    // Test various sizes of memory allocation
    size_t sizes[] = {8, 16, 32, 64, 128, 256, 512, 1024};
    void* ptrs[8];
    
    for (int i = 0; i < 8; ++i)
    {
        ptrs[i] = MemoryPool::Allocate(sizes[i]);
        std::cout << "Allocated " << sizes[i] << " bytes: " << ptrs[i] << std::endl;
    }
    
    // Free memory
    for (int i = 0; i < 8; ++i)
    {
        MemoryPool::Free(ptrs[i], sizes[i]);
        std::cout << "Freed " << sizes[i] << " bytes" << std::endl;
    }
    
    std::cout << "Different sizes memory allocation test completed" << std::endl;
}

int main()
{
    TestSingleThread();
    TestMultiThread();
    TestMemoryMerge();
    TestDifferentSizes();
    
    std::cout << "\nAll tests completed!" << std::endl;
    return 0;
}
