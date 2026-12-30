#include "../../../host/host.h"
#include "../../../host/posix/sys.h"
#include <cstdio>
#include <cstring>
#include <fcntl.h>
#include <unistd.h>
extern "C" void HostLogStack(const char*);
void HostGameEvent(const char*,...);
void HostFrameRecord();

int run_diagnostics_probe() {
    sys::Start();
    void* frames[16]{};
    const int found=sys::Backtrace(frames,16);
    if(found<=0||found>16||!frames[0]){std::puts("XENON_DIAG FAIL unwind");return 1;}
    const auto m=sys::ThisMachine();
#ifdef JET2_DIAGNOSTICS_HOST_TEST
    if(m.threads<=0||m.memory<=0)return 2;
    const char* path="jet2_diag_probe.txt";
#else
    if(m.threads!=6||m.memory<0.45||m.memory>0.55)return 2;
    const char* path="game:/jet2_diag_probe.txt";
#endif
    HostLog("diagnostic probe: %d frames, RAM %.1f GiB",found,m.memory);
    HostLogStack("diagnostic unwind");
    HostEvent("diagnostic host marker %d",173);
    HostGameEvent("diagnostic game marker");
    HostFrameRecord();
    char machine[256]{};
    HostMachine(machine,sizeof(machine));
    if(!std::strstr(machine,"Xenon")||!std::strstr(machine,"RAM"))return 3;
    int fd=open(path,O_RDWR|O_CREAT|O_EXCL,0600);
    if(fd<0)return 4; // non toccare file preesistente
    FILE* report=fdopen(fd,"w+");
    if(!report){close(fd);unlink(path);return 5;}
    HostLogCopy(report);
    std::fflush(report);std::rewind(report);
    char line[512];
    bool host=false,game=false,frame=false;
    while(std::fgets(line,sizeof(line),report)){
        host|=std::strstr(line,"diagnostic host marker 173")!=nullptr;
        game|=std::strstr(line,"diagnostic game marker")!=nullptr;
        frame|=std::strstr(line,"present frame")!=nullptr;
    }
    std::fclose(report);unlink(path);
    if(!host||!game||!frame)return 6;
    std::puts("XENON_DIAG PASS: native log, current-thread unwind, machine stats, bounded event recorder");
    return 0;
}
#ifndef JET2_INTEGRATED_PROBE
int main(){const int r=run_diagnostics_probe();if(r)std::printf("XENON_DIAG FAIL %d\n",r);return r;}
#endif
