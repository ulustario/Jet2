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
        return text.replace(b"\n",b"\r\n") if crlf else text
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
    for a,b in selected:
        text=_replace(text,a,b,rel)
    if rel=="JSRF/Files/FileManagerEnemies.cpp":
        text=text.replace(b"record->record.",b"record->")
    if not selected:
        return data
    return text.replace(b"\n",b"\r\n") if crlf else text
