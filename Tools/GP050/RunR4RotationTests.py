from pathlib import Path
import subprocess,sys,time,hashlib
base=Path(__file__).resolve().parent
src=Path(sys.argv[1]).resolve(strict=True)
out=base/"out"
assert src.parent==out and src.name.startswith("r4-j1b-input")
def hashes():return {p.name:hashlib.sha256(p.read_bytes()).hexdigest() for p in src.iterdir() if p.is_file() and p.name!=".writer.lock"}
before=hashes()
assert len(before)==12
dest=out/("r4-"+str(time.time_ns()));dest.mkdir()
exe=out/"R4RotationTests.exe"
def run(mode,expected,case):
    p=subprocess.run([str(exe),mode,str(src),str(dest/case)],capture_output=True,text=True,timeout=90)
    print(mode, "exit",p.returncode,flush=True)
    print(p.stdout+p.stderr,flush=True)
    if p.returncode!=expected:raise SystemExit(1)
run("baseline",0,"unused")
run("rotate",0,"badpin")
for name in ("before","after","prune"):
    run("crash-"+name,77,name)
    run("recover-"+name,0,name)
    run("dedup",0,name)
run("repeat",0,"repeat")
run("recover-repeat",0,"repeat")
run("dedup",0,"repeat")
run("corrupt",0,"repeat")
run("worker",0,"worker")
assert hashes()==before
print("PASS R4 actual J1B WAL: rotation crash points, lease fence, repeat append/rotation, exact ACK/dedup, no original writes",flush=True)
