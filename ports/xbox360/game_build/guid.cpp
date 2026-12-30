// Valori standard definiti dalle due unità XDK/Uuid/cguid.c e unknwn.c.
// Qui il campo Data1 ha sempre 32 bit anche quando il compilatore host è LP64.
#include "xtl_abi.hpp"
extern "C" const IID IID_IUnknown = {0,0,0,{0xc0,0,0,0,0,0,0,0x46}};
extern "C" const IID IID_IClassFactory = {1,0,0,{0xc0,0,0,0,0,0,0,0x46}};
extern "C" const IID IID_AsyncIUnknown = {0x000e0000,0,0,{0xc0,0,0,0,0,0,0,0x46}};
extern "C" const GUID GUID_NULL = {0,0,0,{0,0,0,0,0,0,0,0}};
