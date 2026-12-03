"""CP109: corrected H03 route for the exact B043 harness, no UE source change.
Only the Tester invokes this with its existing guarded background-input functions.
This module is an observation-driven test adapter, never a gameplay controller.
"""
import math,re,time,json
from dataclasses import dataclass
COMMIT=re.compile(r"GP020D32_COMMIT player_id=(\d+) role=(\d+) native_frame=(\d+).*?resim=(\d+) x=([-\d.]+) y=([-\d.]+) z=([-\d.]+) vx=([-\d.]+) vz=([-\d.]+).*?seed_epoch=(\d+) seed_frame=(\d+)")
COMMON=re.compile(r"GP020D32_COMMON frame=(\d+) native_frame=(\d+) players=2 ")
BODY=re.compile(r"J3H_HOST_SOLVER epoch=(\d+) frame=(\d+) rod_x=([-\d.]+) rod_z=([-\d.]+) rod_a=([-\d.]+) bob_x=([-\d.]+) bob_z=([-\d.]+) bob_a=([-\d.]+)")
PAIR=re.compile(r"GP020D32_PAIR epoch=(\d+) frame=(\d+) a=(\d+) b=(\d+) points=(\d+) impulse_ns=([-\d.]+)")
def need(ok,message):
    if not ok:raise RuntimeError("CP109 "+message)
@dataclass(frozen=True)
class Pose:
    native:int
    x:float
    y:float
    z:float
    vx:float
    vz:float
def rows(raw,epoch,player,role):
    out={}
    for pl,ro,n,rs,x,y,z,vx,vz,ep,f in COMMIT.findall(raw):
        if (int(pl),int(ro),int(rs),int(ep))!=(player,role,0,epoch):continue
        p=Pose(int(n),*map(float,(x,y,z,vx,vz)))
        need(all(math.isfinite(v) for v in (p.x,p.y,p.z,p.vx,p.vz)),"nonfinite pose")
        key=int(f)
        need(key not in out or out[key]==p,"divergent duplicate forward frame")
        out[key]=p
    return out
def common_snapshot(raw,epoch,host,client):
    h,c=rows(raw,epoch,host,3),rows(raw,epoch,client,3)
    # GP020D32_COMMON lacks epoch; bind by exact same native frame of both
    # actual forward commits in the selected epoch. Never infer from latest
    # marker alone or use local predicted position as authority.
    common={(int(f),int(n)) for f,n in COMMON.findall(raw)}
    f=max((f for f in h.keys()&c.keys() if h[f].native==c[f].native and (f,h[f].native) in common),default=None)
    if f is None:return None
    samples=[(int(f0),tuple(map(float,v))) for ep,f0,*v in BODY.findall(raw) if int(ep)==epoch and int(f0)<=f]
    if not samples:return None
    bf,body=max(samples,key=lambda v:v[0])
    if f-bf>20:return None # actual solver marker every15; freshness only
    return {"frame":f,"host":h[f],"client":c[f],"body_frame":bf,"body":body}
def positive_pairs(raw,epoch,first,last,a=None,other=None):
    out=[]
    for ep,f,x,y,n,j in PAIR.findall(raw):
        f,x,y,n,j=int(f),int(x),int(y),int(n),float(j)
        if int(ep)!=epoch or not first<=f<=last or n<=0 or j<=0:continue
        if a is not None and a not in (x,y):continue
        if other is not None and not ({x,y}&set(other)):continue
        out.append({"frame":f,"a":x,"b":y,"points":n,"impulse_ns":j})
    return out
def neutral_geometry(s,origin):
    rx,rz,ra,bx,bz,ba=s["body"]
    # Measured actual neutral payload/rod poses; immutable R07 dimensions.
    # No test input while assembly is unexpectedly moving/tilted.
    if abs(bx-origin)>2 or abs(ra)>.02 or abs(ba)>.02:return False
    bottom=min(rz-(5*abs(math.sin(ra))+150*abs(math.cos(ra))),
               bz-(100*abs(math.sin(ba))+30*abs(math.cos(ba))))
    return all(abs(p.y)<.1 and abs(p.z-116)<=2 and math.hypot(p.vx,p.vz)<=3 and
               p.z+86+10<bottom for p in (s["host"],s["client"]))
