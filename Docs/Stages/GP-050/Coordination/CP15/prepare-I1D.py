from pathlib import Path
import hashlib
O=Path(__file__).parent
s=(O/'I1-passage-C-gated-128.py').read_text(encoding='utf-8-sig')
def rep(a,b):
 global s
 assert s.count(a)==1,(a[:120],s.count(a));s=s.replace(a,b)
rep("+'-I1-PASSAGE-C';out=","+'-I1-PASSAGE-D';out=")
# Move AP on the intact floor, BEFORE cutting. This directly eliminates
# observed overshoot into the first 40cm aperture. Do not shift either
# pawn with fixture reset after activation.
rep("  trace=[];deadline=time.monotonic()+45","  trace=[];deadline=time.monotonic()+55")
# Conservative pulses on intact ground, larger movement only when far
# away. A slow near-target approach and actual settling feedback prevent
# the prior 155cm overshoot. Preserve actual ordinary control path.
rep("   end=time.monotonic()+min(2.5,max(.65,abs(err)/130.))","   end=time.monotonic()+min(.32,max(.085,abs(err)/650.))")
rep("      brake=min(15,max(2,abs(b['vel']['x'])*.055))","      brake=min(25,max(2,abs(b['vel']['x'])*.12))")
rep("     if abs(b['vel']['x'])<1 and (b['grounded'] or allow_drop):break","     if abs(b['vel']['x'])<1 and (b['grounded'] or allow_drop) and time.monotonic()>until-1.6:break")
a=s.index(" verdict['first_mutation']=commit_one");b=s.index(" # At x≈4",a)
s=s[:a]+''' # Set up both real owners while the slab is intact. AP starts at +115;
 # the intact floor permits ordinary correction without a narrow aperture.
 verdict['ap_aim']=move_to(c,3,5,max_pulses=30)
 ca=at_rest(c);ha=at_rest(h)
 assert abs(ca['pos']['x']-3)<=5 and ca['pos']['z']>110
 # Do not silently use a shifted target if actual pawn collision moved host.
 if abs(ha['pos']['x']+85)>1:
  verdict['host_reposition']=move_to(h,-85,1,max_pulses=30)
 ha=at_rest(h);ca=at_rest(c)
 assert abs(ha['pos']['x']+85)<=1 and abs(ca['pos']['x']-3)<=5
 assert ha['pos']['z']>110 and ca['pos']['z']>110
 verdict['before_first_cut']=dict(host=ha,client=ca)
 verdict['first_mutation']=commit_one(h,1,2,vk=0x75)
 ha=at_rest(h);ca=at_rest(c)
 assert ha['grounded'] and ca['grounded']
 assert abs(ha['pos']['x']+85)<=1 and abs(ca['pos']['x']-3)<=5
 assert ha['pos']['z']>110 and ca['pos']['z']>110
 verdict['after_first_cut']=dict(host=ha,client=ca)
 # AP already on the intact right lip; no need to walk across the first
 # narrow aperture before the second mutation.
'''+s[b:]
# Third mutation at lower floor: same normal key and proof, no reset.
out=O/'I1-passage-D-gated-128.py';compile(s,str(out),'exec');out.write_text(s,encoding='utf-8')
print('I1D prepared',hashlib.sha256(out.read_bytes()).hexdigest())