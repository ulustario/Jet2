"""Verifica applicazione stretta sui sorgenti originali; nessun asset del gioco."""
import argparse
from pathlib import Path
import tempfile
import subprocess
from native32_async import apply_async_fixups

p=argparse.ArgumentParser()
p.add_argument("decomp_src",type=Path)
p.add_argument("--cxx",default="g++")
args=p.parse_args()
results={}
for rel in ("MUSASHI/CMFile2.hpp","MUSASHI/CMFile2.cpp","MUSASHI/AsyncFile.cpp","MUSASHI/CAlertableThread.hpp","JSRF/Files/TalkEventFiles.cpp","JSRF/Files/FileTypeReaders.cpp"):
    src=(args.decomp_src/rel).read_bytes()
    out=apply_async_fixups(rel,src)
    assert src!=out, rel
    results[rel]=out
    try:
        apply_async_fixups(rel,b"not the source")
    except ValueError:
        pass
    else:
        raise AssertionError(f"Mismatch non rilevato: {rel}")

for name in ("CMFile2.cpp","AsyncFile.cpp"):
    out=results["MUSASHI/"+name]
    assert b"this->blockEnd.value - cur" in out
    assert b"end - cur" in out
    assert b"if (!n) break;" in out
    assert b"DWORD available = this->blockSize - offset;" not in out
assert b"memcpy(&nativeOffset, start, sizeof(nativeOffset))" in results["MUSASHI/AsyncFile.cpp"]
assert b"return HostTrySuspendAlertableThread(this->thread) ? S_OK : E_FAIL;" in results["MUSASHI/CAlertableThread.hpp"]
assert b"talk::dialogue" in results["JSRF/Files/TalkEventFiles.cpp"]
assert b"talk::camera_records" in results["JSRF/Files/TalkEventFiles.cpp"]
assert b"file_read::complete" in results["JSRF/Files/FileTypeReaders.cpp"]
assert b"writeSize = (this->fileSize + sectorMask)" not in results["JSRF/Files/FileTypeReaders.cpp"]

# Usare la definizione estratta dallo staging (non una riscrittura del tipo).
# Il controllo BE simulato verifica soltanto layout compile-time, non valori
# numerici BE su host LE. Quelli saranno verificati compilando per Xenon.
union=results["MUSASHI/CMFile2.hpp"].split(b"union Offset64 {",1)[1].split(b"};",2)
snippet=b"union Offset64 {"+union[0]+b"};"+union[1]+b"};"
with tempfile.TemporaryDirectory() as td:
    path=Path(td)/"test.cpp"
    for big in (False,True):
        path.write_bytes(b"#include <cstdint>\n#include <cstddef>\nusing DWORD=uint32_t;using ULONGLONG=uint64_t;\n"+snippet+
            (b"\nstatic_assert(sizeof(Offset64)==8 && offsetof(Offset64,high)==0 && offsetof(Offset64,low)==4);\n" if big else
             b"\nstatic_assert(sizeof(Offset64)==8 && offsetof(Offset64,high)==4 && offsetof(Offset64,low)==0);\n"))
        argv=[args.cxx,"-std=c++17","-fsyntax-only",str(path)]
        if big:
            argv+=["-DJET2_XBOX360_TARGET=1","-U__BYTE_ORDER__","-D__BYTE_ORDER__=__ORDER_BIG_ENDIAN__"]
        subprocess.run(argv,check=True)
print("PASS: native32 async exact source staging, layout offsets, early EOF bounds")
