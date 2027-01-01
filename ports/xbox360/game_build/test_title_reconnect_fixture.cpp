#include "JSRF/Files/Xbox360MissionBin.hpp"
#include "JSRF/Files/Xbox360Map.hpp"
#include <cassert>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>
#include <vector>
using namespace jet2::xbox360::disc;
using Bytes=std::vector<uint8_t>;
struct RawDelete{void operator()(void* p)const{::operator delete(p);}};
using Raw=std::unique_ptr<uint8_t,RawDelete>;
template<class T>T get(const void* p,size_t at){T v{};std::memcpy(&v,static_cast<const uint8_t*>(p)+at,sizeof v);return v;}
static Bytes read(const std::string& path){std::ifstream f(path,std::ios::binary);assert(f);return Bytes(std::istreambuf_iterator<char>(f),{});}
int main(int argc,char** argv){
 assert(argc==2);std::string root=argv[1];
 auto bin=read(root+"/Media/Mission/mssn0101.bin");MissionBinPlan plan;
 assert(mission_bin_plan(bin.data(),bin.size(),plan));Bytes out(bin.size());
 assert(normalize_mission_bin(bin.data(),bin.size(),plan,out.data()));
 auto resource=get<uint32_t>(out.data(),0x34),immediate=get<uint32_t>(out.data(),0x174);
 assert(get<uint32_t>(out.data(),0x38)==1&&get<uint32_t>(out.data(),resource)==10&&get<uint32_t>(out.data(),resource+4)==0);
 assert(get<uint32_t>(out.data(),0x178)==1&&get<uint32_t>(out.data(),immediate+16)==239&&get<uint32_t>(out.data(),immediate+48)==1);
 assert(get<uint32_t>(out.data(),immediate+52)==0&&get<uint32_t>(out.data(),immediate+12)==1);
 assert(get<uint32_t>(out.data(),get<uint32_t>(out.data(),immediate+8))==((0x1B0<<3)|(1<<19)));
 for(unsigned i=0;i<7;++i)assert(get<uint32_t>(out.data(),immediate+20+4*i)==0);
 auto wait=get<uint32_t>(out.data(),0x184);assert(get<uint32_t>(out.data(),wait+16)==87&&get<uint32_t>(out.data(),wait+20)==1);
 assert(!mission_bin_plan(bin.data(),bin.size()-1,plan));
 auto spb=read(root+"/Media/Disp/SprNorm1.bin"),spd=read(root+"/Media/Disp/SprNorm1.dat");MapPlan bp,dp;
 assert(map_plan(spb.data(),spb.size(),true,bp,false)&&map_plan(spd.data(),spd.size(),false,dp));
 assert(bp.groups[0].entries.size()==129&&bp.groups[1].entries.size()==19&&dp.groups[0].entries.size()==2&&dp.groups[1].entries.size()==129);
 unsigned models=0,motions=0;
 for(unsigned i=0;i<129;++i){
  auto k=bp.groups[0].entries[i],m=dp.groups[1].entries[i];
  bool required=i==3||i==4||i==15||i==0x4B||i==0x62||i==0x6B||(i>=0x6C&&i<=0x77)||i==0x80;
  assert(bool(k.data)==required&&bool(m.data)==required);
  if(!required)continue;
  assert(k.size==4&&get<uint32_t>(k.data,0)==0);
  Raw n(copy_model_section(m.data,m.size));assert(n&&get<uint32_t>(n.get(),4)==1);
  auto p=n.get()+16;auto mat=get<uint32_t>(p,4);assert(get<uint32_t>(p,0x6C)==1&&mat+20==m.size-16&&get<float>(p,mat+16)==1.f);++models;
 }
 for(unsigned i=0;i<19;++i){auto m=bp.groups[1].entries[i];assert(bool(m.data)==(i==9||i==18));if(m.data){assert(m.data[0]==1&&m.data[1]==1&&get<uint16_t>(m.data,2)==2);++motions;}}
 assert(models==19&&motions==2);
 assert(!map_plan(spd.data(),spd.size()-1,false,dp));
 std::puts("JET2_RECONNECT_FIXTURE_HOST PASS: native mission EF resource, 19 SprNorm models, motions9/18 and bounded truncation");
}
