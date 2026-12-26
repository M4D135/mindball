"""Exports FERRO des GLB frères des FBX importés dans Unreal (sans Blender au build)."""
import json
from pathlib import Path
import struct
import sys
import math

FORMAT = {5121:"B", 5123:"H", 5125:"I", 5126:"f"}
DIM = {"SCALAR":1, "VEC3":3}

def exporter(source, sortie):
    b = source.read_bytes()
    sig, ver, length = struct.unpack_from("<4sII",b)
    assert (sig,ver,length)==(b"glTF",2,len(b)), source
    j, chunks = {}, b""
    i = 12
    while i < len(b):
        n,t = struct.unpack_from("<I4s",b,i)
        if t==b"JSON": j=json.loads(b[i+8:i+8+n])
        if t==b"BIN\x00": chunks=b[i+8:i+8+n]
        i+=8+n
    assert len(j["nodes"])==1 and not (set(j["nodes"][0])-{"mesh","name"}), source
    assert len(j["meshes"])==1 and chunks, source
    def lire(index):
        a=j["accessors"][index]
        view=j["bufferViews"][a["bufferView"]]
        fmt=struct.Struct("<"+FORMAT[a["componentType"]]*DIM[a["type"]])
        assert not a.get("sparse") and not a.get("normalized"), source
        start=view.get("byteOffset",0)+a.get("byteOffset",0)
        stride=view.get("byteStride",fmt.size)
        assert stride>=fmt.size and start+stride*(a["count"]-1)+fmt.size<=len(chunks), source
        return [fmt.unpack_from(chunks,start+i*stride) for i in range(a["count"])]
    result=bytearray()
    for part in j["meshes"][0]["primitives"]:
        assert part.get("mode",4)==4, source
        p=lire(part["attributes"]["POSITION"])
        normal=lire(part["attributes"]["NORMAL"])
        index=lire(part["indices"])
        assert len(index)%3==0 and len(p)==len(normal)
        for k, in index:
            x,y,z=p[k]
            nx,ny,nz=normal[k]
            assert all(math.isfinite(v) for v in (x,y,z,nx,ny,nz)), source
            # GLB : +Y vers le haut et +Z dans le tunnel ; FERRO : Y vers le bas.
            result+=struct.pack("<8f",x/100,-y/100,z/100,0,nx,-ny,nz,0)
    assert result and len(result)%(32*3)==0
    sortie.write_bytes(result)
    print(f"{source.stem} : {len(result)//(32*3)} triangles source")

if __name__=="__main__":
    origine,dest = map(Path,sys.argv[1:])
    dest.mkdir(parents=True,exist_ok=True)
    for nom in ("Ball","Cylinder","Cone","Pyramid","Brick","MagnetBody","MagnetTips","Bumper","PickupLife","PickupShield","PickupX2","PickupGeneric"):
        exporter(origine/f"SM_Ricochey{nom}.glb",dest/f"{nom}.sommets")
