// Aggregated deterministic asset fixture gate; not the game executable.
#include <cstdio>
#ifdef NDEBUG
#error Fixture checks must remain enabled
#endif
#ifdef JET2_ASSET_FIXTURE_PPC
#include "xsdk/log.h"
static_assert(sizeof(void*)==4 && __BYTE_ORDER__==__ORDER_BIG_ENDIAN__,"PPC32 big-endian target");
#endif
static void mark(const char* line){
#ifdef JET2_ASSET_FIXTURE_PPC
    xsdk_log_write(line);
#else
    std::puts(line);
#endif
}
int run_mission_bin_endian_test();
int run_enemy_endian_test();
int run_effect_endian_test();
int run_misc_dat_endian_test();
int run_mark_endian_test();
int run_event_assets_endian_test();
int run_dense_assets_test();
int main(){
    struct Case {int(*run)();const char* marker;};
    const Case cases[]={
        {run_mission_bin_endian_test,"JET2_ASSET_MISSION PASS"},
        {run_enemy_endian_test,"JET2_ASSET_ENEMY PASS"},
        {run_effect_endian_test,"JET2_ASSET_EFFECT PASS"},
        {run_misc_dat_endian_test,"JET2_ASSET_MISC PASS"},
        {run_mark_endian_test,"JET2_ASSET_MARK PASS"},
        {run_event_assets_endian_test,"JET2_ASSET_EVENT PASS"},
        {run_dense_assets_test,"JET2_ASSET_DENSE PASS"},
    };
    for(const auto& c:cases){
        if(c.run()!=0){mark("JET2_ASSET_FIXTURE FAIL");return 1;}
        mark(c.marker);
    }
    mark("JET2_ASSET_FIXTURE PASS");
    return 0;
}
