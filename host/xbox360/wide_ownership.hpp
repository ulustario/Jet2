#pragma once
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <limits>
#include <unordered_set>
#include <vector>
#include <pthread.h>

namespace jet2::xbox360 {
// Registro dei derivati costruiti da un file. Il source è un indirizzo INTERNO
// al suo blocco, il built è un'allocazione CRT distinta, size solo se nota.
class WideOwnership {
    struct Record { std::uintptr_t source; void* built; std::size_t bytes; };
    pthread_mutex_t mutex_=PTHREAD_MUTEX_INITIALIZER;
    struct Guard {
        pthread_mutex_t& mutex;
        explicit Guard(pthread_mutex_t& m):mutex(m){if(pthread_mutex_lock(&mutex)!=0)std::abort();}
        ~Guard(){if(pthread_mutex_unlock(&mutex)!=0)std::abort();}
    };
    std::vector<Record> records_;
    std::unordered_set<void*> allocated_;
    auto lower(std::uintptr_t address) {
        return std::lower_bound(records_.begin(),records_.end(),address,
            [](const Record& r,std::uintptr_t a){return r.source<a;});
    }
    static bool includes(std::uintptr_t base,std::size_t bytes,std::uintptr_t address) noexcept {
        // Evita overflow di base+bytes, anche all'estremo 32 bit.
        return address>=base && address-base<bytes;
    }
public:
    WideOwnership()=default;
    WideOwnership(const WideOwnership&)=delete;
    WideOwnership& operator=(const WideOwnership&)=delete;
    ~WideOwnership(){if(pthread_mutex_destroy(&mutex_)!=0)std::abort();}
    // Stesso built e source: idempotente. Built diverso da source; se una
    // dimensione era ignota può diventare esplicita, ma non diminuire arbitrariamente.
    bool own(const void* source,void* built,std::size_t bytes=0) {
        if(!built)return true;
        const auto address=reinterpret_cast<std::uintptr_t>(source);
        const auto child=reinterpret_cast<std::uintptr_t>(built);
        if(!address||address==child||(bytes && (bytes-1>UINTPTR_MAX-child || includes(child,bytes,address))))return false;
        Guard guard(mutex_);
        const auto inserted=allocated_.find(built);
        if(inserted!=allocated_.end()) {
            auto begin=lower(address);
            for(auto it=begin;it!=records_.end()&&it->source==address;++it) {
                if(it->built==built) {
                    if(it->bytes && bytes && it->bytes!=bytes)return false;
                    if(bytes)it->bytes=bytes;
                    return true;
                }
            }
            return false; // uno stesso oggetto non appartiene a due file
        }
        // Prenota il vettore prima dell'insieme: inserire Record (banale) non
        // alloca dopo il reserve. Le eccezioni del CRT non lasciano metà record.
        if(records_.size()==records_.capacity()) {
            const auto capacity=records_.capacity();
            if(capacity>records_.max_size()/2)std::abort();
            records_.reserve(capacity?capacity*2:1024);
        }
        allocated_.insert(built);
        records_.insert(lower(address),Record{address,built,bytes});
        return true;
    }
    std::size_t count() {
        Guard guard(mutex_);
        return records_.size();
    }
    // Chiamato PRIMA di liberare il blocco sorgente (VirtualFree o release
    // esplicito per sorgenti native). La cancellazione è atomica rispetto ai
    // registri; le callback avvengono sbloccate. Se size di un derivato è nota,
    // libera ricorsivamente i suoi figli prima di liberare quel derivato.
    template<class Delete>
    void release(void* source,std::size_t bytes,Delete& destroy) {
        if(!source||!bytes)return;
        const auto from=reinterpret_cast<std::uintptr_t>(source);
        // Il chiamante passa un intervallo reale non avvolto.
        if(bytes-1>UINTPTR_MAX-from)std::abort();
        for(;;) {
            Record batch[64]{};
            unsigned taken=0;
            {
                Guard guard(mutex_);
                auto first=lower(from);
                auto end=first;
                while(end!=records_.end()&&taken<64&&includes(from,bytes,end->source)) {
                    batch[taken++]=*end;
                    allocated_.erase(end->built);
                    ++end;
                }
                records_.erase(first,end);
            }
            for(unsigned i=0;i<taken;++i) {
                if(batch[i].bytes)release(batch[i].built,batch[i].bytes,destroy);
                destroy(batch[i].built);
            }
            if(taken<64)return;
        }
    }
};
}
