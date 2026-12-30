"""Staging della vita dei texture slot PPC32; non modifica i sorgenti desktop.

L'allocazione originale pubblicava la chiave prima di conoscere il risultato
di LoadTexture. Il backend 360 può rifiutare allocazioni/formati: nessuna
chiave valida deve puntare ad uno slot inesistente o già rilasciato.
"""

def apply_texture_slot_fixups(rel,text,functions):
    if rel!="JSRF/Core/CTextureSlots.cpp":
        return text
    text=text.replace("\r\n","\n")
    def replace(name,new):
        nonlocal text
        found=[(a,b) for n,a,b in functions(text) if n==name]
        if len(found)!=1:
            raise RuntimeError(f"TextureSlots: expected one {name}, found {len(found)}")
        a,b=found[0]
        text=text[:a]+new+text[b:]
    def once(old,new):
        nonlocal text
        if text.count(old)!=1:
            raise RuntimeError(f"TextureSlots anchor: {old[:80]!r}")
        text=text.replace(old,new,1)

    # Helper comune: conserva pool, hash, primo slot libero e ordine FIFO del
    # free list originali. Una chiamata fallita lascia invariato il registro.
    marker="DWORD CTextureSlots::ParseTexture(void * texData) {"
    once(marker,r"""static constexpr UINT kInvalidTextureKey=0xffffffffu;
static constexpr int kMaxTextureRefs=0x7fffffff;

static bool NativeLoadTextureSlot(CTextureSlots* slots,UINT key,TextureDesc& desc){
    if(key==kInvalidTextureKey||!slots->freeHead||!g_pMGameGLInterface)return false;
    UINT slot=0;
    while(slot<500&&slots->slotUsed[slot])++slot;
    if(slot>=500)return false;
    TextureSlot* node=slots->freeHead;
    if(g_pMGameGLInterface->LoadTexture(slot,&desc)<0){
        // LoadTexture può avere allocato risorse solo in parte.
        g_pMGameGLInterface->FreeTextures(slot);
        return false;
    }
    slots->freeHead=node->freeNext;
    if(!slots->freeHead)slots->freeTail=NULL;
    --slots->freeCount;
    slots->Link(node,key,key&0xff);
    node->slot=slot;
    slots->slotUsed[slot]=TRUE;
    return true;
}

static UINT NativeCreateDynamicTexture(CTextureSlots* slots,UINT size,DWORD flags){
    if(!size||size>4096||(size&(size-1)))return kInvalidTextureKey;
    // Le chiavi dinamiche hanno esattamente 256 valori. Non ciclare in
    // eterno se tutte sono occupate. Aggiornare lastKey solo al successo.
    UINT key=slots->lastKey;
    for(unsigned attempt=0;attempt<256;++attempt){
        key=(key+1)&0x100ff;
        bool occupied=false;
        for(TextureSlot* node=slots->buckets[key&0xff];node;node=node->next)
            if(node->key==key){occupied=true;break;}
        if(occupied)continue;
        TextureDesc desc{};
        desc.dimensions=size;desc.flags=flags;desc.data=NULL;desc.levels=0;
        if(!NativeLoadTextureSlot(slots,key,desc))return kInvalidTextureKey;
        slots->lastKey=key;
        return key;
    }
    return kInvalidTextureKey;
}

"""+marker)
    replace("CTextureSlots::ParseTexture",r"""DWORD CTextureSlots::ParseTexture(void * texData) {
    // Solo chiamante legacy già obbligato a fornire gli header nativi.
    // File raw non fidato: usare ParseTextureSized al confine LE.
    if(!texData)return kInvalidTextureKey;
    TextureRecord* record=(TextureRecord*)texData;
    UINT key=record->key;
    if(key==kInvalidTextureKey)return kInvalidTextureKey;
    for(TextureSlot* node=this->buckets[key&0xff];node;node=node->next){
        if(node->key==key){
            if(node->slot>=500||node->refCount<=0||node->refCount==kMaxTextureRefs)return kInvalidTextureKey;
            ++node->refCount;return key;
        }
    }
    TextureDesc desc=record->desc;
    desc.data=&record->desc+1;desc.flags|=0x1000000;
    if((desc.flags&0x400)&&desc.levels>0){
        if(desc.levels>16)return kInvalidTextureKey;
        for(UINT level=desc.levels-1;level>0;--level){
            if((desc.dimensions>>level)>=4){desc.levels=level+1;break;}
        }
    }
    return NativeLoadTextureSlot(this,key,desc)?key:kInvalidTextureKey;
}""")
    replace("CTextureSlots::CreateRenderTargetKey",r"""UINT CTextureSlots::CreateRenderTargetKey(UINT size) {
    return NativeCreateDynamicTexture(this,size,0x21002);
}""")
    replace("CTextureSlots::CreateBlankTextureKey",r"""UINT CTextureSlots::CreateBlankTextureKey(UINT size) {
    return NativeCreateDynamicTexture(this,size,0x20806);
}""")
    replace("CTextureSlots::LoadFixedKeyTexture",r"""UINT CTextureSlots::LoadFixedKeyTexture(int index, UINT texture) {
    // Contratto legacy: sorgente di una texture 1024x1024 A8. Il caller
    // del file su 360 usa direttamente la variante Sized con lunghezza vera.
    if(!LoadFixedKeyTextureSized(index,(const void*)texture,1024u*1024u))return kInvalidTextureKey;
    return g_fixedTextureKeys[index];
}""")
    replace("CTextureSlots::ReleaseTexture",r"""void CTextureSlots::ReleaseTexture(UINT key) {
    if(key==kInvalidTextureKey)return;
    for(TextureSlot* node=this->buckets[key&0xff];node;node=node->next){
        if(node->key!=key)continue;
        if(node->refCount>1){--node->refCount;return;}
        *node->prev=node->next;
        if(node->next)node->next->prev=node->prev;
        else this->bucketTails[key&0xff]=node->prev;
        // Difesa anche da uno slot storico invalido: non scrivere fuori
        // da slotUsed né chiedere al device di liberare un indice 500.
        if(node->slot<500){
            if(g_pMGameGLInterface)g_pMGameGLInterface->FreeTextures(node->slot);
            this->slotUsed[node->slot]=FALSE;
        }
        node->slot=500;node->refCount=0;
        this->Free(node);++this->freeCount;
        return;
    }
}""")
    # I due ingressi sized sono già forniti da native32_endian; manteniamo
    # decoder/validator e integriamo solo gli stessi invarianti del registro.
    once("if (!jet2::xbox360::disc::player_texture_plan(data,size,plan)) return false;",
         "if (!jet2::xbox360::disc::player_texture_plan(data,size,plan)||plan.key==kInvalidTextureKey||!g_pMGameGLInterface) return false;")
    once("if (node->slot>=500 || node->refCount<=0) return false;",
         "if (node->slot>=500 || node->refCount<=0 || node->refCount==kMaxTextureRefs) return false;")
    once("if(index<0||index>=2||!bytes||size!=1024u*1024u)return false;",
         "if(index<0||index>=2||!bytes||size!=1024u*1024u||!g_pMGameGLInterface)return false;")
    once("if(g_pMGameGLInterface->LoadTexture(slot,&desc)<0){if(!existing)g_pMGameGLInterface->FreeTextures(slot);return false;}",
         """if(g_pMGameGLInterface->LoadTexture(slot,&desc)<0){
        // La sostituzione originale può aver già distrutto la vecchia
        // texture. Invalidare il registro invece di conservare un key
        // utilizzabile solo apparentemente.
        if(existing){node->refCount=1;this->ReleaseTexture(key);}
        else g_pMGameGLInterface->FreeTextures(slot);
        return false;
    }""")
    return text

