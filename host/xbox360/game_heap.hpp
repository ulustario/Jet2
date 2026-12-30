#pragma once
#include <cstddef>
namespace jet2::xbox360 {
// Heap XAPI esplicito, non allocator globale. I puntatori nativi del CRT restano separati.
void* GameHeapAllocate(std::size_t bytes);
bool GameHeapRelease(void* block);
bool GameHeapSize(const void* block, std::size_t& bytes);
}
