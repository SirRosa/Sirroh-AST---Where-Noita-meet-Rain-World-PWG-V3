"""Read existing authenticated runtime logs for C21; no process/input/UE launch.
A row is evidence for its historical build, never full or current-build PASS.
"""
import json, hashlib, collections, re
from pathlib import Path
root=Path(__file__).resolve().parent.parent
out=Path(__file__).resolve().parent
runs={
 'C06':['CP115-LOWER-DROP-R01','CP115-LOWER-DROP-R02'],
 'C05':['CP159-VAULT11-MP-128-R01','CP159-VAULT11-MP-256-R01','CP172-VAULT6-MP-128-R01','CP172-VAULT6-MP-256-R01','CP489-NP9-VAULT-128-R01','CP489-NP9-VAULT-256-R01','CP522-NP9-VAULT-HOST-128-R01','CP522-NP9-VAULT-HOST-256-R01'],
 'C09':['CP498-NP9-VERTICAL-BRACED-128-R01','CP498-NP9-VERTICAL-FREE-256-R01'],
 'C11/C12':['CP458-NP10-BODY-3-128-R01','CP467-NP10-BODY-4-256-R01','CP468-NP10-AP-MANTLE-256-R01'],
 'C10':['CP509-NP10-BEAM-256-R01','CP511-NP10-BEAM-256-R01'],
 'C13':['CP470-NP10-ACTIVE-TX2-256-R01','CP541-NP10-BODY4-FAR-TX2-256-R01','CP561-NP10-MANUAL-BODY4-128-R02','CP584-NP10-TX2-128-R02','CP584-NP10-TX2-256-R02'],
 'C02/C03':['CP36-BRACED-DROP-CLOSE-R02'],
}
marker=re.compile(r'\b(GP040_[A-Z0-9_]+|J3_CUTOVER_NP_ALIGNED|J3_SERVER_CLIENT_INSTALLED|GP020D32_COMMIT|J3_NP_DESERIALIZED|J3_EXACT_CONFIRMED|GP020_ROLLBACK)\s+')
field=re.compile(r'(\w+)=([^\s]+)')
selected=re.compile(r'(OFFER|START|MOTOR|VISUAL|ABORT|RELEASE|LAND|CHOOS|TRANSITION|SUCCESS|ARRIV|CUTOVER|ATTACH|BPC_ENTRY|IK_TRACE|RIG_CONTACT|GRAPH_COST|OWNER_COST|BEAM|ACK|COMMIT|ALIGNED|INSTALLED|CONFIRMED|ROLLBACK)')
ident=('role','player','player_id','pawn','pawn_epoch','sequence','action','asset','type','profile','body','phase','tx','style','held','active','accepted','resim','replay','status','reason','matched')
def sha(b):return hashlib.sha256(b).hexdigest()
def reduce(role,info,path):
    b=path.read_bytes()
    h=sha(b); expected=info.get('logSHA256')
    groups=collections.defaultdict(list); counters=collections.Counter()
    raw_faults=[]
    for line in b.decode('utf-8-sig',errors='replace').splitlines():
        if 'Command Line:' in line:continue
        if any(s in line for s in ('Ensure condition failed:','Fatal error:','Assertion failed:','GP020D32_DENY ','GP020D32_RESOLVE_DENY ','GP020_DENY ','GP020C_ACTIVATION_REFUSED','J1_DENY ')):
            raw_faults.append(line)
        m=marker.search(line)
        if not m:continue
        name=m[1];counters[name]+=1
        if not selected.search(name):continue
        fs=dict(field.findall(line[m.end():]))
        if name=='GP020D32_COMMIT':
            key=(name,fs.get('role','?'),fs.get('player_id','?'),fs.get('resim','?'))
        else:
            key=(name,*((k,fs[k]) for k in ident if k in fs))
        rows=groups[key]
        if not rows:rows.extend([0,line,line])
        rows[0]+=1;rows[2]=line
    observations=[]
    for k,(n,first,last) in groups.items():
        name=k[0]
        observations.append(dict(marker=name,identity=dict(k[1:]) if name!='GP020D32_COMMIT' else dict(role=k[1],player_id=k[2],resim=k[3]),count=n,first=first,last=last))
    return dict(role=role,sha256=h,expected=expected,hashMatches=bool(expected and expected==h),exit=info.get('exit'),reportedFaults=info.get('faults'),rawFaults=raw_faults,counters=dict(counters),observations=observations)
def run(kind,name):
    folder=root/name; path=folder/'runtime-result.json'
    if not path.is_file():return dict(contract=kind,folder=name,missingResult=True)
    b=path.read_bytes(); j=json.loads(b.decode('utf-8-sig'))
    record=dict(contract=kind,folder=name,resultSHA256=sha(b),status=j.get('status'),reason=j.get('reason'),run=j.get('run'),commit=j.get('commit'),build=j.get('build'),slotReleased=j.get('slotReleased'),protectedSavesUnchanged=j.get('protectedSavesUnchanged'),inputsUnchanged=j.get('inputsUnchanged'),manualGameplay=j.get('manualGameplay'),visual=j.get('visual'),verdictKeys=list(j.get('verdict',{})),roles={})
    for role,info in j.get('roles',{}).items():
        log=folder/(role+'-UE.log')
        record['roles'][role]=reduce(role,info,log) if log.is_file() else dict(missingLog=True)
    return record
records=[run(kind,name) for kind,names in runs.items() for name in names]
path=out/'retained-gameplay-evidence.json'
assert not path.exists()
path.write_text(json.dumps(records,indent=2,ensure_ascii=True),encoding='utf-8')
for r in records:
    summary={k:r.get(k) for k in ('contract','folder','status','reason','commit','missingResult')}
    summary['roles']={role:dict(hashMatches=v.get('hashMatches'),exit=v.get('exit'),faults=len(v.get('rawFaults',[])),markers={k:n for k,n in v.get('counters',{}).items() if selected.search(k) and k.startswith('GP040_') and not re.search(r'(TRACE|FRAME|PERF|COST|GRAPH|PREPARE|CHECK|REFUSED|DETAIL|DIAGNOSTIC|INGRESS)',k)}) for role,v in r.get('roles',{}).items()}
    print(json.dumps(summary,ensure_ascii=True),flush=True)
print('RETAINED_GAMEPLAY_EVIDENCE',len(records),sha(path.read_bytes()),str(path),flush=True)
