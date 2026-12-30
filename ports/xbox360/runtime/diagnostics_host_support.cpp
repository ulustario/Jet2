// Mocks only xsdk log endpoint and thread inventory on Linux.
// The log formatter/ring/unwinder/time/machine code is the actual target implementation.
#include "../../../host/host.h"
#include <xsdk/log.h>
#include <cassert>
#include <cstdio>
#include <cstdarg>
#include <cstring>
#include <vector>
#include <mutex>
std::mutex messages_lock;
std::vector<std::string> messages;
extern "C" void xsdk_log_write(const char* fmt,...) {
    char line[1024];va_list args;va_start(args,fmt);
    std::vsnprintf(line,sizeof(line),fmt,args);va_end(args);
    std::lock_guard<std::mutex> guard(messages_lock);
    messages.emplace_back(line);
}
extern "C" const char* xsdk_log_path(){return nullptr;}
int KernelFrames(void*,void**,int){return 0;}
void KernelOtherThreads(void(*each)(void*,unsigned,int)){each(reinterpret_cast<void*>(4),42,0);}
