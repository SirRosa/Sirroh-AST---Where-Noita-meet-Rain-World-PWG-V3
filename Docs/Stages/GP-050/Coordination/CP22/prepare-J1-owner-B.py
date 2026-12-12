from pathlib import Path
import hashlib
O=Path(__file__).parent
a=(O/'J1-owner-A-MP1715-gated-128.py').read_text(encoding='utf-8-sig')
b=(O/'I1-passage-K-MP1714-gated-128.py').read_text(encoding='utf-8-sig')
assert a.count("+'-J1-OWNER-A';out=")==1
a=a.replace("+'-J1-OWNER-A';out=","+'-J1-OWNER-B';out=")
start=a.index(" # Three distinct owner mutations;")
end=a.index(" verdict['tail']=rows",start)
first=b.index(" verdict['ap_aim']=move_to")
last=b.index(" # AP already on the intact right lip",first)
a=a[:start]+''' # Reuse the proven ordinary two-tool seam geometry only to obtain a
 # third actual mutation. This is not a repeated I1 acceptance; no host
 # passage or capsule witness is needed for J1. The AP can proceed to
 # the lower support without wedging a capsule in thick rock.
'''+b[first:last]+''' verdict['second_mutation']=commit_one(c,2,3)
 ca=sample(c)
 if ca and ca['pos']['z']>=80:
  verdict['ap_enter']=move_to(c,-19,7,allow_drop=True)
 else:verdict['ap_enter']={'outcome':'already-descending-after-commit','last':ca}
 verdict['ap_landing']=phase(lambda:a if (a:=stopped(c)) and a['pos']['z']<-450 else None,20,'actual AP lower support')
 verdict['ap_lower_clear']=move_to(c,105,10,max_pulses=20,clear_lower=True)
 lower=at_rest(c)
 assert lower['pos']['z']<-450 and 90<=lower['pos']['x']<=400
 verdict['lowerReady']=lower
 verdict['third_mutation']=commit_one(c,3,4,seq=2)
'''+a[end:]
a=a.replace("Three ordinary real owner F10 inputs","Three ordinary real owner F6/F10 inputs").replace("three ordinary host/AP/host mutations","three ordinary host/AP/AP mutations")
out=O/'J1-owner-B-MP1715-gated-128.py';compile(a,str(out),'exec');out.write_text(a,encoding='utf-8')
print('J1B_NOT_RUN',hashlib.sha256(out.read_bytes()).hexdigest())
