"""Read-only, fail-closed proof of the explicitly allocated MP-1708 window.
No process control, no polling daemon, no claim of a system-wide lock.
"""
from pathlib import Path
import hashlib,json,re,subprocess,sys
ROOT=Path('D:/K8C/Analysis-251/Port-27314101')
def sha(b):return hashlib.sha256(b).hexdigest()
def need(v,why):
    if not v:raise RuntimeError(why)
def prove(root):
    paths={n:root/n for n in ('summary.txt','receipt.json','preimage.json','postimage.json')}
    need(all(p.is_file() for p in paths.values()),'no complete rollback evidence')
    raw={n:p.read_bytes() for n,p in paths.items()}
    text=raw['summary.txt'].decode('utf-8-sig')
    rows=[l.strip() for l in text.splitlines() if l.strip()]
    need(len(rows)>=3,'incomplete summary')
    match=re.fullmatch(r'(\d\d:\d\d:\d\d) RESULT (\S+) A17_DEC050_TEARDOWN_SAVE',rows[-1])
    need(match,'no final exact MP1708 result')
    rb=re.fullmatch(r'(\d\d:\d\d:\d\d) ROLLBACK_PASS exact BepInEx, save hashes, save mtime, cloud cache',rows[-2])
    need(rb,'no final ROLLBACK_PASS')
    receipt=json.loads(raw['receipt.json']);pre=json.loads(raw['preimage.json']);post=json.loads(raw['postimage.json'])
    need(receipt.get('result')==match[2],'receipt/summary disagree')
    need(pre==post,'rollback fingerprint differs')
    launched=re.findall(r'LAUNCH (\w+) PID=(\d+)',text)
    closed=re.findall(r'CLOSED (\w+) PID=(\d+) exit=(-?\d+)',text)
    need(len(set(launched))==len(launched),'duplicate launch row')
    need(set(launched)<=set((role,pid) for role,pid,code in closed),'launched peer lacks closed row')
    need(all(paths[n].read_bytes()==v for n,v in raw.items()),'changing rollback evidence')
    return {'root':str(root),'result':match[2],'resultTime':match[1],'rollbackTime':rb[1],
        'closed':closed,'evidenceSHA256':{n:sha(v) for n,v in raw.items()}}
def census(owned=()):
    # Exclude only the exact Unreal processes this runner owns, never a
    # foreign Kingdom, build, shader or Unreal process.
    cmd="Get-CimInstance Win32_Process | Where-Object {$_.Name -match 'Kingdom|Unreal|UBT|UAT|AutomationTool|Uba|ShaderCompile|MSBuild|^cl\\.exe$|^link\\.exe$'} | Select ProcessId,Name | ConvertTo-Json -Compress"
    value=subprocess.check_output(['powershell','-NoProfile','-NonInteractive','-Command',cmd],text=True,timeout=20).strip()
    processes=json.loads(value) if value else []
    if isinstance(processes,dict):processes=[processes]
    busy=[x for x in processes if not(x['ProcessId'] in owned and x['Name'].lower()=='unrealeditor.exe')]
    need(not busy,'busy: '+str(busy))
    return processes
def require_release(owned=()):
    result=prove(ROOT/'MP-1708')
    result['census']=census(owned)
    return result
if __name__=='__main__':
    try:print(json.dumps(require_release(),indent=2))
    except Exception as e:print('HOLD',e);sys.exit(10)
