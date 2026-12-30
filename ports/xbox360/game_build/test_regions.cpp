// Test dei tre gestori originali. La funzione geometrica IsInVolume è una fixture
// del solo test; la libreria deve in futuro collegare la vera GameHelpers.
#include "CSysBoxRegionManager.hpp"
#include "CSysChallengeRegionManager.hpp"
#include "ExitNameRegionManager.hpp"
#include <cstring>
 #ifndef JET2_REAL_MATH
BOOL IsInVolume(D3DVECTOR* ref, D3DVECTOR*) { return ref->x == 0.0f; }
#endif

#ifndef JET2_CORE_HOST
static_assert(sizeof(AreaVolume)==0x90 && sizeof(BoxArea)==0x18 && sizeof(BoxAreaMember)==0x1c, "ABI Box");
static_assert(sizeof(ChallengeRegion)==0x8c && sizeof(ChallengeStep)==0x20 && sizeof(ChallengeMember)==0x20, "ABI Challenge");
static_assert(sizeof(ExitNameRegion)==0xa8 && sizeof(ExitNameMember)==0x28, "ABI ExitName");
#endif
int test_regions() {
    AreaVolume volume{};
    // Sei piani di un cubo: test dei percorsi con l\u0027IsInVolume del gioco.
    volume.vectors[0]={-0.5f,0,0}; volume.vectors[6]={-1,0,0};
    volume.vectors[1]={ 0.5f,0,0}; volume.vectors[7]={ 1,0,0};
    volume.vectors[2]={0,-0.5f,0}; volume.vectors[8]={0,-1,0};
    volume.vectors[3]={0, 0.5f,0}; volume.vectors[9]={0, 1,0};
    volume.vectors[4]={0,0,-0.5f}; volume.vectors[10]={0,0,-1};
    volume.vectors[5]={0,0, 0.5f}; volume.vectors[11]={0,0, 1};
    AreaSource src{&volume,1};
    CSysBoxRegionManager box;
    auto* region=box.AddBoxRegion(&src);
    auto* player=box.AddMember();
    D3DVECTOR point{0,0,0};
    player->kind=7; player->id=19;
    box.SetMemberPosition(player,&point); box.TestMembers();
    if (region->hitCount!=1 || region->hits[0].kind!=7 || region->hits[0].id!=19) return 1;
    point.x=1; box.SetMemberPosition(player,&point); box.TestMembers();
    if (region->hitCount!=0) return 2;
    box.RemoveMember(player);
    box.freeBoxRegion(reinterpret_cast<unsigned*>(region));
    if (box.regions || box.members || box.regionsTail!=&box.regions || box.membersTail!=&box.members) return 3;

    CSysChallengeRegionManager challenge;
    ChallengeStep steps[2]{};
    steps[0].kind=0; steps[0].amount=2; steps[0].volumes=&volume; steps[0].volumeCount=1;
    steps[1].kind=9;
    ChallengeSteps list{steps,0};
    auto* r=challenge.AddRegion(&list);
    auto* m=challenge.AddMember(0);
    point.x=0; challenge.SetMemberState(m,&point,1,1);
    challenge.TestMembers();
    if (!r->progress[0] || r->progress[0]->amount!=1 || r->progress[0]->step!=0) return 4;
    challenge.TestMembers();
    if (r->progress[0]->step!=1) return 5;
    challenge.TestMembers();
    if (!r->progress[0]->done) return 6;
    challenge.RemoveMember(m); challenge.freeChallengeRegion(r);

    CSysExitNameRegionManager exit;
    ExitNameRegionSource names{};
    std::memcpy(&names.volume, &volume, sizeof(volume));
    names.name=5;
    float x=17; std::memcpy(&names.nameX,&x,4);
    auto* ex=exit.AddRegion(&names);
    auto* em=exit.AddMember();
    em->position={0,0,0}; exit.TestMembers();
    if (!em->active || em->name!=5 || em->namePosition.x!=17) return 7;
    em->position.x=1; exit.TestMembers();
    if (em->active) return 8;
    exit.RemoveMember(em); exit.freeExitNameRegion(ex);
    return 0;
}
