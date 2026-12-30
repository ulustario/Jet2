#include <cstdio>
#include <cstdlib>
[[noreturn]] void HostFatal(const char* message, ...) {
    std::fprintf(stderr, "%s\n", message);
    std::abort();
}
