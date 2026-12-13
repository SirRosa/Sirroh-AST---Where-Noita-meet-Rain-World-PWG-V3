"""Read-only post-run analysis of actual GP050 SP log. No gameplay or PASS inference."""
import argparse, hashlib, json, math, re, statistics
from pathlib import Path
POSE=re.compile(r"GP050_STEP_RENDER_FRAME frame=(\d+) stance=(\w+) error=([-\d.]+) pelvis=X=([-\d.]+) Y=([-\d.]+) Z=([-\d.]+) actor=X=([-\d.]+) Y=([-\d.]+) Z=([-\d.]+)")
CONTACT=re.compile(r"GP050_STEP_RENDER_CONTACT frame=(\d+) bone=(\w+) point=X=([-\d.]+) Y=([-\d.]+) Z=([-\d.]+) hit=(\d)")
PHYSICS=re.compile(r"GP020D32_COMMIT .*?native_frame=(\d+) .*? x=([-\d.]+) y=([-\d.]+) z=([-\d.]+) vx=([-\d.]+) vz=([-\d.]+)")
PHASE=re.compile(r"GP050_STEP_AUTO_PHASE phase=(\d+) x=([-\d.]+) frame=(\d+)")
BLEND=re.compile(r"GP050_STEP_BLEND render=")
NATIVE_CONTACT=re.compile(r"GP050_STEP_NATIVE_CONTACT frame=(\d+) bone=(\w+) hit=(\d) key=(\d+) expected=(\d+) x=([-\d.]+) floor=([-\d.]+) ref_z=([-\d.]+) gap=([-\d.]+)")
PLATEAUS=[(-1040,-880,10),(-760,-600,20),(-300,-140,30),(20,180,40)]
DENSE=[(600+40*i,640+40*i,h) for i,h in enumerate((10,20,30,40,30,20,10,20,30,20,10))]
def summary(values):
    if not values: return dict(n=0)
    v=sorted(values)
    return dict(n=len(v),min=round(v[0],4),median=round(statistics.median(v),4),p95=round(v[math.ceil(.95*len(v))-1],4),max=round(v[-1],4))
