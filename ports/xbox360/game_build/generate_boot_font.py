#!/usr/bin/env python3
"""Genera fixture font interamente sintetica, non copia font o texture di JSRF."""
import argparse, hashlib, json, struct
from pathlib import Path

def prepare_output_dir(base):
    # Ninja crea in anticipo la directory del custom-command OUTPUT.
    # Accetta soltanto una directory vuota: mai sovrascrivere file utente,
    # né una fixture esistente, anche se il percorso esiste già.
    base.mkdir(parents=True, exist_ok=True)
    if any(base.iterdir()):
        raise FileExistsError(f"Directory fixture non vuota: {base}")

def font():
    # 96 celle, 12 colonne * 8 righe, altezza 16. Nessun glifo leggibile.
    metrics=b"".join(struct.pack("<fffI", (i%12)*10/127, (i//12)*16/127,
                       6+(i%3), 0xB0070000+i) for i in range(96))
    bitmap=bytearray()
    for y in range(128):
        for x in range(0,128,4):
            value=0
            for k in range(4):
                # Alterna i quattro livelli alpha, con pattern non artistico.
                level=((x+k)//4 + y//4 + ((x+k)^y)%3)&3
                value=(value<<2)|level
            bitmap.append(value)
    result=metrics+bitmap
    assert len(result)==0x1600 and len(set(bitmap))>3
    return bytes(result)

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--out",required=True,type=Path)
    args=parser.parse_args()
    base=args.out.resolve()
    prepare_output_dir(base)
    directory=base/"Media"/"Font"
    directory.mkdir(parents=True)
    valid=font()
    invalid=bytearray(valid)
    invalid[:4]=struct.pack("<I",0x7FC00000)
    files={"TNRoman.bin":valid,"SyntheticShort.bin":valid[:-1],"SyntheticInvalid.bin":bytes(invalid)}
    for name,payload in files.items():
        with (directory/name).open("xb") as f: f.write(payload)
    report={"synthetic":True,"glyph_count":96,"atlas_width":128,"atlas_height":128,
            "metric_bytes":1536,"packed_bitmap_bytes":4096,"expanded_alpha_bytes":16384,
            "files":{f"Media/Font/{name}":{"bytes":len(payload),"sha256":hashlib.sha256(payload).hexdigest()} for name,payload in files.items()}}
    with (base/"synthetic_boot_manifest.json").open("x", encoding="utf-8") as f:
        f.write(json.dumps(report,indent=2,sort_keys=True)+"\n")
    print("JET2_SYNTHETIC_BOOT_FONT",len(valid),report["glyph_count"])

if __name__=="__main__":
    main()
