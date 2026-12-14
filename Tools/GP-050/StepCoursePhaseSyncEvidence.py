"""Read actual CP210 publication/correction identity. Never infer posture PASS."""
import argparse,collections,math,json
from pathlib import Path
from StepCourseSprintEvidence import read_bound,fields

def key(r):
    return tuple(int(r[k]) for k in ("player","epoch","serial"))

def verify(p,a):
    if key(p)!=key(a) or int(p["serial"])<=0 or p["asset"]!=a["asset"] or p["mirror"]!=a["mirror"]:
        return False
    old,new,actual,length,localrate,dt,age,x,vx=map(float,(a[k] for k in ("old","new","actual","length","rate","dt","age","x","vx")))
    t,rate,sx,sv=map(float,(p[k] for k in ("time","rate","x","vx")))
    if not all(map(math.isfinite,(old,new,actual,length,localrate,dt,age,x,vx,t,rate,sx,sv))):
        return False
    if not (length>=.15 and 0<=old<=length and 0<=t<=length and .25<=rate<=3 and .25<=localrate<=3 and 0<dt<=.100001 and -.050001<=age<=.450001 and abs(sv)>=44.9999 and vx*sv>0 and abs(vx-sv)<=max(20,abs(sv)*.15)+.0002):
        return False
    travel=(x-sx)/sv
    if abs(travel)>.25001 or not -.06001<=age-travel<=.40001:return False
    target=t+travel*rate;err=target-old
    if not .03999<=target<=length-.03999 or not .01799<=abs(err)<=.40001:return False
    limit=min(.018,dt*localrate*.3)
    predicted=old+max(-limit,min(limit,err))
    return abs(predicted-new)<=.00002 and abs(actual-new)<=.00001 and .03999<=new<=length-.03999

def associate(logs):
    pubs=collections.defaultdict(list);apps=[];seen=set();reject=collections.Counter()
    for side,ls in logs.items():
        for l in ls:
            if "Command Line:" in l:continue
            if "GP050_PHASE_PUBLISH player=" in l:
                r=fields(l,"GP050_PHASE_PUBLISH ")
                if side!="host":reject["wrong_publisher"]+=1;continue
                pubs[key(r)].append(r)
            elif "GP050_PHASE_APPLIED player=" in l:
                r=fields(l,"GP050_PHASE_APPLIED ")
                if side!="client":reject["wrong_consumer"]+=1;continue
                apps.append(r)
    accepted=[]
    for a in apps:
        k=key(a);identity=(k[0],int(a["render"]))
        if identity in seen:reject["duplicate_render"]+=1;continue
        seen.add(identity)
        pp=pubs[k]
        if len(pp)!=1:reject["missing_or_ambiguous_publication"]+=1;continue
        if not verify(pp[0],a):reject["invalid_correction"]+=1;continue
        accepted.append(a)
    return dict(published=sum(map(len,pubs.values())),applied=len(apps),verified=len(accepted),
                rejected=dict(reject),maxDelta=max((abs(float(a["new"])-float(a["old"])) for a in accepted),default=None),
                distinctSamples=len({key(a) for a in accepted}),
                status="OBSERVATION_ONLY" if accepted and not reject else "NO_VALID_PHASE_ACCEPTANCE",
                limits="Immediate native setter readback only; subsequent animation evaluation and posture require independent evidence.")

def selftest():
    p=dict(player="256",epoch="3",serial="7",asset="/Game/A",mirror="0",time=".5",rate="1",x="110",vx="100")
    a=dict(player="256",epoch="3",serial="7",asset="/Game/A",mirror="0",render="20",old=".3",new=".312",actual=".312",length="1",rate="1",dt=".04",age=".05",x="100",vx="100")
    assert verify(p,a)
    for k,v in (("serial","8"),("epoch","4"),("mirror","1"),("asset","/Game/B"),("age","1"),("actual",".4"),("new",".33"),("vx","-100"),("old","nan")):
        assert not verify(p,dict(a,**{k:v})),k
    line=lambda tag,r:tag+" "+" ".join(f"{k}={v}" for k,v in r.items())
    pub=line("GP050_PHASE_PUBLISH",p);app=line("GP050_PHASE_APPLIED",a)
    assert associate({"host":[pub],"client":[app]})["verified"]==1
    assert associate({"host":[pub,pub],"client":[app]})["verified"]==0
    assert associate({"host":[],"client":[app]})["verified"]==0
    assert associate({"host":[pub],"client":[app,app]})["rejected"]=={"duplicate_render":1}
    print("GP050_PHASE_EVIDENCE 14/14")
if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__);p.add_argument("roles",nargs="*");p.add_argument("--self-test",action="store_true");a=p.parse_args()
    if a.self_test:selftest()
    for root in a.roles:
        q=json.loads((Path(root)/"result.json").read_bytes())
        if not q["status"].startswith("OBSERVATION_ONLY") or not q["protectedUnchanged"] or not q["buildUnchanged"]:raise ValueError("unbound observation")
        logs,identity=read_bound(root);print(json.dumps(dict(run=identity[0],source=identity[1],side=identity[2],**associate(logs)),indent=2,allow_nan=False))
