// Primo port offline: sorgenti audio del gioco locale, niente cartella
// musicale personalizzata del launcher. Le API dichiarano non disponibilita
// anziche fingere di trovare file o stream.
#include <string>

void HostCustomMusicStart() {}
std::wstring HostCustomMusicFile(int) { return {}; }
extern "C" {
int HostCustomMusicMode(void) { return 0; }
int HostCustomMusicCount(void) { return 0; }
int HostCustomMusicPath(int,char* out,int size) {
    if(out && size>0) out[0]=0;
    return 0;
}
int HostCustomMusicTitle(int,char* out,int size) {
    if(out && size>0) out[0]=0;
    return 0;
}
unsigned HostCustomMusicKey(int) { return 0x1e; } // fallback originale per song assente
int HostCustomMusicFind(unsigned) { return 0x1e; }
}
