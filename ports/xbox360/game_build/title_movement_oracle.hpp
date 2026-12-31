// Gate solo osservativo: il replay originale fornisce tutti gli input e
// aggiorna fisica/pose. Qui non si impostano velocita', coordinate o attori.
#pragma once
namespace jet2_title_movement {
constexpr unsigned magnitude=0x7fff;
constexpr int motions[]={0x39,0x3A,0x3B,0x3C,0x3D,0x3E,0x41,0x42,
                         0x43,0x44,0x4D,0x4E,0x4F,0x50,0x5D,0x5E};
inline bool fixture_ready(){
    const char expected[]="JET2_TITLE_MOVEMENT_FIXTURE_V1\n";
    char actual[sizeof expected]{};
    FILE* f=std::fopen("game:/fixture/synthetic_title_movement.id","rb");
    if(!f)return false;
    bool ok=std::fread(actual,1,sizeof actual,f)==sizeof(expected)-1&&!std::ferror(f)&&!std::memcmp(actual,expected,sizeof(expected)-1);
    std::fclose(f);return ok;
}
struct Observation {
    unsigned samples=0,pressedContacts=0,releasedContacts=0,lastFrame=0;
    float lastSpeed=0.f,lastZ=-1.f,peak=0.f,pressedZ=-1.f;
    const char* inspect(const CPlayerInput* input,const CPlayer* p,unsigned phase,unsigned ordinal){
        const unsigned expected=phase?0:magnitude;
        const float normalized=expected*1.52590219e-05f;
        const float speed=p->speedForwards;
        const auto pos=p->position;
        using jet2_spawn_fixture::finiteValue;
        using jet2_spawn_fixture::finiteVector;
        if(!finiteValue(speed)||!finiteVector(pos)||!finiteValue(p->stickMagnitudeHistory[0])||
           input->lastInput.stickMagnitude!=expected||
           input->stickMagnitude<normalized-0.00001f||input->stickMagnitude>normalized+0.00001f||
           p->stickMagnitudeHistory[0]<normalized-0.00001f||p->stickMagnitudeHistory[0]>normalized+0.00001f||
           p->stickAngleHistory[0]!=0||p->angles[1]!=0)
            return "movement input/history/heading";
        if(p->frameCounter<=lastFrame||speed<0.f||speed>1.f||pos.x<0.98f||pos.x>1.02f||
           pos.y< -0.02f||pos.y>0.02f||pos.z<lastZ-0.002f||pos.z>7.5f||p->dashTimer||p->boostTimer)
            return "movement real frame/pose/speed";
        if(!phase){
            if(ordinal!=samples+1||ordinal>8||speed<=lastSpeed+0.0001f||
               pos.z<=lastZ+0.0001f||p->currentAnimation!=7)
                return "movement acceleration";
            if(p->onGround)++pressedContacts;
            peak=speed;pressedZ=pos.z;
        }else{
            if(ordinal!=samples-7||ordinal>12||speed>lastSpeed+0.0001f)
                return "movement coast";
            if(p->onGround)++releasedContacts;
            if(speed>0.001f&&p->currentAnimation!=4)return "movement coast animation";
        }
        if(p->onGround){
            if(p->groundObjectId!=-1||p->surfaceFlags!=0x41||
               !finiteVector(p->groundPoint)||p->groundPoint.y< -0.001f||p->groundPoint.y>0.001f||
               p->groundPoint.x< -8.f||p->groundPoint.x>8.f||p->groundPoint.z< -8.f||p->groundPoint.z>8.f)
                return "movement stock stage ground";
        }
        // Unita' fisse 1e-6 evitano dipendenze dalla formattazione float del CRT.
        char line[230];
        std::snprintf(line,sizeof line,
            "JET2_TITLE_MOVEMENT SAMPLE phase=%u tick=%u frame=%u input=%u speed=%d x=%d y=%d z=%d ground=%d animation=%d",
            phase,ordinal,unsigned(p->frameCounter),expected,int(speed*1000000.f),
            int(pos.x*1000000.f),int(pos.y*1000000.f),int(pos.z*1000000.f),
            int(!!p->onGround),int(p->currentAnimation));
        jet2_core_log(line);
        ++samples;lastFrame=p->frameCounter;lastSpeed=speed;lastZ=pos.z;
        return nullptr;
    }
    bool complete() const {
        return samples==20&&pressedContacts&&releasedContacts&&peak>0.1f&&lastSpeed<peak-0.01f&&
            pressedZ> -0.5f&&lastZ>pressedZ+0.1f;
    }
};
}
