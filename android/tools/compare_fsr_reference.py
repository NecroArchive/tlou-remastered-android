#!/usr/bin/env python3
"""Compare matched, linear RGBA16F HDR output frames, BEFORE guest post.
Provide one manifest per build/reference:
{"scene":"...", "preset":"performance", "render":[640,360],
 "output":[1280,720], "stage":"fsr", "frames":[{"id":"...", "file":"...raw"}, ...]}
Frame IDs must identify the same game state, camera and jitter phase in each
capture; this tool cannot establish alignment or produce an AMD reference.
No clipping, spatial resampling, sharpening or proxy texture scores.
"""
import argparse
import json
import math
import struct
from pathlib import Path

def load(path):
    path=Path(path)
    data=json.loads(path.read_text())
    assert data["stage"]=="fsr"
    assert len(data["frames"])>0
    assert len(data["output"])==2 and all(x>0 for x in data["output"])
    assert len({f["id"] for f in data["frames"]})==len(data["frames"])
    return data,path.parent

def pixels(path,count):
    raw=path.read_bytes()
    if len(raw)!=count*8: raise ValueError(f"Incorrect RGBA16F size: {path}")
    for p in struct.iter_unpack("<4e",raw):
        if not all(math.isfinite(v) for v in p[:3]):
            raise ValueError(f"Non-finite HDR color in {path}")
        yield p[:3]

def compare(baseline,candidate,reference):
    b,bdir=load(baseline); c,cdir=load(candidate); r,rdir=load(reference)
    for k in ("scene","preset","render","output","stage"):
        if b[k]!=r[k] or c[k]!=r[k]: raise ValueError(f"Mismatched {k}")
    ids=[f["id"] for f in r["frames"]]
    if ids!=[f["id"] for f in b["frames"]] or ids!=[f["id"] for f in c["frames"]]:
        raise ValueError("Mismatched scene/frame/jitter identifiers")
    n=r["output"][0]*r["output"][1]
    be=ce=0.0; rows=[]
    for bf,cf,rf in zip(b["frames"],c["frames"],r["frames"]):
        eb=ec=0.0
        for bp,cp,rp in zip(pixels(bdir/bf["file"],n),pixels(cdir/cf["file"],n),pixels(rdir/rf["file"],n)):
            eb+=sum(abs(x-y) for x,y in zip(bp,rp))
            ec+=sum(abs(x-y) for x,y in zip(cp,rp))
        be+=eb;ce+=ec
        rows.append({"id":rf["id"],"baseline_mae":eb/(3*n),"candidate_mae":ec/(3*n)})
    return {"reference":"same declared HDR frames", "baseline_mae":be/(3*n*len(ids)),
            "candidate_mae":ce/(3*n*len(ids)),
            "error_reduction_percent":100*(1-ce/be) if be else None,
            "frames":rows,
            "limitation":"Spatial HDR MAE only; does not establish temporal stability or perceptual equivalence."}

if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    for name in ("baseline","candidate","reference"):p.add_argument(name)
    args=p.parse_args()
    print(json.dumps(compare(args.baseline,args.candidate,args.reference),indent=2))