def analyze(root):
    root=Path(root)
    raw=(root/"UE.log").read_bytes()
    receipt=json.loads((root/"result.json").read_bytes())
    attempt=json.loads((root/"attempt.json").read_bytes())
    if receipt["logSHA256"]!=hashlib.sha256(raw).hexdigest(): raise RuntimeError("final log digest mismatch")
    s=raw.decode("utf-8-sig",errors="replace")
    phase=0; poses={}; contacts={}; nativeContacts={}; physical={}; segments={}; blend=[]; phaseStarts=[]; legBindings=[]; projections=[]; finalDeltas=[]; preplants=[]; driveIntent=[]; floorTargets=[]; floorGuards=[]
    for l in s.splitlines():
        if "Command Line:" in l: continue
        if m:=PHASE.search(l):
            phase=int(m[1]);phaseStarts.append(dict(phase=phase,x=float(m[2]),frame=int(m[3])))
        if m:=PHYSICS.search(l):
            row=(int(m[1]),*map(float,m.groups()[1:]))
            physical[row[0]]=row[1:];segments.setdefault(phase,[]).append((*row[1:],row[0]))
        if m:=POSE.search(l):
            poses[int(m[1])]=(phase,m[2],float(m[3]),tuple(map(float,m.groups()[3:6])),tuple(map(float,m.groups()[6:9])))
        if m:=CONTACT.search(l):
            contacts[(int(m[1]),m[2])]=(tuple(map(float,m.groups()[2:5])),int(m[6]))
        if m:=NATIVE_CONTACT.search(l):
            nativeContacts[(int(m[1]),m[2])]=dict(hit=int(m[3]),key=int(m[4]),expected=int(m[5]),gap=float(m[9]))
        if 'GP050_STEP_LEG_BIND frame=' in l:
            legBindings.append(dict(re.findall(r'(\w+)=([-\d.]+)',l)))
        if 'GP050_STEP_CONTACT_PROJECT render=' in l:
            d=dict(re.findall(r"([a-z_]+)=([-\d.]+)",l))
            keys=("render","native","side","ok","reach","fresh","budget","before","after","travel","anchor_x","anchor_z")
            if all(k in d for k in keys):projections.append({k:float(d[k]) for k in keys})
        if 'GP050_STEP_FLOOR_TARGET frame=' in l:
            d=dict(re.findall(r"([a-z_]+)=([-\d.]+)",l))
            keys=("frame","side","lower","key","floor","clearance","reach","candidate_error")
            if all(k in d for k in keys):
                v={k:float(d[k]) for k in keys}
                v.update({k:float(d[k]) for k in ("locked","lock_id","lock_key","pelvis_shift") if k in d})
                floorTargets.append(v)
        if 'GP050_STEP_FLOOR_GUARD render=' in l:
            d=dict(re.findall(r"([a-z_]+)=([-\d.]+)",l))
            keys=("render","native","side","plant","ankle_gap","ball_gap","lift","solved")
            if all(k in d for k in keys):
                v={k:float(d[k]) for k in keys}
                if 'ahead' in d:v['ahead']=float(d['ahead'])
                floorGuards.append(v)
        if 'GP050_STEP_PREPLANT render=' in l:
            d=dict(re.findall(r"([a-z_]+)=([-\d.]+)",l))
            keys=("render","native","side","ok","reach","budget","before","after","travel")
            if all(k in d for k in keys):preplants.append({k:float(d[k]) for k in keys})
        if 'GP050_STEP_DRIVE_INTENT native=' in l:
            d=dict(re.findall(r"([a-z_]+)=([-\d.]+)",l))
            keys=("native","active","proposed","target","direction","raw_x","input_type","support")
            if all(k in d for k in keys):driveIntent.append({k:float(d[k]) for k in keys})
        if 'GP050_STEP_FINAL_DELTA render=' in l:
            d=dict(re.findall(r"([a-z_]+)=([-\d.]+)",l))
            keys=("render","native","active","max_deg","max_cm","left_cm","right_cm","dt")
            if all(k in d for k in keys):finalDeltas.append({k:float(d[k]) for k in keys})
        if BLEND.search(l):
            d=dict(re.findall(r"([a-z_]+)=([-\d.]+)",l))
            required=("dt","base_delta_deg","output_delta_deg","output_delta_cm","correction_delta_deg","correction_delta_cm")
            if all(k in d for k in required):blend.append({k:float(d[k]) for k in required})
    def cover(rows,plateau):
        a,b,h=plateau
        center=(a+b)*.5
        inside=[r for r in rows if abs(r[0]-center)<=10]
        # Native capsule half-height 86 cm. Dense contour is too narrow
        # for isolated capsule-center plateau-height acceptance.
        return dict(x=[a,b],height=h,centerSamples=len(inside),
                    bottomAtCenter=summary([r[2]-86 for r in inside]),
                    centerHeightWithin2=sum(abs(r[2]-86-(30+h))<=2 for r in inside))
    route={}
    for ph,rows in segments.items():
        if ph not in (3,5,7,9):continue
        adjacent=[(a,b) for a,b in zip(rows,rows[1:]) if b[5]==a[5]+1]
        deltaV=[abs(b[3]-a[3]) for a,b in adjacent]
        deltaZ=[abs(b[2]-a[2]) for a,b in adjacent]
        route[str(ph)]=dict(samples=len(rows),xRange=[min(r[0] for r in rows),max(r[0] for r in rows)],
          adjacentNativePairs=len(adjacent),deltaVx=summary(deltaV),deltaZ=summary(deltaZ),
          velocityJoltsOver16=sum(v>16 for v in deltaV),verticalJoltsOver4_5=sum(v>4.5 for v in deltaZ),
          peakAbsVx=max(abs(r[3]) for r in rows),peakAbsVz=max(abs(r[4]) for r in rows),
          plateaus=[cover(rows,p) for p in PLATEAUS],dense=[cover(rows,p) for p in DENSE])
    pelvis=[];stanceDrift=[];last=None
    for f,p in sorted(poses.items()):
        ph,foot,err,pelvisPos,actor=p
        if last and f==last[0]+1:
            _,old=last
            rel=tuple(a-b for a,b in zip(pelvisPos,actor))
            oldrel=tuple(a-b for a,b in zip(old[3],old[4]))
            pelvis.append(math.dist(rel,oldrel))
            if foot==old[1] and (f,foot) in contacts and (f-1,foot) in contacts:
                stanceDrift.append(math.dist(contacts[(f,foot)][0],contacts[(f-1,foot)][0]))
        last=(f,p)
    failures=[b for b in blend if b["correction_delta_cm"]>90*min(max(b["dt"],0),1/30)+.02 or b["correction_delta_deg"]>720*min(max(b["dt"],0),1/30)+.05]
    stance=[v for v in nativeContacts.values() if v['expected']]
    stanceHit=[v for v in stance if v['hit']]
    nativeWitness=dict(samples=len(nativeContacts),hits=sum(v['hit'] for v in nativeContacts.values()),
        stanceSamples=len(stance),stanceHits=len(stanceHit),stanceSameSurface=sum(v['key']==v['expected'] for v in stanceHit),
        stanceReferenceBoneGap=summary([v['gap'] for v in stanceHit]),
        stanceReferenceBoneAbsGap=summary([abs(v['gap']) for v in stanceHit]))
    validProjections=[v for v in projections if v['ok']==1]
    sameAnchor=[(a,b) for a,b in zip(projections,projections[1:]) if b['render']==a['render']+1 and a['ok']==b['ok']==1 and a['side']==b['side'] and abs(a['anchor_x']-b['anchor_x'])<.01 and abs(a['anchor_z']-b['anchor_z'])<.01]
    projectWitness=dict(samples=len(projections),ok=len(validProjections),reachLimited=sum(v['reach']==1 for v in validProjections),
        before=summary([v['before'] for v in validProjections]),after=summary([v['after'] for v in validProjections]),
        travel=summary([v['travel'] for v in validProjections]),
        sameAnchorTravel=summary([b['travel'] for a,b in sameAnchor]),
        travelOverBudget=sum(v['travel']>v['budget']+.21 for v in validProjections),
        reachFreeOverBudget=sum(v['reach']==0 and v['travel']>v['budget']+.21 for v in validProjections))
    transfers=[b for a,b in zip(projections,projections[1:]) if b['render']==a['render']+1 and a['side']!=b['side'] and b['ok']==1]
    entries=[b for i,b in enumerate(projections) if (i==0 or b['render']>projections[i-1]['render']+1) and b['ok']==1]
    projectWitness.update(transferCount=len(transfers),transferError=summary([v['after'] for v in transfers]),
        entryCount=len(entries),entryError=summary([v['after'] for v in entries]))
    validPreplants=[v for v in preplants if v['ok']==1]
    preplantWitness=dict(samples=len(preplants),ok=len(validPreplants),reachLimited=sum(v['reach']==1 for v in validPreplants),
        before=summary([v['before'] for v in validPreplants]),after=summary([v['after'] for v in validPreplants]),
        travelOverBudget=sum(v['travel']>v['budget']+.21 for v in validPreplants))
    stalledIntent=[v for v in driveIntent if v['active']==1 and abs(v['raw_x'])>.9 and abs(v['target'])<1 and v['support']>0]
    intentWitness=dict(samples=len(driveIntent),fullInputLowTarget=len(stalledIntent),first=stalledIntent[:3],last=stalledIntent[-3:])
    floorWitness=dict(samples=len(floorTargets),frames=len({v['frame'] for v in floorTargets}),
        reachLimited=sum(v['reach']==1 for v in floorTargets),candidateError=summary([v['candidate_error'] for v in floorTargets]),
        lowerClearance=summary([v['clearance'] for v in floorTargets if v['lower']==1]),
        renderedLowerProxyGap=summary([nativeContacts[(int(v['frame']),'foot_l' if v['side']==0 else 'foot_r')]['gap']
            for v in floorTargets if v['lower']==1 and (int(v['frame']),'foot_l' if v['side']==0 else 'foot_r') in nativeContacts]))
    locked=[v for v in floorTargets if v.get('locked')==1]
    def foot_key(v):return (int(v['frame']),'foot_l' if v['side']==0 else 'foot_r')
    lockHits=[(v,nativeContacts[foot_key(v)]) for v in locked if foot_key(v) in nativeContacts and nativeContacts[foot_key(v)]['hit']]
    lockPairs=[(a,b) for a,b in zip(locked,locked[1:]) if b['frame']==a['frame']+1 and a['side']==b['side'] and a['lock_id']==b['lock_id'] and a['lock_key']==b['lock_key'] and foot_key(a) in contacts and foot_key(b) in contacts]
    floorWitness.update(lockedFrames=len(locked),lockIds=len({v['lock_id'] for v in locked}),
        lockSameSurface=sum(c['key']==int(v['lock_key']) for v,c in lockHits),
        lockHits=len(lockHits),lockAbsGap=summary([abs(c['gap']) for v,c in lockHits]),
        lockAdjacentDrift=summary([math.dist(contacts[foot_key(a)][0],contacts[foot_key(b)][0]) for a,b in lockPairs]),
        lockAdjacentHorizontal=summary([abs(contacts[foot_key(a)][0][0]-contacts[foot_key(b)][0][0]) for a,b in lockPairs]),
        pelvisShift=summary([abs(v['pelvis_shift']) for v in floorTargets if 'pelvis_shift' in v]))
    proxyPenetration={}
    for name,prefix in [('ankle','foot_'),('ball','ball_')]:
        rows=[v for (f,b),v in nativeContacts.items() if b.startswith(prefix) and v['hit']]
        proxyPenetration[name]=dict(samples=len(rows),below2=sum(v['gap']<-2 for v in rows),
            below5=sum(v['gap']<-5 for v in rows),depth=summary([max(0.,-v['gap']) for v in rows]))
    floorWitness.update(proxyPenetration=proxyPenetration,guardSamples=len(floorGuards),
        guardSolved=sum(v['solved']==1 for v in floorGuards),
        guardSwing=sum(v['plant']==0 for v in floorGuards),
        guardLift=summary([v['lift'] for v in floorGuards]),
        anticipationSamples=sum(v.get('ahead',0.)>.05 for v in floorGuards),
        anticipationLift=summary([v['ahead'] for v in floorGuards if 'ahead' in v and v['ahead']>.05]))
    outputWitness={name:dict(samples=len(rows),**{k:summary([r[k] for r in rows]) for k in ('max_deg','max_cm','left_cm','right_cm')})
        for name,rows in [('all',finalDeltas),('active',[r for r in finalDeltas if r['active']==1]),('inactive',[r for r in finalDeltas if r['active']==0])]}
    screenshots=sorted(str(p.relative_to(root)) for p in (root/"Saved/ChatGPT/StepCourseAuto").glob("*.png"))
    return dict(run=attempt["run"],source=attempt["commit"],logSHA256=receipt["logSHA256"],
        processStatus=receipt["status"],autoComplete=receipt.get("autoComplete",False),phaseStarts=phaseStarts,
        nativeSamples=len(physical),routes=route,poseFrames=len(poses),poseError=summary([p[2] for p in poses.values()]),
        pelvisAdjacentRelativeDelta=summary(pelvis),sameStanceAdjacentFootDelta=summary(stanceDrift),
        unrealTraceHits=sum(v[1] for v in contacts.values()),unrealTraceSamples=len(contacts),
        blendSamples=len(blend),correctionBudgetViolations=len(failures),blendMax={k:max(b[k] for b in blend) for k in blend[0]} if blend else {},
        nativeFloorWitness=nativeWitness,legBindings=legBindings,contactProjection=projectWitness,preplant=preplantWitness,lowDriveIntent=intentWitness,floorPose=floorWitness,poseTargetMode='authored_floor' if floorTargets else 'native_anchor',finalPoseDelta=outputWitness,
        screenshots=screenshots,visualAcceptance="UNASSESSED",nativeContactAcceptance="UNASSESSED")
if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__);p.add_argument("root");a=p.parse_args()
    print(json.dumps(analyze(a.root),indent=2,allow_nan=False))
