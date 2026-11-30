"""Common finite native-wire scenario engine; independent of process backend.
Fixture clients are explicitly labeled by their caller, never native evidence.
"""
import math, sys, time
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/"Runner"))
from protocol import *
from focus_policy import audit_ok, config_policy, focus_report
from native_wire import request, validate_ack, capture_integrity, NATIVE_ID, KEYS

def native_identity(s,attempt=1):
    return {**{k:s[k] for k in NATIVE_ID if k!="attempt"},"attempt":attempt}

def auto_state(s):
    a=s["state"]["auto_native"]
    require(a["attempt"]==1 and a["input_backend"]=="native_key" and a["display"]=="offscreen_rendered"
            and a["injection_layer"]=="game_viewport_fkey" and a["slate_offscreen"] is True
            and a["fault"] is False,"native profile/fault mismatch")
    require(all(type(a.get(k)) is int and a[k]>=0 for k in ("frame","draw_count","last_command_seq","last_dispatch_seq","held_count")),"native counters")
    return a

class Wire:
    def __init__(self,root,state,guard,read_record=read,timed_state=None,require_texture=False):
        self.root=clean_path(root);self.ctrl=child(self.root/"auto-control",self.root)
        self.state=state;self.guard=guard;self.read_record=read_record
        self.t=0;self.q=0;self.held={};self.last_capture=0;self.last_draw=-1;self.camera=None
        self.uncertain=False;self.capture_attempted=False;self.timed_state=timed_state;self.require_texture=require_texture
    def send(self,op,key="",lease=0,negative=None):
        require(not self.uncertain,"previous request unresolved; stop")
        self.guard();s=self.state();a0=auto_state(s)
        require(a0["last_command_seq"]==self.q,"unexpected command watermark")
        require(a0["held_count"]==len(self.held),"native held set diverged")
        require(not self.held or min(self.held.values())>time.monotonic(),"lease already expired before request")
        require(self.t<512 and self.q<512,"native sequence exhausted")
        self.t+=1
        q=self.q+1;ident=native_identity(s)
        req=request(ident,self.t,q,op,key,5000 if op=="capture" else 2000,lease)
        if negative:
            require(not self.held and op=="hold","negative only with no held keys")
            if negative=="role":req["role"]="client" if ident["role"]=="host" else "host"
            elif negative=="nonce":req["nonce"]="0"*32 if ident["nonce"]!="0"*32 else "1"*32
            elif negative=="pid":req["pid"]+=1
            elif negative=="attempt":req["attempt"]=2
            elif negative=="epoch":req["pawn_epoch"]+=1
            elif negative=="expired":req["issued_utc_ms"]-=6000
            elif negative=="replay":require(self.q>0,"replay requires previous command");req["command_seq"]=self.q
            elif negative=="key":req["key"]="F8"
            elif negative=="phase":req["phase"]="panel"
            else:raise RuntimeError("unsupported negative")
        # Conservatively treat every sent request as possibly effective until
        # ACK + observed state. On failure caller terminates owned job.
        self.uncertain=True
        started=time.monotonic()
        publish(self.ctrl/("request-%06d.json"%self.t),req)
        if op=="capture":self.capture_attempted=True
        path=self.ctrl/("ack-%06d.json"%self.t)
        deadline=started+(2.5 if op=="capture" else 1.5)
        ack=None
        while time.monotonic()<deadline:
            self.guard()
            if path.exists():
                ack=self.read_record(path)
                if ack is not None:break
            time.sleep(.025)
        require(ack is not None,"native ACK watchdog timeout")
        ack_at=time.monotonic()
        validate_ack(ack,req,ident,s["seq"])
        require(ack["frame"]>=a0["frame"],"ACK frame regressed")
        # A dispatch ACK is never the action oracle. Wait for a later state.
        z=self.state(after=max(s["seq"],ack["state_seq"]));a=auto_state(z)
        require(native_identity(z)==ident,"epoch changed during command")
        require(a["frame"]>=ack["frame"],"post-ACK frame regressed")
        if negative:
            reasons={"role":"identity","nonce":"identity","pid":"identity","attempt":"identity","epoch":"epoch",
                "expired":"expired_or_clock","replay":"replay_or_sequence","key":"key_or_lease","phase":"not_gameplay_ready"}
            require(ack["accepted"] is False and ack["reason"]==reasons[negative] and a["last_command_seq"]==self.q
                    and a["held_count"]==0,"negative command not cleanly denied")
        else:
            require(a["last_command_seq"]==q,"native watermark mismatch")
            self.q=q
            if op=="capture" and not ack["accepted"]:
                require(ack["reason"] in ("capture_rate_or_held","capture_unavailable"),"unexpected capture rejection")
            else:require(ack["accepted"] is True,"native request rejected: "+ack["reason"])
            if op in ("hold","press"):
                if key not in self.held:
                    require(a["last_controller_route_observed"] is True,"controller route not observed")
                require(a["last_dispatch_seq"]==q,"dispatch not observed")
                self.held[key]=started+lease/1000
                require(a["held_count"]==len(self.held),"held count mismatch")
            elif op=="release":
                self.held.pop(key,None);require(a["held_count"]==len(self.held),"release not observed")
            elif op=="cancel":
                self.held.clear();require(a["held_count"]==0,"cancel not observed")
        self.uncertain=False
        result={"request":req,"ack":ack,"before":s,"after":z,"ack_and_state_s":time.monotonic()-started,"ack_observed_mono":ack_at}
        publish(self.ctrl/("observed-%06d.json"%self.t),result)
        return result
    def hold(self,keys,seconds,collect,capture=False):
        require(0<seconds<=5 and 1<=len(keys)<=3 and len(set(keys))==len(keys) and set(keys)<=KEYS,"hold bounds")
        for key in keys:self.send("hold",key,2000)
        end=time.monotonic()+seconds
        images=[]
        while time.monotonic()<end:
            self.guard()
            # Renew all keys well before expiry, even for long sample sequences.
            for key in keys:
                if self.held[key]-time.monotonic()<1.25:self.send("hold",key,2000)
            s=self.state();collect(s)
            if capture and not images and end-time.monotonic()>.25 and time.monotonic()-self.last_capture>=.55 and min(self.held.values())-time.monotonic()>=1.1:
                images.append(self.capture())
                require(images[-1]["status"]=="PASS_SCOPED","during-hold capture not verified")
        if capture and not images:images.append({"status":"NOT_RUN","reason":"no safe during-hold capture window"})
        return images
    def cancel(self):
        return self.send("cancel")
    def capture(self):
        if time.monotonic()-self.last_capture<.55:
            # No sleep with a nearly-expired held chord.
            if self.held:return {"status":"NOT_RUN","reason":"capture rate with held lease"}
            while time.monotonic()-self.last_capture<.55:self.guard();time.sleep(.025)
        if self.held and min(self.held.values())-time.monotonic()<1.1:
            return {"status":"NOT_RUN","reason":"insufficient lease margin"}
        z=self.send("capture");self.last_capture=time.monotonic();ack=z["ack"]
        if not ack["accepted"]:raise RuntimeError("actual capture rejected: "+ack["reason"]+" / "+str(ack.get("capture_diagnostic","unspecified")))
        if self.require_texture:
            require(ack.get("texture_valid") is True and ack.get("texture_source")=="viewport_rendered_shader_resource" and ack.get("texture_format") in ("PF_B8G8R8A8","PF_R8G8B8A8","PF_A2B10G10R10") and ack.get("texture_width")==ack.get("width")==1280 and ack.get("texture_height")==ack.get("height")==720 and ack.get("texture_frame")==ack.get("draw_frame"),"actual ordered texture metadata")
            require(type(ack.get("readback_ms")) in (int,float) and 0<=ack["readback_ms"]<2000,"readback bound")
            if self.held:
                require(min(self.held.values())>time.monotonic() and auto_state(z["after"])["held_count"]==len(self.held) and all(key_down(z["before"],k) and key_down(z["after"],k) for k in self.held if k in ("A","D")),"capture crossed active lease")
        meta=capture_integrity(self.root,ack,z["request"])
        from PIL import Image,ImageStat
        path=self.ctrl/meta["path"]
        with Image.open(path) as im:
            require(im.format=="PNG" and im.size==(ack["width"],ack["height"]),"decoded PNG metadata")
            im.verify()
        with Image.open(path) as im:
            rgb=im.convert("RGB");extrema=rgb.getextrema()
            require(max(b for a,b in extrema)>8 and max(b-a for a,b in extrema)>8,"black/uniform capture")
            variance=sum(ImageStat.Stat(rgb).var)
        require(digest(path)==ack["sha256"],"capture changed after decode")
        require(z["before"]["seq"]<=ack["requested_state_seq"]<=ack["state_seq"]<z["after"]["seq"],"capture state correlation")
        require(ack["draw_frame"]>self.last_draw and auto_state(z["before"])["frame"]<=ack["draw_frame"]<=ack["frame"]
                and ack["rhi"].lower()=="d3d12","capture draw/RHI correlation")
        require(self.camera is None or self.camera==ack["camera"],"capture camera changed")
        self.camera=ack["camera"];self.last_draw=ack["draw_frame"]
        return {**meta,"status":"PASS_SCOPED","scope":"decoded_pixels_and_frame_metadata_only","variance":variance,
                "draw_frame":self.last_draw,"state_seq":ack["requested_state_seq"],"camera":self.camera,
                "visual_animation":"NOT_RUN",**({"texture":{k:ack[k] for k in ("texture_valid","texture_source","texture_format","texture_width","texture_height","texture_frame","readback_ms")}} if self.require_texture else {})}
    def expire(self,key,collect,action="/Game/Input/IA_Move.IA_Move"):
        z=self.send("hold",key,1000)
        anchor=z["after"];ident=native_identity(anchor);q=self.q
        begin=z["ack_observed_mono"];expiry_deadline=begin+2
        last=anchor["seq"];trace={"hold":z,"release_before_cancel":None,"stop_before_cancel":None,"samples":[]}
        release_at=None;seen_zero=False
        try:
            require(auto_state(anchor)["held_count"]==1 and key_down(anchor,key),"lease hold not observed")
            collect(anchor);trace["samples"].append({"elapsed_s":time.monotonic()-begin,"state":anchor})
            while True:
                deadline=expiry_deadline if release_at is None else release_at+1
                self.guard();remaining=deadline-time.monotonic()
                require(remaining>0,"natural lease release/stop deadline")
                s=self.timed_state(last,remaining) if self.timed_state else self.state(after=last)
                now=time.monotonic();a=auto_state(s)
                trace["samples"].append({"elapsed_s":now-begin,"state":s})
                require(now<=deadline,"natural lease observation arrived after deadline")
                require(s["seq"]>last and native_identity(s)==ident and a["last_command_seq"]==q and a["last_dispatch_seq"]==q,"lease identity/watermark/freshness")
                last=s["seq"];collect(s)
                require(a["held_count"] in (0,1) and not (seen_zero and a["held_count"]!=0),"lease held re-entry")
                seen_zero=seen_zero or a["held_count"]==0
                i=s["state"]["input_chain"];m=i["mover_world_input"]
                cleared=seen_zero and not key_down(s,"A") and not key_down(s,"D") and action in i["action_magnitudes"] and abs(i["action_magnitudes"][action])<=.1 and all(abs(m[k])<=.1 for k in ("x","y","z"))
                if release_at is None and cleared:
                    release_at=now;trace["release_before_cancel"]={"elapsed_s":now-begin,"state":s}
                elif release_at is not None:require(cleared,"input re-entry after natural expiry")
                if release_at is not None and stopped(s) and s["state"]["grounded"]:
                    trace["stop_before_cancel"]={"elapsed_s":now-begin,"after_release_s":now-release_at,"state":s}
                    self.held.clear();return trace
        finally:
            publish(self.ctrl/("expiry-%06d.json"%self.t),trace)

