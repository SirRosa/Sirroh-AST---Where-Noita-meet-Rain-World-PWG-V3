from pathlib import Path
import hashlib,json,re,struct,zlib,sys
r=Path(__file__).parent;side=int(sys.argv[1]);assert side in (128,256);p=r/('ColdMP'+str(side))
orig=Path('D:/PWGT/A17R01')/('VJournal'+str(side))/'F5-Isolated/TerrainJournal'
copied=r/('ColdJournal'+str(side))/'F5-Isolated/TerrainJournal'
def sha(f):
 with f.open('rb') as s:return hashlib.file_digest(s,'sha256').hexdigest()
v=json.loads((p/'runtime-result.json').read_text());tr=json.loads((r/(p.name+'-transaction')/'transaction.json').read_text())
assert v['commit']=='cad498a65877134503364beecae7659ff830dce3' and v['build']['dllSHA256']=='b7a1f37d8552484c7cd3f5711d592cbf6e7b5010efcda711e85528db1f6bbcfc'
assert v['slotReleased'] and v['inputsUnchanged'] and v['protectedSavesUnchanged'] and tr['state']=='RESTORED_SLOT_RELEASED' and tr['processes']==0
assert all(x['exit']==0 and not x['faults'] and not x['saves'] and not x['persistence'] for x in v['roles'].values())
assert v['status']=='CP23_COLD_TERRAIN_REPLAY_PASS_SCOPED' or (v['status']=='FAIL_RUNTIME' and 'Permission denied' in v['reason'] and '.writer.lock' in v['reason'])
before=json.loads((p/'journal-before.json').read_text())
assert {f.name:sha(f) for f in orig.iterdir()}==before=={f.name:sha(f) for f in copied.iterdir()}=={k:x['sha256'] for k,x in v['journalAfter'].items()}
src=json.loads((Path('D:/PWGT/A17R01')/('F5MP'+str(side))/'runtime-result.json').read_text())
a=src['verdict'];head=a['f5TX2'];first=a['f5Common']['first'][1];tick=head['activation']
def rows(raw,mark):return [line[line.index(mark):] for line in raw.splitlines() if mark in line and 'Command Line:' not in line]
def fields(l):return dict(re.findall(r'(\w+)=([^\s]+)',l))
def one(raw,mark,pred=lambda x:True):
 a=[fields(l) for l in rows(raw,mark) if pred(fields(l))];assert len(a)==1,(mark,a);return a[0]
