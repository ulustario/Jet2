#pragma once
#include "../../../src/JSRF/Files/Xbox360SaveCodec.hpp"
#include <vector>
extern "C" int HostCheckSaveFile(const char*,unsigned);
extern "C" int HostReadSaveFile(const char*,void*,unsigned);
extern "C" int HostWriteSaveFile(const char*,const void*,unsigned);
namespace jet2::xbox360::test {
inline int save_file_check(){
    using namespace jet2::xbox360::save;
    constexpr char path[]="U:\\JSRFDATA.SAV";
    constexpr char temp[]="U:\\JSRFDATA.SAV.tmp";
    if(HostCheckSaveFile(path,file_bytes)!=0)return 60;
    std::vector<std::uint8_t> native(file_bytes),plain(sd_bytes),got(file_bytes,0x52),prior;
    std::memcpy(native.data(),"JSRF",4);
    write32(native.data()+0x1c,1,native_order());write32(native.data()+0x20,3,native_order());
    write32(native.data()+0x24,0x1234,native_order());
    write32(plain.data(),3,native_order());
    write32(plain.data()+scores_start,0x88776655,native_order());
    plain[scores_start+4]=7;
    Key key;
    for(unsigned i=0;i<8;i++){key.lane[i]=static_cast<std::uint8_t>(7-i);key.bit[i]=static_cast<std::uint8_t>((i+3)&7);}
    for(unsigned i=0;i<32;i++)key.rotate[i]=static_cast<std::uint8_t>(i*31);
    if(!encode_slot(plain.data(),native_order(),key,native.data()+header_bytes,slot_bytes))return 61;
    if(!HostWriteSaveFile(path,native.data(),file_bytes)||HostCheckSaveFile(path,file_bytes)!=1||
       !HostReadSaveFile(path,got.data(),file_bytes)||got!=native)return 62;
    unsigned n=0;
    auto* whole=static_cast<unsigned char*>(HostDiscFileWhole(path,&n));
    if(!whole||n!=file_bytes+20){HostDiscFileFree(whole);return 63;}
    const bool canonical=valid_disk_payload(whole+20,file_bytes)&&
        whole[20+0x24]==0x34&&whole[20+0x25]==0x12&&whole[20+0x26]==0&&whole[20+0x27]==0;
    HostDiscFileFree(whole);
    if(!canonical)return 64;
    // Temp preesistente: nuovo save rifiutato, precedente e temp restano intatti.
    HANDLE h=CreateFileA(temp,GENERIC_WRITE,0,nullptr,CREATE_NEW,0,nullptr);
    if(h==INVALID_HANDLE_VALUE)return 65;
    const unsigned char marker=0x9a;DWORD done=0;
    const bool written=HostWriteFile(h,&marker,1,&done,nullptr)&&done==1;
    CloseHandle(h);if(!written)return 66;
    prior=native;write32(native.data()+0x24,0x9999,native_order());
    if(HostWriteSaveFile(path,native.data(),file_bytes)||HostCheckSaveFile(path,file_bytes)!=1||
       !HostReadSaveFile(path,got.data(),file_bytes)||got!=prior)return 67;
    whole=static_cast<unsigned char*>(HostDiscFileWhole(temp,&n));
    const bool temp_intact=whole&&n==1&&whole[0]==marker;
    HostDiscFileFree(whole);
    if(!temp_intact||!DeleteFileW(L"game:/jet2_storage_probe/save/JSRFDATA.SAV.tmp"))return 68;
    // Rinomina sostitutiva vera dopo flush, modifica metadata e mantiene payload.
    if(!HostWriteSaveFile(path,native.data(),file_bytes)||!HostReadSaveFile(path,got.data(),file_bytes)||got!=native)return 69;
    h=CreateFileA(path,GENERIC_WRITE,0,nullptr,OPEN_EXISTING,0,nullptr);
    if(h==INVALID_HANDLE_VALUE)return 70;
    OVERLAPPED at{};at.Offset=20+0x24;
    const unsigned char changed=0x22;
    const bool corrupted=HostWriteFile(h,&changed,1,&done,&at)&&done==1;
    CloseHandle(h);
    if(!corrupted||HostCheckSaveFile(path,file_bytes)!=-1)return 71;
    std::fill(got.begin(),got.end(),0x52);
    if(HostReadSaveFile(path,got.data(),file_bytes)||got[0]!=0x52)return 72;
    if(!HostWriteSaveFile(path,native.data(),file_bytes)||HostCheckSaveFile(path,file_bytes)!=1)return 73;
    if(XDeleteSaveGame("U:\\",u"JSRF Game Save Data")||HostCheckSaveFile(path,file_bytes)!=0)return 74;
    std::puts("XENON_SAVEFILE PASS: canonical header+slots, exact signature, temp collision preserves old, atomic replacement, corruption rejection");
    return 0;
}
}