def pos(s,axis="x"):return s["state"]["position_cm"][axis]
def speed(s):return abs(s["state"]["velocity_cm_s"]["x"])
# Observed in FIX-001 MP raw samples with exact pinned AST assets.
# Named values remain accepted for the explicit wire fixture only.
GAIT_ENUMS={"Walk":"NewEnumerator0","Run":"NewEnumerator1","Sprint":"NewEnumerator2"}
def gait_matches(value,expected,scope):
    return value==GAIT_ENUMS[expected] if scope=="UE_NATIVE_PILOT" else value==expected
def key_down(s,key):return s["state"]["input_chain"]["key_"+key.lower()]
def stopped(s):
    st=s["state"]
    return auto_state(s)["held_count"]==0 and not key_down(s,"A") and not key_down(s,"D") and speed(s)<=5
def peer(s,other):
    matches=[p for p in s["state"]["peers"] if p["player_id"]==other["player_id"] and p["pawn_epoch"]==other["pawn_epoch"]]
    require(len(matches)==1,"peer identity/epoch missing")
    return matches[0]
def assert_host(s):
    st=s["state"];require(s["role"]=="host" and st["authority"] is True and st["net_role"].split("::")[-1] in ("Authority","ROLE_Authority"),"host authority")
    require(len(st["peers"])==1,"unexpected host connection")
    peer(s,s)