def plan(s,role,origin):
    if not neutral_geometry(s,origin):return "WAIT",0
    h,c=s["host"],s["client"]
    if h.x>=c.x or c.x-h.x<60:return "ABORT",0
    lo,hi=(origin-460,origin-200) if role=="host" else (origin-70,origin+70)
    if role=="client" and not origin-460<=h.x<=origin-200:return "ABORT",0
    if lo<=s[role].x<=hi:
        if role=="client" and c.x-h.x<120:return "ABORT",0
        return "READY",0
    if s[role].x<lo:return "ABORT",0 # never chase overshoot across player
    # B044 actual planned .30 s pulses produced 18.70–38.24 cm;
    # tapering to .10 s produced only .206 cm. 375 cm/s is not
    # a settled displacement/hold-time model. Preserve the existing
    # maximum and early target release, not the unverified taper.
    return "A",.30
def observed_progress(s,role,previous_x):
    return s[role].x<previous_x-1
def pulse_observations(raw,epoch,player,after,previous_x):
    # Actual role-3 forward samples after the pre-pulse observation.
    # This window includes latency and settling, not keydown duration.
    selected=sorted((f,p) for f,p in rows(raw,epoch,player,3).items() if f>after)
    if not selected:return {"count":0}
    first,last=selected[0],selected[-1]
    return {"count":len(selected),"first_frame":first[0],"last_frame":last[0],
            "max_left_cm":max(previous_x-p.x for _,p in selected),
            "end_left_cm":previous_x-last[1].x,
            "max_abs_vx_cm_s":max(abs(p.vx) for _,p in selected)}
def plain(s):
    return {**s,"host":vars(s["host"]),"client":vars(s["client"])}
