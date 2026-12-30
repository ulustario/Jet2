"""Alias ICF originali del gioco e dei factory, senza alias binari tra ABI diverse."""
import re

# (alias VC7, destinazione VC7, header, firma C++, corpo tipizzato)
# Gli alias con parametri int/float diversi NON vanno collegati con --defsym:
# PPC usa registri distinti. I getter usano i membri nominati, non offset x86.
EXEC="?Exec0Default@CActBase@@UAEXXZ"
PLAY="?PlayMenuSound@CCharacterGrid@@QAEXI@Z"
PORTAL="?SetMemberLine@CSysPortalManager@@QAEXPAUPortalMember@@PAU_D3DVECTOR@@1@Z"
ACTIVE="?IsActive@CCarriedBall@@QAEKXZ"
QUERY="?QueryInterface@CMEventFactory@@UAGJPBU_GUID@@PAPAX@Z"
MENU_BODY="""CTrtSoundXbox * sound = (CTrtSoundXbox *)g_lpActMan->GetAction(eACTID_SOUNDMANAGER);
if (sound != NULL) sound->PlaySound(8, soundId, NULL);"""
LINE_BODY="MakeSegment((float *)&member->line, (float *)previous, (float *)position); member->crossed = FALSE;"
SPECS=[
("??1BatchDrawRecord@@QAE@XZ",EXEC,"JSRF/Core/CBatchBuffer.hpp","BatchDrawRecord::~BatchDrawRecord()",""),
("?Nop0Arg@CGraffitiMenu@@QAEXXZ",EXEC,"JSRF/Graffiti/CGraffitiMenu.hpp","void CGraffitiMenu::Nop0Arg()",""),
("?PlayMenuSound@CGraffitiMenu@@QAEXI@Z",PLAY,"JSRF/Graffiti/CGraffitiMenu.hpp","void CGraffitiMenu::PlayMenuSound(UINT soundId)",MENU_BODY),
("?PlayMenuSound@CVersusModeSelect@@QAEXI@Z",PLAY,"JSRF/Menu/VersusModeSelect.hpp","void CVersusModeSelect::PlayMenuSound(UINT soundId)",MENU_BODY),
("?PlayMenuSound@CVersusTagSelect@@QAEXI@Z",PLAY,"JSRF/Menu/CVersusTagSelect.hpp","void CVersusTagSelect::PlayMenuSound(UINT soundId)",MENU_BODY),
("?SetState@CCharacterGrid@@QAEXK@Z","?SetState@CRoboyMenuFull@@QAEXK@Z","JSRF/Menu/CCharacterGrid.hpp","void CCharacterGrid::SetState(DWORD state)","this->state = state;"),
("?SetMemberLine@CSysTeleporterManager@@QAEXPAUTeleporterMember@@PAU_D3DVECTOR@@1@Z",PORTAL,"JSRF/Actor/CSysTeleporterManager.hpp","void CSysTeleporterManager::SetMemberLine(TeleporterMember * member, D3DVECTOR * previous, D3DVECTOR * position)",LINE_BODY),
("?SetMemberLine@CSysDeathWarpManager@@QAEXPAUDeathWarpMember@@PAU_D3DVECTOR@@1@Z",PORTAL,"JSRF/Stage/CSysDeathWarpManager.hpp","void CSysDeathWarpManager::SetMemberLine(DeathWarpMember * member, D3DVECTOR * previous, D3DVECTOR * position)",LINE_BODY),
("?SetMemberPosition@CSysExitNameRegionManager@@QAEXPAUExitNameMember@@PAU_D3DVECTOR@@@Z","?SetMemberPosition@CSysBoxRegionManager@@QAEXPAXPAU_D3DVECTOR@@@Z","JSRF/Stage/ExitNameRegionManager.hpp","void CSysExitNameRegionManager::SetMemberPosition(ExitNameMember * member, D3DVECTOR * position)","member->position = *position;"),
("?SetMemberSegment@CSysRacePathManager@@QAEXPAUCSysRacePathManagerMember@@PAU_D3DVECTOR@@1@Z","?SetMemberSegment@CSysPlaneRegionManager@@QAEXPAXPAU_D3DVECTOR@@1@Z","JSRF/Mission/RacePathManager.hpp","void CSysRacePathManager::SetMemberSegment(CSysRacePathManagerMember * member, D3DVECTOR * previous, D3DVECTOR * position)","MakeSegment((float *)&member->line, (float *)previous, (float *)position);"),
("?GetHead@GraffitiSoulList@@QAEPAUGraffitiSoulNode@@XZ","?Get@Language@@QAE?AW4eLANGUAGE@@XZ","JSRF/Player/CPlayer.hpp","GraffitiSoulNode * GraffitiSoulList::GetHead()","return this->head;"),
("?SetState@CGridCursor@@QAEXI@Z","?setColour@CLightingAction@@QAEXK@Z","JSRF/Menu/GridCursor.hpp","void CGridCursor::SetState(UINT state)","this->state = state;"),
("?SetDrawInEvents@CStageObjectManager@@QAEXH@Z","?SetRegionsFollowEye@CEventCamera@@QAEXH@Z","JSRF/Stage/CSysTagManager.hpp","void CStageObjectManager::SetDrawInEvents(BOOL value)","this->drawInEvents = value;"),
("?GetCharacters@CTalkRegistry@@QAEPAUTalkCharacterNode@@XZ",ACTIVE,"JSRF/Mission/CTalkRegistry.hpp","TalkCharacterNode * CTalkRegistry::GetCharacters()","return this->characters;"),
("?GetId@Language@@QAEIXZ",ACTIVE,"JSRF/Files/Language.hpp","UINT Language::GetId()","return static_cast<UINT>(this->videoMode);"),
("?GetCollisions@StageBin@@QAEPAUStageCollisions@@XZ","?GetState@CCarriedBall@@QAEKXZ","JSRF/Mission/RacePathManager.hpp","StageCollisions * StageBin::GetCollisions()","return this->collisions;"),
("?GetRails@StageBin@@QAEPAUStageRails@@XZ","?GetSpawnPosIndex@CSaveData@@QAEKXZ","JSRF/Mission/RacePathManager.hpp","StageRails * StageBin::GetRails()","return this->fileRails;"),
("?Exec1@MissionPlayerState@@QAEXXZ",EXEC,"JSRF/Mission/MissionPlayerState.hpp","void MissionPlayerState::Exec1()",""),
("?StageObjectManagerCreated@@YAXPAUCStageObjectManager@@@Z",EXEC,"JSRF/Stage/CStageObjectManager.hpp","void StageObjectManagerCreated(CStageObjectManager *)",""),
("?MakeUnusedObject@@YAXIPAU_D3DVECTOR@@@Z",EXEC,"JSRF/Stage/CStageObjectManager.hpp","void MakeUnusedObject(UINT, D3DVECTOR *)",""),
("?PostAnimation@CSquadEnemy@@QAEXXZ",EXEC,"JSRF/Actor/CSquadEnemy.hpp","void CSquadEnemy::PostAnimation()",""),
("?Nop3Arg@CXboxSaveManager@@QAEXHHPAD@Z","?DrawShadowVolume@CShadowVolumeList@@UAGXPAUMeshEntry@@M@Z","JSRF/Files/CXboxSaveManager.hpp","void CXboxSaveManager::Nop3Arg(int,int,char*)",""),
("?IsSphereInView@CMissionGeometry@@QAEHPAUD3DVECTOR4@@M@Z","?MakeEntry@CShadowVolumeList@@UAGPAUMeshEntry@@PBUMeshDescription@@@Z","JSRF/Mission/CMissionGeometry.hpp","BOOL CMissionGeometry::IsSphereInView(D3DVECTOR4 *,float)","return FALSE;"),
("?MustStayDown@CSquadEnemy@@QAEHXZ","?methodReturn0@CPlayer@@QAEHXZ","JSRF/Actor/CSquadEnemy.hpp","BOOL CSquadEnemy::MustStayDown()","return FALSE;"),
("?IsInRange@CMissionObject@@QAEHM@Z","?initEmptyFile@FileManager@@QAEHI@Z","JSRF/Mission/MissionObjectManager.hpp","BOOL CMissionObject::IsInRange(float)","return TRUE;"),
]
FACTORIES=[
("CDirectInput8Factory","CDirectInput8Factory.hpp","this->outer"),
("CMGameSound8Factory","SoundSystemFactory.hpp","reinterpret_cast<IUnknown*>(static_cast<UINT_PTR>(this->reserved))"),
("CMRIFFFileFactory","CStreamSound.hpp","reinterpret_cast<IUnknown*>(static_cast<UINT_PTR>(this->reserved))"),
("CMemStreamFactory","CWave.hpp","this->outer"),
("CMFile2Factory","StreamFactory.hpp","this->outer"),
("CMThreadFactory","ThreadFactory.hpp","this->outer"),
("CMGameInput8Factory","CMGameInput8.hpp","reinterpret_cast<IUnknown*>(static_cast<UINT_PTR>(this->outer))"),
]
# Verifiche sul corpo sopravvissuto nel decomp originale. Se upstream cambia,
# il generatore non inventa un comportamento equivalente.
TARGETS={
EXEC:("JSRF/Event/Action.cpp","CActBase::Exec0Default",""),
PLAY:("JSRF/Menu/CharacterGridMenu.cpp","CCharacterGrid::PlayMenuSound","CTrtSoundXbox * sound = (CTrtSoundXbox *)g_lpActMan->GetAction(eACTID_SOUNDMANAGER); if (sound != NULL) { sound->PlaySound(8, soundId, NULL); }"),
"?SetState@CRoboyMenuFull@@QAEXK@Z":("JSRF/Menu/RoboyMenuFull.cpp","CRoboyMenuFull::SetState","this->state = state;"),
PORTAL:("JSRF/Actor/CSysPortalManager.cpp","CSysPortalManager::SetMemberLine",LINE_BODY),
"?SetMemberPosition@CSysBoxRegionManager@@QAEXPAXPAU_D3DVECTOR@@@Z":("JSRF/Stage/CSysBoxRegionManager.cpp","CSysBoxRegionManager::SetMemberPosition","*(D3DVECTOR *)member = *position;"),
"?SetMemberSegment@CSysPlaneRegionManager@@QAEXPAXPAU_D3DVECTOR@@1@Z":("JSRF/Stage/PlaneRegionManager.cpp","CSysPlaneRegionManager::SetMemberSegment","MakeSegment((float *)member, (float *)previous, (float *)position);"),
"?Get@Language@@QAE?AW4eLANGUAGE@@XZ":("JSRF/Player/Pickups.cpp","Language::Get","return this->id;"),
"?setColour@CLightingAction@@QAEXK@Z":("JSRF/Effect/CLightingAction.cpp","CLightingAction::setColour","this->colour = col;"),
"?SetRegionsFollowEye@CEventCamera@@QAEXH@Z":("JSRF/Event/CEventCamera.cpp","CEventCamera::SetRegionsFollowEye","this->regionsFollowEye = newRegionsFollowEye;"),
ACTIVE:("JSRF/Player/CCarriedBall.cpp","CCarriedBall::IsActive","return this->active;"),
"?GetState@CCarriedBall@@QAEKXZ":("JSRF/Player/CCarriedBall.cpp","CCarriedBall::GetState","return this->state;"),
"?GetSpawnPosIndex@CSaveData@@QAEKXZ":("JSRF/Files/SaveData.cpp","CSaveData::GetSpawnPosIndex","return this->m_SaveData.m_dwSpawnPosIndex;"),
"?DrawShadowVolume@CShadowVolumeList@@UAGXPAUMeshEntry@@M@Z":("MUSASHI/DrawObjects.cpp","CShadowVolumeList::DrawShadowVolume",""),
"?MakeEntry@CShadowVolumeList@@UAGPAUMeshEntry@@PBUMeshDescription@@@Z":("MUSASHI/DrawObjects.cpp","CShadowVolumeList::MakeEntry","return 0;"),
"?methodReturn0@CPlayer@@QAEHXZ":("JSRF/Player/PlayerDamage.cpp","CPlayer::methodReturn0","return 0;"),
"?initEmptyFile@FileManager@@QAEHI@Z":("JSRF/Files/ProgressFileLoaders.cpp","FileManager::initEmptyFile","return TRUE;"),
QUERY:("MUSASHI/EventFactory.cpp","CMEventFactory::QueryInterface","""HRESULT hr;
if (SameIID(riid, &IID_IUnknown) || SameIID(riid, &IID_IClassFactory)) {
*ppvObject = this; this->AddRef(); hr = S_OK;
} else { IUnknown * outer = this->outer; if (outer != NULL) { hr = outer->QueryInterface(*riid, ppvObject); } else { *ppvObject = NULL; hr = E_NOINTERFACE; } } return hr;"""),
}
def norm(s): return re.sub(r"\s+","",s)

