#include <cstdio>
int jet2_pcm_test();
int jet2_riff_test();
int jet2_wave_bank_test();
int jet2_event_dat_test();
int jet2_event_scene_test();
int main() {
    if (jet2_pcm_test() || jet2_riff_test() || jet2_wave_bank_test() || jet2_event_dat_test() || jet2_event_scene_test()) return 1;
    std::puts("JET2_PCM_RIFF PASS");
    return 0;
}