def run_route(*,h,c,pidH,pidC,hc,cc,ep,OUT,guard,state,full,ng_clock,native_log,post,record):
    owners={"host":(h,pidH,hc),"client":(c,pidC,cc)}
    original={}
    for role,(q,pid,clock) in owners.items():
        v=state(q)
        need(v is not None and full(q,v),"initial ready bridge missing")
        original[role]=(v["pawn_id"],v["pawn_epoch"])
    events=[]
    def valid(role,v):
        q,pid,clock=owners[role]
        if v is None or not full(q,v):return None
        need((v["pawn_id"],v["pawn_epoch"])==original[role],"pawn incarnation changed")
        n=ng_clock(v,role,pid)
        if n is None:return None
        need(n["epoch"]==ep and n["own_id"]==clock["own_id"],"NP owner or epoch changed")
        need(v["state"]["capsule_radius_cm"]==30 and v["state"]["capsule_half_height_cm"]==86,"shape changed")
        return n
    def fresh(after,origin=None,seconds=5,progress=None):
        end=time.monotonic()+seconds
        while time.monotonic()<end:
            guard()
            need(all(q["p"].poll() is None for q,_,_ in owners.values()),"owned role exited")
            H,C=state(h),state(c)
            hn,cn=valid("host",H),valid("client",C)
            if hn and cn:
                s=common_snapshot(native_log(h),ep,pidH,pidC)
                if s and s["frame"]>after and abs(s["frame"]-hn["seed_frame"])<=30 and abs(s["frame"]-cn["seed_frame"])<=30:
                    if (H["state"].get("grounded") is True and C["state"].get("grounded") is True and
                        neutral_geometry(s,s["body"][3] if origin is None else origin) and
                        (progress is None or observed_progress(s,*progress))):
                        same=True
                        for role,v in (("host",H),("client",C)):
                            p=v["state"]["position_cm"];a=s[role]
                            same&=math.dist((a.x,a.y,a.z),tuple(p[k] for k in ("x","y","z")))<=5
                        if same:return s,H,C
            time.sleep(.09)
        raise RuntimeError("CP109 no fresh settled matched authority/bridge observation")
    initial,H,C=fresh(-1)
    origin=initial["body"][3];start=initial["frame"]
    need(abs(origin+640)<=2 and initial["host"].x<initial["client"].x,"original R07 layout not observed")
    def save():
        (OUT/"H03-corrected-route.json").write_text(json.dumps({"epoch":ep,"origin_x":origin,"events":events},indent=2))
    def no_unintended(s):
        raw=native_log(h)
        # Exact selected capsule IDs are from the independent existing
        # admission gate, not inferred from player ID or spawn order.
        a,b=hc["own_id"],cc["own_id"]
        bad=positive_pairs(raw,ep,start+1,s["frame"],a,{b,11,12})+positive_pairs(raw,ep,start+1,s["frame"],b,{11,12})
        need(not bad,"unexpected pawn/assembly contact during floor route")
    events.append({"phase":"initial","authority":plain(initial),"host":H,"client":C});save()
    current=initial
    try:
        for role in ("host","client"):
            q,pid,clock=owners[role]
            for i in range(20):
                action,duration=plan(current,role,origin)
                need(action not in ("ABORT","WAIT"),"route not safely reachable")
                if action=="READY":break
                previous=state(q);need(valid(role,previous) is not None,"missing local input gate")
                hi=origin-(200 if role=="host" else -70)
                pulse={"phase":role+"_pulse","number":i+1,"key":action,
                       "hold_limit_s":duration,"before_frame":current["frame"],
                       "before_x":current[role].x,"release_target_x":hi,
                       "stop_callback_calls":0,"stop_reason":"hold_limit_or_wrapper_exit"}
                events.append(pulse);save()
                def stop(v):
                    guard()
                    pulse["stop_callback_calls"]+=1
                    if valid(role,v) is None:
                        pulse["stop_reason"]="invalid_bridge"
                        return True # release promptly, never extend the hold
                    if v["seq"]>previous["seq"] and v["state"]["position_cm"]["x"]<=hi:
                        pulse["stop_reason"]="target_observed"
                        return True
                    return False
                started=time.monotonic()
                try:
                    post(q,action,duration,stop=stop)
                finally:
                    # Wall time of wrapper call includes callback/guard overhead;
                    # neither this nor planned limit proves native held duration.
                    pulse["post_elapsed_s"]=time.monotonic()-started
                    save()
                need(pulse["stop_reason"]!="invalid_bridge","pulse released on invalid bridge")
                try:
                    s,H,C=fresh(current["frame"],origin,progress=(role,current[role].x))
                    no_unintended(s)
                finally:
                    pulse["forward_observations"]=pulse_observations(native_log(h),ep,pid,current["frame"],current[role].x)
                    save()
                events.append({"phase":role+"_move","key":action,"hold_limit_s":duration,"authority":plain(s),"host":H,"client":C});save()
                current=s
                # A valid arrival on the final allowed pulse is not exhaustion.
                if plan(current,role,origin)[0]=="READY":break
            else:raise RuntimeError("CP109 route action budget exhausted")
        need(plan(current,"host",origin)[0]=="READY" and plan(current,"client",origin)[0]=="READY","takeoff not reached")
        no_unintended(current)
        events.append({"phase":"takeoff","authority":plain(current),"host":H,"client":C});save()
        # One genuine original AST jump edge, no added force, no retry.
        before=current["frame"];post(c,"SPACE",.15)
        end=time.monotonic()+5
        after=None
        while time.monotonic()<end:
            guard();need(h["p"].poll() is None and c["p"].poll() is None,"role closed during action")
            s=common_snapshot(native_log(h),ep,pidH,pidC)
            if s and s["frame"]>=before+90:after=s;break
            time.sleep(.09)
        need(after is not None,"incomplete post-jump common-frame window")
        rawH,rawC=native_log(h),native_log(c)
        hits=positive_pairs(rawH,ep,before+1,after["frame"],cc["own_id"],{11,12})
        hr,cr=rows(rawH,ep,pidC,3),rows(rawC,ep,pidC,2)
        matched=[f for f in sorted(hr.keys()&cr.keys()) if before<f<=after["frame"] and hr[f].native==cr[f].native]
        # Body markers have no explicit resim flag. Preserve those samples
        # separately from exact paired forward commit evidence.
        body=[(int(f),tuple(map(float,v))) for e,f,*v in BODY.findall(rawH) if int(e)==ep and before<int(f)<=after["frame"]]
        motion=max((math.dist(v[3:5],current["body"][3:5]) for _,v in body),default=0)
        rise=max((p.z-current["client"].z for f,p in hr.items() if before<f<=after["frame"]),default=0)
        errors=[math.dist((hr[f].x,hr[f].y,hr[f].z),(cr[f].x,cr[f].y,cr[f].z)) for f in matched]
        events.append({"phase":"jump_observations","start_frame":before,"end_frame":after["frame"],"hits":hits,
                       "matched_forward_frames":matched,"forward_position_errors_cm":errors,
                       "body_samples":body,"body_motion_cm":motion,"client_rise_cm":rise,"authority_after":plain(after)})
        save()
        observed=bool(hits) and len(matched)>=10 and motion>.1 and rise>10
        record("H03_CP109_CONTACT_OBSERVATIONS",observed,client_hits=len(hits),forward_frames=len(matched),
               body_motion_cm=motion,client_rise_cm=rise,
               scope="changed-risk contact/forward observation gate only; Tester independently reviews physical response and prediction")
    finally:save()
