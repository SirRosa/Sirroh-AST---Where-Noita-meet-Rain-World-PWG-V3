"""Extract one observed native jump+climb for the existing G4 route probe.
Read-only evidence tool: no engine launch, no save or terrain mutation.
An accepted extraction is not itself a full cave route.
"""
import argparse,json,re
from pathlib import Path
p=argparse.ArgumentParser(description=__doc__)
p.add_argument("log",type=Path)
p.add_argument("--field",required=True)
p.add_argument("--seed",type=int,required=True)
a=p.parse_args()
lines=a.log.read_text(encoding="utf-8-sig",errors="replace").splitlines()
def reject(msg):
 print(json.dumps({"candidate":False,"reason":msg}))
 raise SystemExit(4)
def find(pattern,start=0,end=None):
 rx=re.compile(pattern)
 return [(i,m) for i in range(start,len(lines) if end is None else end)
            for m in [rx.search(lines[i])] if m]
def one(pattern,reason,start=0,end=None):
 result=find(pattern,start,end)
 if len(result)!=1:reject(reason)
 return result[0]
if not re.fullmatch(r"[a-f\d]{16}",a.field):reject("invalid field pin")
i,w=one(r"GP060_GUIDED_WORLD seed=(\d+) built=1 field=([a-f\d]+) .*published=1 owners=(\d+) runs=(\d+)", "no unique active world")
if int(w[1])!=a.seed or w[2]!=a.field:reject("wrong generated world")
txs=find(r"J2_VIEWPORT_OBSERVED result=1 .*\btx=(\d+)",i)
if not txs or {m[1] for _,m in txs}!={"1"}:reject("not a single immutable terrain transaction")
if find(r"\b(?:GP020D32_DENY|GP060_BASIN_LOCAL_FRAME_DENIED|GP040_CATCH_ABORT)\b",i):reject("engine denied the actual action")
k,positive=one(r"GP060_UNEVEN_ROOT_PREFLIGHT player=(\d+) sequence=(\d+) valid=1","authored pull-up not accepted",i)
player,native=positive[1],int(positive[2])
def tok(n):return re.escape(str(n))
k2,foot=one(r"GP060_UNEVEN_CLIMB_GRAPH player="+tok(player)+r" sequence="+tok(native)+r" valid=1 foot=(\d+) deps=[1-9]\d*\b","no independent exact footing",k)
k3,done=one(r"GP040_HANG_COMPLETE player="+tok(player)+r" sequence="+tok(native)+r" tick=(\d+) x=([-\d.]+) z=([-\d.]+) support="+tok(foot[1])+r"\b","no live completion on expected footing",k2)
j,hold=one(r"GP040_HANG_REQUEST player="+tok(player)+r" tick=\d+ previous=(\d+) x=([-\d.]+) z=([-\d.]+)","no matching held predecessor",i,k)
prior=hold[1]
if int(prior)>=native:reject("invalid action order")
g,graph=one(r"GP040_APPROACH_GRAPH role=authority player="+tok(player)+r" tick=\d+ sequence="+tok(prior)+r" asset=(9[45]) valid=1 deps=[1-9]\d*\b","no accepted airborne approach for this grip",i,j)
q,anchor=one(r"GP040_CATCH_INGRESS player="+tok(player)+r" sequence="+tok(prior)+r" tick=\d+ .* x=([-\d.]+) z=([-\d.]+)","no exact handhold",i,g)
_,input_frame=one(r"GP040_AST_AUTH_INPUT player="+tok(player)+r" .* native=(\d+) tick=\d+ air=1 local=1","no local original AST input frame",max(i,q-12),q)
f=int(input_frame[1])
rows={}
for _,m in find(r"GP020D32_COMMIT player_id="+tok(player)+r" role=3 native_frame=(\d+) .*resim=0 x=([-\d.]+) y=([-\d.]+) z=([-\d.]+) vx=([-\d.]+) vz=([-\d.]+)",i,j):
 n=int(m[1])
 if n in rows:reject("ambiguous native frame")
 rows[n]=tuple(float(x) for x in m.groups()[1:])
if f not in rows:reject("native approach commit missing")
t=next((x for x in range(f-1,max(0,f-80),-1)
        if x in rows and x+1 in rows and abs(rows[x][4])<2.5 and rows[x+1][4]>250),None)
if t is None or any(x not in rows for x in range(t,f+1)):reject("native takeoff trace missing or incomplete")
trace=[rows[x] for x in range(t,f+1)]
if any(abs(row[1])>.05 for row in trace):reject("unexpected out-of-plane motion")
print(json.dumps({"candidate":True,"seed":int(w[1]),"field":w[2],"owners":int(w[3]),"runs":int(w[4]),
 "player":int(player),"approach_asset":int(graph[1]),"approach_sequence":int(prior),"climb_sequence":native,
 "takeoff_native_frame":t,"approach_native_frame":f,"grip_xz":[float(anchor[1]),float(anchor[2])],
 "held_xz":[float(hold[2]),float(hold[3])],"actual_landing_xz":[float(done[2]),float(done[3])],
 "foot":int(foot[1]),"trace":[[r[0],r[2]] for r in trace]},separators=(",",":")))
