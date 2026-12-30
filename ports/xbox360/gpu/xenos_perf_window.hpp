#pragma once
#include <array>
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
namespace jet2::xbox360::perf {
constexpr unsigned Frames=120,MinimumSceneFrames=30;
enum Metric : unsigned { FrameInterval, WorkBeforePresent, Compose, Pace, Present, RenderThreadVBlank, MetricCount };
struct SceneKey {
    int flow=-1,chapter=-1,mission=-1,character=-1;
    bool stage=false,menu=false;
    bool operator==(const SceneKey& o) const {
        return flow==o.flow&&chapter==o.chapter&&mission==o.mission&&character==o.character&&stage==o.stage&&menu==o.menu;
    }
};
struct Counts {
    std::uint64_t draws=0,source_vertex_bytes=0,source_index_bytes=0,source_constant_bytes=0;
    std::uint64_t pipeline_hits=0,pipeline_misses=0,sampler_hits=0,sampler_misses=0,uniform_allocations=0;
    std::uint64_t geometry_hits=0,geometry_misses=0,geometry_evictions=0,geometry_retained_bytes=0;
    bool geometry_counters=false;
    std::uint32_t vblanks=0,flips=0,missed=0,late=0;
    // Un frame può includere più vblank fisici. Questi sono delta reali.
};
struct Frame {
    std::array<double,MetricCount> ms{};
    Counts counts{};
};
struct Distribution {
    double mean=0,sd=0,p50=0,p95=0,p99=0,max=0;
};
struct Report {
    SceneKey scene{};unsigned frames=0;std::array<Distribution,MetricCount> metrics{};
    std::array<unsigned,7> interval_hist{}; // <=8.33,16.67,25,33.33,50,100, >100 ms
    Counts total{};
};
struct Accumulator {
    std::array<double,Frames> values{};
    unsigned size=0;double mean=0,m2=0,maximum=0;
    void add(double v) {
        values[size++]=v;const double d=v-mean;mean+=d/size;m2+=d*(v-mean);maximum=std::max(maximum,v);
    }
    Distribution report() const {
        if(!size)return {};
        auto sorted=values;std::sort(sorted.begin(),sorted.begin()+size);
        auto quantile=[&](unsigned percent){return sorted[(percent*size+99)/100-1];};
        return {mean,size>1?std::sqrt(std::max(0.0,m2/(size-1))):0.0,
                quantile(50),quantile(95),quantile(99),maximum};
    }
};
class Window {
    SceneKey key{};unsigned size=0;Counts total{};
    std::array<Accumulator,MetricCount> statistics{};std::array<unsigned,7> hist{};
    void reset(const SceneKey& scene) {key=scene;size=0;total={};statistics={};hist={};}
    void emit(Report& out) const {
        out={};out.scene=key;out.frames=size;out.interval_hist=hist;out.total=total;
        for(unsigned i=0;i<MetricCount;++i)out.metrics[i]=statistics[i].report();
    }
    void add_counts(const Counts& c) {
        total.draws+=c.draws;total.source_vertex_bytes+=c.source_vertex_bytes;total.source_index_bytes+=c.source_index_bytes;
        total.source_constant_bytes+=c.source_constant_bytes;total.pipeline_hits+=c.pipeline_hits;total.pipeline_misses+=c.pipeline_misses;
        total.sampler_hits+=c.sampler_hits;total.sampler_misses+=c.sampler_misses;total.uniform_allocations+=c.uniform_allocations;
        if(c.geometry_counters) {
            total.geometry_counters=true;total.geometry_hits+=c.geometry_hits;total.geometry_misses+=c.geometry_misses;
            total.geometry_evictions+=c.geometry_evictions;
            total.geometry_retained_bytes=std::max(total.geometry_retained_bytes,c.geometry_retained_bytes);
        }
        total.vblanks+=c.vblanks;total.flips+=c.flips;total.missed+=c.missed;total.late+=c.late;
    }
public:
    // Non aggrega intervalli con clock non valido; nessuna allocazione dinamica.
    bool push(const SceneKey& scene,const Frame& f,Report& out) {
        for(double v:f.ms)if(!std::isfinite(v)||v<0)return false;
        bool ready=false;
        if(size&&!(scene==key)) {
            if(size>=MinimumSceneFrames){emit(out);ready=true;}
            reset(scene);
        } else if(!size)key=scene;
        for(unsigned i=0;i<MetricCount;++i)statistics[i].add(f.ms[i]);
        constexpr double limits[]{8.333333,16.666667,25,33.333333,50,100};
        unsigned bin=0;while(bin<6&&f.ms[FrameInterval]>limits[bin])++bin;++hist[bin];
        add_counts(f.counts);++size;
        if(size==Frames){emit(out);reset(scene);ready=true;}
        return ready;
    }
};
inline std::uint64_t delta(std::uint64_t current,std::uint64_t previous) {
    // Un contatore 64 bit azzerato significa ricreazione device, non overflow reale.
    return current>=previous?current-previous:0;
}
inline std::uint32_t delta32(std::uint32_t current,std::uint32_t previous) {return current-previous;}
}
