// Configurazione nativa di prima release: solamente il gioco originale.
// Non legge jsrf.ini del launcher desktop e non cambia i salvataggi audio.
#include "../video.h"
#include "../host.h"

namespace {
HostOptions originalOptions() {
    HostOptions o;
    o.width=640; o.height=480; o.widescreen=false; o.fullscreen=true;
    o.logic=60; o.fpsLimit=60; o.freeLook=false; o.mouseLook=0;
    o.drawDistance=5000; o.objectDistance=500; o.noFog=false;
    o.snow=0; o.anisotropy=1; o.msaa=1; o.renderScale=100;
    o.originalBoost=true; o.vsync=true; o.hdr=false; o.speedNumber=false;
    o.customMusic=0; o.sync=false; o.xboxDsp=0;
    return o;
}
}
HostOptions g_options=originalOptions();
volatile bool g_dumpRequested=false;

// Il dispositivo fisico usa WSI 720p. Le dimensioni qui sono il render guest.
void HostSettleSize(){g_options.width=640;g_options.height=480;g_options.fullscreen=true;}
void HostReadOptions(){
    // Questo target ha un solo profilo; i valori audio/language locali restano
    // disponibili alle API proprie del gioco e non vengono riscritti qui.
    HostSettleSize();
    g_options.logic=60; g_options.snow=0; g_options.originalBoost=true;
}
extern "C" int HostTickRate(void){return g_options.logic;}
extern "C" int HostFreeLook(void){return g_options.freeLook;}
extern "C" int HostCameraRecenter(void){return g_options.cameraRecenter;}
extern "C" int HostStickSens(void){return g_options.stickSens;}
extern "C" int HostCutsceneBars(void){return g_options.bars;}
extern "C" int HostSpeedNumber(void){return g_options.speedNumber;}
extern "C" int HostOriginalBoost(void){return g_options.originalBoost;}
extern "C" int HostCustomMusicSetting(void){return g_options.customMusic;}
extern "C" float HostDrawDistance(void){return g_options.objectDistance/500.0f;}
float HostFarScale(){return g_options.drawDistance/5000.0f;}
extern "C" int HostDisplayWidth(void){return g_options.width;}
extern "C" int HostDisplayHeight(void){return g_options.height;}
extern "C" int HostIsFullscreen(void){return g_options.fullscreen;}
extern "C" int HostLanguageChosen(void){
    // Identico mapping base al port desktop; nessuna lingua mod italiana.
    const int value=g_options.language;
    return value>=0&&value<=4?value:1;
}
extern "C" int HostLanguage(void){return HostLanguageChosen();}
bool HostMouseLook(){return false;} // il controller è gestito dal provider nativo
bool HostBackground(){return false;} // XEX stock, nessuna modalità launcher
