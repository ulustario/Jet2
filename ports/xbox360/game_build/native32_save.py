#!/usr/bin/env python3
"""Native-save boundary for PPC32: generated CModel only, not the submodule."""
from pathlib import Path

def apply_native32_save(rel: str, data: bytes, repo: Path) -> bytes:
    if rel != "JSRF/Mission/CModel.cpp":
        return data
    text = data.decode("utf-8")
    decl = '''extern "C" int HostCheckSaveFile(const char*,unsigned);
extern "C" int HostReadSaveFile(const char*,void*,unsigned);
extern "C" int HostWriteSaveFile(const char*,const void*,unsigned);
'''
    anchor = "#include <string.h>\n"
    if text.count(anchor) != 1:
        raise RuntimeError("CModel save include anchor mismatch")
    text = text.replace(anchor, anchor+decl, 1)
    # Queste tre funzioni sono definite senza brace in stringhe/char nel corpo;
    # delimitatore robusto: chiusura metodo a colonna zero, non blocchi interni.
    def replace_method(signature, anchor, expect, tail):
        nonlocal text
        if text.count(signature) != 1:
            raise RuntimeError(f"Native save signature mismatch: {signature}")
        start = text.index(signature)
        end = text.index("\n}",start)+2
        old = text[start:end]
        if old.count(anchor)!=1 or any(item not in old for item in expect):
            raise RuntimeError(f"Native save body mismatch: {signature}")
        body = old.split(anchor,1)[0]+tail+"\n}"
        text = text[:start]+body+text[end:]
    replace_method("BOOL CXboxSaveManager::LoadGame(char cDriveLetter, void * lpvFileBuffer, DWORD unused) {",
                   "\tHANDLE hFile = CreateFile(", ["ReadFile(hFile, signature","ReadFile(hFile, lpvFileBuffer"],
                   "\treturn HostReadSaveFile(szPath, lpvFileBuffer, cbData) != 0;")
    replace_method("int CXboxSaveManager::CheckFileSignature(char cDriveLetter, char * unused) {",
                   "\tHANDLE hFile = CreateFile(", ["XCalculateSignatureUpdate","memcmp(computed, stored"],
                   "\treturn HostCheckSaveFile(szPath, g_SaveData.GetSaveDataSize()*3+0x4C);")
    replace_method("BOOL CXboxSaveManager::SaveGame(char cDriveLetter, void * lpvSaveData, DWORD unused) {",
                   "\tDeleteFile(saveFilepath);\n\tHANDLE hFile = CreateFile(", ["XCalculateSignatureUpdate","WriteFile(hFile, lpvSaveData"],
                   "\treturn HostWriteSaveFile(saveFilepath, lpvSaveData, cbData) != 0;")
    return text.encode("utf-8")

if __name__ == "__main__":
    import argparse
    parser=argparse.ArgumentParser()
    parser.add_argument("repo",type=Path)
    args=parser.parse_args()
    rel="JSRF/Mission/CModel.cpp"
    source=(args.repo/"Jet2Decomp/src"/rel).read_bytes()
    staged=apply_native32_save(rel,source,args.repo).decode("utf-8")
    assert "return HostReadSaveFile(szPath, lpvFileBuffer, cbData) != 0;" in staged
    assert "return HostCheckSaveFile(szPath, g_SaveData.GetSaveDataSize()*3+0x4C);" in staged
    assert "return HostWriteSaveFile(saveFilepath, lpvSaveData, cbData) != 0;" in staged
    assert apply_native32_save("other",source,args.repo)==source
    print("PASS native CModel save anchors and raw signature boundary")