def assert_pair(states):
    require(set(states)=={"host","client"},"MP requires real pair")
    a,b=states["host"],states["client"]
    require(a["player_id"]!=b["player_id"] and a["state"]["authority"] is True and b["state"]["authority"] is False,"MP authority")
    require(a["state"]["net_role"].split("::")[-1] in ("Authority","ROLE_Authority") and b["state"]["net_role"].split("::")[-1] in ("AutonomousProxy","ROLE_AutonomousProxy"),"MP net role")
    for s,o in ((a,b),(b,a)):peer(s,o)

# Each scenario is bounded, validates actual states; no direct pawn writes.
# Caller supplies reviewed action paths from actual AST bound actions, not guessed names.
KINDS={"gait","jump","contact","negative","lease","impossible","toggle","move"}
NEGATIVES={"role","nonce","pid","attempt","epoch","expired","replay","key","phase"}
def validate_cases(cases):
    require(isinstance(cases,list) and 1<=len(cases)<=32,"finite case count")
    ids=set()
    for c in cases:
        require(set(c)=={"id","role","kind","keys","seconds","gait","target","action","negative","capture"},"case schema")
        token(c["id"]);require(c["id"] not in ids,"duplicate case");ids.add(c["id"])
        require(c["role"] in ("host","client") and c["kind"] in KINDS,"case role/kind")
        require(isinstance(c["keys"],list) and len(c["keys"])<=3 and len(set(c["keys"]))==len(c["keys"]) and set(c["keys"])<=KEYS,"case keys")
        require(type(c["seconds"]) in (int,float) and 0<c["seconds"]<=5 and type(c["capture"]) is bool,"case time/capture")
        require(isinstance(c["action"],str) and len(c["action"])<=256,"action path")
        if c["kind"]=="gait":
            require(c["gait"] in ("Walk","Run","Sprint") and c["target"]=={"Walk":165,"Run":375,"Sprint":585}[c["gait"]],"FIX001 target")
        else:require(c["gait"]=="" and c["target"]==0,"unexpected gait target")
        if c["kind"]=="negative":require(c["negative"] in NEGATIVES and len(c["keys"])==1 and c["keys"][0] in ("A","D") and not c["capture"],"negative schema")
        else:require(c["negative"]=="","unexpected negative")
        if c["kind"] in ("gait","move","contact","impossible","lease"):
            require(len(set(c["keys"])&{"A","D"})==1 and c["action"].startswith("/"),"actual movement action required")
        if c["kind"]=="jump":require(c["keys"]==["SpaceBar"] and c["action"].startswith("/"),"jump action required")
        if c["kind"]=="toggle":require(c["keys"]==["LeftControl"] and c["action"].startswith("/"),"toggle binding")
    return cases

