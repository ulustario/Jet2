#pragma once
// Sola osservazione del percorso stock; il test invia solo input XAM fisico.
namespace jet2_title_grind {
inline bool fixture_ready(){
    const char expected[]="JET2_TITLE_GRIND_FIXTURE_V1\n";char actual[sizeof expected]{};
    auto* f=std::fopen("game:/fixture/synthetic_title_grind.id","rb");if(!f)return false;
    bool ok=std::fread(actual,1,sizeof actual,f)==sizeof(expected)-1&&!std::memcmp(actual,expected,sizeof(expected)-1)&&!std::ferror(f);std::fclose(f);return ok;
}
struct Observation {
    unsigned samples=0,entryTick=0,railFrames=0,lastRun=0,lastSegment=0;
    float previousSpeed=0,previousZ=-1;
    bool sawStep=false,sawSegment2=false,reported=false;
    GrindPathGroup** registeredHeader=nullptr;
    bool rail_path(CPlayer* p){
        auto* stage=static_cast<StageBin*>(FileGet(eFILETYPE_STAGE1,0x10000,0,0));
        if(!stage||!stage->GetRails())return false;
        auto* header=reinterpret_cast<GrindPathGroup**>(stage->GetRails());
        if(!header||!*header)return false;
        const auto& group=(*header)[0];
        if(group.cnt!=1||!group.grindPaths||!p->railPath||p->railPath!=group.grindPaths[0])return false;
        unsigned found=0;for(auto* e=g_collisionManager.grindPathEntries;e;e=e->next)if(e->header==header)++found;
        if(found!=1||(registeredHeader&&registeredHeader!=header))return false;
        registeredHeader=header;
        const auto* path=p->railPath;const float z[]={.5f,24.f,55.f};
        if(path->nodeCnt!=3||path->flags||!path->nodes)return false;
        for(unsigned i=0;i<3;++i){const auto& node=path->nodes[i];if(node.pos.x!=1.f||node.pos.y!=.5f||node.pos.z!=z[i]||node.normal.x||node.normal.y!=1.f||node.normal.z)return false;}
        return true;
    }
    bool retired()const{if(!registeredHeader)return false;for(auto* e=g_collisionManager.grindPathEntries;e;e=e->next)if(e->header==registeredHeader)return false;return true;}
    const char* inspect(CPlayer* p,CPlayerInput* in,const Inputs& pad,unsigned packet,int boundary,int tracker,unsigned beforeYaw,bool beforeKept){
        // Input già aggregato dal tracker originale, con latenza documentata.
        const bool active=samples<12;const unsigned quant=static_cast<unsigned>(pad.lStickMagnitude*65535.f);
        const float want=active?(0.8f/std::sqrt(2.f)-0.25f)*2.2222223f:0.f;
        if(packet!=(samples<11?11u:12u)||boundary!=(samples<11?24576:0)||tracker!=(active?-8000:0)||pad.lStickX||pad.lStickAngle||std::abs(pad.lStickMagnitude-want)>.00001f||in->lastInput.stickMagnitude!=quant||in->lastInput.buttons||!in->lastInput.frames)return "grind actual port2 input/latency";
        if(active&&(beforeKept||in->lastInput.stickAngle!=(beforeYaw&0xffff)))return "grind approach camera yaw";
        const auto pos=p->position;++samples;
        if(!entryTick&&p->movementState!=MOVESTATE_GRIND){
            float expected=previousSpeed+(float(quant)*1.52590219e-5f-previousSpeed)*.02f;
            if(!active&&std::abs(expected)<.05f)expected=0.f;
            if(samples>25||!p->onGround||p->railOnStage||p->slopeAngle||std::abs(p->speedForwards-expected)>.003f||std::abs(pos.x-1)>.02f||std::abs(pos.y)>.02f||pos.z<previousZ-.002f||pos.z>.60f||p->score)return "grind ground approach";
            if(active&&(p->speedForwards<=previousSpeed+.001f||pos.z<=previousZ+.001f))return "grind no approach movement";
        }else{
            if(p->movementState!=MOVESTATE_GRIND||p->cameraMode!=CAMMODE_GRIND||!p->railOnStage||p->railBackwards||p->verticalGrind||p->railFlags||p->hasPointRailBonus||p->railSegment<1||p->railSegment>2||!std::isfinite(p->railT)||p->railT<0||p->railT>1||!rail_path(p)||p->score!=10)return "grind state/owner/score";
            const float z0=p->railSegment==1?.5f:24.f,z1=p->railSegment==1?24.f:55.f;
            if(std::abs(pos.x-1.f)>.002f||std::abs(pos.y-.5f)>.002f||std::abs(pos.z-(z0+(z1-z0)*p->railT))>.003f)return "grind interpolated position";
            if(!entryTick){
                if(active||samples<=12||samples>25||p->railSegment!=1||p->grindRun||p->grindLongest||pos.z<.5f||pos.z>.7f||std::abs(p->speedForwards-.9259259f)>.003f||p->grindComboSide!=1)return "grind stock entry";
                entryTick=samples;jet2_core_log("JET2_GRIND ENTER: original StartGrind state3 camera5 own StageBin rail and score10");
            }else{
                if(p->grindRun!=int(lastRun+1)||p->grindLongest!=p->grindRun||p->railSegment<int(lastSegment)||p->railSegment>int(lastSegment+1)||std::abs(pos.z-previousZ-previousSpeed)>.004f||std::abs(p->speedForwards-(previousSpeed-.00046296295f))>.003f||p->slopeAngle||std::abs(p->railDirection.z-1)>.002f||std::abs(p->railNormal.y-1)>.002f)return "grind stock advance/braking/run";
                ++railFrames;
            }
            if(p->currentAnimation==0x4C&&std::abs(p->pathStep-.5f)<.001f&&std::abs(p->pathLookahead-.75f)<.001f)sawStep=true;
            if(p->railSegment==2)sawSegment2=true;
            lastRun=p->grindRun;lastSegment=p->railSegment;
        }
        char line[420];std::snprintf(line,sizeof line,"JET2_GRIND SAMPLE tick=%u frame=%u packet=%u boundary=%d tracker=%d quant=%u state=%d cam=%d speed=%d x=%d y=%d z=%d segment=%d t=%d run=%d longest=%d score=%d anim=%d step=%d look=%d",
           samples,unsigned(p->frameCounter),packet,boundary,tracker,quant,int(p->movementState),int(p->cameraMode),int(p->speedForwards*1000000.f),int(pos.x*1000000.f),int(pos.y*1000000.f),int(pos.z*1000000.f),entryTick?p->railSegment:0,entryTick?int(p->railT*1000000.f):0,p->grindRun,p->grindLongest,p->score,p->currentAnimation,int(p->pathStep*1000000.f),int(p->pathLookahead*1000000.f));jet2_core_log(line);
        previousSpeed=p->speedForwards;previousZ=pos.z;
        if(samples==11&&!TitleLivePadStick(0))return "grind physical2 release";
        if(!reported&&railFrames>=28&&sawStep&&sawSegment2){reported=true;jet2_core_log("JET2_TITLE_LIVE MOVEMENT: approach and sustained original stage grind across two segments");}
        return nullptr;
    }
    bool complete()const{return entryTick&&railFrames>=28&&sawStep&&sawSegment2&&reported&&lastRun==railFrames&&samples>=40;}
};
}
