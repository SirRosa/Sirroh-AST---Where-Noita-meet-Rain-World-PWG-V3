"""B2 native C2/D2/F3 bridge compatibility. Pure validation, no OS at import."""
import json, math, time, re
from datetime import datetime, timezone
from pathlib import Path
from core import VERSION, require, clean_path, child, ready_check, HEX

MAP="/AST_PWGv3/Maps/L_PWGv3_Sandbox"
PAWN="/Game/SirrohIntegration/BP_SirrohCharacter.BP_SirrohCharacter_C"
GI="/AST_StateManager/Blueprints/Instance/AST_GameInstance.AST_GameInstance_C"
SCENARIOS=("GP010A_Control","GP010F_Climb")
PANEL_POINTS={"SeedMinusBig":(280,96),"SeedMinus":(340,96),"SeedPlus":(397,96),
    "SeedPlusBig":(455,96),"Scenario":(440,118),"XMinus":(390,140),"XPlus":(450,140),
    "ZMinus":(390,162),"ZPlus":(450,162),"DepthMinus":(390,184),"DepthPlus":(450,184),
    "Profile":(440,206),"Mode":(442,250),"Reset":(90,272),"Save":(240,272),"Load":(402,272)}

def retry_read(path, reader, *, json_value=True, attempts=4, delay=.025, sleep=time.sleep):
    """Atomic rename friendly. Never retry a semantic/identity failure.
    Missing/locked/torn records become temporarily unavailable; invalid UTF8/JSON
    on a persistent file is not accepted. Bounded even if publisher stalls."""
    require(1<=attempts<=8 and 0<=delay<=.2,"retry bounds")
    for i in range(attempts):
        try:
            path=clean_path(path)
            raw=reader(path)
            return json.loads(raw.decode("utf-8-sig")) if json_value else raw
        except (FileNotFoundError,PermissionError,UnicodeDecodeError,json.JSONDecodeError):
            if i+1<attempts:sleep(delay)
        except OSError as e:
            if getattr(e,"winerror",None) not in (2,3,5,32,33):raise
            if i+1<attempts:sleep(delay)
    return None

def identity(s,c,role,pid,nonce):
    for k,v in {"version":VERSION,"run_id":c["run_id"],"role":role,"pid":pid,"nonce":nonce,
                "map":c["map"],"commit":c["build"]["commit"],"build_id":c["build"]["id"]}.items():
        require(type(s.get(k))==type(v) and s[k]==v,"bridge identity mismatch: "+k)
    return s

def age(s,now=None):
    try:
        dt=datetime.fromisoformat(s["utc"].replace("Z","+00:00"))
        return ((now or datetime.now(timezone.utc))-dt).total_seconds()
    except (ValueError,TypeError,KeyError,AttributeError):return math.inf

def passive_observation_status(current,anchor,supervisor_alive,now=None):
    """Read-only continuity for an already-owned live MP supervisor.
    A synchronous full guard can take >15s without publishing a heartbeat.
    This predicate must NEVER authorize commands, input, launch, adoption or
    stop; those still require the original fresh status and supervisor guards.
    The caller must acquire anchor from a fresh READY with actual role states
    and must independently validate fresh native state for both roles.
    """
    if supervisor_alive is not True or not isinstance(current,dict) or not isinstance(anchor,dict):
        return False
    if current.get("status")!="READY" or anchor.get("status")!="READY":return False
    if set(current.get("roles",{}))!={"host","client"}:return False
    if any(current.get(k)!=anchor.get(k) for k in ("version","run_id","session_nonce","supervisor_pid","roles")):
        return False
    if not all(current.get(k) for k in ("run_id","session_nonce","supervisor_pid")):return False
    # Limit passive tolerance; no clock regression or indefinitely stale status.
    dt=age(current,now);origin=age(anchor,now)
    return 0<=dt<=45 and math.isfinite(origin) and dt<=origin

def state_record(s,c,role,pid,nonce,previous=None,now=None):
    identity(s,c,role,pid,nonce)
    if not -.5<=age(s,now)<=2:return None
    require(all(type(s.get(k)) is int and s[k]>=0 for k in ("seq","ready_epoch","pawn_epoch")),
            "invalid sequence/epoch")
    require(s.get("phase") in ("gameplay","panel","unpossessed","possess","unpossess",
                                "pawn_changed","teardown","gate_closed","identity_missing"),"unexpected phase")
    if s["phase"] not in ("gameplay","panel"):
        require(s.get("possessed") is False and s.get("input_enabled") is False,"inactive state claims input")
    require(type(s.get("possessed")) is bool and type(s.get("input_enabled")) is bool
            and isinstance(s.get("state"),dict),"malformed state")
    require(isinstance(s.get("player_id"),str) and s["player_id"],"missing connection")
    if s["possessed"]:
        require(s.get("pawn_id")==s["player_id"]+":"+str(s["pawn_epoch"]),"pawn identity mismatch")
    if previous:
        require(s["player_id"]==previous["player_id"],"connection changed in same process")
        require(s["seq"]>=previous["seq"] and s["ready_epoch"]>=previous["ready_epoch"] and
                s["pawn_epoch"]>=previous["pawn_epoch"],"state sequence/epoch regressed")
        require(s["ready_epoch"]<=previous["ready_epoch"]+1,"unexpected skipped ready epoch")
        if s["seq"]==previous["seq"]:
            require(s==previous,"sequence reused with changed state")
    st=s["state"]
    if st.get("fixture_ready") is True:
        require(type(s.get("seed")) is int and -(2**31)<=s["seed"]<2**31 and
                s.get("scenario") in SCENARIOS,"invalid effective fixture")
    return s

