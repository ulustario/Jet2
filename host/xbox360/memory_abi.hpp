#pragma once
#include <cstddef>
#include <cstdint>

// ABI delle funzioni effettive di host/posix/memory.cpp; selezionare la versione Xbox 360
// al posto della versione PC. Non esporta allocator CRT né rimpiazza malloc/new.
extern "C" {
void* HostLowAlloc(void* address, std::size_t bytes, std::uint32_t type, std::uint32_t protection);
void* KernelVirtualAlloc(void* address, std::size_t bytes, std::uint32_t type, std::uint32_t protection);
int KernelVirtualFree(void* address, std::size_t bytes, std::uint32_t type);
int VirtualProtect(void* address, std::size_t bytes, std::uint32_t protection, std::uint32_t* old);
bool HostOwns(const void* address);
std::size_t HostVirtualRunBytes(const void* base);
bool HostVirtualReadable(const void* address, std::size_t bytes);
}
