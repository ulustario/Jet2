#include "JSRF/Files/Xbox360MissionBin.hpp"
#include "JSRF/Stage/PlaneRegionManager.hpp"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <vector>
using namespace jet2::xbox360::disc;
using Bytes=std::vector<uint8_t>;
template<class T>T get(const void* p,size_t at){T v{};std::memcpy(&v,static_cast<const uint8_t*>(p)+at,sizeof v);return v;}
int main(int argc,char** argv){
 assert(argc==2);std::ifstream f(argv[1],std::ios::binary);assert(f);Bytes b(std::istreambuf_iterator<char>(f),{});
 MissionBinPlan plan;assert(mission_bin_plan(b.data(),b.size(),plan));Bytes n(b.size());assert(normalize_mission_bin(b.data(),b.size(),plan,n.data()));
 auto plane=get<uint32_t>(n.data(),0x64),listener=get<uint32_t>(n.data(),0x17C),cmd=get<uint32_t>(n.data(),0x184);
 assert(get<uint32_t>(n.data(),0x68)==1&&get<uint32_t>(n.data(),0x180)==1&&get<uint32_t>(n.data(),0x188)==10);
 assert(get<uint32_t>(n.data(),listener+16)==1&&get<uint32_t>(n.data(),listener+20)==0&&get<uint32_t>(n.data(),listener+28)==0);
 const unsigned ops[]={44,52,92,72,87,93,77,87,58,66};
 for(unsigned i=0;i<10;++i)assert(get<uint32_t>(n.data(),cmd+0x54*i+16)==ops[i]);
 auto condition=[&](uint32_t at,unsigned i){return get<uint32_t>(n.data(),get<uint32_t>(n.data(),at)+4*i);};
 auto write=[&](uint32_t at){assert(get<uint32_t>(n.data(),at+12)==1);return get<uint32_t>(n.data(),get<uint32_t>(n.data(),at+8));};
 auto yes=[](unsigned f){return (f<<3)|(1u<<19);};auto no=[](unsigned f){return f<<3;};
 assert(get<uint32_t>(n.data(),listener+4)==3&&condition(listener,0)==yes(0x1B8)&&condition(listener,1)==no(0x1B9)&&condition(listener,2)==no(0x1BA)&&write(listener)==yes(0x1B9));
 auto create=cmd+2*0x54,spawn=cmd+3*0x54,free=cmd+5*0x54,remove=cmd+6*0x54;
 assert(get<uint32_t>(n.data(),create+4)==2&&condition(create,0)==yes(0x1B1)&&condition(create,1)==no(0x1B8)&&write(create)==yes(0x1B8));
 assert(get<uint32_t>(n.data(),spawn+4)==3&&condition(spawn,2)==yes(0x1B8));
 assert(get<uint32_t>(n.data(),free+4)==3&&condition(free,0)==yes(0x1B3)&&condition(free,1)==yes(0x1B9)&&condition(free,2)==no(0x1BA)&&write(free)==yes(0x1BA));
 assert(get<uint32_t>(n.data(),remove+4)==3&&condition(remove,2)==yes(0x1BA));
 PlaneRegionSource src{};std::memcpy(&src,n.data()+plane,48);
 CSysPlaneRegionManager m;auto* r=m.AddPlaneRegion(&src);auto* member=m.AddMember();
 assert(m.regions==r&&m.members==member&&r->a.normal.z<-.99f&&r->b.normal.z<-.99f&&std::abs(r->a.distance-.25f)<.001f);
 member->kind=0;member->id=0;member->controllerIndex=0;
 auto sample=[&](D3DVECTOR a,D3DVECTOR b,bool hit){m.SetMemberSegment(member,&a,&b);m.TestMembers();assert(r->hitCount==int(hit));if(hit)assert(r->hits[0].controllerIndex==0);};
 sample({1,0,-1},{1,0,-1},false);sample({1,0,-.133f},{1,0,-.273f},false);sample({3,0,-.273f},{3,0,-.133f},false);
 float speed=0,z=-1;unsigned hits=0;
 for(unsigned i=1;i<=12;++i){speed+=(45974.f/65535.f-speed)*.02f;float next=z+speed;bool hit=i==11;sample({1,0,z},{1,0,next},hit);hits+=hit;z=next;}
 assert(hits==1&&z>0);
 sample({1,0,z},{1,0,z},false);
 m.freePlaneRegion(r);assert(!m.regions&&m.regionsTail==&m.regions);m.RemoveMember(member);assert(!m.members&&m.membersTail==&m.members);
 assert(!mission_bin_plan(b.data(),b.size()-1,plan));
 std::puts("JET2_OBJECTIVE_HOST PASS: normalized CMD92/listener1/CMD93, actual plane manager one forward hit, neutral/reverse/outside miss, cleanup");
}