def scoped(s,phase="gameplay"):
    if not s:return False
    st=s["state"]
    return (s["phase"]==phase and s["possessed"] is True and
            s["input_enabled"] is (phase=="gameplay") and
            st.get("physical_probe") is True and st.get("imc_active") is True and
            st.get("legacy_actor_count")==0 and st.get("pawn_class")==PAWN and st.get("game_instance")==GI and
            st.get("panel_open") is (phase=="panel"))

def full_pair(full,s,c,role,pid,root,nonce,scene,epoch,paths,writer):
    """Native full-ready is epoch-stamped, not a heartbeat. Pair with fresh state."""
    identity(full,c,role,pid,nonce)
    require(state_record(s,c,role,pid,nonce) is not None,"stale actual state")
    require(math.isfinite(age(full)) and age(full)>=-.5,"invalid full-ready timestamp")
    require(scoped(s) and s["state"].get("fixture_ready") is True,"not actual gameplay fixture")
    seed,scenario=scene
    require((s["seed"],s["scenario"],s["ready_epoch"])==(seed,scenario,epoch),"unexpected effective fixture/epoch")
    current={**c,"seed":seed,"scenario":scenario}
    ready_check(full,current,role,pid,root,nonce)
    require(full.get("player_id")==s["player_id"] and full.get("pawn_id")==s["pawn_id"] and
            full.get("pawn_epoch")==s["pawn_epoch"] and full.get("ready_epoch")==epoch and
            type(full.get("seq")) is int and 0<=full["seq"]<=s["seq"],"stale full-ready identity/epoch")
    require(writer["connection_id"]==s["player_id"] and writer["pawn_epoch"]==s["pawn_epoch"] and
            writer["ready_epoch"]==epoch,"writer observation from another epoch")
    require({clean_path(p) for p in full["writer_paths"]}=={clean_path(p) for p in paths},
            "native writer paths differ from observed paths")
    require(all(child(p,root).exists() for p in paths),"writer path disappeared")
    return True

def canvas_point(width,height,x,y,mode):
    require(type(width) is int and type(height) is int and width>0 and height>0,"invalid client rect")
    require(mode in ("sp","mp"),"layout mode")
    require(all(type(v) in (float,int) and math.isfinite(v) for v in (x,y)),"invalid hitbox")
    if mode=="mp":
        vw=min(width,height*16/9);vh=min(height,width*9/16)
        ox=(width-vw)/2;oy=(height-vh)/2
    else:vw,vh,ox,oy=width,height,0,0
    scale=min(1.,vw/500.,vh/700.)
    require(0<=x<500 and 0<=y<700,"outside HUD logical bounds")
    px,py=round(ox+x*scale),round(oy+y*scale)
    require(0<=px<width and 0<=py<height,"mapped point outside client")
    return (px,py),{"client":[width,height],"canvas":[ox,oy,vw,vh],"scale":scale}

def click_outcome(s,prior,key):
    """Only a new matching native click can attribute terminal status."""
    if not s or s["phase"]!="panel":return None
    p=s["state"].get("panel",{})
    if type(p.get("click_sequence")) is not int or p["click_sequence"]<=prior or p.get("last_click")!=key:
        return None
    status=p.get("status")
    if not isinstance(status,str):return None
    if key in ("Save","Load","Reset"):
        if status.startswith(key+": "):return status
        if key=="Reset" and status.startswith("APPLIED:"):return status
        if status.startswith(("DENIED","NOT_READY","CONFLICT","BUSY","DISABLED","IO_ERROR","APPLY_FAILED","ROLLBACK_FAILED","BAD_REQUEST","BAD_ID","BAD_DATA","BAD_PATH","CORRUPT","NOT_FOUND")):return status
        return None
    return status

