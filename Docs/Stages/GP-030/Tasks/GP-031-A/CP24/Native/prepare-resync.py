from pathlib import Path
import hashlib,json,ast
r=Path(__file__).parent;old=Path('D:/PWGT/A17R01')
def sha(f):return hashlib.sha256(f.read_bytes()).hexdigest()
q=json.loads((r/'candidate-manifest.json').read_text());t=json.loads((r/'transaction.json').read_text())
assert q['sourceIdentity']=='cad498a65877134503364beecae7659ff830dce3' and q['buildExit']==0 and t['state']=='RESTORED_SLOT_RELEASED' and not t['failure']
def rep(s,a,b):
 assert s.count(a)==1,(a,s.count(a));return s.replace(a,b)
s=(old/'scaled-mp.py').read_text()
for a,b in [('A17R01','A23R01'),('CP17','CP23'),('369d84359bb105de2ef81f3d27dce56dfd6df2fc',q['sourceIdentity']),(sha(old/'candidate-manifest.json'),sha(r/'candidate-manifest.json')),("('MP'+str(side))","('ResyncMP'+str(side))"),('CP23-SCALED-','CP23-RESYNC-')]:
 assert a in s,a;s=s.replace(a,b)
s=rep(s," else:args+=['-PWGv3CombatRigSlicedStartup','-PWGv3CombatPrewarmPilot',]"," else:args+=['-PWGv3CombatRigSlicedStartup','-PWGv3CombatPrewarmPilot','-PWGv3J3FaultDeltaPart']")
s=rep(s," if role=='host':args+=['-PWGv3D2Pilot']"," args+=['-PWGv3GP031Metrics','-PWGv3GP031SupportAudit']\n if role=='host':args+=['-PWGv3D2Pilot']")
s=rep(s,"   if serial is None:\n    m=re.search(r'J3_SERVER_TRANSFER[^\\r\\n]*tx='+str(tx)+r' serial=(\\d+) parts=(\\d+)',hl)\n    if m:serial=m[1];parts=int(m[2]);assert parts>0",r"""   if serial is None:
    transfers=[fields(l) for l in rows(h,'J3_SERVER_TRANSFER ') if fields(l).get('tx')==str(tx)]
    if tx==2:transfers=[f for f in transfers if f.get('snapshot')=='1']
    if transfers:
     assert len(transfers)==1
     serial=transfers[0]['serial'];parts=int(transfers[0]['parts']);assert parts>0""")
s=rep(s,"  await_match('host',r'J3_SERVER_TRANSFER[^\\r\\n]*tx='+str(tx)+r' serial=(\\d+) parts=(\\d+)')","  if tx==2:\n   await_match('host',r'J3_SERVER_TRANSFER[^\\r\\n]*tx=2 serial=(\\d+) parts=(\\d+)[^\\r\\n]* snapshot=1')\n  else:await_match('host',r'J3_SERVER_TRANSFER[^\\r\\n]*tx=1 serial=(\\d+) parts=(\\d+)')")
s=rep(s,"  pack=await_match('host',r'GP031_SCALED_FIELD_PACK tx='+str(tx)+r' kind=(\\d+) raw=(\\d+) wire=(\\d+) version=(\\d+)')", "  packs=[l for l in rows(h,'GP031_SCALED_FIELD_PACK ') if fields(l).get('tx')==str(tx)]\n  assert len(packs)==(2 if tx==2 else 1)\n  pack=re.search(r'kind=(\\d+) raw=(\\d+) wire=(\\d+) version=(\\d+)',packs[-1])")
s=rep(s,"unpack[1]==('1' if tx==1 else '0')","unpack[1]=='1'")
s=rep(s,"  log('PACKING_VERIFIED',tx=tx,**packing)",r"""  if tx==2:
   rejected=[fields(l) for l in rows(c,'J3_TEST_PART_REFUSED ')]
   retries=[fields(l) for l in rows(h,'J3_SERVER_RESYNC ')]
   sent=[fields(l) for l in rows(h,'J3_SERVER_TRANSFER ') if fields(l).get('tx')=='2']
   assert len(rejected)==len(retries)==1 and len(sent)==2
   first,replacement=sent
   assert rejected[0]['serial']==retries[0]['serial']==first['serial'] and rejected[0]['tx']==retries[0]['tx']=='2' and rejected[0]['index']=='0'
   assert first['snapshot']=='0' and replacement['snapshot']=='1' and int(replacement['serial'])==int(first['serial'])+1 and replacement['serial']==serial
   for mark,role in [('J3_CUTOVER_PRESENTED ',c),('J3_SERVER_CLIENT_INSTALLED ',h)]:
    accepted=[fields(l) for l in rows(role,mark) if fields(l).get('tx')=='2']
    assert len(accepted)==1 and accepted[0]['serial']==serial
   verdict['controlledResync']={'refused':rejected[0],'retry':retries[0],'sent':sent,'replacementInstalled':True,'nativeNPAlignedFrame':aligned}
   log('CONTROLLED_RESYNC_PASS',**verdict['controlledResync'])
  log('PACKING_VERIFIED',tx=tx,**packing)""")
s=s.replace('CP23_SCALED_MP_GAMEPLAY_PASS_SCOPED','CP23_CONTROLLED_RESYNC_PASS_SCOPED')
ast.parse(s);(r/'resync-mp.py').write_text(s)
w=(old/'runtime-transaction.py').read_text()
for a,b in [('A17R01','A23R01'),('CP17','CP23'),('369d84359bb105de2ef81f3d27dce56dfd6df2fc',q['sourceIdentity']),(sha(old/'candidate-manifest.json'),sha(r/'candidate-manifest.json')),(sha(old/'transaction.json'),sha(r/'transaction.json')),(sha(old/'scaled-mp.py'),sha(r/'resync-mp.py')),(sha(old/'manifest.json'),sha(r/'manifest.json')),('"MP"+str(side)','"ResyncMP"+str(side)'),('scaled-mp.py','resync-mp.py'),('CP23-SCALED-','CP23-RESYNC-'),('CP23_SCALED_MP_GAMEPLAY_PASS_SCOPED','CP23_CONTROLLED_RESYNC_PASS_SCOPED')]:
 assert a in w,a;w=w.replace(a,b)
ast.parse(w);(r/'resync-runtime-transaction.py').write_text(w)
print('RESYNC_READY',sha(r/'resync-mp.py'),sha(r/'resync-runtime-transaction.py'))
