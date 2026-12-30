"""Trasformazioni BE del target PPC32: nessun allargamento di pointer desktop.
Applicare a ogni sorgente PRIMA di compilare, dopo overlay nativo.
Il file x64/wide.py rimane la sorgente condivisa dei call site sized.
"""
from functools import lru_cache
from pathlib import Path
import runpy

@lru_cache(maxsize=4)
def _wide(repo: str):
    return runpy.run_path(str(Path(repo) / "x64" / "wide.py"))["WIDE"]

def _replace(data: bytes, old: str, new: str, rel: str) -> bytes:
    a, b = old.encode("utf-8"), new.encode("utf-8")
    n=data.count(a)
    if n!=1:
        raise RuntimeError(f"Native32 endian: {rel}: expected one replacement, got {n}: {old[:100]!r}")
    return data.replace(a,b,1)

def apply_native32_endian(rel: str,data: bytes,repo: Path)->bytes:
    rel=rel.replace("\\","/").removeprefix("src/")
    # I file della decompilazione possono avere CRLF: mantenere line endings.
    crlf=b"\r\n" in data
    text=data.replace(b"\r\n",b"\n") if crlf else data
    wide=_wide(str(Path(repo).resolve()))
    selected=[]
    if rel in ("JSRF/Files/FileManager.cpp","JSRF/Files/PlayerFileLoaders.cpp","JSRF/Files/MapStageLoaders.cpp",
               "JSRF/Files/ProgressFileLoaders.cpp","JSRF/Files/FontGarageFiles.cpp","JSRF/Files/LogoFiles.cpp","JSRF/Files/IconAndSprNormLoaders.cpp",
               "JSRF/Files/TitleFiles.cpp","JSRF/Files/CPlayDemo.cpp"):
        selected=[(a,b) for a,b in wide[rel] if "__ORDER_BIG_ENDIAN__" in b]
        if rel=="JSRF/Files/FontGarageFiles.cpp":
            selected.append(("\t\t\tAddWavInfo(8, this->fonts.file);",
                "\t\t\tif (!AddWavInfo(8, this->fonts.file)) {\n"
                "\t\t\t\tvirtualFree(this->fonts.file); this->fonts.file=NULL;\n"
                "\t\t\t\tthis->fonts.soundLoaded=FALSE; this->fonts.state=7; return FALSE;\n"
                "\t\t\t}"))
        if rel=="JSRF/Files/LogoFiles.cpp":
            # FinishRead e AbandonRead chiudono il file. Il buffer resta
            # di proprietà del lettore anche su errore o cancellazione.
            selected.append(("if (!WideLoadLogoTextures(this->logoFile,this->fileSize,this->logoTextures)) return FALSE;",
                             "if (!WideLoadLogoTextures(this->logoFile,this->fileSize,this->logoTextures)) {\n"
                             "\t\t\t\tthis->freeLogo(0); this->logoState=7; return FALSE;\n"
                             "\t\t\t}"))
            selected.append(("void FileManager::freeLogo(DWORD id) {",
                             "void FileManager::freeLogo(DWORD id) {\n"
                             "\tif (this->logoFile) { VirtualFree(this->logoFile, 0, MEM_RELEASE); this->logoFile = NULL; }\n"
                             "\tthis->logoState = 0;"))
        if rel=="JSRF/Files/CPlayDemo.cpp":
            # LoadedDemo.missionCode è un DWORD numerico già normalizzato
            # da WideLoadDemoSized; il byte dell'union LE non vale in BE.
            selected.extend([
                ('#include "Files.hpp"','#include "Files.hpp"\n#include "Xbox360Demo.hpp"'),
                ('g_lpActMan->SetGlobal(eGLOBAL_CHAPTER, this->file->bytes[1]);',
                 'g_lpActMan->SetGlobal(eGLOBAL_CHAPTER, jet2::xbox360::disc::demo_mission_chapter(this->file->missionCode));')
            ])
        if rel=="JSRF/Files/TitleFiles.cpp":
            # Le chiamate Wide sono già inserite dai fixup sopra. Un formato
            # rifiutato non è un read asincrono in attesa: libera tutto ed
            # entra nello stato terminale non-loaded (default FALSE).
            for check in (
                "WideParseTitleDat(&this->title,this->titleDat,this->fileSize)",
                "WideParseTitleBin(&this->title,this->title.bin,this->fileSize)",
                "WideLoadDemoSized(&this->playdemo,this->playdemo.file,this->fileSize)",
            ):
                selected.append(("if (!"+check+") return FALSE;",
                                 "if (!"+check+") { this->freeTitle(0); this->titleState=7; return FALSE; }"))
            # FinishRead non libera il buffer. Anche AbandonRead chiude
            # soltanto l'handle: freeTitle è l'owner del DAT ancora pending.
            selected.append(("void FileManager::freeTitle(DWORD id) {",
                "void FileManager::freeTitle(DWORD id) {\n"
                "\tif (this->titleDat != NULL) {\n"
                "\t\tVirtualFree(this->titleDat, 0, MEM_RELEASE);\n"
                "\t\tthis->titleDat = NULL;\n"
                "\t}"))
    elif rel=="JSRF/Files/CacheCarEndingFiles.cpp":
        selected=[(a,b) for a,b in wide[rel] if "__ORDER_BIG_ENDIAN__" in b]
        selected += [("\t\tSCacheTable * fbuf = this->cacheTableFileBuf;\n\t\tfbuf->paths = (char **)((int)fbuf->paths + (int)fbuf);\n\t\tfor (UINT i = 0; i < this->cacheTableFileBuf->count; i++) {\n\t\t\tUINT * path = (UINT *)&this->cacheTableFileBuf->paths[i];\n\t\t\t*path = *path + (UINT)fbuf;\n\t\t}\n","\t\tif (!WideRelocateCacheTable(this->cacheTableFileBuf,this->fileSize)) {\n\t\t\tVirtualFree(this->cacheTableFileBuf,0,MEM_RELEASE); this->cacheTableFileBuf=NULL;\n\t\t\tthis->cacheTableReadState=2; return FALSE;\n\t\t}\n"),
                     ("\t\tSCacheTable * fbuf = this->dmCacheTableBuffer;\n\t\tfbuf->paths = (char **)((int)fbuf->paths + (int)fbuf);\n\t\tfor (UINT i = 0; i < this->dmCacheTableBuffer->count; i++) {\n\t\t\tUINT * path = (UINT *)&this->dmCacheTableBuffer->paths[i];\n\t\t\t*path = *path + (UINT)fbuf;\n\t\t}\n","\t\tif (!WideRelocateCacheTable(this->dmCacheTableBuffer,this->fileSize)) {\n\t\t\tVirtualFree(this->dmCacheTableBuffer,0,MEM_RELEASE); this->dmCacheTableBuffer=NULL;\n\t\t\tthis->dmCacheTableReadState=2; return FALSE;\n\t\t}\n")]
    elif rel=="JSRF/Files/CCacheBuilder.cpp":
        selected=[
            ('UINT word = this->pathIndex / 32;\n\t\t\t\tUINT bit = this->pathIndex - word * 32;',
             'UINT word = index / 32;\n\t\t\t\tUINT bit = index - word * 32;'),
            ('((1 << bit) & this->done[this->currentTable * 8 + word])',
             '((1u << bit) & this->done[this->currentTable * 8 + word])'),
            ('void CCacheBuilder::SetDoneBit(UINT pathIndex, int value) {',
             'void CCacheBuilder::SetDoneBit(UINT pathIndex, int value) {\n\tif (pathIndex>=256 || this->currentTable<0 || this->currentTable>=9) return;'),
            ('~(1 << bit);','~(1u << bit);'),
            ('|= value << bit;','|= (value ? 1u : 0u) << bit;'),
            ('BOOL CCacheBuilder::IsTableDone() {\n\tUINT last = (this->pathCnt - 1) / 32;\n\tint bit = this->pathCnt - last * 32 - 1;\n\tif ((((1 << bit) * 2 - 2) | 1) != this->done[this->currentTable * 8 + last]) {\n\t\treturn FALSE;\n\t}\n\tint n = last - 1;\n\tif (n >= 0) {\n\t\tDWORD * word = &this->done[this->currentTable * 8 + n];\n\t\tdo {\n\t\t\tif (*word != 0xFFFFFFFF) {\n\t\t\t\treturn FALSE;\n\t\t\t}\n\t\t\tn++;\n\t\t\tword++;\n\t\t} while (n >= 0);\n\t}\n\treturn TRUE;\n}',
             'BOOL CCacheBuilder::IsTableDone() {\n\tif (this->currentTable<0 || this->currentTable>=9 || this->pathCnt>256) return FALSE;\n\tfor (UINT i=0;i<this->pathCnt;++i)\n\t\tif (!(this->done[this->currentTable*8+i/32] & (1u<<(i%32)))) return FALSE;\n\treturn TRUE;\n}')
        ]
    elif rel=="JSRF/Core/CTextureSlots.cpp":
        # Il layout TextureRecord raw PPC32 è ancora valido per le vecchie chiamate.
        selected=[(a,b) for a,b in wide[rel] if "bool CTextureSlots::ParseTextureSized" in b]
        selected.insert(0,('#include "CTextureSlots.hpp"','#include "CTextureSlots.hpp"\n#include "../Files/Xbox360PlayerTexture.hpp"'))
    elif rel=="JSRF/Core/CTextureSlots.hpp":
        selected=[(a,b) for a,b in wide[rel] if "bool ParseTextureSized" in b]
    elif rel=="MUSASHI/MGameGL.hpp":
        selected=[(a,b) for a,b in wide[rel] if "conserva dimensions" in b]
    elif rel=="JSRF/Files/MotionFile.hpp":
        selected=[('#include "FileSection.hpp"\n','#include "FileSection.hpp"\n#include "WideFiles.hpp"\n')]
    elif rel=="JSRF/Files/FileTypeReaders.cpp":
        selected=[('readSize = GetFileSize(file, NULL);','readSize = this->fileSize = GetFileSize(file, NULL);')]
        selected.append(("memset(&this->title, 0, sizeof(this->title));",
                         "memset(&this->title, 0, sizeof(this->title));\n"
                         "\tthis->titleState = 0; this->titleDat = NULL;\n"
                         "\tmemset(&this->playdemo, 0, sizeof(this->playdemo));"))
    elif rel=="JSRF/Mission/RacePathManager.hpp":
        # In PPC32 si può mantenere StageBin::StageBin originale, che effettua
        # relocation in place sulla nostra copia nativa. Non serve StageBuilt
        # né modificare StageCollisions/OffPtr/StageRails del layout originale.
        selected=[('\tStageBinFile *    fileBuf;           // 0xC48\n',
                   '\tStageBinFile *    fileBuf;           // 0xC48\n\tvoid * ownedStageFile; // copia endian PPC32\n')]
    elif rel=="JSRF/Files/StageBin.cpp":
        selected=[('this->fileBuf = (StageBinFile *)stgBinBuf;',
                   'this->fileBuf = (StageBinFile *)stgBinBuf;\n\tthis->ownedStageFile = NULL;'),
                  ('\tif (this->modelSets != NULL) {\n\t\toperator delete(this->modelSets);\n\t}\n}\n',
                   '\tif (this->modelSets != NULL) {\n\t\toperator delete(this->modelSets);\n\t}\n\toperator delete(this->ownedStageFile);\n}\n')]
    if rel=="JSRF/Stage/StageObjectHelpers.cpp":
        selected=[("void SetupStageObjectModel(StageObjFile * file, UINT index, ModelNode * nodes) {\n\tUINT bits;\n\tswitch (file->fileNumber) {\n\tcase 1:\n\t\tbits = ModelBitsFile1(index);\n\t\tbreak;\n\tcase 2:\n\t\tbits = ModelBitsFile2(index);\n\t\tbreak;\n\tcase 3:\n\t\tbits = ModelBitsFile3(index);\n\t\tbreak;\n\tcase 4:\n\t\tbits = 0x20000800;\n\t\tbreak;\n\tdefault:\n\t\tif (index > 2 && index == 3) {\n\t\t\tbits = 0xA2000800;\n\t\t} else if (index <= 2) {\n\t\t\tbits = 0xA0000800;\n\t\t} else {\n\t\t\tbits = 0x20000800;\n\t\t}\n\t\tbreak;\n\t}\n","static UINT WideStageObjectBits(UINT fileNumber, UINT index) {\n\tUINT bits;\n\tswitch (fileNumber) {\n\tcase 1:\n\t\tbits = ModelBitsFile1(index);\n\t\tbreak;\n\tcase 2:\n\t\tbits = ModelBitsFile2(index);\n\t\tbreak;\n\tcase 3:\n\t\tbits = ModelBitsFile3(index);\n\t\tbreak;\n\tcase 4:\n\t\tbits = 0x20000800;\n\t\tbreak;\n\tdefault:\n\t\tif (index > 2 && index == 3) {\n\t\t\tbits = 0xA2000800;\n\t\t} else if (index <= 2) {\n\t\t\tbits = 0xA0000800;\n\t\t} else {\n\t\t\tbits = 0x20000800;\n\t\t}\n\t\tbreak;\n\t}\n\treturn bits;\n}\nbool WideStageObjectTextureRefsValid(UINT fileNumber,UINT index,UINT textureCount) {\n\tUINT bits=WideStageObjectBits(fileNumber,index);\n\tif(bits&0xF00)return true;\n\tif(bits&0x80)return textureCount>4;\n\tif(bits&0x40)return textureCount>5;\n\tif(bits&0x20)return textureCount>6;\n\tif(bits&0x10)return textureCount>7;\n\treturn true;\n}\nvoid SetupStageObjectModel(StageObjFile * file, UINT index, ModelNode * nodes) {\n\tUINT bits=WideStageObjectBits(file->fileNumber,index);\n")]
    if rel=="JSRF/Files/EffectAndStageObjFiles.cpp":
        selected.append(("\tcase 0x17:\n\t\tif (this->FinishRead()) {\n\t\t\tRelocateSection((FileSection *)this->stageObjFileBuf);\n\t\t\tthis->stageObjEntry = (FileSectionEntry *)((BYTE *)this->stageObjFileBuf + 0x10);\n\t\t\tthis->stageObjState = 0x19;",
                         "\tcase 0x17:\n\t\tif (this->FinishRead()) {\n\t\t\tif (!WideBuildStageObjDat(this->stageObjPending,this->stageObjFileBuf,this->fileSize)) return FALSE;\n\t\t\tthis->stageObjState = 0x22;"))
    if rel=="JSRF/Files/CacheCarEndingFiles.cpp":
        selected.append(("\tdatHeld:\n\t\tif (this->FinishRead()) {\n\t\t\tRelocateSection((FileSection *)reader.file);\n\t\t\treader.entry = &((FileSection *)reader.file)->first;\n\t\t\treader.state = 0x1F;",
                         "\tdatHeld:\n\t\tif (this->FinishRead()) {\n\t\t\tif (!WideBuildCarDat(reader.cur,reader.file,this->fileSize)) return FALSE;\n\t\t\treader.state = 0x2B;"))
    if rel=="JSRF/Files/EffectAndStageObjFiles.cpp":
        selected.append(("\tcase 2:\n\t\tif (this->FinishRead()) {\n\t\t\tRelocateSection((FileSection *)this->stageObjFileBuf);\n\t\t\tthis->stageObjEntry = (FileSectionEntry *)((BYTE *)this->stageObjFileBuf + 0x10);\n\t\t\tthis->stageObjState = 4;",
                         "\tcase 2:\n\t\tif (this->FinishRead()) {\n\t\t\tif (!WideBuildStageObjBin(this->stageObjPending,this->stageObjFileBuf,this->fileSize)) return FALSE;\n\t\t\tthis->stageObjState = 3;"))
    if rel=="JSRF/Files/CacheCarEndingFiles.cpp":
        selected.append(("\tbinHeld:\n\t\tif (this->FinishRead()) {\n\t\t\tRelocateSection((FileSection *)reader.file);\n\t\t\treader.entry = &((FileSection *)reader.file)->first;\n\t\t\treader.state = 4;",
                         "\tbinHeld:\n\t\tif (this->FinishRead()) {\n\t\t\tif (!WideBuildCarBin(reader.cur,reader.file,this->fileSize)) return FALSE;\n\t\t\treader.state = 3;"))
    if rel=="JSRF/Files/FileManagerEnemies.cpp":
        selected=[("BOOL FileManager::readEnemy() {","CModel* WideMakeEnemyModel(UINT flags,ModelNode* data) {\n\tCModel* model=NULL;\n\tUINT f=0;\n\tif ((flags & 8) != 0) {\n\t\tCShadowModel * skin = new CShadowModel;\n\t\tskin->flags &= ~2;\n\t\tskin->flags |= (flags & 1) << 1;\n\t\tskin->Create(g_pMGameGLInterface, g_drawFactory, data);\n\t\tmodel = skin;\n\t} else if ((flags & 0x10) != 0) {\n\t\tCGizaModel * big = new CGizaModel;\n\t\tbig->Create(g_pMGameGLInterface, g_drawFactory, data);\n\t\tmodel = big;\n\t} else if ((flags & 0x40) != 0) {\n\t\tCLayeredModel * shaded = new CLayeredModel;\n\t\tshaded->flags &= ~4;\n\t\tshaded->flags |= flags & 4;\n\t\tf = flags;\n\t\tif ((f & 0x80) == 0) {\n\t\t\tf = f >> 8 & 1;\n\t\t} else {\n\t\t\tf = f >> 8 & 1 | 2;\n\t\t}\n\t\tshaded->shaderIndex = f;\n\t\tshaded->Create(g_pMGameGLInterface, g_drawFactory, data);\n\t\tshaded->drawMode = ChooseDrawMode(flags, shaded);\n\t\tshaded->stage23Key = 0x102;\n\t\tmodel = shaded;\n\t} else if ((flags & 0x2000) != 0) {\n\t\tCPaintModel * shaded = new CPaintModel;\n\t\tshaded->flags &= ~4;\n\t\tshaded->flags |= flags & 4;\n\t\tf = flags;\n\t\tif ((f & 0x80) == 0) {\n\t\t\tf = f >> 8 & 1;\n\t\t} else {\n\t\t\tf = f >> 8 & 1 | 2;\n\t\t}\n\t\tshaded->shaderIndex = f;\n\t\tshaded->Create(g_pMGameGLInterface, g_drawFactory, data);\n\t\tshaded->drawMode = ChooseDrawMode(flags, shaded);\n\t\tshaded->stage2Key = 0x102;\n\t\tmodel = shaded;\n\t} else {\n\t\tmodel = new CModel;\n\t\tmodel->flags &= ~2;\n\t\tmodel->flags |= (flags & 1) << 1;\n\t\tmodel->flags &= ~4;\n\t\tmodel->flags |= flags & 4;\n\t\tf = flags;\n\t\tif ((f & 0x80) == 0) {\n\t\t\tf = f >> 8 & 1;\n\t\t} else {\n\t\t\tf = f >> 8 & 1 | 2;\n\t\t}\n\t\tmodel->shaderIndex = f;\n\t\tmodel->flags &= ~0x40;\n\t\tmodel->flags |= flags >> 9 & 0x40;\n\t\tmodel->flags &= ~0x10;\n\t\tmodel->flags |= (flags & 2) << 3;\n\t\tmodel->Create(g_pMGameGLInterface, g_drawFactory, data);\n\t\tmodel->drawMode = ChooseDrawMode(flags, model);\n\t}\n\tmodel->flags &= ~0x80;\n\tmodel->flags |= flags >> 1 & 0x80;\n\tmodel->flags &= ~8;\n\tmodel->flags |= flags >> 0xB & 8;\n\tmodel->flags &= ~0x10;\n\tmodel->flags |= (flags & 2) << 3;\n\tif ((flags >> 16 & 1) == 0) {\n\t\tmodel->stage1Key = TextureKeyForKind(0);\n\t} else {\n\t\tmodel->stage1Key = TextureKeyForKind(1);\n\t}\n\tmodel->flags &= ~1;\n\tmodel->flags |= flags >> 0xC & 1;\n\treturn model;\n}\n\nBOOL FileManager::readEnemy() {"),
                  ("EnemyRecordFrame * record = (EnemyRecordFrame *)((BYTE *)&reader + id * 0x30 - 0x6F8);", "if (id>=24||id==14) return FALSE;\n\tEnemyFile * record = &this->enemyRecords[id];"),
                  ("this->ParseEnemyDat((EnemyModelFile *)reader.file);","if (!WideBuildEnemyDat(record,id,reader.modelFlags,reader.file,this->fileSize)) return FALSE;"),
                  ("this->ParseEnemyBin(record->record.file);","if (!WideBuildEnemyBin(record,record->file,this->fileSize)) return FALSE;"),
                  ("for (UINT i = 0; i < record->record.modelCount; i++) {", "for (UINT i = 0; i < record->record.modelCount; i++) {\n\t\t\tif (!record->record.models[i]) continue;")]
    if rel=="JSRF/Files/EffectAndStageObjFiles.cpp":
        selected += [
            ("LoadEffects(6, (void **)&this->effectFileBuf);","if (!WideLoadEffects(6,(void **)&this->effectFileBuf,this->fileSize)) return FALSE;"),
            ("RetainEffectBin(6, (void **)&this->effectFileBuf);","if (!WideRetainEffectBin(6,(void **)&this->effectFileBuf,this->fileSize)) return FALSE;"),
            ("LoadEffects(this->effectId, (void **)&this->effectFileBuf);","if (!WideLoadEffects(this->effectId,(void **)&this->effectFileBuf,this->fileSize)) return FALSE;"),
            ("RetainEffectBin(this->effectId, (void **)&this->effectFileBuf);","if (!WideRetainEffectBin(this->effectId,(void **)&this->effectFileBuf,this->fileSize)) return FALSE;"),
            ("void ReleaseEffects(int id) {\n\tif (!g_effectFileStates[id].loaded) return;","void ReleaseEffects(int id) {\n\tif (id<0||id>=25||(!g_effectFileStates[id].loaded&&!WideEffectPending(id))) return;\n\tWideClearEffectPending(id);"),
            ("ParticleParams * next = record->next;\n\t\t\t\t\toperator delete(record);","ParticleParams * next = record->next;\n\t\t\t\t\tWideReleaseEffectBinding(record);\n\t\t\t\t\toperator delete(record);")]
    if rel=="JSRF/Files/FileManagerEnemies.cpp":
        selected += [
            ("LoadEffects(g_enemyEffectFiles[reader.enemyId], &reader.file);","if (!WideLoadEffects(g_enemyEffectFiles[reader.enemyId],&reader.file,this->fileSize)) return FALSE;"),
            ("RetainEffectBin(g_enemyEffectFiles[reader.enemyId], &reader.file);","if (!WideRetainEffectBin(g_enemyEffectFiles[reader.enemyId],&reader.file,this->fileSize)) return FALSE;")]
    if rel=="JSRF/Files/PeopleFiles.cpp":
        selected=[('this->ParsePeopleDat(this->peopleFile);','if (!WideBuildPeopleDat(rec,this->peopleFile,this->fileSize)) return FALSE;'),
                  ('this->ParsePeopleBin(rec->file);','if (!WideBuildPeopleBin(rec,rec->file,this->fileSize)) return FALSE;'),
                  ('for (UINT i = 0; i < rec->modelCount; i++) {\n\t\t\tif (i < rec->partTexturesCount)', 'for (UINT i = 0; i < rec->modelCount; i++) {\n\t\t\tif (!rec->models[i]) continue;\n\t\t\tif (i < rec->partTexturesCount)')]
    if rel=="JSRF/Stage/CSysTagManager.cpp":
        selected=[("act->SpawnFromRecord((StageObjectSpawn *)&value,","act->SpawnFromRecord((StageObjectSpawn *)value,")]
        old,new=selected.pop()
        if text.count(old.encode())!=2: raise RuntimeError("Mission tag spawn pointer expected two sites")
        text=text.replace(old.encode(),new.encode())
        # VC7 emetteva copie esterne di queste funzioni inline del .cpp.
        # GCC puo' eliminarle: le dichiarazioni nell'header sono non-inline.
        selected=[("inline BOOL CSysTagManager::IsTagActive(UINT id)", "BOOL CSysTagManager::IsTagActive(UINT id)"),
                  ("inline CSysTagManagerChild * CSysTagManager::FindTag(UINT id)", "CSysTagManagerChild * CSysTagManager::FindTag(UINT id)")]
    if rel=="JSRF/Hud/CTextRenderer.cpp":
        selected=[("inline int CTextRenderer::FindKanjiGlyph(WORD code)", "int CTextRenderer::FindKanjiGlyph(WORD code)")]
    if rel=="JSRF/Mission/CMission.cpp":
        # Le condizioni e le scritture dello script si alternano: non fare un
        # pre-pass che le esegua. Calcolare solo la capacita massima strutturale.
        selected += [
            ('#include "CMission.hpp"', '#include "CMission.hpp"\n#include "../Files/Xbox360MissionResource.hpp"\n#include <cstdio>\n#include <cstdlib>\n\nstatic Resource * AllocateNativeMissionResources(const MissionBin * bin) {\n\tstatic_assert(eFILETYPE_PLAYER == 2, "player resource ABI");\n\tstd::size_t bytes=0;\n\tconst Resource * entries=(const Resource *)bin->resources.offset.p;\n\tif (!jet2::xbox360::disc::mission_resource_bytes(entries,bin->resources.count,bytes)) {\n\t\tstd::fputs("JET2_MISSION_RESOURCE invalid capacity\\n", stderr); std::abort();\n\t}\n\tResource * out=(Resource *)operator new(bytes);\n\tif (!out) { std::fputs("JET2_MISSION_RESOURCE allocation failed\\n", stderr); std::abort(); }\n\treturn out;\n}'),
            ('\n\t\tresources = (Resource *)operator new((bin->resources.count + 9) * sizeof(Resource));',
             '\n\t\tresources = AllocateNativeMissionResources(bin);'),
            ('\n\tresources = (Resource *)operator new((bin->resources.count + 9) * sizeof(Resource));',
             '\n\tresources = AllocateNativeMissionResources(bin);')]
        # Il campo contiene un offset disco DWORD prima della relocation, non
        # un indirizzo: il test unsigned > 0 della routine originale è nonzero.
        selected.append(("static __forceinline void ResolveCmdList(MissionBin * bin, OffCnt & header) {\n\tif (header.offset.p > 0) {",
                         "static __forceinline void ResolveCmdList(MissionBin * bin, OffCnt & header) {\n\tif (header.offset.o != 0) {"))
    if rel=="JSRF/Files/PlayerFileLoaders.cpp":
        # Il contatore del ciclo precedente (texture) è già fuori scope: due
        # cicli di distruzione indipendenti, come nel ramo dei personaggi caricati.
        selected += [("for (i = 0; i < 13; i++) {\n\t\t\tif (this->pendingCharacter->partTextures[i] != NULL)",
                      "for (UINT i = 0; i < 13; i++) {\n\t\t\tif (this->pendingCharacter->partTextures[i] != NULL)"),
                     ("for (i = 0; i < 10; i++) {\n\t\t\tif (this->pendingCharacter->clothPartTextures[i] != NULL)",
                      "for (UINT i = 0; i < 10; i++) {\n\t\t\tif (this->pendingCharacter->clothPartTextures[i] != NULL)")]
    if rel=="JSRF/Files/FileManager.cpp":
        selected.append(("this->SetListBins(this->mark.listBin);","if (!WideBuildMarkKeys(0,this->mark.listBin,this->fileSize)) return FALSE;"))
        selected.append(("this->BuildListModels(this->listDat);","if (!WideBuildMarkModels(0,this->listDat,this->fileSize)) return FALSE;"))
        selected.append(("this->SetModelBins(this->mark.modelBin);","if (!WideBuildMarkKeys(1,this->mark.modelBin,this->fileSize)) return FALSE;"))
        selected.append(("this->BuildModels(this->modelDat);","if (!WideBuildMarkModels(1,this->modelDat,this->fileSize)) return FALSE;"))
        selected.append(("this->SetWallBins(this->mark.wallBin);","if (!WideBuildMarkKeys(2,this->mark.wallBin,this->fileSize)) return FALSE;"))
        selected.append(("this->BuildWallModels(this->wallDat);","if (!WideBuildMarkModels(2,this->wallDat,this->fileSize)) return FALSE;"))
        selected.append(("this->SetKeyboard1Bins(this->mark.keyboard1Bin);","if (!WideBuildMarkKeys(3,this->mark.keyboard1Bin,this->fileSize)) return FALSE;"))
        selected.append(("this->SetKeyboard2Bins(this->mark.keyboard2Bin);","if (!WideBuildMarkKeys(4,this->mark.keyboard2Bin,this->fileSize)) return FALSE;"))
        selected.append(("this->BuildKeyboard1Models(this->keyboard1Dat);","if (!WideBuildMarkModels(3,this->keyboard1Dat,this->fileSize)) return FALSE;"))
        selected.append(("this->SetFont1Bins(this->mark.font1Bin);","if (!WideBuildMarkKeys(5,this->mark.font1Bin,this->fileSize)) return FALSE;"))
        selected.append(("this->BuildFont1Models(this->font1Dat);","if (!WideBuildMarkModels(5,this->font1Dat,this->fileSize)) return FALSE;"))
        selected.append(("this->ParseMarkTextures(this->texDat);","if (!WideBuildMarkTextures(this->texDat,this->fileSize)) return FALSE;"))
        selected.append(("this->SetMotionDat(this->motionDat);","if (!WideBuildMarkMotions(this->motionDat,this->fileSize)) return FALSE;"))
        selected.append(("this->SetCameraDat(this->cameraDat);","if (!WideBuildMarkCamera(this->cameraDat,this->fileSize)) return FALSE;"))
        selected.append(("this->ParseMiscDat(this->miscDat, this->miscFilesLoading);","if (!WideBuildMiscDat(this->miscFilesLoading,this->miscDat,this->fileSize)) return FALSE;"))
        selected.append(("resolveMissionBinPtrs(this->pendingMissionBin->buf);","if (!WideNormalizeMissionBin(this->pendingMissionBin->buf,this->fileSize)) return FALSE;"))
        selected.append(("\t\tthis->missionDatReading->recordHeads = (MissionDatRecordHead **)operator new(this->missionDatReading->count * 4);\n\t\tmemset(this->missionDatReading->recordHeads, 0, this->missionDatReading->count * 4);\n\t\tthis->missionDatReading->drawRecords = (BatchDrawRecord **)operator new(this->missionDatReading->count * 4);\n\t\tmemset(this->missionDatReading->drawRecords, 0, this->missionDatReading->count * 4);\n\t\t{\n\t\t\tvoid * file = this->missionDatFile;\n\t\t\tMissionDatRecord * record = (MissionDatRecord *)file;\n\t\t\tHRESULT hr = g_batchBuffer.AllocBuffers();\n\t\t\tif (hr >= 0) {\n\t\t\t\tint index;\n\t\t\t\tdo {\n\t\t\t\t\tMissionDatRecord * cur = record;\n\t\t\t\t\tif (cur->index >= 0 && record->index < (int)this->missionDatReading->count) {\n\t\t\t\t\t\tthis->missionDatReading->recordHeads[record->index] = new MissionDatRecordHead;\n\t\t\t\t\t\t*this->missionDatReading->recordHeads[record->index] = *record;\n\t\t\t\t\t\tFileSection * mesh = &record->mesh;\n\t\t\t\t\t\tRelocateModel(mesh, (ModelNode *)&mesh->first);\n\t\t\t\t\t\tthis->missionDatReading->drawRecords[record->index] = new BatchDrawRecord;\n\t\t\t\t\t\tAppendBatchMesh(this->missionDatReading->drawRecords[record->index], record->index, g_pMGameGLInterface, g_drawFactory, (MeshDescription **)&mesh->first);\n\t\t\t\t\t}\n\t\t\t\t\tindex = cur->index;\n\t\t\t\t\trecord = (MissionDatRecord *)((BYTE *)record + record->size);\n\t\t\t\t} while (index >= 0);\n\t\t\t\tg_batchBuffer.CreateMeshHandle();\n\t\t\t}\n\t\t}\n", "\t\tif (!WideBuildMissionDat(this->missionDatReading,this->missionDatFile,this->fileSize)) return FALSE;\n"))
    if rel=="JSRF/Files/MarkDefaultFiles.cpp":
        selected=[("g_textureSlots.LoadFixedKeyTexture(0, (int)this->markDefault.file);","if (!g_textureSlots.LoadFixedKeyTextureSized(0,this->markDefault.file,this->fileSize)) return FALSE;"),
                  ("g_textureSlots.LoadFixedKeyTexture(1, (int)this->markDefault.file);","if (!g_textureSlots.LoadFixedKeyTextureSized(1,this->markDefault.file,this->fileSize)) return FALSE;")]
    if rel=="JSRF/Core/CTextureSlots.cpp":
        selected.append(("UINT CTextureSlots::LoadFixedKeyTexture(int index, UINT texture) {","bool CTextureSlots::LoadFixedKeyTextureSized(int index,const void* bytes,size_t size){\n    if(index<0||index>=2||!bytes||size!=1024u*1024u)return false;\n    UINT key=g_fixedTextureKeys[index],bucket=key&0xFF;\n    TextureSlot* node=nullptr;\n    for(auto found=this->buckets[bucket];found;found=found->next)if(found->key==key){node=found;break;}\n    UINT slot=0;\n    bool existing=node!=nullptr;\n    if(existing){if(node->slot>=500||node->refCount<=0)return false;slot=node->slot;}\n    else{\n        node=this->freeHead;if(!node)return false;\n        while(slot<500&&this->slotUsed[slot])++slot;\n        if(slot>=500)return false;\n    }\n    TextureDesc desc{};desc.data=const_cast<void*>(bytes);\n    desc.dimensions=0x400;desc.flags=0x1000206;desc.levels=0;\n    if(g_pMGameGLInterface->LoadTexture(slot,&desc)<0){if(!existing)g_pMGameGLInterface->FreeTextures(slot);return false;}\n    if(!existing){\n        this->freeHead=node->freeNext;if(!this->freeHead)this->freeTail=NULL;\n        --this->freeCount;this->Link(node,key,bucket);node->slot=slot;this->slotUsed[slot]=TRUE;\n    }\n    return true;\n}\nUINT CTextureSlots::LoadFixedKeyTexture(int index, UINT texture) {"))
    if rel=="JSRF/Core/CTextureSlots.hpp":
        selected.append(("UINT LoadFixedKeyTexture(int index, UINT texture);","bool LoadFixedKeyTextureSized(int index,const void* data,size_t size);\n\tUINT LoadFixedKeyTexture(int index, UINT texture);"))

    # Raw GRF/BC3 pixel readers: keep payload byte order, use logical read size.
    if rel=="JSRF/Files/MarkTexFiles.cpp":
        selected += [["#include \"EffectAndStageObjFiles.hpp\"","#include \"EffectAndStageObjFiles.hpp\"\n#include \"Xbox360TagPixels.hpp\"\nnamespace { const void* readyMarkTex=nullptr; size_t readyMarkTexBytes=0; }\nextern \"C\" size_t WideMarkTexBytes(const void* bytes){return bytes&&bytes==readyMarkTex?readyMarkTexBytes:0;}"],["BOOL FileManager::initMarkTex(UINT index) {\n","BOOL FileManager::initMarkTex(UINT index) {\n\tif(readyMarkTex&&this->markTex.file==readyMarkTex)VirtualFree(this->markTex.file,0,MEM_RELEASE);\n\tthis->markTex.file=NULL;readyMarkTex=nullptr;readyMarkTexBytes=0;\n"],["void * FileManager::getMarkTex(DWORD id, DWORD y, DWORD z) {\n\tif (this->markTex.done != 0)","void * FileManager::getMarkTex(DWORD id, DWORD y, DWORD z) {\n\tif (this->markTex.done != 0 && WideMarkTexBytes(this->markTex.file))"],["BOOL FileManager::readMarkTex() {\n","BOOL FileManager::readMarkTex() {\n#if defined(JET2_XBOX360_TARGET)\n\tif(this->markTex.index>=175){this->markTex.file=NULL;this->markTex.done=TRUE;return TRUE;}\n\tif(this->markTexState==0){\n\t\tchar path[256];wsprintf(path,g_grfFileNames[this->markTex.index]);\n\t\tif(!this->BeginReadFromPath(path,&this->markTex.file)){\n\t\t\tthis->AbandonRead();this->markTex.file=NULL;this->markTex.done=TRUE;return TRUE;\n\t\t}\n\t\tthis->markTexState=1;\n\t}\n\tif(this->markTexState==1){\n\t\tif(!this->FinishRead())return FALSE;\n\t\tconst size_t bytes=this->fileSize;\n\t\tif(!this->markTex.file||bytes<18||bytes>18+1024u*1024u*4u){\n\t\t\tif(this->markTex.file)VirtualFree(this->markTex.file,0,MEM_RELEASE);\n\t\t\tthis->markTex.file=NULL;\n\t\t}else{readyMarkTex=this->markTex.file;readyMarkTexBytes=bytes;}\n\t\tthis->markTexState=2;\n\t}\n\tthis->markTex.done=TRUE;return TRUE;\n#else\n"],["\tthis->markTex.done = TRUE;\n\treturn TRUE;\n}\n\n// Address: 0x00038E90","\tthis->markTex.done = TRUE;\n\treturn TRUE;\n#endif\n}\n\n// Address: 0x00038E90"],["\tVirtualFree(this->markTex.file, 0, MEM_RELEASE);\n}","\tif(this->markTex.file)VirtualFree(this->markTex.file, 0, MEM_RELEASE);\n\tthis->markTex.file=NULL;readyMarkTex=nullptr;readyMarkTexBytes=0;\n}"]]
    if rel=="JSRF/Graffiti/GraffitiMenuPictures.cpp":
        selected += [["#include \"../Files/Language.hpp\"","#include \"../Files/Language.hpp\"\n#include \"../Files/Xbox360TagPixels.hpp\""],["void CGraffitiMenu::CopyFilePicture(int index) {\n","void CGraffitiMenu::CopyFilePicture(int index) {\n#if defined(JET2_XBOX360_TARGET)\n\tvoid** file=static_cast<void**>(FileGet(eFILETYPE_MARKTEX,0,0,0));\n\tif(file){\n\t\tif(index>=0&&index<5){\n\t\t\tvoid* pixels=nullptr;this->tagSurface->Lock(&pixels,0,0);\n\t\t\tif(pixels){\n\t\t\t\tjet2::xbox360::disc::tag_picture_copy(*file,WideMarkTexBytes(*file),pixels,1024u*1024u*4u,\n\t\t\t\t\tg_filePictureSizes[index].w,g_filePictureSizes[index].h,\n\t\t\t\t\tstatic_cast<int>(g_picturePositions[index].x),static_cast<int>(g_picturePositions[index].y));\n\t\t\t\tthis->tagSurface->Unlock();\n\t\t\t}\n\t\t}\n\t\tFileFree(eFILETYPE_MARKTEX,0);\n\t}\n#else\n"],["\t\tFileFree(eFILETYPE_MARKTEX, 0);\n\t}\n}\n\n// Address: 0x00120EA0","\t\tFileFree(eFILETYPE_MARKTEX, 0);\n\t}\n#endif\n}\n\n// Address: 0x00120EA0"]]
    if rel=="JSRF/Files/FileManager.cpp":
        selected += [["static DWORD * g_combinedImage = 0;","static DWORD * g_combinedImage = 0;\n#include \"Xbox360TagPixels.hpp\"\n#include <vector>\nstatic bool g_combinedInvalid=false;"],["\tthis->returnChapterNo = g_SaveData.GetReturnChapterNo();","\tthis->returnChapterNo = g_SaveData.GetReturnChapterNo();\n\tg_combinedInvalid=false;\n\tif(this->returnChapterNo>=11){this->returnChapterNo=0;this->tagFallbackUsed=TRUE;}"],["\tg_combinedImage = (DWORD *)buffer;\n\treturn TRUE;","\tg_combinedImage = (DWORD *)buffer;\n\tif(g_combinedImage)memset(g_combinedImage,0,jet2::xbox360::disc::tag_atlas_bytes);\n\treturn TRUE;"],["void FileManager::CopyTagToImage(UINT size, UINT gang) {\n","void FileManager::CopyTagToImage(UINT size, UINT gang) {\n#if defined(JET2_XBOX360_TARGET)\n\tusing namespace jet2::xbox360::disc;\n\tTagAtlasRect rect{};\n\tconst bool valid=tag_atlas_rect(size,gang,rect);\n\tconst bool custom=valid&&g_SaveData.GetCustomTagSelected(this->tagGangOrPlayer,(eTAGTYPE)this->tagSize,this->tagImage.multiplayer);\n\tconst void* input=custom?static_cast<const void*>(g_customTagPixels):this->tagImage.file;\n\tconst size_t bytes=custom?std::size_t(rect.w)*rect.h*4:this->fileSize;\n\tif(!valid||!tag_atlas_copy(size,gang,input,bytes,g_combinedImage,tag_atlas_bytes)){\n\t\tg_combinedInvalid=true;this->tagFallbackUsed=TRUE;\n\t}\n\tif(!custom&&this->tagImage.file){VirtualFree(this->tagImage.file,0,MEM_RELEASE);this->tagImage.file=NULL;}\n#else\n"],["\t\t\tg_combinedImage[row * 1024 + col] = g_customTagPixels[n];\n\t\t\tn++;\n\t\t}\n\t}\n}","\t\t\tg_combinedImage[row * 1024 + col] = g_customTagPixels[n];\n\t\t\tn++;\n\t\t}\n\t}\n#endif\n}"],["BOOL FileManager::WriteCombinedImage() {\n","BOOL FileManager::WriteCombinedImage() {\n#if defined(JET2_XBOX360_TARGET)\n\tif(g_combinedInvalid||!g_combinedImage){this->tagFallbackUsed=TRUE;return FALSE;}\n\tconst UINT index=0+(this->tagImage.multiplayer!=0);\n\tHANDLE out=CreateFile(g_combinedImageFileNames[index],GENERIC_WRITE,FILE_SHARE_WRITE,NULL,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL);\n\tif(out==INVALID_HANDLE_VALUE){this->tagFallbackUsed=TRUE;return FALSE;}\n\tDWORD written=0;const DWORD bytes=jet2::xbox360::disc::tag_atlas_bytes;\n\tconst BOOL ok=WriteFile(out,g_combinedImage,bytes,&written,NULL)&&written==bytes;\n\tCloseHandle(out);if(!ok)this->tagFallbackUsed=TRUE;\n\treturn ok;\n#else\n"],["\tVirtualFree(this->tagImage.file, 0, MEM_RELEASE);\n\treturn TRUE;\n}\n\n// Address: 0x0002D950","\tVirtualFree(this->tagImage.file, 0, MEM_RELEASE);\n\treturn TRUE;\n#endif\n}\n\n// Address: 0x0002D950"],["BOOL FileManager::WriteCombinedXlImage() {\n","BOOL FileManager::WriteCombinedXlImage() {\n#if defined(JET2_XBOX360_TARGET)\n\tif(g_combinedInvalid||!g_combinedImage){this->tagFallbackUsed=TRUE;return FALSE;}\n\tconst UINT index=2+(this->tagImage.multiplayer!=0);\n\tHANDLE out=CreateFile(g_combinedImageFileNames[index],GENERIC_WRITE,FILE_SHARE_WRITE,NULL,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL);\n\tif(out==INVALID_HANDLE_VALUE){this->tagFallbackUsed=TRUE;return FALSE;}\n\tDWORD written=0;const DWORD bytes=jet2::xbox360::disc::tag_atlas_bytes;\n\tconst BOOL ok=WriteFile(out,g_combinedImage,bytes,&written,NULL)&&written==bytes;\n\tCloseHandle(out);if(!ok)this->tagFallbackUsed=TRUE;\n\treturn ok;\n#else\n"],["\tVirtualFree(this->tagImage.file, 0, MEM_RELEASE);\n\treturn TRUE;\n}\n\n// Address: 0x0002D9D0","\tVirtualFree(this->tagImage.file, 0, MEM_RELEASE);\n\treturn TRUE;\n#endif\n}\n\n// Address: 0x0002D9D0"],["BOOL FileManager::WriteTagTexture(UINT index) {\n","BOOL FileManager::WriteTagTexture(UINT index) {\n#if defined(JET2_XBOX360_TARGET)\n\tconst DWORD bytes=jet2::xbox360::disc::tag_atlas_bytes;\n\tBOOL ok=FALSE;\n\tif(index<4&&this->tagImage.file&&this->fileSize==bytes){\n\t\tHANDLE out=CreateFile(g_tagTextureFileNames[index],GENERIC_WRITE,FILE_SHARE_WRITE,NULL,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL);\n\t\tif(out!=INVALID_HANDLE_VALUE){DWORD written=0;ok=WriteFile(out,this->tagImage.file,bytes,&written,NULL)&&written==bytes;CloseHandle(out);}\n\t}\n\tif(this->tagImage.file)VirtualFree(this->tagImage.file,0,MEM_RELEASE);\n\tthis->tagImage.file=NULL;if(!ok)this->tagFallbackUsed=TRUE;return ok;\n#else\n"],["\tVirtualFree(this->tagImage.file, 0, MEM_RELEASE);\n\treturn TRUE;\n}\n\n// Address: 0x0002DA70","\tVirtualFree(this->tagImage.file, 0, MEM_RELEASE);\n\treturn TRUE;\n#endif\n}\n\n// Address: 0x0002DA70"],["BOOL FileManager::ReadCustomTagFile(UINT id) {\n","BOOL FileManager::ReadCustomTagFile(UINT id) {\n#if defined(JET2_XBOX360_TARGET)\n\tusing namespace jet2::xbox360::disc;\n\tif(id>=999||!g_customTagPixels||this->tagSize>=5)return FALSE;\n\tchar drive[]=\"U:\\\\\";\n\tFormatGraffitiName(id);char path[304]{};\n\tif(XCreateSaveGame(drive,g_graffitiSaveName,OPEN_EXISTING,0,path,0x104)!=ERROR_SUCCESS)return FALSE;\n\tconst size_t length=strlen(path),suffix=strlen(g_tagSaveFileName);\n\tif(length>=sizeof(path)||suffix>=sizeof(path)-length)return FALSE;\n\tmemcpy(path+length,g_tagSaveFileName,suffix+1);\n\tHANDLE file=CreateFile(path,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);\n\tif(file==INVALID_HANDLE_VALUE)return FALSE;\n\tstruct CloseFile {HANDLE h;~CloseFile(){CloseHandle(h);}} close{file};\n\tDWORD high=0;const DWORD size=GetFileSize(file,&high);\n\tif(high||size<16+7*20)return FALSE;\n\tBYTE header[16]{},signatures[7][20]{};\n\tauto readExact=[&](void* out,DWORD bytes){DWORD read=0;return ReadFile(file,out,bytes,&read,NULL)&&read==bytes;};\n\tif(!readExact(header,16)||header[0]!=this->tagSize||memcmp(header+4,\"JSRF\",4)!=0)return FALSE;\n\tCustomTagLayout layout{};\n\tif(!custom_tag_layout(header[0],size,layout)||!readExact(signatures,sizeof signatures))return FALSE;\n\tLARGE_INTEGER distance;distance.QuadPart=layout.pixelAt;\n\tif(!SetFilePointerEx(file,distance,NULL,FILE_BEGIN))return FALSE;\n\tstd::vector<BYTE> pixels(layout.pixelBytes);\n\tif(!readExact(pixels.data(),static_cast<DWORD>(pixels.size())))return FALSE;\n\tauto verify=[](BYTE* raw,DWORD bytes,const BYTE* expected){\n\t\tHANDLE sig=XCalculateSignatureBegin(0);if(sig==INVALID_HANDLE_VALUE)return false;\n\t\tif(XCalculateSignatureUpdate(sig,raw,bytes)!=ERROR_SUCCESS){XCalculateSignatureEnd(sig,NULL);return false;}\n\t\tDWORD computed[5]{};\n\t\treturn XCalculateSignatureEnd(sig,reinterpret_cast<XCALCSIG_SIGNATURE*>(computed))==ERROR_SUCCESS&&\n\t\t\tmemcmp(computed,expected,sizeof computed)==0;\n\t};\n\tif(!verify(header,16,signatures[0])||!verify(pixels.data(),static_cast<DWORD>(pixels.size()),signatures[4]))return FALSE;\n\tmemcpy(g_customTagPixels,pixels.data(),pixels.size());return TRUE;\n#else\n"],["\toperator delete(g_customTagFileBuf);\n\treturn FALSE;\n}\n\n// Address: 0x0002D8D0","\toperator delete(g_customTagFileBuf);\n\treturn FALSE;\n#endif\n}\n\n// Address: 0x0002D8D0"],["BOOL FileManager::initMarkPressOrTex(UINT id) {\n","BOOL FileManager::initMarkPressOrTex(UINT id) {\n\tif(g_combinedImage){operator delete(g_combinedImage);g_combinedImage=NULL;}\n\tif(g_customTagPixels){operator delete(g_customTagPixels);g_customTagPixels=NULL;}\n\tthis->tagImage.file=NULL;\n"],["\tcase 4: {\n\t\tDWORD tag = g_SaveData.GetSelectedTag(this->tagGangOrPlayer, (eTAGTYPE)this->tagSize, this->tagImage.multiplayer);\n","\tcase 4: {\n\t\tDWORD tag = g_SaveData.GetSelectedTag(this->tagGangOrPlayer, (eTAGTYPE)this->tagSize, this->tagImage.multiplayer);\n\t\tif(!g_SaveData.GetCustomTagSelected(this->tagGangOrPlayer,(eTAGTYPE)this->tagSize,this->tagImage.multiplayer)&&tag>=150){\n\t\t\ttag=g_defaultTagIds[this->tagGangOrPlayer][this->tagSize];this->tagFallbackUsed=TRUE;\n\t\t\tg_SaveData.SetSelectedTag(this->tagGangOrPlayer,(eTAGTYPE)this->tagSize,tag,this->tagImage.multiplayer);\n\t\t}\n"],["\tcase 7: {\n\t\tDWORD tag = g_SaveData.GetSelectedTag(this->tagGangOrPlayer, (eTAGTYPE)this->tagSize, this->tagImage.multiplayer);\n","\tcase 7: {\n\t\tDWORD tag = g_SaveData.GetSelectedTag(this->tagGangOrPlayer, (eTAGTYPE)this->tagSize, this->tagImage.multiplayer);\n\t\tif(!g_SaveData.GetCustomTagSelected(this->tagGangOrPlayer,(eTAGTYPE)this->tagSize,this->tagImage.multiplayer)&&tag>=150){\n\t\t\ttag=g_defaultTagIds[this->tagGangOrPlayer][this->tagSize];this->tagFallbackUsed=TRUE;\n\t\t\tg_SaveData.SetSelectedTag(this->tagGangOrPlayer,(eTAGTYPE)this->tagSize,tag,this->tagImage.multiplayer);\n\t\t}\n"]]
    if rel=="MUSASHI/DeviceLights.cpp":
        # PSB0 è raw little-endian anche per i BYTE[244] statici del gioco.
        # D3DDevice usa DWORD numerici, non il layout raw del file.
        selected += [
            ('#include "MGameGL.hpp"', '#include "MGameGL.hpp"\n#include "Xbox360PixelShader.hpp"\nextern "C" BOOL IsBadReadPtr(const void*, size_t);\nextern "C" void jet2_core_log(const char*);'),
            ("inline HRESULT CPixelShader::CreatePixelShader(DWORD * out, DWORD * data) {\n\tHRESULT hr = 0x80070057;\n\tif (data != NULL) {\n\t\tDWORD handle = 0;\n\t\tif (data[0] == 0x30425350) {\n\t\t\tD3DDevice_CreatePixelShader((D3DPIXELSHADERDEF *)(data + 1), &handle);\n\t\t\thr = 0;\n\t\t\t*out = handle;\n\t\t} else {\n\t\t\treturn 0x80004005;\n\t\t}\n\t}\n\treturn hr;\n}","inline HRESULT CPixelShader::CreatePixelShader(DWORD * out, DWORD * data) {\n\tusing namespace jet2::xbox360::graphics;\n\tif(!out)return 0x80070057;\n\t*out=0;\n\t// Mode 1 è pointer-only (gli 11 blob stock contengono almeno 244 byte);\n\t// mode 2 verifica inoltre la lunghezza esatta della lettura.\n\tif(!data||IsBadReadPtr(data,pixel_shader_blob_bytes)){\n\t\tjet2_core_log(\"PSB0: memoria shader non leggibile\");return 0x80070057;\n\t}\n\tstd::uint32_t words[pixel_shader_words]{};\n\tif(!decode_pixel_shader_blob(data,pixel_shader_blob_bytes,words)){\n\t\tjet2_core_log(\"PSB0: header shader invalido\");return 0x80004005;\n\t}\n\tstatic_assert(sizeof(D3DPIXELSHADERDEF)==sizeof words,\"PSB0 shader definition ABI\");\n\tD3DPIXELSHADERDEF definition{};\n\tmemcpy(&definition,words,sizeof definition);\n\tDWORD handle=0;\n\tD3DDevice_CreatePixelShader(&definition,&handle);\n\tif(!handle){jet2_core_log(\"PSB0: device shader handle nullo\");return 0x80004005;}\n\t*out=handle;return 0;\n}"),
            ("\t\t\tDWORD size = GetFileSize(file, NULL);\n\t\t\tvoid * mem = GlobalAlloc(0x40, size);\n\t\t\tif (mem != NULL) {\n\t\t\t\tReadBytes(file, mem, size);\n\t\t\t\tDWORD handle = 0;\n\t\t\t\thr = this->CreatePixelShader(&handle, (DWORD *)mem);\n\t\t\t\tif (hr >= 0) {\n\t\t\t\t\tthis->handle = handle;\n\t\t\t\t}\n\t\t\t\tGlobalFree(mem);\n\t\t\t} else {\n\t\t\t\thr = 0x8007000E;\n\t\t\t}","\t\t\tusing namespace jet2::xbox360::graphics;\n\t\t\tDWORD high=0,size=GetFileSize(file,&high);\n\t\t\talignas(DWORD) BYTE bytes[pixel_shader_blob_bytes]{};\n\t\t\thr=0x80004005;\n\t\t\tif(!high&&size!=0xffffffffu&&size>=sizeof bytes&&\n\t\t\t   ReadBytes(file,bytes,sizeof bytes)==sizeof bytes){\n\t\t\t\tDWORD handle=0;\n\t\t\t\thr=this->CreatePixelShader(&handle,reinterpret_cast<DWORD*>(bytes));\n\t\t\t\tif(hr>=0)this->handle=handle;\n\t\t\t}else jet2_core_log(\"PSB0: file shader corto o lettura incompleta\");"),
        ]
    for a,b in selected:
        text=_replace(text,a,b,rel)
    if rel=="JSRF/Files/FileManagerEnemies.cpp":
        text=text.replace(b"record->record.",b"record->")
    if not selected:
        return data
    return text.replace(b"\n",b"\r\n") if crlf else text