def validate_runtime_config(c):
    require(c["map"]==MAP and c["scenario"] in SCENARIOS,"B2 exact sandbox scenario")
    require(c["profile"] in ("ephemeral","persistence"),"unapproved launch profile")
    if "cp19_bootstrap" in c:
        require(c["cp19_bootstrap"]=="CP19_ROLE_V2_INITIAL" and c["mode"]=="mp" and
                c["profile"]=="persistence" and c["display_profile"]=="observable" and
                (c["seed"],c["scenario"])==(847,"GP010A_Control") and
                c["ready_timeout_s"]<=500 and set(c["preprobes"])=={"host:1","client:1"} and
                isinstance(c.get("cp19_scratch_root"),str) and c["cp19_scratch_root"] and
                "Saved/PWGv3Persistence" in c["protected_paths"],
                "CP19 exact isolated initial-role profile required")
    require(c["display_profile"] in ("observable","benchmark"),"unapproved display profile")
    require(HEX.fullmatch(c["build"]["id"]),"build_id must be actual DLL SHA256")
    require("F8" in c["bindings"] and "MOUSE_LEFT" in c["bindings"],"panel bindings missing")
    require(not set(c["bindings"]) & {"TILDE","ALT","CTRL","TAB","ESC","F4","F9"},"unsafe or diagnostic binding")
    # The actual persistent HUD draft is observed at bootstrap; the runner
    # bounds physical seed edits to 100 clicks rather than guessing its default.
    require(c["build"]["files"].get("Plugins/AST_PWGv3/Binaries/Win64/UnrealEditor-AST_PWGv3.dll")==c["build"]["id"],"DLL identity mismatch")
    require(type(c.get("manual_focus_timeout_s",90)) is int and 5<=c.get("manual_focus_timeout_s",90)<=90,"focus timeout")
    if c["display_profile"]=="benchmark":
        res=c["benchmark_resolution"]
        require(isinstance(res,list) and len(res)==2 and all(type(n) is int and 320<=n<=3840 for n in res),
                "invalid benchmark resolution")
    require(isinstance(c["preprobes"],dict) and c["preprobes"],"preprobe references required")
    require(all(re.fullmatch(r"(standalone|host|client):(?:[1-9]|[1-9][0-9])",key) and
                isinstance(v,dict) and isinstance(v.get("directory"),str) and HEX.fullmatch(v["verified_sha256"]) and HEX.fullmatch(v["result_sha256"])
                for key,v in c["preprobes"].items()),"invalid preprobe reference")
    roles=("standalone",) if c["mode"]=="sp" else ("host","client")
    require(all(role+":1" in c["preprobes"] for role in roles),"initial role preprobes required")
    require(all(key.split(":")[0] in roles for key in c["preprobes"]),"unexpected role preprobe")
    return c

def proof_extension(proof,c):
    require(proof.get("profile")==c["profile"] and proof.get("display_profile")==c["display_profile"]
            and proof.get("preprobes")==c["preprobes"],"approval does not bind profile/preprobes")
    require(proof.get("writer_pilot_reviewed") is True,"D2 observer not reviewed")
    require(proof.get("seed")==c["seed"] and proof.get("scenario")==c["scenario"] and
            proof.get("port")==c["port"] and proof.get("build_files")==c["build"]["files"] and
            proof.get("bindings")==c["bindings"],"approval does not bind candidate launch configuration")
    if c["display_profile"]=="benchmark":
        require(proof.get("benchmark_resolution")==c["benchmark_resolution"],"benchmark approval mismatch")
    if c["profile"]=="persistence":
        require(proof.get("broker_reviewed") is True,"D2 broker not reviewed")
    if "cp19_bootstrap" in c:
        require(proof.get("cp19_bootstrap")==c["cp19_bootstrap"] and
                proof.get("cp19_scratch_root")==c["cp19_scratch_root"],
                "CP19 proof not bound to initial-role profile and scratch")

def probe_records(verified,result,root,c,role,attempt,raw_hash):
    require(verified.get("exit")==0 and verified.get("role")==role and verified.get("attempt")==attempt and
            verified.get("dll_sha")==c["build"]["id"] and clean_path(verified["root"])==clean_path(root)
            and verified.get("production_saves_match") is True,"preprobe mismatch")
    require(type(verified.get("pid")) is int and verified["pid"]>0 and result.get("pid")==verified["pid"]
            and isinstance(result.get("world"),str) and result["world"].startswith("/Temp/"),"preprobe process/world mismatch")
    require(all(result.get(k) is True for k in ("save","load","payload","delete")) and
            clean_path(result["root"])==clean_path(root/"Saved") and
            child(result["physical_file"],root/"Saved"/"SaveGames").parent==root/"Saved"/"SaveGames" and
            not Path(result["physical_file"]).exists(),"physical probe mismatch")
    require(verified["sha256"]==result["sha256"]==raw_hash and
            type(verified["size"]) is int and verified["size"]==result["size"] and verified["size"]>0,
            "preprobe payload mismatch")
    require(not (root/"attempt-reservation.json").exists() and not (root/"bridge").exists() and not (root/"d2-private").exists() and
            not (root/"launch.json").exists() and not (root/"UE.log").exists() and
            not (root/"Saved/PWGv3Persistence").exists(),"consumed role attempt")
    require((root/"Saved/SaveGames").is_dir() and not list((root/"Saved/SaveGames").rglob("*")),
            "role SaveGames not empty")
    return True

