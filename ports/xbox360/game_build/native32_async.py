"""Fixup nativi dei lettori file MUSASHI. Nessuna modifica al port desktop."""
def replace_once(data, old, new, rel):
    old, new = old.encode(), new.encode()
    if data.count(old) != 1:
        raise ValueError(f"{rel}: fixup async non univoco: {old[:80]!r}")
    return data.replace(old, new, 1)


def apply_async_fixups(rel, data):
    if rel == "MUSASHI/CMFile2.hpp":
        data = replace_once(data,
            "\t\tDWORD low;\n\t\tDWORD high;",
            "#if defined(JET2_XBOX360_TARGET) && __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__\n"
            "\t\tDWORD high;\n\t\tDWORD low;\n"
            "#else\n\t\tDWORD low;\n\t\tDWORD high;\n#endif", rel)

    if rel == "MUSASHI/AsyncFile.cpp":
        data = replace_once(data,
            "\tthis->overlapped.Offset = ((Offset64 *)start)->low;\n"
            "\tthis->overlapped.OffsetHigh = ((Offset64 *)start)->high;",
            "\t// Il membro ULONGLONG dell'oggetto packed puo essere allineato a 4 byte.\n"
            "\tULONGLONG nativeOffset;\n"
            "\tmemcpy(&nativeOffset, start, sizeof(nativeOffset));\n"
            "\tthis->overlapped.Offset = (DWORD)nativeOffset;\n"
            "\tthis->overlapped.OffsetHigh = (DWORD)(nativeOffset >> 32);", rel)
        # Anche lo staging PC ha gia corretto il valore non inizializzato dell'EOF originale.
        raw = "DWORD count, DWORD * done) {\n\tHRESULT hr;\n\tmemset(&this->overlapped"
        fixed = "DWORD count, DWORD * done) {\n\tHRESULT hr = S_OK;   // at the end of the file\n\tmemset(&this->overlapped"
        new = "DWORD count, DWORD * done) {\n\tHRESULT hr = S_FALSE;\n\tmemset(&this->overlapped"
        if raw.encode() in data:
            data = replace_once(data, raw, new, rel)
        elif fixed.encode() in data:
            data = replace_once(data, fixed, new, rel)
        else:
            raise ValueError(f"{rel}: inizializzazione ReadOverlapped non riconosciuta")

    if rel == "MUSASHI/CMFile2.cpp":
        # LONG deve corrispondere al typedef XTL Win32, non al long dell'host.
        for member in ("position", "blockStart"):
            old = f"long high = this->{member}.high;"
            new = f"LONG high = static_cast<LONG>(this->{member}.high);"
            if old.encode() in data:
                data = replace_once(data,old,new,rel)
            else:
                data = replace_once(data,f"LONG high = this->{member}.high;",new,rel)

    if rel in ("MUSASHI/CMFile2.cpp", "MUSASHI/AsyncFile.cpp"):
        # Evitare overflow start+count e leggere solo i byte realmente restituiti
        # dal refill, anche se il file e stato troncato dopo Open().
        data = replace_once(data,
            "ULONGLONG end = (this->position.value + count < this->size.value) ? this->position.value + count : this->size.value;",
            "ULONGLONG end = start < this->size.value && (ULONGLONG)count < this->size.value - start ? start + count : this->size.value;", rel)
        data = replace_once(data,
            "DWORD offset = (DWORD)cur - this->blockStart.low;\n"
            "\t\t\t\t\t\tDWORD n = count - total;\n"
            "\t\t\t\t\t\tDWORD available = this->blockSize - offset;\n"
            "\t\t\t\t\t\tif (!(n < available)) {\n"
            "\t\t\t\t\t\t\tn = available;\n"
            "\t\t\t\t\t\t}",
            "// Fine anticipata del file: nessun avanzamento o accesso a buffer non letto.\n"
            "\t\t\t\t\t\tif (cur < this->blockStart.value || cur >= this->blockEnd.value) break;\n"
            "\t\t\t\t\t\tDWORD offset = (DWORD)(cur - this->blockStart.value);\n"
            "\t\t\t\t\t\tDWORD n = count - total;\n"
            "\t\t\t\t\t\tULONGLONG available = this->blockEnd.value - cur;\n"
            "\t\t\t\t\t\tif ((ULONGLONG)n > available) n = (DWORD)available;\n"
            "\t\t\t\t\t\tif ((ULONGLONG)n > end - cur) n = (DWORD)(end - cur);\n"
            "\t\t\t\t\t\tif (offset > this->blockSize || n > this->blockSize - offset) { hr = E_FAIL; goto finish; }\n"
            "\t\t\t\t\t\tif (!n) break;", rel)
    if rel == "MUSASHI/CAlertableThread.hpp":
        data = replace_once(data, '#include "CEventGroup.hpp"\n',
            '#include "CEventGroup.hpp"\nextern "C" int __stdcall HostTrySuspendAlertableThread(HANDLE thread);\n', rel)
        raw = "\t\t\tSuspendThread(this->thread);\n\t\t\treturn S_OK;"
        edited = "\t\t\tHostSuspendThread(this->thread);\n\t\t\treturn S_OK;"
        new = "\t\t\treturn HostTrySuspendAlertableThread(this->thread) ? S_OK : E_FAIL;"
        if raw.encode() in data:
            data = replace_once(data,raw,new,rel)
        elif edited.encode() in data:
            data = replace_once(data,edited,new,rel)
        else:
            raise ValueError(f"{rel}: Suspend non riconosciuto")

    if rel == "JSRF/Files/TalkEventFiles.cpp":
        data = replace_once(data, '#include "Language.hpp"\n',
            '#include "Language.hpp"\n#include "Xbox360TalkEvent.hpp"\n#include "WideFiles.hpp"\n#include "../Player/CPlayer.hpp"\n'
            'extern "C" const char* HostTalkEventFile(const char* name);\n'
            '[[noreturn]] extern void HostFatal(const char* format,...);\n',rel)
        data = replace_once(data,
            'strcat(path, filename);\n\t\tif (this->BeginReadFromPath',
            'strcat(path, HostTalkEventFile(filename));\n\t\tif (this->BeginReadFromPath',rel)
        data = replace_once(data,
            'parseTalkEvent((UINT *)this->eventFileBuf, *link, (eLANGUAGE)this->eventState.language);',
            """// Il nome PTE identifica la tabella europea a sei lingue.
            const char* leaf=strrchr(this->pathFileName,92);
            leaf=leaf?leaf+1:this->pathFileName;
            std::vector<uint8_t> native;
            unsigned language=0;
            if(this->pathFileOverlapped.Internal!=0 ||
               !jet2::xbox360::talk::dialogue(this->eventFileBuf,this->fileSize,
                   leaf[0]=='P'?6:5,(unsigned)this->eventState.language,native,language)){
                VirtualFree(this->eventFileBuf,0,MEM_RELEASE);
                this->eventFileBuf=NULL;
                HostFatal("TalkEvent %u: dialogo non valido",this->talkEventId);
            }
            parseTalkEvent((UINT*)native.data(),*link,(eLANGUAGE)language);""",rel)
        start = "\t\t\tFileSectionEntry * entry = &((FileSection *)(*link)->camFile)->first;"
        end = "\t\t\tthis->talkEventState = 9;"
        first=data.find(start.encode())
        last=data.find(end.encode(),first)
        if first<0 or last<0 or data.count(start.encode())!=1:
            raise ValueError(f"{rel}: TalkCam record loop non riconosciuto")
        old=data[first:last].decode()
        if 'RelocateCameraMotion((*link)->anims[i]);' not in old or 'entry = (FileSectionEntry *)((BYTE *)(*link)->camFile + input->next + cur->offset);' not in old:
            raise ValueError(f"{rel}: TalkCam link traversal non riconosciuta")
        new = """            auto* file=static_cast<uint8_t*>((*link)->camFile);
            const size_t size=this->fileSize;
            std::array<jet2::xbox360::talk::CameraRecord,4> records{};
            if(this->pathFileOverlapped.Internal!=0 || !jet2::xbox360::talk::camera_records(file,size,records)){
                VirtualFree((*link)->camFile,0,MEM_RELEASE);
                (*link)->camFile=nullptr;
                HostFatal("TalkCam: catena record non valida");
            }
            for(unsigned i=0;i<records.size();++i){
                const auto& r=records[i];
                auto* anim=WideLoadCameraSized(reinterpret_cast<const CameraDisc*>(file+r.animation),(UINT)r.animationBytes,8);
                static_assert(sizeof(CameraBlock)==64,"TalkCam CameraBlock");
                if(!anim){
                    VirtualFree((*link)->camFile,0,MEM_RELEASE);
                    (*link)->camFile=nullptr;
                    HostFatal("TalkCam: animazione %u non valida",i);
                }
                auto* input=new CameraBlock;
                if(!jet2::xbox360::talk::camera_input(file,size,r.input,input,sizeof(*input))){
                    delete input;
                    VirtualFree((*link)->camFile,0,MEM_RELEASE);
                    (*link)->camFile=nullptr;
                    HostFatal("TalkCam: ingresso %u non valido",i);
                }
                WideOwnSized(file+r.input,input,sizeof(*input));
                (*link)->anims[i]=anim;
                (*link)->animInputs[i]=input;
            }
"""
        data=replace_once(data,old,new,rel)

    if rel == "JSRF/Files/FileTypeReaders.cpp":
        data=replace_once(data,'BOOL FileManager::FinishRead() {',
            '#include "Xbox360FileRead.hpp"\n[[noreturn]] extern void HostFatal(const char* format,...);\nBOOL FileManager::FinishRead() {',rel)
        def replace_function(sig,next_anchor,body,required):
            nonlocal data
            first=data.find(sig.encode());last=data.find(next_anchor.encode(),first)
            if first<0 or last<0 or data.count(sig.encode())!=1:
                raise ValueError(f"{rel}: funzione lettura non riconosciuta")
            old=data[first:last].decode()
            if any(anchor not in old for anchor in required):
                raise ValueError(f"{rel}: corpo originale lettura non riconosciuto")
            data=replace_once(data,old,body+"\n\n",rel)
        replace_function("BOOL FileManager::FinishRead() {","// Address: 0x000255C0",
            """BOOL FileManager::FinishRead() {
    if(!this->pathFilePending)return TRUE;
    if(!jet2::xbox360::file_read::complete(this->fileSize,
        this->pathFileOverlapped.Internal,this->pathFileOverlapped.InternalHigh))
        HostFatal("FileManager: completamento lettura non valido");
    CloseHandle(this->file);
    this->file=INVALID_HANDLE_VALUE;
    // Le syscall xsdk sono sincrone. La cache non modifica il risultato
    // della lettura e copia esclusivamente i byte effettivi del file.
    if(this->pathFileShouldBeCached){
        char final[260],marker[260];
        strcpy(final,this->pathFileName);final[0]='Z';
        strcpy(marker,final);strcat(marker,"~");
        HANDLE flag=CreateFile(marker,GENERIC_WRITE,0,NULL,CREATE_ALWAYS,0x80,NULL);
        if(flag!=INVALID_HANDLE_VALUE){
            CloseHandle(flag);
            HANDLE cache=CreateFile(final,GENERIC_WRITE,0,NULL,CREATE_ALWAYS,0x80,NULL);
            if(cache!=INVALID_HANDLE_VALUE){
                DWORD written=0;
                const BOOL ok=WriteFile(cache,*this->pathFileBuf,this->fileSize,&written,NULL)&&
                    written==this->fileSize&&FlushFileBuffers(cache);
                CloseHandle(cache);
                if(!ok)DeleteFile(final);
            }
            DeleteFile(marker);
        }
    }
    this->tempFileExists=0;
    this->pathFileShouldBeCached=0;
    this->pathFilePending=0;
    return TRUE;
}""", ["this->pathFileOverlapped.Internal != 0x103","this->tempFileExists","this->pathFileShouldBeCached"])
        replace_function("BOOL FileManager::BeginReadFromPath(char * filePath, void ** buf) {","// Address: 0x00026010",
            """BOOL FileManager::BeginReadFromPath(char * filePath, void ** buf) {
    if(!filePath||!buf||this->pathFilePending)return FALSE;
    size_t length=0;
    while(length<258&&filePath[length])++length;
    if(!length||length==258)return FALSE;
    this->pathFileBuf=buf;
    this->pathFileShouldBeCached=0;
    this->tempFileExists=0;
    this->fileSize=0;
    this->file=INVALID_HANDLE_VALUE;
    auto size=[&](HANDLE file)->bool {
        DWORD hi=0,lo=GetFileSize(file,&hi),checked=0;
        if(!jet2::xbox360::file_read::size(lo,hi,checked))return false;
        this->fileSize=checked;return true;
    };
    char path[260];
    strcpy(this->pathFileName,filePath);
    if(filePath[0]=='D'){
        strcpy(path,filePath);path[0]='Z';
        char marker[260];strcpy(marker,path);strcat(marker,"~");
        WIN32_FIND_DATA found;
        HANDLE f=FindFirstFile(marker,&found);
        if(f!=INVALID_HANDLE_VALUE){
            FindClose(f);DeleteFile(path);DeleteFile(marker);
        } else {
            this->file=CreateFile(path,GENERIC_READ,0,NULL,OPEN_EXISTING,0x80,NULL);
            if(this->file!=INVALID_HANDLE_VALUE&&!size(this->file)){
                CloseHandle(this->file);this->file=INVALID_HANDLE_VALUE;
            }
        }
        this->pathFileShouldBeCached=this->file==INVALID_HANDLE_VALUE;
    }
    if(this->file==INVALID_HANDLE_VALUE){
        strcpy(path,filePath);if(path[0]=='A')path[0]='D';
        this->file=CreateFile(path,GENERIC_READ,0,NULL,OPEN_EXISTING,0x80,NULL);
        if(this->file!=INVALID_HANDLE_VALUE&&!size(this->file)){
            CloseHandle(this->file);this->file=INVALID_HANDLE_VALUE;
        }
    }
    if(this->file!=INVALID_HANDLE_VALUE){
        void* data=VirtualAlloc(NULL,this->fileSize,MEM_COMMIT|MEM_RESERVE,PAGE_READWRITE);
        if(data){
            memset(&this->pathFileOverlapped,0,sizeof(this->pathFileOverlapped));
            const BOOL ok=ReadFile(this->file,data,this->fileSize,NULL,&this->pathFileOverlapped);
            if(ok&&jet2::xbox360::file_read::complete(this->fileSize,
                this->pathFileOverlapped.Internal,this->pathFileOverlapped.InternalHigh)){
                *this->pathFileBuf=data;
                this->pathFilePending=1;
                this->readAttempts=0;
                QueryPerformanceCounter(&this->pathFilePerfCount);
                return TRUE;
            }
            VirtualFree(data,0,MEM_RELEASE);
        }
        CloseHandle(this->file);
        this->file=INVALID_HANDLE_VALUE;
    }
    this->readAttempts++;
    return FALSE;
}""", ["this->pathFilePending == 0","XGetDiskSectorSize","this->pathFileOverlapped"])

    return data