def apply_texture_consumer_fixups(rel,text):
    """I consumer legacy void non hanno un risultato da propagare.
    Arrestare con diagnostica reale invece di dereferenziare una risorsa nulla.
    CActMan è separato: il bootstrap gestisce il fallimento e cleanup.
    """
    import re
    counts={
        "JSRF/Stage/CWaterStageObject.cpp":(1,0),
        "JSRF/Graffiti/GraffitiMenuEditor.cpp":(3,3),
        "JSRF/Graffiti/GraffitiMenuPictures.cpp":(2,2),
        "JSRF/Graffiti/ColourPicker.cpp":(1,1),
        "JSRF/Menu/VersusTagDraw.cpp":(1,1),
    }
    if rel not in counts:return text
    text=text.replace("\r\n","\n")
    key_pattern=r"(?m)^(?P<i>[ \t]*)(?P<key>this->\w+|g_tagTextureKeys\[player \* 5 \+ size\]) = g_textureSlots\.Create(?:RenderTarget|BlankTexture)Key\([^\n]*\);$"
    def key_guard(m):
        key=m.group("key");i=m.group("i")
        return m.group(0)+"\n"+i+f'if({key}==0xffffffffu)HostFatal("Xenos texture slot allocation failed: {rel}");'
    text,n=re.subn(key_pattern,key_guard,text)
    surface_pattern=r"(?m)^(?P<i>[ \t]*)(?P<call>g_pMGameGLInterface->CreateSurface\(0, 0, g_textureSlots\.getTexIndex\((?P<key>[^\n]+?)\), 2, \(CSurface \*\*\)&(?P<surface>[^\n]+?)\));$"
    def surface_guard(m):
        i=m.group("i");key=m.group("key");surface=m.group("surface")
        return i+f'if({m.group("call")}<0||!({surface})){{\n'+i+f'    g_textureSlots.ReleaseTexture({key});{key}=0xffffffffu;\n'+i+f'    HostFatal("Xenos texture surface creation failed: {rel}");\n'+i+"}"
    text,m=re.subn(surface_pattern,surface_guard,text)
    if (n,m)!=counts[rel]:
        raise RuntimeError(f"Texture consumer {rel}: expected {counts[rel]}, got {(n,m)}")
    return "extern void HostFatal(const char*,...);\n"+text

