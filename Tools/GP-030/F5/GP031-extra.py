from pathlib import Path
import os, subprocess, hashlib, json, uuid, shutil
root=Path(__file__).resolve().parent
exe=root/'bin/F5Tests.exe'
out=root/('extra-'+uuid.uuid4().hex);out.mkdir()
def run(tag,profile,mode,dir,*args,expected=0):
    env=os.environ.copy();env['F5_PROFILE']=profile;env['TEMP']=env['TMP']=str(root/'tmp')
    p=subprocess.run([str(exe),mode,str(dir),*map(str,args)],env=env,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,timeout=90)
    (out/(tag+'.log')).write_bytes(p.stdout)
    print(tag,p.returncode,p.stdout.decode(errors='replace'),flush=True)
    assert p.returncode==expected
    return p.stdout
for profile in ('scaled128','scaled256'):
    for fault in (2,3,6):
        dir=out/(profile+'-'+str(fault));dir.mkdir()
        run(profile+'-initial-write-'+str(fault),profile,'empty-write',dir,fault,expected=0 if fault==6 else 77)
        run(profile+'-initial-recover-'+str(fault),profile,'empty-recover',dir)
dir=out/'capacity';dir.mkdir()
run('scaled256-capacity','scaled256','capacity',dir)
# Existing legacy journal/witness from independently captured previous actual run.
old=root/'run-11f743c3db4a4260b754e3d225086aae'/'legacy'
dir=out/'wrong-profile';dir.mkdir()
for name in ('1.record','1.commit','1.manifest'):shutil.copyfile(old/'base'/name,dir/name)
run('wrong-profile','scaled128','witness-reject',dir,old/'ack1.txt')
res={'status':'PASS','exe_sha256':hashlib.sha256(exe.read_bytes()).hexdigest(),'logs':{x.name:hashlib.sha256(x.read_bytes()).hexdigest() for x in out.glob('*.log')}}
(out/'result.json').write_text(json.dumps(res,indent=2))
print('PASS_EXTRA',out,flush=True)
