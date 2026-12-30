#include "wide_ownership_checks.hpp"
#include <cstdio>
int run_wide_ownership_probe(){
    const int result=jet2::xbox360::test::ownership_check();
    if(result)std::printf("XENON_WIDEOWN FAIL %d\n",result);
    else std::puts("XENON_WIDEOWN PASS: range ownership, dedup, batch release, nested child lifetime, address limit");
    return result;
}
#ifndef JET2_INTEGRATED_PROBE
int main(){return run_wide_ownership_probe();}
#endif