def validate_host_cases(cases,input_only=False,targeted=False):
    if targeted:
        require([c["kind"] for c in cases]==["lease","move"] and all(c["role"]=="host" for c in cases),"P07 lease first, capture second")
        require(cases[0]["keys"]==["A"] and cases[0]["capture"] is False and cases[1]["keys"]==["D"] and cases[1]["capture"] is True and cases[1]["seconds"]>=1.5,"P07 bounded A expiry and D capture")
        require(all(c["action"]=="/Game/Input/IA_Move.IA_Move" for c in cases),"P07 actual action path")
        return cases
    require(len(cases)==3 and {c["kind"] for c in cases}=={"move","negative","lease"} and all(c["role"]=="host" for c in cases),"host smoke requires exactly move, negative, lease")
    require(all(len(c["keys"])==1 and c["keys"][0] in ("A","D") for c in cases),"host smoke one movement key")
    require(all(c["capture"] is (not input_only and c["kind"]=="move") for c in cases),"host capture only movement")
    require(all(c["action"]=="/Game/Input/IA_Move.IA_Move" for c in cases),"host actual action path")
    require(next(c for c in cases if c["kind"]=="move")["seconds"]>=1.5,"host capture duration")
    return cases

class Scenario:
    def __init__(self,wires,states,guard,evidence,scope):
        self.wires=wires;self.states=states;self.guard=guard;self.evidence=evidence;self.scope=scope
    def settle(self,role,limit=1):
        end=time.monotonic()+limit
        last=None
        while time.monotonic()<end:
            last=self.states(role)
            if stopped(last) and last["state"]["grounded"]:return last
        raise RuntimeError("release/ground/stop not observed")
    def run(self,c):
        role=c["role"];w=self.wires[role];other="client" if role=="host" else "host"
        host=self.scope in ("UE_NATIVE_HOST_SMOKE","UE_NATIVE_HOST_INPUT_ONLY","UE_NATIVE_HOST_LEASE_CAPTURE")
        if self.scope=="UE_NATIVE_HOST_INPUT_ONLY":require(c["capture"] is False,"input-only capture forbidden")
        before=self.states(role)
        if host:
            require(set(self.wires)=={"host"} and role=="host","host-only wire topology");assert_host(before)
            ob=None
            require(c["action"] in before["state"]["bound_actions"],"host actual action unbound")
            if c["kind"] in ("move","lease"):
                axis="plus_x" if c["keys"][0]=="D" else "minus_x"
                require(before["state"]["capsule_clearance_100cm_lift2cm"][axis]["blocked"] is False,"host movement clearance blocked")
        else:ob=self.states(other);assert_pair({role:before,other:ob})
        require(stopped(before),"case begins with active input")
        samples=[];images=[];conditions=[]
        def collect(s):
            require(abs(pos(s,"y"))<=.1,"Y plane drift")
            require(s["pawn_id"]==before["pawn_id"] and s["ready_epoch"]==before["ready_epoch"],"case epoch changed")
            if host:assert_host(s)
            samples.append(s)
        kind=c["kind"]
        expiry=None
        if c["capture"]:
            images.append(w.capture());require(images[-1]["status"]=="PASS_SCOPED","idle capture not verified")
        if kind=="negative":
            require(not c["capture"],"negative input must not request capture")
            if c["negative"]=="replay" and w.q==0:w.cancel()
            z=w.send("hold",c["keys"][0],500,negative=c["negative"])
            collect(z["after"])
        elif kind=="lease":
            expiry=w.expire(c["keys"][0],collect,c["action"])
        else:
            images.extend(w.hold(c["keys"],c["seconds"],collect,c["capture"]))
        release=None
        if host and kind=="move":
            release=w.send("release",c["keys"][0]);collect(release["after"])
        w.cancel();after=self.settle(role)
        if c["capture"]:
            images.append(w.capture());require(images[-1]["status"]=="PASS_SCOPED","after capture not verified")
        remote=None
        if host:
            assert_host(after);require(after["pawn_id"]==before["pawn_id"] and after["ready_epoch"]==before["ready_epoch"],"host post-release epoch changed")
        else:
            # Convergence within 1 second after the observed release/stop.
            deadline=time.monotonic()+1;error=None;remote=None
            while time.monotonic()<deadline:
                local=self.states(role);remote=self.states(other)
                p=peer(remote,local);error=math.hypot(p["position_cm"]["x"]-pos(local),p["position_cm"]["z"]-pos(local,"z"))
                if error<=5 and abs(p["position_cm"]["y"])<=.1:break
            conditions.append({"name":"peer_settled_cm","actual":error,"match":error is not None and error<=5 and abs(p["position_cm"]["y"])<=.1})
        conditions.append({"name":"Y","actual":pos(after,"y"),"match":abs(pos(after,"y"))<=.1})
        dx=pos(after)-pos(before);action=c["action"]
        def cond(name,value,ok):conditions.append({"name":name,"actual":value,"match":bool(ok)})
        if host:
            cond("host stopped after release",speed(after),stopped(after) and after["state"]["grounded"] and abs(after["state"]["input_chain"]["mover_world_input"]["x"])<=.1)
            if kind=="move":
                a=auto_state(release["after"]);cond("actual viewport/controller key up",release["ack"]["accepted"],release["ack"]["accepted"] is True and a["last_controller_route_observed"] is True and a["last_dispatch_seq"]==release["request"]["command_seq"] and not key_down(release["after"],c["keys"][0]))
            if kind=="lease":
                cond("lease release before cancel",expiry["release_before_cancel"]["elapsed_s"],expiry["release_before_cancel"] is not None)
                cond("natural stop before cancel",expiry["stop_before_cancel"]["after_release_s"],expiry["stop_before_cancel"] is not None)
        if kind=="negative":
            if host:cond("no mapped action magnitude",len(samples),all(abs(s["state"]["input_chain"]["action_magnitudes"].get(action,0))<=.1 for s in [before,*samples,after]))
            cond("no displacement",dx,abs(dx)<=1)
            cond("no mapped movement",len(samples),all(stopped(s) and abs(s["state"]["input_chain"]["mover_world_input"]["x"])<=.1 for s in samples))
        elif kind in ("gait","move","contact","lease","impossible"):
            key=next(k for k in c["keys"] if k in ("A","D"));direction=1 if key=="D" else -1
            active=[s for s in samples if key_down(s,key) and s["state"]["input_chain"]["action_magnitudes"].get(action,0)>.1]
            cond("actual mapped key/action",len(active),bool(active))
            cond("actual mover input",len(active),any(abs(s["state"]["input_chain"]["mover_world_input"]["x"])>.1 for s in active))
            if kind=="contact":
                axis="plus_x" if direction==1 else "minus_x"
                hits=[s for s in active if s["state"]["capsule_clearance_100cm_lift2cm"][axis]["blocked"] and speed(s)<=5]
                cond("blocked contact while input active",len(hits),bool(hits))
            else:cond("directional displacement",dx,direction*dx>1)
            if kind=="gait":
                target=c["target"];near=[s for s in active if s["state"]["grounded"] and abs(speed(s)-target)<=target*.05
                    and gait_matches(s["state"]["fix001"]["gait"],c["gait"],self.scope)
                    and gait_matches(s["state"]["fix001"]["anim_gait"],c["gait"],self.scope)]
                distinct={s["seq"]:speed(s) for s in near}
                cond("settled gait/anim samples +/-5%",list(distinct.values()),len(distinct)>=3)
                overrides=[]
                for s in near:
                    try:overrides.append(float(s["state"]["fix001"]["MaxSpeedOverride"]))
                    except (ValueError,TypeError,KeyError):pass
                cond("actual effective override +/-5%",overrides,len(overrides)>=3 and all(math.isfinite(v) and abs(v-target)<=target*.05 for v in overrides))
            if kind=="impossible":
                # Keep the actual independent oracle mismatch, not a fake status.
                rule=[{"at":"after","from":"before","path":["state","position_cm","x"],"op":"delta_range","min":1000000,"max":1000001}]
                raw=evaluate(rule,{"before":before,"after":after})
                cond("intentional impossible",raw,raw["oracle"]=="MATCH")
        elif kind=="jump":
            airborne=[s for s in samples if not s["state"]["grounded"]]
            peak=max([pos(s,"z")-pos(before,"z") for s in samples] or [0])
            cond("mapped jump",action,any(s["state"]["input_chain"]["action_magnitudes"].get(action,0)>.1 for s in samples))
            cond("airborne and landed",peak,bool(airborne) and peak>5 and after["state"]["grounded"])
        elif kind=="toggle":
            cond("toggle action",action,any(s["state"]["input_chain"]["action_magnitudes"].get(action,0)>.1 for s in samples))
        matches=all(x["match"] for x in conditions)
        negative_gate="NOT_RUN"
        if kind=="impossible":
            negative_gate="PASS" if all(x["match"] for x in conditions[:-1]) and not conditions[-1]["match"] else "FAIL"
        result={"id":c["id"],"scope":self.scope,"case":c,"raw_status":"PASS" if matches else "FAIL",
            "negative_gate":negative_gate,"conditions":conditions,"before":before,"samples":samples,"after":after,
            "peer_before":ob,"peer_after":remote,"captures":images,"expiry":expiry,
            **({"topology":"one_local_listen_host","release":release} if host else {}),
            "visual_status":"PASS_SCOPED" if c["capture"] and len(images)>=3 and all(i["status"]=="PASS_SCOPED" for i in images)
                and len({i["sha256"] for i in images})>=2 else "NOT_RUN"}
        if host and c["capture"] and result["visual_status"]!="PASS_SCOPED":result["visual_status"]="FAIL"
        publish(self.evidence/("case-"+c["id"]+".json"),result)
        return result

