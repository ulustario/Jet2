// Impostazioni audio del motore locale: sono conservate dal salvataggio
// del gioco. Non dipendono da una finestra/launcher o da jsrf.ini desktop.
#include "../video.h"
#include <algorithm>
namespace {
int* field(int which) {
    switch(which) {
    case 0:return &g_options.musicVolume;
    case 1:return &g_options.effectVolume;
    case 2:return &g_options.musicShuffle;
    default:return nullptr;
    }
}
}
extern "C" int HostSoundSetting(int which) {
    auto* value=field(which);
    return value?*value:-1;
}
extern "C" void HostSoundSettingSet(int which,int value) {
    auto* setting=field(which);
    if(setting) *setting=std::clamp(value,0,which==2?2:100);
}
