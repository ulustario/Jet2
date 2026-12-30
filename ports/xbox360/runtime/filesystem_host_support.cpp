// Host test only: target path source reads the loader's command line symbol.
#include "../../../host/xbox360/executable_path.hpp"
#include <cassert>
#include <cstdio>
#include <cstdlib>
extern "C" const char* const ExLoadedCommandLine = "\"default.xex\"";
[[noreturn]] void HostFatal(const char* message, ...) { std::fprintf(stderr,"%s\n",message);std::abort(); }
