#include <windows.h>
#include <cassert>
#include <thread>
#include <vector>
#include <cstdio>

int main() {
    MEMORY_BASIC_INFORMATION info{};
    auto ptr = [](uintptr_t address) { return reinterpret_cast<void*>(address); };
    assert(!VirtualQuery(ptr(0x10001), nullptr, sizeof(info)));
    assert(!VirtualQuery(ptr(0x10001), &info, sizeof(info)-1));
    assert(VirtualQuery(ptr(0x10001), &info, sizeof(info)) == sizeof(info));
    assert(info.BaseAddress == ptr(0x10000) && info.AllocationBase == ptr(0x10000));
    assert(info.RegionSize == 4096 && info.State == MEM_COMMIT && info.Protect == 0x1002);
    assert(!IsBadReadPtr(ptr(0x10001), 0x2fff));
    assert(IsBadReadPtr(ptr(0x10001), 0x3000));
    assert(IsBadReadPtr(ptr(0x13000), 1));
    assert(IsBadReadPtr(ptr(0x14000), 1));
    assert(IsBadReadPtr(ptr(0x15000), 1));
    assert(IsBadReadPtr(ptr(0x16000), 1));
    assert(IsBadReadPtr(ptr(0x17000), 1));
    assert(!VirtualQuery(ptr(0x17000), &info, sizeof(info)));
    assert(!IsBadReadPtr(ptr(0xfffff000), 4096));
    assert(IsBadReadPtr(ptr(0xfffff000), 4097));
    assert(!IsBadReadPtr(nullptr, 0) && IsBadReadPtr(nullptr, 1));
    assert(VirtualQuery(ptr(0x82000002), &info, sizeof(info)) == sizeof(info));
    assert(info.BaseAddress == ptr(0x82000000) && info.AllocationBase == nullptr && info.Protect == 0x20);
    assert(!IsBadReadPtr(ptr(0x82000000), 1));
    assert(IsBadReadPtr(ptr(0x82000fff), 2));
#if UINTPTR_MAX > UINT32_MAX
    assert(!VirtualQuery(ptr(0x100000000ULL), &info, sizeof(info)));
#endif
    SYSTEM_INFO sys{};
    GetSystemInfo(&sys);
    assert(sys.dwPageSize == 4096 && sys.dwAllocationGranularity == 65536 && sys.dwNumberOfProcessors >= 1);
    auto heap = GetProcessHeap();
    assert(heap && !HeapDestroy(heap));
    assert(!KernelHeapAlloc(ptr(2), 0, 4));
    assert(!KernelHeapAlloc(heap, 1, 4));
    assert(!KernelHeapFree(ptr(2), 0, nullptr));
    assert(!KernelHeapFree(heap, 1, nullptr));
    assert(KernelHeapFree(heap, 0, nullptr));
    std::vector<std::thread> threads;
    for (int i=0;i<4;i++) threads.emplace_back([=]{
        for (size_t size=0;size<129;size++) {
            auto* p = static_cast<unsigned char*>(KernelHeapAlloc(i%2 ? heap : nullptr, HEAP_ZERO_MEMORY, size));
            assert(p && !(reinterpret_cast<uintptr_t>(p)&15));
            for(size_t j=0;j<size;j++) assert(!p[j]);
            memset(p, 0x97, size);
            assert(KernelHeapFree(heap,0,p));
        }
    });
    for (auto& thread : threads) thread.join();
    std::puts("PASS: native query mapping, bounds, protection, image fallback, CRT heap and concurrency");
}
