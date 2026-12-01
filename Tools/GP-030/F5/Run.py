"""Process-interruption evidence, not power-loss testing."""
import pathlib, subprocess, sys, tempfile, shutil
build = pathlib.Path(sys.argv[1]).resolve()
exe = build / "f5_tests"
if not exe.exists():
    exe = build / "Release" / "f5_tests.exe"
assert exe.is_file(), exe
def run(mode, path, *args, code=0):
    proc = subprocess.run([str(exe), mode, str(path), *map(str,args)], text=True, capture_output=True, timeout=60)
    print(proc.stdout, end="")
    if proc.stderr: print(proc.stderr, end="")
    assert proc.returncode == code, (mode, args, proc.returncode, code)
with tempfile.TemporaryDirectory(prefix="pwg-f5-ci-") as tmp:
    root = pathlib.Path(tmp)
    for fault in range(7):
        p = root / str(fault); p.mkdir()
        run("init",p)
        run("write",p,fault,code=77 if 1<=fault<=5 else 0)
        run("recover",p,2 if fault in (0,4,5) else 1)
        previous = {f.name:f.read_bytes() for f in p.glob("1.*")}
        run("resume",p)
        run("recover",p,3)
        assert all((p/k).read_bytes()==v for k,v in previous.items())
        size = sum(f.stat().st_size for f in p.iterdir())
        assert size < 8*(1024*1024+1024)
        print("STORAGE",fault,size)
    good = root/"0"
    for name,file,edit in [
        ("record-bit","2.record",lambda b:b[:-1]+bytes([b[-1]^1])),
        ("record-short","2.record",lambda b:b[:100]),
        ("version","2.record",lambda b:b[:4]+b"\x02"+b[5:]),
        ("manifest","2.manifest",lambda b:b[:-1]+bytes([b[-1]^1])),
        ("commit","2.commit",lambda b:b[:12]),
        ("missing","2.record",None),
        ("gap","2.commit",None),
    ]:
        p=root/name;shutil.copytree(good,p);target=p/file
        if edit is None: target.unlink()
        else: target.write_bytes(edit(target.read_bytes()))
        run("corrupt",p)
    run("wrong-epoch",good);run("wrong-config",good)
print("F5 subprocess matrix PASS")
