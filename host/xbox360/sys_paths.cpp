#include "executable_path.hpp"
#include <xsdk/kernel.h>
namespace sys {
std::string Executable() {
    return jet2::xbox360::executable_path(ExLoadedCommandLine);
}
}
