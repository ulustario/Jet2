#include "xenos_perf_window.hpp"
#include <cassert>
#include <limits>
using namespace jet2::xbox360::perf;
int main() {
    Window w;Frame f;Report report;SceneKey a{},b{};b.flow=1;
    f.counts.draws=10;f.counts.geometry_counters=true;f.counts.geometry_hits=3;
    for(unsigned i=1;i<=120;++i) {
        f.ms[FrameInterval]=i;f.counts.geometry_retained_bytes=i*100;
        assert(w.push(a,f,report)==(i==120));
    }
    assert(report.frames==120&&report.total.draws==1200&&report.total.geometry_hits==360);
    assert(report.total.geometry_retained_bytes==12000);
    auto d=report.metrics[FrameInterval];
    assert(d.p50==60&&d.p95==114&&d.p99==119&&d.max==120&&d.mean==60.5&&d.sd>34);
    unsigned n=0;for(auto v:report.interval_hist)n+=v;assert(n==120);
    for(unsigned i=0;i<29;++i)assert(!w.push(a,f,report));
    assert(!w.push(b,f,report)); // brevi transizioni non producono spam.
    for(unsigned i=1;i<30;++i)assert(!w.push(b,f,report));
    assert(w.push(a,f,report)&&report.scene==b&&report.frames==30);
    f.ms[FrameInterval]=std::numeric_limits<double>::quiet_NaN();
    assert(!w.push(a,f,report));assert(delta(1,2)==0&&delta32(1,0xffffffffu)==2);
}
