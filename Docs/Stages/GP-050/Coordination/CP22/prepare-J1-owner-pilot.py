from pathlib import Path
import hashlib
O=Path(__file__).parent
s=(O/'I1-passage-K-MP1714-gated-128.py').read_text(encoding='utf-8-sig')
def rep(a,b):
 global s
 assert s.count(a)==1,(a[:120],s.count(a));s=s.replace(a,b)
rep('"""I1 actual 128/10 showcase seam passage, ordinary host/AP F10, controlled partial resubscription, both descend through same aperture and another mutation. No transform or action injection."""','"""J1 real host publication + canonical tail with detached staging. Three ordinary real owner F10 inputs; no new membership, no repeated passage, no injected pose."""')
rep("'mp1714-release-gate.py'","'mp1715-release-gate.py'")
rep("'MP-1714-release.json'","'MP-1715-release.json'")
rep("+'-I1-PASSAGE-K';out=","+'-J1-OWNER-A';out=")
rep("args+=['-PWGv3D2Pilot','-PWGv3GP031F5Root='+str(wal)]","args+=['-PWGv3D2Pilot','-PWGv3GP031F5Root='+str(wal),'-PWGv3GP050J1CatchupPilot']")
# Keep actual movement routine, discard I1-specific geometry/descent.
start=s.index(" # New transfer/subscription implementation, actual controlled fault.")
move=s.index(" # One actual movement path;",start)
end=s.index(" def descent(",move)
movement=s[move:end].replace("and (not verdict.get('first_mutation') or (a['grounded'] and a['pos']['z']<-450 and -60<a['pos']['x']<150))","and a['grounded']")
finish=s.index("\nexcept Exception as e:",end)
s=s[:start]+movement+''' # Actual publication and canonical bytes precede the ordinary owner inputs.
 capture=phase(lambda:next(iter(rows(h,'GP050_J1_CAPTURE ')),None),10,'native J1 capture')
 baseBytes=phase(lambda:next(iter(rows(h,'GP050_J1_BASE_BYTES ')),None),10,'canonical base')
 assert fields(capture)['base']=='1' and fields(baseBytes)['tx']=='1'
 verdict['capture']=capture;verdict['baseBytes']=baseBytes
 # Three distinct owner mutations; all ordinary controls, no controlled
 # packet loss, no passage test, no reset after activation.
 verdict['host_position']=move_to(h,-220,15,max_pulses=30)
 verdict['first_mutation']=commit_one(h,1,2)
 verdict['client_position']=move_to(c,260,15,max_pulses=30)
 verdict['second_mutation']=commit_one(c,2,3)
 verdict['host_second_position']=move_to(h,-410,15,max_pulses=30)
 verdict['third_mutation']=commit_one(h,3,4,seq=2)
 verdict['tail']=rows(h,'GP050_J1_TAIL ')
 assert [int(fields(r)['tx']) for r in verdict['tail']]==[2,3,4]
 assert [int(fields(r)['count']) for r in verdict['tail']]==[1,2,3]
 verdict['stage']=phase(lambda:next(iter(rows(h,'GP050_J1_STAGE_PASS ')),None),20,'detached staging exact final head')
 v=fields(verdict['stage'])
 assert v['head']=='4' and v['tail']=='3' and v['released']=='1' and int(v['charged'])<=32*1024*1024
 assert not rows(h,'GP050_J1_PILOT_FAIL ')
 assert len(rows(h,'GP050_D5_SUCCESS '))==3
 assert not rows(h,'J3_SERVER_REMOVAL ')
 assert len({verdict[k]['alignment']['digest'] for k in ('first_mutation','second_mutation','third_mutation')})==3
 status='J1_OWNER_TAIL_RUNTIME_SCOPED'
'''+s[finish:]
s=s.replace("I1_RUNTIME_PASSAGE_SCOPED","J1_OWNER_TAIL_RUNTIME_SCOPED")
rep("Real host/AP ordinary F10 on existing Showcase upper strip, controlled partial resync, same aperture actual sampled downward crossing and lower-floor next Tx. No injected pose.","Actual owner capture at Tx1, three ordinary host/AP/host mutations, exact canonical tail and detached staging. Existing active pair, not native late join or client installation.")
# Fail fast on scoped pilot failure, not on unrelated historical events.
rep("or 'GP031_SHOWCASE_ASSET_MISSING' in l)","or 'GP031_SHOWCASE_ASSET_MISSING' in l or 'GP050_J1_PILOT_FAIL ' in l)")
out=O/'J1-owner-A-MP1715-gated-128.py';compile(s,str(out),'exec');out.write_text(s,encoding='utf-8')
print('J1_RUNNER',hashlib.sha256(out.read_bytes()).hexdigest())
