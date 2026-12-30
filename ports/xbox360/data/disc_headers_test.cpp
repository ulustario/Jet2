#include "disc_headers.hpp"
#include <array>
#include <cassert>
#include <cstdio>
using namespace jet2::xbox360::disc;
int main() {
    // Buffer deliberatamente disallineato e little-endian, senza asset del gioco.
    const std::array<std::uint8_t, 9> scalar = {0, 0x78,0x56,0x34,0x12, 0,0,0x80,0x3f};
    View v(scalar.data()+1, 8); std::uint16_t s=0; std::uint32_t w=0; float f=0;
    assert(v.le16(0,s) && s == 0x5678);
    assert(v.le32(0,w) && w == 0x12345678);
    assert(v.f32(4,f) && f == 1.0f);
    assert(!v.le32(5,w)); assert(!v.fits(std::size_t(-1),1)); assert(!v.array(0,std::size_t(-1),4));
    std::array<std::uint8_t,24> motion{}; motion[0]=7; motion[1]=1; motion[2]=0x20; motion[3]=0x01; motion[4]=8;
    MotionHeader mh{}; assert(motion_header(View(motion.data(),motion.size()),mh)); assert(mh.frames==0x120 && mh.keys==8 && mh.bones==1);
    assert(!motion_header(View(motion.data(),23),mh)); motion[4]=0; assert(!motion_header(View(motion.data(),motion.size()),mh));
    std::array<std::uint8_t,44> cam{}; cam[0]=12; cam[4]=7; cam[8]=0xc1; cam[9]=1;
    CameraHeader ch{}; assert(camera_header(View(cam.data(),cam.size()),ch)); assert(ch.version==0x1c1 && ch.path==12 && ch.frames==7);
    assert(!camera_header(View(cam.data(),43),ch)); cam[9]=0; assert(!camera_header(View(cam.data(),cam.size()),ch));
    std::array<std::uint8_t,32> tex{}; tex[0]=0xaa; tex[0x14]=0x80; tex[0x15]=0x01; tex[0x16]=0x20; tex[0x18]=0x40; tex[0x1c]=5;
    TextureHeader th{}; assert(texture_header(View(tex.data(),tex.size()),th)); assert(th.key==0xaa && th.width==384 && th.height==32 && th.flags==64 && th.levels==5);
    assert(!texture_header(View(tex.data(),31),th));
    std::puts("PASS: scalar, motion, camera, texture; invalid and unaligned buffers");
}
