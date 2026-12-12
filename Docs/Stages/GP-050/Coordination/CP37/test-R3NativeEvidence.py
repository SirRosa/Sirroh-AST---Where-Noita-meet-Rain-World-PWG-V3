"""Pure verifier unit tests. No actual R3 runtime result is manufactured.
Historical I1K and dormant CP31 are negative provenance fixtures.
The small constructed samples below are in-memory unit data only.
"""
import copy,datetime as dt,io,json,runpy,tempfile
from pathlib import Path
import R3NativeEvidence as E
from R3MixedWalOracle import InvalidEvidence
O=Path(__file__).parent
OLD=O/"20261211-GP050-D1-128-0e157e4a270e-I1-PASSAGE-K"
DORMANT=O/"20261211-GP050-D1-128-8c70efd6445b-R3-PAIR-A"
checks=[]
def yes(v,name):
    assert v,name;checks.append(name)
def deny(fn,name,reason=None):
    try:fn()
    except (InvalidEvidence,AssertionError) as err:
        if reason is not None:assert reason in str(err),(name,str(err))
        checks.append(name)
    else:raise AssertionError("incorrectly accepted "+name)
for p in (OLD,DORMANT):
    j=E.read_json(p/"runtime-result.json")
    deny(lambda:E.audit(p,None,j["commit"],j["build"]["dllSHA256"]),
         "historical/dormant status rejected "+p.name,"no completed full R3 runtime")
yes(callable(E.proof_helper("I1-native-identity.py")["bind"]) and callable(E.proof_helper("I1-capsule-section-proof.py")["proof"]),"exact pinned proof helpers")
log=(OLD/"host-UE.log").read_text(encoding="utf-8-sig")
when,fields,line=E.one(log,"GP020D32_COMMON",frame=5497,native_frame=8935,players=2)
yes(when.tzinfo==E.UTC and fields["frame"]=="5497","actual log UTC/frame parser")
deny(lambda:E.one(log+"\n"+line,"GP020D32_COMMON",frame=5497,native_frame=8935,players=2),"duplicate exact native frame marker","missing/duplicate")
# Constructed helper data only, deliberately not a full native trial.
after=dt.datetime(2026,1,1,tzinfo=E.UTC);before=after+dt.timedelta(seconds=10)
run="UNIT-NOT-RUNTIME";session="a"*32;world="b"*32;commit="c"*40;build="d"*64
binding={"host":{"native":11,"epoch":2,"ready":0},"client":{"native":12,"epoch":2,"ready":0}}
def state(role,i=1,z=126.,vz=0.,x=-19.,grounded=True):
    own=binding[role]["native"];t=(after+dt.timedelta(seconds=i)).isoformat()
    def root(n):
        return dict(player_id=n,role=3 if role=="host" else 2 if n==own else 1,
                    x=x,y=0.,z=z,vx=0.,vz=vz,mover_cached_sync=dict(seed_epoch=2,seed_world_frame=i),
                    mover_last_tick_frame=100+i)
    return dict(version=1,pid=11 if role=="host" else 12,run_id=run,role=role,nonce=("1" if role=="host" else "2")*32,
                map="/unit",commit=commit,build_id=build,scenario="GP010A_Control",seed=847,
                pawn_epoch=2,ready_epoch=0,player_id=("3" if role=="host" else "4")*32,
                pawn_id=role+":2",phase="gameplay",possessed=True,input_enabled=True,seq=i,utc=t,
                state=dict(session_id=session,world_id=world,fixture_ready=True,persistence_enabled=False,
                           net_role="ROLE_Authority" if role=="host" else "ROLE_AutonomousProxy",
                           capsule_radius_cm=30,capsule_half_height_cm=86,position_cm=dict(x=x,y=0.,z=z),
                           velocity_cm_s=dict(x=0.,y=0.,z=vz),grounded=grounded,
                           dynamic2d=dict(active=True,authority=role=="host",sequence=i,np_observation_utc=t,
                                          actual_roots=[root(11),root(12)],objects=[dict(pawn=True,player_id=n,world_epoch=2,world_frame=i) for n in (11,12)])))
