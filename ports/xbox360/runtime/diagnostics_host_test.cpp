#include "../../../host/host.h"
#include <cassert>
#include <cstring>
#include <cstdio>
#include <thread>
#include <vector>
#include <mutex>
#include <unistd.h>
#include <sys/wait.h>
extern std::mutex messages_lock;
extern std::vector<std::string> messages;
int run_diagnostics_probe();
int main(){
    assert(!run_diagnostics_probe());
    std::string huge(2048,'x');
    HostLog("%s",huge.c_str());
    assert(messages.back().size()==511&&messages.back().substr(508)=="...");
    HostDumpOtherThreads();
    assert(messages.back().find("cross-thread unwind not supported")!=std::string::npos);
    for(int i=0;i<600;i++)HostEvent("seq_marker_%d",i);
    auto* out=tmpfile();assert(out);
    HostLogCopy(out);std::fflush(out);std::rewind(out);
    char line[256];bool latest=false,old=false;
    while(std::fgets(line,sizeof(line),out)){
        latest|=std::strstr(line,"seq_marker_599")!=nullptr;
        old|=std::strstr(line,"seq_marker_0\n")!=nullptr;
    }
    std::fclose(out);assert(latest&&!old);
    std::vector<std::thread> threads;
    for(int i=0;i<4;i++)threads.emplace_back([=]{for(int j=0;j<125;j++)HostEvent("thread-%d/%d",i,j);});
    for(auto& thread:threads)thread.join();
    // Fatale deve terminare veramente con status 1; test elevato in processo separato.
    const pid_t child=fork();assert(child>=0);
    if(!child)HostFatal("expected synthetic failure %d",17);
    int status=0;assert(waitpid(child,&status,0)==child&&WIFEXITED(status)&&WEXITSTATUS(status)==1);
    std::puts("PASS: bounded logs, wrap, multithread events, actual fatal status, no fake cross-thread trace");
}