for role in ('host','client'):
 f=p/(role+'-UE.log');assert sha(f)==v['roles'][role]['logSHA256']
 raw=f.read_text(encoding='utf-8-sig',errors='strict')
 for m in ('GP031_F5_ACK ','GP031_F5_START_RELEASE ','J3_SERVER_TRANSFER ','J3_SERVER_CLIENT_INSTALLED ','J3_CUTOVER_NP_ALIGNED ','GP020D32_COMMON ','Ensure condition failed:','LocalFrame - ToFrame','LocalFrame-ToFrame','GP020D32_DENY ','GP020D32_RESOLVE_DENY ','GP020_DENY ','GP020C_ACTIVATION_REFUSED','GP031_F5_OPEN_DENIED','GP031_F5_START_DENIED','J1_DENY ','GP031_SHOWCASE_PRESENTATION_FAILED','GP031_SHOWCASE_ASSET_MISSING'):assert not rows(raw,m),(role,m)
 if role=='client':
  assert not rows(raw,'GP031_F5_REPLAY_OPEN ') and not rows(raw,'GP031_F5_REPLAY_COMPLETE ')
  continue
 o=one(raw,'GP031_F5_REPLAY_OPEN ');assert (int(o['side']),int(o['first']),int(o['tick']),int(o['budget']),int(o['head']))==(side,first,tick,a['f5Common']['count'],2)
 c=one(raw,'GP031_F5_REPLAY_COMPLETE ')
 assert (int(c['tick']),int(c['archived_native']),int(c['tx']),int(c['high']),int(c['runs']))==(tick,first+tick-1,2,1,73)
 assert c['root']==head['root'] and c['record']==head['record']==before['2.record'] and (int(c['ledger7']),int(c['ledger42']))==tuple(head['ledger']) and c['writes']==c['gameplay']=='0'
 commits=[fields(x) for x in rows(raw,'GP031_F5_REPLAY_COMMIT ')]
 assert [(int(x['tick']),int(x['archived_native'])) for x in commits]==[(1,first),(tick,first+tick-1)]
 pm=one(raw,'J2_VIEWPORT_OBSERVED ',lambda x:x.get('result')=='1' and x.get('tx')=='2')
 assert pm['activation']==str(tick) and pm['removed']=='1' and int(pm['captured'])>=int(pm['requested'])>int(pm['submitted'])
 ap=one(raw,'GP031_VIEWPORT_ASYNC ',lambda x:x.get('serial')==pm['serial'] and x.get('eligible')=='1');assert ap['frame']==pm['captured']
 st=one(raw,'GP031_VIEWPORT_STYLE ',lambda x:x.get('tx')=='2' and x.get('result')=='1');assert st['version']==str(1 if side==128 else 2)
 cap=one(raw,'GP031_SHOWCASE_CAPTURE_COMPLETE ',lambda x:x.get('tx')=='2' and x.get('result')=='1');assert cap['role']=='host' and cap['w']=='880' and cap['h']=='540'
 req=one(raw,'GP031_SHOWCASE_CAPTURE_REQUEST ',lambda x:x.get('tx')=='2' and x.get('file')==cap['file']);assert req['async']=='1'
 decor=one(raw,'GP031_SHOWCASE_DECOR ',lambda x:x.get('tx')=='2')
 assert (decor['grass'],decor['root'],decor['collision'])==('181','22','0')
 for ext,m in [('ppm',pm),('png',cap)]:
  dst=p/('host-recovered-TX2.'+ext);assert sha(dst)==sha(Path(m['file']))
 b=(p/'host-recovered-TX2.ppm').read_bytes();header=b'P6\n880 540\n255\n';assert b.startswith(header) and len(b)==len(header)+880*540*3
 b=(p/'host-recovered-TX2.png').read_bytes();assert b[:8]==b'\x89PNG\r\n\x1a\n';pos=8;types=[];payload=[]
 while pos+12<=len(b):
  n=struct.unpack_from('>I',b,pos)[0];t=b[pos+4:pos+8];d=b[pos+8:pos+8+n];last=pos+12+n
  assert zlib.crc32(t+d)&0xffffffff==struct.unpack_from('>I',b,last-4)[0]
  types.append(t);pos=last
  if t==b'IHDR':assert struct.unpack('>IIBBBBB',d)==(880,540,8,2,0,0,0)
  if t==b'IDAT':payload.append(d)
 assert pos==len(b) and types==[b'IHDR',b'IDAT',b'IEND']
 raw=zlib.decompress(b''.join(payload));stride=2641
 assert len(raw)==540*stride and all(raw[y*stride]==0 for y in range(540))
 rgb=b''.join(raw[y*stride+1:(y+1)*stride] for y in range(540))
 assert sum(any(rgb[i:i+3]) for i in range(0,len(rgb),3))>20000
 result={'side':side,'engine':'PASS_SCOPED_COLD_TERRAIN','originalHarnessStatus':v['status'],'originalHarnessReason':v['reason'],'recovered':c,'commits':commits,'ppm':pm,'style':st,'capture':cap,'decor':decor,'journalUnchanged':True,'roleLogs':v['roles'],'noLiveGameplay':True,'pngSHA256':sha(p/'host-recovered-TX2.png'),'decodedRGBSHA256':hashlib.sha256(rgb).hexdigest(),'rollback':tr}
 (p/'verified-cold.json').write_text(json.dumps(result,indent=2))
 print('NATIVE_COLD_VERIFIED',json.dumps(result),flush=True)
