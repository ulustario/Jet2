"""Correzioni mirate della logica game in staging PPC32."""
from native32_math import one

def apply_core_fixups(rel, data):
    if rel=="JSRF/Mission/CMission.cpp":
        text=data.decode("latin-1").replace("\r\n","\n")
        text=one(text,'#include "CMission.hpp"','#include "CMission.hpp"\n#include "native_pad_select.hpp"')
        # Le due query di pausa leggono un indice logico diretto, non la
        # tabella g_padIndices del player. Il risultato è sempre porta fisica.
        text=one(text,"if (state != NULL && state->controller != -1 && state->state == 0\n\t\t\t&& (g_inputs[state->controller].pressedButtonMask & 1) && g_inputs[state->controller].connected != 0) {\n\t\t\t*out = state->controller;\n\t\t\tif (*out == 4) {\n\t\t\t\t*out = g_activeController;\n\t\t\t}\n\t\t\treturn TRUE;\n\t\t}",
            "if (state != NULL && state->state == 0) {\n\t\t\tconst Inputs* input = jet2::xbox360::SelectLogicalPad(g_inputs, g_activeControllerInput, state->controller);\n\t\t\tconst int port = jet2::xbox360::ResolvePhysicalPort(static_cast<UINT>(state->controller), g_activeController);\n\t\t\tif (input && port >= 0 && (input->pressedButtonMask & 1) && input->connected != 0) {\n\t\t\t\t*out = static_cast<UINT>(port);\n\t\t\t\treturn TRUE;\n\t\t\t}\n\t\t}")
        text=one(text,"if (state != NULL && state->controller != -1) {\n\t\t\tCMission * mission = (CMission *)g_lpActMan->GetAction(eACTID_MISSION);\n\t\t\tif (mission != NULL\n\t\t\t\t&& (state->state == 0 || state->state == 7 || (state->state == 0xB && mission->bin->multipleControllers != 0))\n\t\t\t\t&& g_inputs[state->controller].connected == 0) {\n\t\t\t\t*out = state->controller;\n\t\t\t\tif (*out == 4) {\n\t\t\t\t\t*out = g_activeController;\n\t\t\t\t}\n\t\t\t\treturn TRUE;\n\t\t\t}\n\t\t}",
            "if (state != NULL) {\n\t\t\tCMission * mission = (CMission *)g_lpActMan->GetAction(eACTID_MISSION);\n\t\t\tconst Inputs* input = jet2::xbox360::SelectLogicalPad(g_inputs, g_activeControllerInput, state->controller);\n\t\t\tconst int port = jet2::xbox360::ResolvePhysicalPort(static_cast<UINT>(state->controller), g_activeController);\n\t\t\tif (mission != NULL && input && port >= 0\n\t\t\t\t&& (state->state == 0 || state->state == 7 || (state->state == 0xB && mission->bin->multipleControllers != 0))\n\t\t\t\t&& input->connected == 0) {\n\t\t\t\t*out = static_cast<UINT>(port);\n\t\t\t\treturn TRUE;\n\t\t\t}\n\t\t}")
        return text.encode("latin-1")
    if rel in ("JSRF/Input/CPlayerInput.cpp","JSRF/Input/PadHost.cpp","JSRF/Input/PlayerRumble.cpp","JSRF/Input/Rumble.cpp"):
        text=data.decode("latin-1").replace("\r\n","\n")
        # Il pad logico 4 rappresenta g_activeControllerInput. La collocazione
        # immediatamente successiva a g_inputs[4] era propria del linker VC7.
        if rel=="JSRF/Input/CPlayerInput.cpp":
            text=one(text,'#include "PadHost.hpp"','#include "PadHost.hpp"\n#include "native_pad_select.hpp"')
            text=one(text,"if (this->controller != -1) {\n\t\t\t\t\tPlayerCamera * camera =",
                "if (const Inputs* padInput = jet2::xbox360::SelectPlayerPad(g_inputs, g_activeControllerInput, g_padIndices, this->controller)) {\n\t\t\t\t\tPlayerCamera * camera =")
            text=one(text,"\t\t\t\t\tUINT pad = g_padIndices[this->controller];\n","")
            if text.count("g_inputs[pad].")!=9:
                raise RuntimeError("Percorso pad originale inatteso")
            text=text.replace("g_inputs[pad].","padInput->")
        elif rel=="JSRF/Input/PadHost.cpp":
            text=one(text,'#include "PadHost.hpp"','#include "PadHost.hpp"\n#include "native_pad_select.hpp"\n#include "native_pad_words.hpp"')
            # Le tre parole rappresentano byte DIJOYSTATE little endian.
            # Preservare la correzione B51 e aggiornare lo snapshot logico4.
            for name in ("c","b","a"):
                text=one(text,f"int {name} = pad->buttons{name.upper()};",
                    f"UINT {name} = jet2::xbox360::LegacyPadWord(&pad->buttons{name.upper()});")
            text=one(text,"((pad->buttonsB >> 16) & 0xFF)","((b >> 16) & 0xFF)")
            text=one(text,"((pad->buttonsB >> 24) & 0xFF)","((b >> 24) & 0xFF)")
            text=one(text,"g_activeControllerInput = g_inputs[g_activeController];",
                "g_activeControllerInput = jet2::xbox360::SnapshotActivePad(g_inputs, g_activeController);")
        elif rel=="JSRF/Input/PlayerRumble.cpp":
            text=one(text,'#include "../Sound/TrtSoundXbox.hpp"','#include "../Sound/TrtSoundXbox.hpp"\n#include "native_pad_select.hpp"')
            text=one(text,"if (state->controller != -1) {\n\t\tg_rumble.Start(g_padIndices[state->controller], 0, NULL);",
                "if (const int logical = jet2::xbox360::MapPlayerPad(g_padIndices, state->controller); logical >= 0) {\n\t\tg_rumble.Start(static_cast<UINT>(logical), 0, NULL);")
        else:
            text=one(text,'#include "../../MUSASHI/dinput.h"','#include "../../MUSASHI/dinput.h"\n#include "native_pad_select.hpp"')
            text=one(text,"if (controller == 4) {\n\t\t\tcontroller = g_activeController;\n\t\t}",
                "const int physical = jet2::xbox360::SelectRumblePort(controller, g_activeController);\n\t\tif (physical < 0) return;\n\t\tcontroller = static_cast<UINT>(physical);")
        return text.encode("latin-1")
    if rel=="JSRF/Player/PlayerParams.cpp":
        # InitKeys rifiuta indirizzi non multipli di 16. Allineare le
        # definizioni evita copie e mantiene i punti originali per tutti i player.
        text=data.decode("latin-1").replace("\r\n","\n")
        for table,count in (("jump",13),("unusedBlend",11),("blend",11)):
            declaration=f"float g_{table}CurvePoints[{count}][4] ="
            text=one(text,declaration,"alignas(16) "+declaration)
        return text.encode("latin-1")
    if rel=="JSRF/Stage/FallingStageObjectsExec.cpp":
        # La factory azzera l'uscita su errore. Non tentare Release su
        # una curva assente durante la distruzione di un player parziale.
        text=data.decode("latin-1").replace("\r\n","\n")
        for curve in ("jumpCurve","unusedBlendCurve","blendCurve"):
            release=f"this->{curve}->Release() != 0"
            text=one(text,release,f"this->{curve} && {release}")
        return text.encode("latin-1")
    if rel not in ("JSRF/Core/GameHelpers.cpp","JSRF/Core/KeyframeAnimation.cpp","JSRF/Jet2.cpp","JSRF/Musashi.cpp","JSRF/Files/FileManager.cpp","JSRF/Event/ActMan.cpp","JSRF/Stage/CSysTagManager.cpp","JSRF/Mission/CModel.cpp","JSRF/Actor/ThrownPickup.cpp","JSRF/Stage/CStageObjectSet.cpp","JSRF/Player/PlayerHelpers.cpp","JSRF/Player/CCarriedBall.cpp"):
        return data
    text=data.decode("latin-1").replace("\r\n","\n")
    if rel == "JSRF/Core/GameHelpers.cpp":
        # Lo xsdk CRT è il solo proprietario dell'allocatore generale.
        # Non duplicare operator new/delete, né lasciare malloc() nullable al posto
        # della normale semantica C++ di operator new.
        text=one(text,"void * __cdecl operator new(unsigned int size) {\n\treturn malloc(size);\n}","// operator new fornito dal CRT nativo")
        text=one(text,"void __cdecl operator delete(void * ptr) {\n\tfree(ptr);\n}","// operator delete fornito dal CRT nativo")
    elif rel == "JSRF/Player/CCarriedBall.cpp":
        # Il globale g_CarriedBall viene distrutto dal CRT dopo main.
        # CActMan è già stato distrutto (oppure il probe preinit non lo crea).
        # Come nel costruttore e Reset originali, accedi all'azione solo
        # quando il manager esiste; conserva il rilascio originale se vivo.
        text=one(text,"inline CCarriedBall::~CCarriedBall() {\n\tCActBase * action = g_lpActMan->GetAction(eACTID_BALL);",
            "inline CCarriedBall::~CCarriedBall() {\n\tif (g_lpActMan == NULL) return;\n\tCActBase * action = g_lpActMan->GetAction(eACTID_BALL);")
    elif rel == "JSRF/Player/PlayerHelpers.cpp":
        # VC7 emetteva i simboli inline anche se definiti soltanto in questa
        # unità. GCC non deve eliminarli: le dichiarazioni nel CPlayer.hpp
        # sono esterne e le altre unità del gioco chiamano questi metodi.
        for signature in (
            "int CPlayer::Pitch(", "int CPlayer::Roll(",
            "int CPlayer::Yaw(", "int CPlayer::Elevation(",
            "BOOL CPlayer::IsInPlay()", "float CPlayer::StickMagnitude()",
            "UINT CPlayer::StickAngle()", "UINT CPlayer::GetButtons()",
            "int CPlayer::CountHolders()",
        ):
            text=one(text,"inline "+signature,signature)
    elif rel == "JSRF/Core/KeyframeAnimation.cpp":
        text=one(text,"void * __cdecl operator new(unsigned size);","#include <new>")
    elif rel == "JSRF/Actor/ThrownPickup.cpp":
        # La dichiarazione effettiva di PopMatrix è già in MMatrix.hpp.
        text=one(text,"void __fastcall PopMatrix() throw();","// PopMatrix dichiarata da MMatrix.hpp")
    elif rel == "JSRF/Stage/CStageObjectSet.cpp":
        # La ricostruzione esplicita che il campo dopo childActions riceve l\'ID della factory.
        # Non scrivere fuori limite in C++: assegnare direttamente il campo a 32 bit.
        text=one(text,"this->items[i].childActions[k] = MakeStageObjects(this, type, spawns, childCount);",
                 "this->items[i].collisionFile = reinterpret_cast<CollisionTreeNode *>(static_cast<std::uintptr_t>(MakeStageObjects(this, type, spawns, childCount)));")
    elif rel == "JSRF/Jet2.cpp":
        text=one(text,"void main(void) {","int main(void) {")
        text=one(text,"\tg_lpActMan->RunMainLoop();\n\tdelete g_lpActMan;","\tint result = g_lpActMan->RunMainLoop();\n\tdelete g_lpActMan;\n\tg_lpActMan = NULL;\n\treturn result;")
    elif rel == "JSRF/Files/FileManager.cpp":
        # Stesso percorso failure dell\u0027originale, senza salto illegale GCC attraverso lo scope case 7.
        text=one(text,"\t\t\t\tgoto fail;","\t\t\t\tthis->AbandonRead();\n\t\t\t\tthis->tagImage.done = TRUE;\n\t\t\t\tthis->tagFallbackUsed = TRUE;\n\t\t\t\treturn TRUE;")
        text=one(text,"\t\t\t\tfail:\n","")
    elif rel == "JSRF/Mission/CModel.cpp":
        # WCHAR è un codice UTF-16 di 16 bit, distinta dal wchar_t GCC (32 bit).
        text=one(text,'WCHAR g_jsrfSaveGameName[] = L"JSRF Game Save Data";',
                 "WCHAR g_jsrfSaveGameName[] = {" + ", ".join(str(ord(c)) for c in "JSRF Game Save Data") + ", 0};")
    elif rel == "JSRF/Stage/CSysTagManager.cpp":
        text=one(text,"BYTE * cursor = (BYTE *)(copy->marks.count * sizeof(TagMarkSource) + (UINT)copy->marks.offset.p);",
                 "BYTE * cursor = (BYTE *)copy->marks.offset.p + copy->marks.count * sizeof(TagMarkSource);")
    elif rel == "JSRF/Event/ActMan.cpp":
        text=one(text,"\tthis->m_InitState = g_lpMusashi->Init(m_musashiInstance, m_musashiWindow);\n\tInitInputs();",
                 "\tthis->m_lpActExecRoot = NULL;\n\tthis->m_InitState = g_lpMusashi->Init(m_musashiInstance, m_musashiWindow);\n\tif (this->m_InitState < 0) return;\n\tInitInputs();")
        text=one(text,"\tg_textureSlots.ReleaseTexture(m_renderTargetKey0);\n\tg_textureSlots.ReleaseTexture(m_renderTargetKey1);",
                 "\tif (this->m_InitState >= 0) {\n\t\tg_textureSlots.ReleaseTexture(m_renderTargetKey0);\n\t\tg_textureSlots.ReleaseTexture(m_renderTargetKey1);\n\t}")
    else:
        # Mantieni la sequenza originale, ma non dereferenziare oggetti se un servizio ha fallito.
        text=one(text, "int CMusashi::Init(UINT * instance, UINT window) {", "extern \"C\" void jet2_core_log(const char *);\nint CMusashi::Init(UINT * instance, UINT window) {")
        text=one(text,"int CMusashi::Init(UINT * instance, UINT window) {\n\tthis->window = window;\n\tthis->instance = instance;\n\tHRESULT res;\n\tfloat * data;\n\tint ret = MMath_Initialize();\n\tif (ret >= 0 && (res = MMatrix_Initialize(0x10)) >= 0) {\n\t\tMGLCLASS settings;\n\t\tmemset(&settings, 0, sizeof(settings));\n\t\tsettings.multiSampleType = 0;\n\t\tsettings.size = sizeof settings;\n\t\tsettings.window = window;\n\t\tsettings.width = 640;\n\t\tsettings.height = 480;\n\t\tsettings.colorBits = 16;\n\t\tsettings.backBufferCount = 2;\n\t\tsettings.depthEnabled = 1;\n\t\tsettings.stencilBuffer = 1;\n\t\tsettings.vsync = 1;\n\t\tsettings.textureSlots = 500;\n\t\tsettings.materialCount = 0x1000;\n\t\tsettings.m_MMath = MMath_ExportLibrary();\n\t\tsettings.m_MMatrix = MMatrix_ExportLibrary();\n\t\tres = MGameGL_Initialize(&settings, &g_pMGameGLInterface);\n\t\tif (res >= 0 && (ret = this->CreateControllerManager()) >= 0) {\n\t\t\tres = g_pMGameGLInterface->CreateFont(-1, \"D:\\\\Media\\\\Font\\\\TNRoman.bin\", 2, &g_lpTimesNewRoman);\n\t\t\tg_lpTimesNewRoman->SetScaleAndColour(0x10, -1);\n\t\t\tif (res >= 0\n\t\t\t\t&& (res = CreateDrawFactory(g_pMGameGLInterface, &g_drawFactory)) >= 0\n\t\t\t\t&& (res = g_drawFactory->CreateQuadBatch(0x10, 0, &g_quadBatch)) >= 0) {\n\t\t\t\tthis->CreateShaders();\n\t\t\t\tfor (UINT stage = 0; stage < 4; stage++) {\n\t\t\t\t\tg_textureOps[stage] = 2;\n\t\t\t\t\tg_pMGameGLInterface->setTextureOps(stage, 2);\n\t\t\t\t\tg_texIndexPerStage[stage] = -1;\n\t\t\t\t}\n\t\t\t\tg_pMGameGLInterface->setFogEnable(FALSE);\n\t\t\t\tg_fogEnable = FALSE;\n\t\t\t\tg_pMGameGLInterface->SetAlphaTestEnable(TRUE);\n\t\t\t\tg_pMGameGLInterface->SetMipFilterLinear(0, 1);\n\t\t\t}\n\t\t}\n\t}\n\tres = g_pMGameGLInterface->CreateGammaRamp(&g_gammaRamp);\n\tif (res >= 0) {\n\t\tg_gammaRamp->ResetRamp();\n\t\tres = CreateSoundSystem(0, (IUnknown * *)&g_soundSystem, NULL);\n\t\tif (res >= 0 && (res = StartADX()) >= 0\n\t\t\t&& (res = g_pMGameGLInterface->CreateBuffers(2, 1, 0, 0, &this->buffer)) >= 0\n\t\t\t&& (ret = this->buffer->LockVertices((BYTE * *)&data, 0)) >= 0) {\n\t\t\tdata[2] = -1.0f;\n\t\t\tdata[1] = -1.0f;\n\t\t\tdata[0] = -1.0f;\n\t\t\tthis->buffer->UnlockVertices();\n\t\t}\n\t}\n\treturn res;\n}","int CMusashi::Init(UINT * instance, UINT window) {\n    this->window = window;\n    this->instance = instance;\n    HRESULT res = MMath_Initialize();\n    if (res < 0) { jet2_core_log(\"JSRF BOOT: MMath initialization failed\"); return res; }\n    res = MMatrix_Initialize(0x10);\n    if (res < 0) { jet2_core_log(\"JSRF BOOT: matrix stack initialization failed\"); return res; }\n    MGLCLASS settings{};\n    settings.multiSampleType = 0;\n    settings.size = sizeof settings;\n    settings.window = window;\n    settings.width = 640;\n    settings.height = 480;\n    settings.colorBits = 16;\n    settings.backBufferCount = 2;\n    settings.depthEnabled = 1;\n    settings.stencilBuffer = 1;\n    settings.vsync = 1;\n    settings.textureSlots = 500;\n    settings.materialCount = 0x1000;\n    settings.m_MMath = MMath_ExportLibrary();\n    settings.m_MMatrix = MMatrix_ExportLibrary();\n    res = MGameGL_Initialize(&settings, &g_pMGameGLInterface);\n    if (res < 0 || !g_pMGameGLInterface) { jet2_core_log(\"JSRF BOOT: graphics initialization failed\"); return res < 0 ? res : E_FAIL; }\n    res = this->CreateControllerManager();\n    if (res < 0 || !g_inputManager) { jet2_core_log(\"JSRF BOOT: input initialization failed\"); return res < 0 ? res : E_FAIL; }\n    res = g_pMGameGLInterface->CreateFont(-1, \"D:\\\\Media\\\\Font\\\\TNRoman.bin\", 2, &g_lpTimesNewRoman);\n    if (res < 0 || !g_lpTimesNewRoman) { jet2_core_log(\"JSRF BOOT: font loading failed\"); return res < 0 ? res : E_FAIL; }\n    g_lpTimesNewRoman->SetScaleAndColour(0x10, -1);\n    res = CreateDrawFactory(g_pMGameGLInterface, &g_drawFactory);\n    if (res < 0 || !g_drawFactory) { jet2_core_log(\"JSRF BOOT: draw factory failed\"); return res < 0 ? res : E_FAIL; }\n    res = g_drawFactory->CreateQuadBatch(0x10, 0, &g_quadBatch);\n    if (res < 0 || !g_quadBatch) { jet2_core_log(\"JSRF BOOT: quad batch failed\"); return res < 0 ? res : E_FAIL; }\n    this->CreateShaders();\n    for (UINT stage=0; stage<4; stage++) {\n        g_textureOps[stage]=2;\n        g_pMGameGLInterface->setTextureOps(stage, 2);\n        g_texIndexPerStage[stage]=-1;\n    }\n    g_pMGameGLInterface->setFogEnable(FALSE);\n    g_fogEnable=FALSE;\n    g_pMGameGLInterface->SetAlphaTestEnable(TRUE);\n    g_pMGameGLInterface->SetMipFilterLinear(0, 1);\n    res = g_pMGameGLInterface->CreateGammaRamp(&g_gammaRamp);\n    if (res < 0 || !g_gammaRamp) { jet2_core_log(\"JSRF BOOT: gamma ramp failed\"); return res < 0 ? res : E_FAIL; }\n    g_gammaRamp->ResetRamp();\n    res = CreateSoundSystem(0, (IUnknown**)&g_soundSystem, NULL);\n    if (res < 0 || !g_soundSystem) { jet2_core_log(\"JSRF BOOT: sound system failed\"); return res < 0 ? res : E_FAIL; }\n    res = StartADX();\n    if (res < 0) { jet2_core_log(\"JSRF BOOT: ADX initialization failed\"); return res; }\n    res = g_pMGameGLInterface->CreateBuffers(2, 1, 0, 0, &this->buffer);\n    if (res < 0 || !this->buffer) { jet2_core_log(\"JSRF BOOT: vertex buffer creation failed\"); return res < 0 ? res : E_FAIL; }\n    float* data = NULL;\n    res = this->buffer->LockVertices((BYTE**)&data, 0);\n    if (res < 0 || !data) { jet2_core_log(\"JSRF BOOT: vertex buffer lock failed\"); return res < 0 ? res : E_FAIL; }\n    data[2]=data[1]=data[0]=-1.0f;\n    this->buffer->UnlockVertices();\n    jet2_core_log(\"JSRF BOOT: initial services ready\");\n    return S_OK;\n}")
        # Il parametro istanza dell'XDK ha 32 bit. Mai troncare un puntatore LP64.
        text=one(text,"\tint ret = CreateInputManager((UINT)this->instance, this->window, 0, &g_inputManager, NULL);",
                 "\tconst std::uintptr_t instanceValue = reinterpret_cast<std::uintptr_t>(this->instance);\n\tif (instanceValue > UINT32_MAX) return E_INVALIDARG;\n\tint ret = CreateInputManager(static_cast<UINT>(instanceValue), this->window, 0, &g_inputManager, NULL);")
    return text.encode("latin-1")
