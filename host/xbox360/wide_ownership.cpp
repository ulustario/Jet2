#include "wide_ownership.hpp"
#include <new>
extern "C" void HostMissionBuiltFreed(void* built);
namespace {
jet2::xbox360::WideOwnership& registry() {
    // Come il registro desktop, vive fino alla fine del processo. Alcuni
    // distruttori statici precedono la prima costruzione del registro e
    // possono quindi rilasciare file anche durante il teardown del CRT.
    alignas(jet2::xbox360::WideOwnership) static unsigned char storage[sizeof(jet2::xbox360::WideOwnership)];
    static auto* value=new (storage) jet2::xbox360::WideOwnership;
    return *value;
}
}
void WideOwn(const void* source,void* built) {
    if(!registry().own(source,built))std::abort();
}
void WideOwnSized(const void* source,void* built,std::size_t builtBytes) {
    if(!builtBytes&&built)std::abort();
    if(!registry().own(source,built,builtBytes))std::abort();
}
void WideBlockFreed(void* block,std::size_t bytes) {
    auto destroy=[](void* built) {
        HostMissionBuiltFreed(built);
        ::operator delete(built); // CRT nativo, non wrapper globale
    };
    registry().release(block,bytes,destroy);
}
// Diagnostica del registro reale, utile anche in un report dei leak.
std::size_t WideOwnershipTrackedCount() { return registry().count(); }
