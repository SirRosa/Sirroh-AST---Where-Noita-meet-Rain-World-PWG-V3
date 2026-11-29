import json,hashlib
from pathlib import Path
from b2_bridge import probe_records
R=Path(__file__).resolve().parent
E=R.parent
pilot=E.parent.parent/"20261129-GP010E1-LayoutPilot2"
root=pilot/"GP-010-B"/"roles"/"standalone"/"1"
ev=pilot/"GP-010-E"/"preprobes"/"standalone-1"
def read(p):return json.loads(p.read_text(encoding="utf-8-sig"))
def digest(p):return hashlib.sha256(p.read_bytes()).hexdigest()
assert hashlib.sha256((R/"core.py").read_bytes()).hexdigest()=="6cd31020cce6f9b9f904577de08b23a652b656c67c4c656b7b95ab0a60d91941"
assert hashlib.sha256((R/"b2_bridge.py").read_bytes()).hexdigest()=="faf389232582ce8477d7013b057394e75d8ee805642b218d7ceb15d688503174"
assert {f.name for f in (pilot/"GP-010-B").iterdir()}=={"roles"}
assert {f.name for f in (pilot/"GP-010-B"/"roles").iterdir()}=={"standalone"}
assert {f.name for f in root.parent.iterdir()}=={"1"}
assert {f.name for f in root.iterdir()}=={"Saved"}
assert all(not f.lstat().st_file_attributes&1024 for f in (root,*root.rglob("*")))
v=read(ev/"verified.json");q=read(ev/"probe-result-private.json")
assert (ev/"probe-synthetic.sav").stat().st_size==v["size"]
assert probe_records(v,q,root,{"build":{"id":"8037b4305a012f7e5d8472e730176f41d1f2ed87a4ac1b1bfc442e47f377053d"}},"standalone",1,digest(ev/"probe-synthetic.sav"))
archive=read(ev/"commandlet-Intermediate-hashes.json")
assert archive=={str(f.relative_to(ev/"commandlet-Intermediate")):digest(f) for f in (ev/"commandlet-Intermediate").rglob("*") if f.is_file()}
deps={}
for name in ("core.py","win.py","probe_f2.py","preprobe_e1_strict.py"):
 b=(pilot/"GP-010-E"/name).read_bytes();deps[name]=dict(sha256=hashlib.sha256(b).hexdigest(),git_blob=hashlib.sha1(b"blob "+str(len(b)).encode()+b"\x00"+b).hexdigest(),bytes=len(b))
out=dict(status="PASS_SCOPED_E_LAYOUT_REHEARSAL",not_b2_approval=True,pid=v["pid"],bytes=v["size"],verified_sha256=digest(ev/"verified.json"),result_sha256=digest(ev/"probe-result-private.json"),probe_sha256=digest(ev/"probe-synthetic.sav"),archived_intermediate=len(archive),deps=deps)
(R/"layout-review-2.json").write_text(json.dumps(out,indent=2))
print(json.dumps(out))