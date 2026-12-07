from pathlib import Path
import hashlib,json,ast
r=Path(__file__).parent
def sha(f):return hashlib.sha256(f.read_bytes()).hexdigest()
t=json.loads((r/'ColdMP128-transaction/transaction.json').read_text())
assert t['state']=='RESTORED_SLOT_RELEASED' and t['processes']==0 and t['runtimeStatus']=='FAIL_RUNTIME'
a=r/'cold-mp.py';b=r/'cold-runtime-transaction.py'
s=a.read_text()
for old,new in [('ColdMP','ColdR02MP'),('ColdJournal','ColdR02Journal'),("+'-R01'","+'-R02'")]:
 assert old in s;s=s.replace(old,new)
old=" with (rr/'stdout.log').open('wb') as f:proc=subprocess.Popen(args,cwd=str(p),stdout=f,stderr=subprocess.STDOUT)"
new=""" # UE's FParse::Value default stops at commas in unquoted arguments.
 cmdline=subprocess.list2cmdline(args)
 if role=='host':
  flag='-PWGv3GP031F5Replay='+coldSpec
  assert cmdline.count(flag)==1
  cmdline=cmdline.replace(flag,'-PWGv3GP031F5Replay="'+coldSpec+'"')
 (rr/'actual-commandline.txt').write_text(cmdline)
 with (rr/'stdout.log').open('wb') as f:proc=subprocess.Popen(cmdline,executable=args[0],cwd=str(p),stdout=f,stderr=subprocess.STDOUT)"""
assert s.count(old)==1;s=s.replace(old,new)
s=s.replace("data.startswith(b'P6\\n880 540\\n255\\n') and len(data)==15+880*540*3","data.startswith(b'P6\\n880 540\\n255\\n') and len(data)==len(b'P6\\n880 540\\n255\\n')+880*540*3")
# Exact PPM header has 15 bytes; use length directly.
ast.parse(s);(r/'cold-r02-mp.py').write_text(s)
w=b.read_text()
for old,new in [('ColdMP','ColdR02MP'),('cold-mp.py','cold-r02-mp.py'),(sha(a),sha(r/'cold-r02-mp.py')),('+"-R01"','+"-R02"')]:
 assert old in w,old;w=w.replace(old,new)
ast.parse(w);(r/'cold-r02-transaction.py').write_text(w)
print('COLD_R02_READY',sha(r/'cold-r02-transaction.py'),sha(r/'cold-r02-mp.py'),flush=True)