def gate_summary(result,ready,planned):
    """Scoped results only. Missing coverage remains NOT_RUN, not implied success."""
    attempted=result["runtime_attempted"];rows=result["cases"]
    clean=result.get("owned_remaining")==[] and result.get("cleanup_errors")==[] and audit_ok(result.get("visibility_audit"),config_policy(result))
    complete=result["status"]=="COMPLETE_SCOPED"
    def gate(ok,ran,scope):
        return {"status":"PASS_SCOPED" if ok else "FAIL" if ran else "NOT_RUN","scope":scope}
    positives=[r for r in rows if r["kind"] not in ("negative","impossible","lease")]
    neg=[r for r in rows if r["kind"] in ("negative","impossible","lease")]
    captured=[r for r in rows if r["visual_status"]=="PASS_SCOPED"]
    expected_capture=[c for c in planned if c["capture"]]
    return {"focus":focus_report(result,config_policy(result),gameplay=True),
        "G1":gate(ready and clean,attempted,"paired native readiness, policy-aware passive audit and owned cleanup"),
        "G2":gate(bool(positives) and all(r["raw_status"]=="PASS" for r in positives),bool(positives),"selected observed AST cases only"),
        "G3":gate(complete and {r["role"] for r in positives}=={"host","client"},bool(positives),"selected MP peer/authority/convergence only"),
        "G4":gate(bool(expected_capture) and len(captured)==len(expected_capture),bool(captured),"decoded viewport frames/metadata; animation interpretation NOT_RUN"),
        "G5":gate(bool(neg) and all(r["negative_gate"]=="PASS" if r["kind"]=="impossible" else r["raw_status"]=="PASS" for r in neg),
            bool(neg),"selected negative and lease cases, forced termination distinct"),
        "G6":gate(ready and result.get("protected_match") is True,attempted,"actual B2 writer guard and protected inventory; persistence NOT_RUN"),
        "G7":gate(ready and clean,attempted,"process CPU/RAM/private commit and timing; VRAM/native frame p95 NOT_RUN"),
        "G8":{"status":"NOT_RUN","scope":"physical runtime unchanged/not re-run"}}


