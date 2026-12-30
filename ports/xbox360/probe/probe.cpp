// Prova PowerPC indipendente dal gioco; usa i decoder condivisi con il port.
#include <cstdint>
#include <cstddef>
#include "../../../src/JSRF/Files/Xbox360GrindPath.hpp"
#include "xsdk/log.h"
#include "../audio_input/native_io.hpp"
#include "../gpu/xenos_bootstrap.hpp"
int run_page_probe();
int run_virtual_memory_probe();
int run_curve_regression();
int run_section_motion_test();
int run_camera_endian_test();
int run_dsp_endian_test();
static int platform_probe();
static_assert(sizeof(void*) == 4, "Il target deve usare puntatori a 32 bit");
static_assert(__BYTE_ORDER__ == __ORDER_BIG_ENDIAN__, "Il target deve essere big endian");
using namespace jet2::xbox360::disc;
struct Vec { float x,y,z; };
struct Node { Vec pos,normal; };
struct Record { Node* nodes; std::uint32_t nodeCnt,flags; };
static_assert(sizeof(Node)==24 && sizeof(Record)==12, "Layout console");
static volatile std::uint32_t test_word = 0x12345678;
static volatile float test_float = -2.0f;
static void put32(std::uint8_t* p, std::uint32_t x) {
    for (unsigned i=0; i<4; ++i) p[i]=static_cast<std::uint8_t>(x>>(8*i));
}
static int fail(const char* msg) { xsdk_log_write(msg); return 1; }
int main() {
    // I valori volatili sono letti a runtime: il test non è un mero static_assert.
    std::uint8_t scalar[9] = {};
    auto w=test_word;
    put32(scalar+1,w);
    const float f=test_float;
    std::uint32_t bits=0; std::memcpy(&bits,&f,4); put32(scalar+5,bits);
    View v(scalar+1,8);
    std::uint16_t a=0; std::uint32_t b=0; float c=0;
    if (!v.le16(0,a) || a!=0x5678 || !v.le32(0,b) || b!=0x12345678 ||
        !v.f32(4,c) || c!=-2.0f || v.le32(5,b) || v.array(0,std::size_t(-1),4))
        return fail("FAIL: scalar runtime");
    xsdk_log_write("Jet2 probe: puntatori 32 bit, PowerPC big endian; decodifica LE32 OK");

    std::uint8_t motion[24]={7,1,0x20,1,8}; MotionHeader mh{};
    if (!motion_header(View(motion,sizeof(motion)),mh) || mh.frames!=0x120 || mh.keys!=8 || mh.bones!=1 ||
        motion_header(View(motion,23),mh)) return fail("FAIL: motion header");
    std::uint8_t cam[44]={12,0,0,0,7,0,0,0,0xc1,1}; CameraHeader ch{};
    if (!camera_header(View(cam,sizeof(cam)),ch) || ch.version!=0x1c1 || ch.path!=12 || ch.frames!=7 ||
        camera_header(View(cam,43),ch)) return fail("FAIL: camera header");
    std::uint8_t tex[32]={}; tex[0]=0xaa; tex[0x14]=0x80; tex[0x15]=1; tex[0x16]=0x20; tex[0x18]=0x40; tex[0x1c]=5;
    TextureHeader th{};
    if (!texture_header(View(tex,sizeof(tex)),th) || th.width!=384 || th.height!=32 || th.flags!=64 || th.levels!=5 ||
        texture_header(View(tex,31),th)) return fail("FAIL: texture header");
    xsdk_log_write("PASS: Motion Camera Texture headers");

    // Stesso decoder usato dal loader reale WideStage.cpp, con un record sintetico.
    std::uint8_t raw[37]={}; auto* record=raw+1;
    put32(record,12); put32(record+4,1); put32(record+8,w);
    put32(record+12,0x3f800000); put32(record+16,bits); put32(record+20,0x40400000);
    put32(record+28,0x3f800000);
    auto* r=build_grind_path<Record,Node>(record,36);
    if (!r || r->flags!=0x12345678 || r->nodeCnt!=1 || !r->nodes) {
        ::operator delete(r); return fail("FAIL: grind path header");
    }
    const bool owned = r->nodes==reinterpret_cast<Node*>(r+1);
    std::memset(record,0,36);
    bool valid=owned && r->nodes[0].pos.x==1.0f && r->nodes[0].pos.y==-2.0f &&
        r->nodes[0].pos.z==3.0f && r->nodes[0].normal.y==1.0f;
    ::operator delete(r);
    if (!valid) return fail("FAIL: grind path data/ownership");
    put32(record,12); put32(record+4,1); put32(record+8,w);
    r=build_grind_path<Record,Node>(record,35);
    valid=r && !r->nodes && r->nodeCnt==0 && r->flags==w;
    ::operator delete(r);
    if (!valid) return fail("FAIL: truncated grind path");
    xsdk_log_write("JET2_DATA_PROBE PASS: scalar, motion, camera, texture, grind path, allocation");
    return platform_probe();
}
static int platform_probe() {
    // Verifica estesa: legge/scrive entrambe le rappresentazioni con valori runtime.
    std::uint8_t raw[20]{};
    volatile std::uint64_t source=UINT64_C(0x0123456789ABCDEF);
    const auto value=source;
    Writer w(raw,sizeof raw); View v(raw,sizeof raw);
    std::uint64_t decoded=0;
    if (!w.integer(1,Order::Big,value) || !w.integer(9,Order::Little,value) ||
        raw[1]!=0x01 || raw[8]!=0xEF || raw[9]!=0xEF || raw[16]!=0x01 ||
        !v.be64(1,decoded) || decoded!=value || !v.le64(9,decoded) || decoded!=value)
        return fail("FAIL: endian toolkit 64-bit");
    xsdk_log_write("PASS: toolkit endian BE/LE 64-bit runtime");
    if (run_page_probe()!=0) return 1;
    if (run_virtual_memory_probe()!=0) return 1;
    if (run_curve_regression()!=0) return 1;
    if (run_section_motion_test()!=0) return 1;
    if (run_camera_endian_test()!=0) return 1;
    if (run_dsp_endian_test()!=0) return 1;
    xsdk_log_write("JET2_EXTENDED_PROBE PASS: virtual memory ABI, curve, motion, DSP endian");
    using namespace jet2::xbox360::io;
    INPUT_GAMEPAD gamepad{};
    gamepad.buttons=INPUT_GAMEPAD_A|INPUT_GAMEPAD_DPAD_UP;
    gamepad.right_trigger=86; gamepad.thumb_ly=32767;
    const auto state=to_pad(gamepad);
    if (!state.connected || state.buttons!=(1<<pads::A|1<<pads::UP|1<<pads::RT) ||
        state.ly!=32767 || read_pad(-1).connected || read_pad(4).connected)
        return fail("FAIL: pad mapping");
    SpeakerLayout stereo{},surround{};
    if (!speaker_layout(XSDK_AUDIO_SPEAKERS_STEREO,stereo) || stereo.channels!=2 ||
        !speaker_layout(XSDK_AUDIO_SPEAKERS_SURROUND,surround) || surround.channels!=6)
        return fail("FAIL: speaker mapping");
    xsdk_log_write("PASS: pad and speaker mapping (synthetic input)");
    // Verifica sul layer reale linkato staticamente. Non apre la GPU né presenta un frame.
    using namespace jet2::xbox360::graphics;
    VkInstance instance=VK_NULL_HANDLE;
    if (create_instance(vkGetInstanceProcAddr,true,instance)!=VK_SUCCESS || !instance)
        return fail("FAIL: Vulkan 1.0 instance");
    VkPhysicalDevice physical=VK_NULL_HANDLE;
    if (physical_device(vkGetInstanceProcAddr,instance,physical)!=VK_SUCCESS) {
        vkDestroyInstance(instance,nullptr); return fail("FAIL: Vulkan physical device");
    }
    VkPhysicalDeviceProperties props{};
    vkGetPhysicalDeviceProperties(physical,&props);
    VkPhysicalDeviceFeatures available{};
    vkGetPhysicalDeviceFeatures(physical,&available);
    std::uint32_t count=0;
    vkGetPhysicalDeviceQueueFamilyProperties(physical,&count,nullptr);
    VkQueueFamilyProperties queue{};
    if (count==1) vkGetPhysicalDeviceQueueFamilyProperties(physical,&count,&queue);
    bool valid=VK_API_VERSION_MAJOR(props.apiVersion)==1 && VK_API_VERSION_MINOR(props.apiVersion)==0 &&
        available.samplerAnisotropy && count==1 && queue.queueCount==1 &&
        (queue.queueFlags & VK_QUEUE_GRAPHICS_BIT) &&
        !vkGetInstanceProcAddr(instance,"vkGetPhysicalDeviceFeatures2");
    vkDestroyInstance(instance,nullptr);
    if (!valid) return fail("FAIL: Vulkan 1.0 capabilities");
    xsdk_log_write("PASS: real Vulkan4Xenon instance and device capabilities (no GPU rendering)");
    xsdk_log_write("JET2_PLATFORM_PROBE PASS: endian, memory, pad, Vulkan 1.0");
    return 0;
}
