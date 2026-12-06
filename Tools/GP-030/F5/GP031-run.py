from pathlib import Path
import concurrent.futures, hashlib, json, os, shutil, subprocess, sys, time, uuid
root=Path(__file__).resolve().parent
exe=root/'bin/F5Tests.exe'
out=root/('run-'+uuid.uuid4().hex)
out.mkdir()
def capture(path, data):
    with path.open('xb') as f:
        f.write(data); f.flush(); os.fsync(f.fileno())
    assert path.read_bytes()==data
def invoke(profile, tag, mode, directory, *args, expected=0):
    env=os.environ.copy(); env['F5_PROFILE']=profile
    env['TEMP']=env['TMP']=str(root/'tmp')
    start=time.monotonic()
    p=subprocess.run([str(exe),mode,str(directory),*map(str,args)],env=env,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,timeout=120)
    capture(out/f'{profile}-{tag}.log',p.stdout)
    print(profile,tag,'exit',p.returncode,'seconds',round(time.monotonic()-start,3),flush=True)
    if p.returncode!=expected: raise AssertionError((profile,tag,p.returncode,p.stdout.decode(errors='replace')))
    return p.stdout
def witness(path, stdout):
    lines=[x for x in stdout.splitlines() if x.startswith(b'WITNESS ')]
    assert len(lines)==1,stdout
    capture(path,lines[0]+b'\n')
def copy_prefix(base,target):
    target.mkdir()
    for name in ('1.record','1.commit','1.manifest'):
        capture(target/name,(base/name).read_bytes())
def scenario(profile):
    p=out/profile;p.mkdir()
    base=p/'base';base.mkdir()
    w=p/'ack1.txt'
    witness(w,invoke(profile,'base','owner-init',base))
    assert {q.name for q in base.iterdir()}=={'.writer.lock','1.record','1.commit','1.manifest'}
    # Changed-risk matrix at both V2 profiles; legacy only representative new adapter smoke.
    faults=(2,4,6) if profile=='legacy' else (1,2,3,4,5,6)
    for fault in faults:
        case=p/f'fault{fault}';copy_prefix(base,case)
        invoke(profile,f'fault{fault}-write','owner-write',case,w,fault,expected=0 if fault==6 else 77)
        res=invoke(profile,f'fault{fault}-recover','owner-recover',case,w,2 if fault in (4,5) else 1)
        if fault==4:
            witness(p/'ack3.txt',res)
            # Valid older prefix must not be accepted against a later independent ACK.
            copy_prefix(base,p/'older-prefix')
            invoke(profile,'older-prefix','witness-reject',p/'older-prefix',p/'ack3.txt')
    corrupt=p/'corrupt';copy_prefix(base,corrupt)
    b=bytearray((corrupt/'1.record').read_bytes());b[len(b)//2]^=1
    with (corrupt/'1.record').open('wb') as f:f.write(b);f.flush();os.fsync(f.fileno())
    invoke(profile,'corrupt','witness-reject',corrupt,w)
    if profile!='legacy':
        case=p/'duplicate';case.mkdir()
        invoke(profile,'duplicate-initialize','init',case)
        invoke(profile,'duplicate-resume','resume',case)
    print(profile,'PASS',flush=True)
def lock_test():
    p=out/'lock';p.mkdir()
    env=os.environ.copy();env['F5_PROFILE']='legacy';env['TMP']=env['TEMP']=str(root/'tmp')
    holder=subprocess.Popen([str(exe),'hold',str(p)],env=env,stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True)
    try:
        # holder writes marker only after actual durable transaction and portable CAS.
        lines=[]
        for line in holder.stdout:
            lines.append(line)
            if line.strip()=='LOCK_HELD':break
        else: raise AssertionError(lines)
        invoke('legacy','other-process-denied','lock-denied',p)
        holder.stdin.write('\n');holder.stdin.flush()
        rest,_=holder.communicate(timeout=30)
        assert holder.returncode==0
        capture(out/'lock-holder.log',(''.join(lines)+rest).encode())
        invoke('legacy','after-lock-release','recover',p,1)
    finally:
        if holder.poll() is None:holder.kill();holder.wait()
with concurrent.futures.ThreadPoolExecutor(max_workers=2) as pool:
    futures=[pool.submit(scenario,p) for p in ('legacy','scaled128','scaled256')]
    for f in futures:f.result()
lock_test()
manifest={str(p.relative_to(out)):hashlib.sha256(p.read_bytes()).hexdigest() for p in out.glob('*.log')}
summary={'status':'PASS','profiles':['legacy','scaled128','scaled256'],'logs':manifest,'exe_sha256':hashlib.sha256(exe.read_bytes()).hexdigest()}
capture(out/'result.json',json.dumps(summary,indent=2).encode())
print('PASS_ALL',out,flush=True)