def broker_request(role,op,pid,run,nonce,seq,fields):
    require(role in ("host","standalone") and op in ("init","issue","redeem"),"broker gameplay/remote op forbidden")
    require(type(seq) is int and seq>0,"broker seq")
    names={"init":{"world_id"},"issue":{"connection_id","token","profile_id","persistent_player_id"},
           "redeem":{"connection_id","token"}}[op]
    require(set(fields)==names,"unexpected broker fields")
    for k,v in fields.items():
        require(isinstance(v,str) and re.fullmatch(r"[a-f0-9]{64}" if k=="token" else r"[a-f0-9]{32}",v),
                "invalid synthetic broker field: "+k)
    return dict(version=1,pid=pid,run_id=run,nonce=nonce,seq=seq,op=op,**fields)

def measurement_settings(settings):
    require(isinstance(settings,dict) and set(settings)=={"resolution","rhi","vsync","max_fps","quality"},
            "five exact native settings required")
    require(isinstance(settings["resolution"],str) and re.fullmatch(r"[1-9]\d*x[1-9]\d*",settings["resolution"]) and
            isinstance(settings["rhi"],str) and bool(settings["rhi"]),"invalid native resolution/RHI")
    require(all(type(settings[k]) in (int,float) and math.isfinite(settings[k]) for k in ("vsync","max_fps","quality")),
            "invalid native numeric settings")
    return settings

def measurement_ack(a,msg):
    for k in ("version","run_id","role","nonce","interval_id","op","condition"):
        require(type(a.get(k))==type(msg[k]) and a[k]==msg[k],"measurement ack identity: "+k)
    require(math.isfinite(age(a)) and age(a)>=-.5,"invalid measurement ack timestamp")
    require(a.get("status")=="PASS","actual native measurement failure: "+str(a.get("reason",a.get("status"))))
    require(a.get("phase")=="gameplay" and measurement_settings(a.get("actual_settings"))==msg["settings"],
            "actual native settings or phase mismatch")
    if msg["op"]=="measure_stop":
        w=a["window"]
        require(w.get("phase")=="gameplay" and w.get("contains_loading") is False and w.get("contains_menu") is False and
                type(w.get("frame_count")) is int and w["frame_count"]>0,"invalid closed CSV window")
        require(isinstance(a.get("csv_sha256"),str) and HEX.fullmatch(a["csv_sha256"]),"missing closed CSV hash")
        require(a.get("metrics_io_error") is False and a.get("settings_drift") is False and a.get("native_timeout") is False
                and a.get("e_world_hooks_at_close")==0,"native measurement close failed")
    return a

def store_transition(before,after,key,status):
    if key=="Save" and status=="Save: PASS":
        require(set(before)<set(after) and len(after)==len(before)+1 and
                all(after[k]==v for k,v in before.items()),"Save did not create one immutable generation")
    else:
        require(before==after,"unexpected persistence mutation")
    return True

def new_lifecycle_pair(rows,prior,operation):
    matches=[r for r in rows if r.get("operation_id") not in prior and r.get("operation")==operation]
    begin,end={"save":("save_begin","save_end"),"load":("load_begin","load_end"),"reset":("reset_request","input_ready")}[operation]
    starts=[r for r in matches if r.get("event")==begin]
    if len(starts)!=1:return None
    ends=[r for r in matches if r.get("operation_id")==starts[0]["operation_id"] and r.get("event")==end]
    failures=[r for r in matches if r.get("operation_id")==starts[0]["operation_id"] and
              (r.get("event")=="reset_failed" or r.get("event")==end and r.get("status")!="PASS")]
    require(not failures,"actual lifecycle failure: "+str(failures))
    if len(ends)!=1:return None
    a,z=starts[0],ends[0]
    require(type(a.get("mono_ms")) in (int,float) and type(z.get("mono_ms")) in (int,float)
            and 0<=a["mono_ms"]<=z["mono_ms"],"invalid lifecycle timing")
    return [a,z]

def render_profile(profile):
    require(isinstance(profile,dict),"missing actual render profile")
    measurement_settings(profile.get("settings"))
    require(type(profile.get("window_mode")) is int,"missing actual window mode")
    require(all(type(profile.get(k)) in (int,float) and math.isfinite(profile[k])
        for k in ("scalability_resolution_quality","r.ScreenPercentage","r.DynamicRes.OperationMode")),
        "missing actual render scale/dynamic resolution")
    return profile