ready={r:state(r) for r in binding}
roles={r:dict(pid=ready[r]["pid"]) for r in binding}
expected=E.scope(ready,roles,run,commit,build,session,world)
def check(s,role="host"):return E.checked_state(s,role,expected,binding,session,world,after,before)
yes(check(ready["host"])[0]>after and check(ready["client"],"client")[0]>after,"valid unit samples")
for field,value,reason in (
    ("run_id","OLD","bridge scope changed"),("pid",99,"bridge scope changed"),("nonce","0"*32,"bridge scope changed"),
    ("commit","0"*40,"bridge scope changed"),("build_id","0"*64,"bridge scope changed"),
    ("pawn_epoch",3,"bridge scope changed"),("possessed",False,"bridge possession not live"),
    ("phase","teardown","bridge possession not live")):
    s=copy.deepcopy(ready["host"]);s[field]=value
    deny(lambda:check(s),"stale/mismatched "+field,reason)
for field,value,reason in (
    ("session_id","e"*32,"bridge session changed"),("world_id","e"*32,"bridge session changed"),
    ("net_role","ROLE_AutonomousProxy","native role/activation"),("persistence_enabled",True,"bridge session changed"),
    ("capsule_radius_cm",40,"actual capsule")):
    s=copy.deepcopy(ready["host"]);s["state"][field]=value
    deny(lambda:check(s),"wrong "+field,reason)
for name,mutate,reason in (
    ("historical NP seed",lambda s:s["state"]["dynamic2d"]["actual_roots"][0]["mover_cached_sync"].update(seed_epoch=1),"historical/non-native NP seed"),
    ("historical solver",lambda s:s["state"]["dynamic2d"]["objects"][0].update(world_epoch=1),"actual solver domain"),
    ("missing member",lambda s:s["state"]["dynamic2d"]["actual_roots"].pop(),"native roster changed"),
    ("inactive",lambda s:s["state"]["dynamic2d"].update(active=False),"native role/activation"),
    ("wrong root",lambda s:s["state"]["dynamic2d"]["actual_roots"][0].update(x=400),"own root/actor mismatch"),
    ("off plane",lambda s:s["state"]["position_cm"].update(y=9),"nonfinite/off-plane pose"),
    ("stale observation",lambda s:s["state"]["dynamic2d"].update(np_observation_utc=(after-dt.timedelta(seconds=5)).isoformat()),"bridge sample outside live pre-mutation interval")):
    s=copy.deepcopy(ready["host"]);mutate(s)
    deny(lambda:check(s),name,reason)
deny(lambda:check(state("host",10)),"post-mutation sample","bridge sample outside live pre-mutation interval")
deny(lambda:check(state("host",0)),"pre-grant sample","bridge sample outside live pre-mutation interval")
rows=[state("host",1),state("host",2,z=-30.,vz=-20.,grounded=False),state("host",3,z=-480.)]
def raw(rows):return "\n".join(json.dumps(s) for s in rows).encode()
def tr(rows):return E.trace(raw(rows),"host",expected,binding,session,world,after,before)
yes(len(tr(rows))==3,"monotonic trace unit fixture")
deny(lambda:tr([rows[0],rows[0],rows[2]]),"duplicate trace","trace duplicate/reordered frame")
deny(lambda:tr([rows[1],rows[0],rows[2]]),"reordered trace","trace duplicate/reordered frame")
stream=io.StringIO();last=E.collect(stream,rows[0],"host",expected,binding,session,world,after,before,None)
same=E.collect(stream,rows[0],"host",expected,binding,session,world,after,before,last)
yes(last==same and len(stream.getvalue().splitlines())==1,"observer ignores duplicate poll")
E.collect(stream,rows[1],"host",expected,binding,session,world,after,before,last)
yes(len(stream.getvalue().splitlines())==2,"observer appends fresh state")
# Scope discrimination, not gameplay proof. Old traces never enter this new scope.
old_ready=E.read_json(OLD/"host-ready.json")["state"]
deny(lambda:check(old_ready),"actual historical ready sample rejected","bridge scope changed")
print("CP37_NATIVE_EVIDENCE_UNIT_PASS",len(checks),json.dumps(checks))
print("CP37_FULL_NATIVE_POSITIVE_NOT_RUN; no constructed runtime result")
(O/"CP37-native-unit-result.json").write_text(json.dumps(dict(checks=checks,count=len(checks),fullRuntime="NOT_RUN",fixture="in-memory helper-only; actual historical/dormant rejection"),indent=2))
