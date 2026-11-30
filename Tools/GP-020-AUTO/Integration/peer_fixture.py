"""Independent real OS peer process for B wire integration; NOT Unreal/AST."""
import sys, os, time, math
from pathlib import Path
from transport import *
from core import write_json
from PIL import Image,ImageDraw
from b2_bridge import MAP,PAWN,GI,retry_read

def snapshot(path):
    if os.name=='nt':
        from win_contained import PassiveFiles
        return retry_read(path,PassiveFiles().shared_bytes)
    return retry_read(path,Path.read_bytes)

MOVE="/Fixture/Move";JUMP="/Fixture/Jump";WALK="/Fixture/Walk"
def main(root):
    root=clean_path(root);spec=read(root/"fixture-launch.json")
    ident={**spec["identity"],"pid":os.getpid()};other="client" if ident["role"]=="host" else "host"
    ctrl=root/"auto-control";bridge=root/"bridge";(root/"Saved/SaveGames").mkdir(parents=True)
    (root/"UE.log").write_text("SIMULATED SCHEMA ONLY; NOT UE\n")
    seq=0;last=0;dispatch=0;transport=0;held={};x=0.;z=0.;velocity=0.;walk=False;draw=0;lastcap=0;last_reason="";route=False
    limit=time.monotonic()+45; peer_cache=None
    while time.monotonic()<limit:
        if (root/"stop.request").exists():return 0
        now=time.monotonic();held={k:v for k,v in held.items() if v>now}
        direction=int("D" in held)-int("A" in held)
        gait="Sprint" if "LeftShift" in held else "Walk" if walk else "Run"
        velocity=direction*{"Walk":165,"Run":375,"Sprint":585}[gait];x+=velocity*.04
        if "SpaceBar" in held:z=min(100.,z+12)
        else:z=max(0.,z-20)
        seq+=1;draw+=1
        st={"position_cm":{"x":x,"y":0.,"z":z},"velocity_cm_s":{"x":velocity,"y":0.,"z":0.},
            "grounded":z==0.,"authority":ident["role"]=="host","net_role":"ROLE_Authority" if ident["role"]=="host" else "ROLE_AutonomousProxy",
            "fix001":{"pawn_local":True,"gait":gait,"anim_gait":gait,"MaxSpeedOverride":str({"Walk":165,"Run":375,"Sprint":585}[gait])},
            "input_chain":{"key_a":"A" in held,"key_d":"D" in held,"action_magnitudes":{MOVE:abs(direction),JUMP:int("SpaceBar" in held),WALK:int("LeftControl" in held)},
                "mover_world_input":{"x":direction,"y":0,"z":0}},
            "auto_native":{"attempt":1,"input_backend":"native_key","display":"offscreen_rendered","injection_layer":"game_viewport_fkey",
                "frame":seq,"draw_count":draw,"last_command_seq":last,"last_dispatch_seq":dispatch,"held_count":len(held),
                "fault":False,"last_reason":last_reason,"last_controller_route_observed":route,"last_viewport_handled":False,"slate_offscreen":True},
            "physical_probe":True,"imc_active":True,"legacy_actor_count":0,"pawn_class":PAWN,"game_instance":GI,"panel_open":False,
            "fixture_ready":True,"persistence_enabled":False,"peers":[]}
        otherfile=root.parents[1]/other/"1/bridge/state.json"
        if otherfile.exists():
            s=snapshot(otherfile)
            if s:peer_cache=(time.monotonic(),s)
        if peer_cache and time.monotonic()-peer_cache[0]<.5:
            s=peer_cache[1];st["peers"].append({"player_id":s["player_id"],"pawn_epoch":s["pawn_epoch"],
                "position_cm":s["state"]["position_cm"],"net_role":s["state"]["net_role"],"fixture_peer_seq":s["seq"]})
        s={**ident,"version":1,"map":MAP,"commit":spec["commit"],"build_id":spec["build_id"],"seed":1000,
            "scenario":"GP010A_Control","seq":seq,"utc":utc(),"phase":"gameplay","possessed":True,"input_enabled":True,
            "player_id":ident["role"]+"-fixture","state":st,"evidence_scope":"WIRE_FIXTURE_ONLY"}
        write_json(bridge/"state.json",s,status_publication=True)
        if seq==1:
            full={**s,"kind":"input_ready","actual_user_dir":str(root),"actual_saved_dir":str(root/"Saved"),
                "actual_log":str(root/"UE.log"),"writer_paths":[str(root/"Saved/SaveGames")],"legacy_writers_active":False}
            publish(bridge/"input-ready.json",full)
        path=ctrl/("request-%06d.json"%(transport+1))
        if path.exists():
            r=read(path);transport+=1;q=r["command_seq"];accepted=False
            op=r["op"];key=r["key"];age=unix_ms()-r["issued_utc_ms"]
            if any(r[k]!=ident[k] for k in ("run_id","role","nonce","pid","attempt")):reason="identity"
            elif q<=last:reason="replay_or_sequence"
            elif any(r[k]!=ident[k] for k in ("pawn_id","pawn_epoch","ready_epoch")):reason="epoch"
            elif r["phase"]!="gameplay":reason="not_gameplay_ready"
            elif age>=r["ttl_ms"] or age< -250:reason="expired_or_clock"
            elif op in ("hold","press","release") and key not in KEYS:reason="key_or_lease"
            else:
                last=q;accepted=True;reason="dispatched"
                if op in ("hold","press"):
                    if key=="LeftControl" and key not in held:walk=not walk
                    held[key]=time.monotonic()+min(r["lease_ms"],r["ttl_ms"]-max(0,age))/1000
                    dispatch=q;route=True
                elif op=="release":held.pop(key,None);dispatch=q
                elif op=="cancel":held.clear();dispatch=q;reason="cancelled"
                elif op=="capture":reason="viewport_readback"
                else:raise RuntimeError("fixture unknown op")
                last_reason=reason
            ack={**ident,"version":1,"transport_seq":transport,"command_seq":q,"accepted":accepted,"reason":reason,
                "frame":seq,"state_seq":seq,"utc_ms":unix_ms(),"injection_layer":"game_viewport_fkey"}
            if accepted and op=="capture":
                im=Image.new("RGB",(320,180),(8,12,16));d=ImageDraw.Draw(im);d.rectangle((int(x)%200,30,int(x)%200+40,100),fill=(160,90,seq%255))
                png=ctrl/("frame-%06d.png"%transport);im.save(png)
                ack.update(capture_kind="game_viewport",file=png.name,sha256=digest(png),bytes=png.stat().st_size,
                    width=320,height=180,draw_frame=seq,requested_state_seq=seq,camera="fixture-camera",rhi="D3D12")
            publish(ctrl/("ack-%06d.json"%transport),ack)
        if spec.get("mutate"):
            (root.parents[2]/"protected"/"sentinel.txt").write_text("changed")
        time.sleep(.04)
    return 17
if __name__=="__main__":sys.exit(main(Path(sys.argv[1])))