def generate_game_aliases(repo, functions, sources):
    base=repo/"Jet2Decomp/src"
    aliases=dict(re.findall(r"^ALIAS <([^>]+)> = <([^>]+)>",(base/"JSRF/aliases.asm").read_text(encoding="latin-1"),re.M))
    specs=list(SPECS)
    for cls,header,outer in FACTORIES:
        body=TARGETS[QUERY][2].replace("this->outer",outer)
        specs.append((f"?QueryInterface@{cls}@@UAGJPBU_GUID@@PAPAX@Z",QUERY,
            "MUSASHI/"+header,f"HRESULT __stdcall {cls}::QueryInterface(const IID * riid, void ** ppvObject)",body))
    for target,(path,name,expected) in TARGETS.items():
        src=(base/path).read_text(encoding="latin-1")
        bodies=[src[a:b] for n,a,b in functions(src) if n==name]
        if len(bodies)!=1 or norm(bodies[0][bodies[0].index("{")+1:-1]) != norm(expected):
            raise RuntimeError(f"alias target non corrisponde: {name}")
    # Rileva le definizioni già disponibili nello staging; non duplica i provider.
    selected={}
    for path,data in sources.items():
        if path.endswith(".cpp"):
            for name,_,_ in functions(data.decode("latin-1")):
                selected.setdefault(name,[]).append(path)
    out={}
    for index,(alias,target,header,signature,body) in enumerate(specs):
        if aliases.get(alias)!=target:
            raise RuntimeError(f"alias originale cambiato: {alias}")
        name=signature.split("(",1)[0].split()[-1]
        if name in selected:
            continue
        extra=[]
        if target==QUERY: extra=["MUSASHI/ClassFactory.hpp"]
        if target==PLAY: extra=["JSRF/Sound/CTrtSoundXbox.hpp","JSRF/Event/Action.hpp"]
        if "CSysTeleporterManager::" in signature: extra=["JSRF/Actor/TeleporterMember.hpp"]
        includes="\n".join(f'#include "../{p}"' for p in (header,*extra))
        text=f"// Generato da aliases.asm: {alias} -> {target}\n{includes}\n{signature} {{ {body} }}\n"
        out[f"MUSASHI/NativeGameAlias_{index:02}.cpp"]=text.encode("latin-1")
    return out
