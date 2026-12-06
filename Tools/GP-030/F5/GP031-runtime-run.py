from pathlib import Path
import os, subprocess, hashlib, json, uuid, shutil
root=Path(__file__).resolve().parent
exe=root/'bin/F5RuntimeTests.exe'
out=root/('runtime-'+uuid.uuid4().hex);out.mkdir()
def capture(path,data):
    with path.open('xb') as f:f.write(data);f.flush();os.fsync(f.fileno())
def run(tag,mode,dir,*args,expected=0):
    env=os.environ.copy();env['TEMP']=env['TMP']=str(root/'tmp')
    p=subprocess.run([str(exe),mode,str(dir),*map(str,args)],env=env,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,timeout=60)
    capture(out/(tag+'.log'),p.stdout)
    print(tag,p.returncode,p.stdout.decode(errors='replace'),flush=True)
    assert p.returncode==expected
    return p.stdout
base=out/'base';base.mkdir()
stdout=run('base','init',base)
w=out/'ack1.txt';capture(w,[line for line in stdout.splitlines() if line.startswith(b'WITNESS ')][-1]+b'\n')
# Each producer starts its own new real world; capture tx1 ACK independently.
for mode,code in [('crash',77),('crash-after',78)]:
    dir=out/mode;dir.mkdir()
    stdout=run(mode,mode,dir,expected=code)
    witness=out/(mode+'-ack1.txt')
    capture(witness,[line for line in stdout.splitlines() if line.startswith(b'WITNESS ')][-1]+b'\n')
    assert witness.read_bytes()==w.read_bytes()
    before={n.name:hashlib.sha256(n.read_bytes()).hexdigest() for n in dir.iterdir() if n.name!='.writer.lock'}
    run(mode+'-recovery','recover',dir,witness)
    after={n.name:hashlib.sha256(n.read_bytes()).hexdigest() for n in dir.iterdir() if n.name!='.writer.lock'}
    assert all(after.get(n)==h for n,h in before.items())
    assert len(after)==9
res={'status':'PASS','exe_sha256':hashlib.sha256(exe.read_bytes()).hexdigest(),'logs':{x.name:hashlib.sha256(x.read_bytes()).hexdigest() for x in out.glob('*.log')}}
capture(out/'result.json',json.dumps(res,indent=2).encode())
print('PASS_RUNTIME',out,flush=True)