def apply_texture_resource_fixups(rel,text):
    if rel!="MUSASHI/MGameGL.cpp":return text
    text=text.replace("\r\n","\n")
    # D3DDevice_GetBackBuffer del provider Jet2 effettua AddRef. Rilascia
    # la reference temporanea una volta letto il descriptor.
    before="\t\t\t\t\tD3DSurface_GetDesc(back, &backDesc);\n\t\t\t\t\tUINT width = backDesc.Width;"
    after="\t\t\t\t\tD3DSurface_GetDesc(back, &backDesc);\n\t\t\t\t\tD3DResource_Release((D3DResource*)back);\n\t\t\t\t\tUINT width = backDesc.Width;"
    if text.count(before)!=1:raise RuntimeError("MGameGL backbuffer anchor")
    text=text.replace(before,after,1)
    # Il render target è ancora locale se CheckDeviceFormat o depth tile
    # fallisce: FreeTextures(slot) non può raggiungerlo. Rilasciarlo qui.
    before="\t\t\t\t\tif (hr >= 0) {\n\t\t\t\t\t\tg_textures[slot] = depthTexture;\n\t\t\t\t\t}\n\t\t\t\t}\n\t\t\t}\n\t\t}\n\t}\n\treturn hr;"
    after="\t\t\t\t\tif (hr >= 0) {\n\t\t\t\t\t\tg_textures[slot] = depthTexture;\n\t\t\t\t\t}\n\t\t\t\t}\n\t\t\t\tif(hr<0) D3DResource_Release((D3DResource*)depthTexture);\n\t\t\t}\n\t\t}\n\t}\n\treturn hr;"
    if text.count(before)!=1:raise RuntimeError("MGameGL partial render target anchor")
    return text.replace(before,after,1)
