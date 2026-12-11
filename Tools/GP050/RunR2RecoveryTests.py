from pathlib import Path
import subprocess,sys,time,hashlib
base=Path(__file__).resolve().parent
src=Path(sys.argv[1]).resolve(strict=True)
out=base/"out"
# Never run against the original UE journal. Require a dedicated copied input.
assert src.parent==out and src.name.startswith("r2-r07-input") and src.is_dir()
before={p.name:hashlib.sha256(p.read_bytes()).hexdigest() for p in src.glob("*") if p.is_file() and p.name!=".writer.lock"}
assert len(before)==12
dest=out/("r2-"+str(time.time_ns()))
dest.mkdir()
exe=out/"R2RecoveryTests.exe"
def run(mode,expected,case):
    p=subprocess.run([str(exe),mode,str(src),str(dest/case)],capture_output=True,text=True,timeout=100)
    print(mode, "exit",p.returncode,flush=True)
    print(p.stdout+p.stderr,flush=True)
    if p.returncode!=expected: raise SystemExit(1)
if len(sys.argv)>2 and sys.argv[2]=="additional":
    run("missing-ack-head",0,"missing")
    run("late-io",0,"late")
    assert before=={p.name:hashlib.sha256(p.read_bytes()).hexdigest() for p in src.glob("*") if p.is_file() and p.name!=".writer.lock"}
    print("PASS R2 additional",flush=True)
    raise SystemExit(0)
run("baseline",0,"unused")
for name in ("before","partial","prepare","durable","manifest","published","ack"):
    run("crash-"+name,77,name)
    run("recover-"+name,0,name)
run("corrupt-middle",0,"corrupt")
run("joint-recovery",0,"joint")
run("missing-ack-head",0,"missing")
run("late-io",0,"late")
after={p.name:hashlib.sha256(p.read_bytes()).hexdigest() for p in src.glob("*") if p.is_file() and p.name!=".writer.lock"}
assert after==before
print("PASS R2: seven actual process exits + seven recoveries, corrupt committed middle denied, copied R07 bytes unchanged",flush=True)
