#include <cassert>
#include <cmath>
#include <cstdio>
#ifdef JET2_XBOX360_TARGET
#include <xsdk/kernel.h>
static void PreinitPhase(const char* label){DbgPrint("JET2_PREINIT_PHASE: %s\n",label);}
#else
static void PreinitPhase(const char*){}
#endif

double HostSeconds();
double HostGameSeconds();
extern "C" void D3DDevice_BlockUntilVerticalBlank();

// Eseguire prima di Direct3D_CreateDevice. Richiede le reali API kernel tempo,
// timer ed eventi, non un mock o un device GPU fittizio.
int jet2_native_preinit_clock_regression(){
    PreinitPhase("before first HostSeconds");
    const double before=HostSeconds();
    PreinitPhase("first HostSeconds returned");
    assert(std::isfinite(before)&&before>=0);
    assert(std::isfinite(HostGameSeconds()));
    PreinitPhase("HostGameSeconds returned, entering first wait");
    D3DDevice_BlockUntilVerticalBlank();
    const double after=HostSeconds();
    PreinitPhase("first wait returned");
    assert(std::isfinite(after)&&after>=before&&after-before<1.0);
    D3DDevice_BlockUntilVerticalBlank();
    const double again=HostSeconds();
    PreinitPhase("second wait returned");
    assert(std::isfinite(again)&&again>=after&&again-after<1.0);
    std::puts("JET2_NATIVE_PREINIT_CLOCK PASS");
    return 0;
}
#ifndef JET2_NATIVE_PREINIT_CLOCK_TEST_NO_MAIN
int main(){return jet2_native_preinit_clock_regression();}
#endif
