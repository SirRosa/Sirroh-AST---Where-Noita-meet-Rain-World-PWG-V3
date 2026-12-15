"""Read-only save inventory and serialized Blueprint reference scan for CP232.
Never copies, deletes, writes, reads via UE or launches the game.
"""
from pathlib import Path
import hashlib,json,os,stat,sys
ROOT=Path("D:/PWG")
TERMS=("SaveGameToSlot","AsyncSaveGameToSlot","DeleteGameInSlot","SaveDataToSlot","WriteSaveGame","SaveWorld","SaveLayout","CreateCharacter","MarkObjectRemoved")
def inventory():
    saved=ROOT/"Saved"
    paths=list((saved/"SaveGames").rglob("*"))
    # The ordinary generator/profile/layout slots live here. Also account for
    # conventional native persistence roots if they exist; do not enter prior test stages.
    for name in ("PersistentDownloadDir","PWGv3Persistence","TerrainJournal","GP050"):
        p=saved/name
        if p.exists(): paths.extend(p.rglob("*"))
    result={}
    for p in paths:
        s=p.lstat()
        if stat.S_ISLNK(s.st_mode) or getattr(s,"st_file_attributes",0)&0x400:
            raise RuntimeError("reparse path in save scope")
        if p.is_file():
            h=hashlib.sha256()
            with p.open("rb") as f:
                for b in iter(lambda:f.read(1024*1024),b""):h.update(b)
            result[p.relative_to(saved).as_posix()]=h.hexdigest()
    return result
def scan():
    roots=[ROOT/"Content",*sorted(p/"Content" for p in (ROOT/"Plugins").iterdir() if p.name.startswith("AST_") or p.name=="GASPALS")]
    found={};count=0
    # Name tables/imports occur in the initial package metadata. Full package
    # byte search is not a semantic graph reachability proof.
    needles={s:(s.encode(),s.encode("utf-16-le")) for s in TERMS}
    for base in roots:
        if not base.is_dir():continue
        for p in base.rglob("*"):
            if p.suffix.lower() not in (".uasset",".umap"):continue
            count+=1
            with p.open("rb") as f:b=f.read(1024*1024)
            match=[s for s,pair in needles.items() if any(q in b for q in pair)]
            if match:found[p.relative_to(ROOT).as_posix()]=match
    return {"packageHeadersScanned":count,"matches":found,"scope":"first 1MiB serialized package metadata; not proof of graph reachability"}
if __name__=="__main__":
    print(json.dumps(inventory() if "--inventory" in sys.argv else scan(),indent=2))