def host_gate_summary(result,ready,planned):
    rows={r["kind"]:r for r in result["cases"]};targeted=[c["kind"] for c in planned]==["lease","move"];clean=result.get("owned_remaining")==[] and result.get("cleanup_errors")==[] and audit_ok(result.get("visibility_audit"),config_policy(result))
    def gate(ok,ran,scope):
        return {"status":"PASS_SCOPED" if ok else "FAIL" if ran else "NOT_RUN","scope":scope}
    def passed(k):return rows.get(k,{}).get("raw_status")=="PASS"
    return {"focus":focus_report(result,config_policy(result),gameplay=True),
        "G1":{"status":"NOT_RUN","scope":"paired readiness; host readiness separate"},
        "host_ready":gate(ready,result["runtime_attempted"],"one actual host writer/full-ready and advancing draws"),
        "G2":gate(passed("move"),"move" in rows,"host-only actual local movement, key/action/Mover and release"),
        "G3":{"status":"NOT_RUN","scope":"MP peer/authority/convergence"},
        "G4":gate(rows.get("move",{}).get("visual_status")=="PASS_SCOPED",any(c["capture"] for c in planned) and rows.get("move",{}).get("visual_status") in ("FAIL","PASS_SCOPED"),"host viewport before/during/after decoded changed PNG"),
        "G5":gate(passed("lease") and (targeted or passed("negative")),"negative" in rows or "lease" in rows,"host lease only; negative NOT_RUN" if targeted else "host negative and expiry"),
        "G6":gate(ready and result.get("protected_match") is True,result["runtime_attempted"],"host writer/guard"),
        "G7":gate(ready and clean,result["runtime_attempted"],"host only resource/cleanup; MP NOT_RUN"),
        "G8":{"status":"NOT_RUN","scope":"physical runtime unchanged"}}
