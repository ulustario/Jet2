#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstdint>
#include <xsdk/kernel.h>

#if !defined(JET2_XBOX360_TARGET) || !defined(__BYTE_ORDER__) || __BYTE_ORDER__ != __ORDER_BIG_ENDIAN__
#error "Gate clock eseguibile solo su Xbox 360 PPC32 big-endian"
#endif
static_assert(sizeof(void*)==4,"ABI Xbox 360 PPC32 richiesta");
#ifdef NDEBUG
#error "Non disattivare gli assert del gate"
#endif

int jet2_native_preinit_clock_regression();
double HostSeconds();
double HostGameSeconds();
unsigned long HostTicks();
extern "C" void HostStockLogicTick(void);
extern "C" void D3DDevice_BlockUntilVerticalBlank();

int main(){
    DbgPrint("JET2_PREINIT_PHASE: main entered\n");
    int result=jet2_native_preinit_clock_regression();
    if(result)return result;
    DbgPrint("JET2_PREINIT_PHASE: monotonic regression completed\n");
    // Il clock deve avanzare e attendere davvero: un timer/funzione vuota
    // supererebbe una verifica di sola monotonicità. Non è un test di
    // vblank hardware; la WSI non è stata creata in questo eseguibile.
    constexpr unsigned waits=4;
    double start=HostSeconds(), previous=start;
    assert(std::isfinite(start)&&start>=0.0);
    assert(HostGameSeconds()==0.0); // nessun tick di gioco eseguito
    for(unsigned i=0;i<waits;++i){
        D3DDevice_BlockUntilVerticalBlank();
        double now=HostSeconds();
        assert(std::isfinite(now)&&now>=previous&&now-previous<1.0);
        previous=now;
    }
    const double elapsed=previous-start;
    DbgPrint("JET2_PREINIT_PHASE: four pacing waits completed\n");
    // Quattro attese consecutive a REFRESH=59.94 devono richiedere
    // tempo reale, anche se la prima fosse al limite del periodo e
    // il runner host avesse jitter. Niente misura prestazioni.
    assert(elapsed>=0.015&&elapsed<2.0);
    assert(HostGameSeconds()==0.0);
    std::printf("JET2_NATIVE_PREINIT_PACING PASS (%f s)\n",elapsed);
    // Test del vero provider clock dopo pacing senza GPU: una chiamata
    // equivale a un tick, altre attese non contano come simulazione.
    assert(HostTicks()==0);
    HostStockLogicTick();
    assert(HostTicks()==1&&std::fabs(HostGameSeconds()-1.0/60.0)<1e-12);
    D3DDevice_BlockUntilVerticalBlank();
    assert(HostTicks()==1);
    HostStockLogicTick();
    assert(HostTicks()==2&&std::fabs(HostGameSeconds()-2.0/60.0)<1e-12);
    std::puts("JET2_NATIVE_STOCK_LOGIC_CLOCK PASS");
    return 0;
}
