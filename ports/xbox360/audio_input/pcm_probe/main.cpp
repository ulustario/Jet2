#include <cstdio>
int jet2_pcm_test();
int jet2_riff_test();
int jet2_wave_bank_test();
int main() {
    if (jet2_pcm_test() || jet2_riff_test() || jet2_wave_bank_test()) return 1;
    std::puts("JET2_PCM_RIFF PASS");
    return 0;
}
