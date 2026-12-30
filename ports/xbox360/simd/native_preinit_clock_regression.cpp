#include <cassert>
#include <cmath>
#include <cstdio>

double HostSeconds();
double HostGameSeconds();
extern "C" void D3DDevice_BlockUntilVerticalBlank();

// Eseguire prima di Direct3D_CreateDevice. Richiede le reali API kernel tempo,
// timer ed eventi, non un mock o un device GPU fittizio.
int jet2_native_preinit_clock_regression(){
    const double before=HostSeconds();
    assert(std::isfinite(before)&&before>=0);
    assert(std::isfinite(HostGameSeconds()));
    D3DDevice_BlockUntilVerticalBlank();
    const double after=HostSeconds();
    assert(std::isfinite(after)&&after>=before&&after-before<1.0);
    D3DDevice_BlockUntilVerticalBlank();
    const double again=HostSeconds();
    assert(std::isfinite(again)&&again>=after&&again-after<1.0);
    std::puts("JET2_NATIVE_PREINIT_CLOCK PASS");
    return 0;
}
#ifndef JET2_NATIVE_PREINIT_CLOCK_TEST_NO_MAIN
int main(){return jet2_native_preinit_clock_regression();}
#endif
