"""Trusted fixture process, started only through containment gate. Not gameplay."""
import os, subprocess, sys, time
from pathlib import Path
from protocol import *
def main():
    if sys.stdin.buffer.read(1)!=b"G": return 90
    root=clean_path(sys.argv[1]); ctrl=root/"auto-control"
    parent=os.getppid(); p=None
    spec=read(root/"launch.json"); ident={**spec["identity"],"pid":os.getpid()}
    behavior=spec["behavior"]
    if behavior=="exit": return 17
    if behavior=="descendant":
        p=subprocess.Popen([sys.executable,"-c","import time; time.sleep(120)"],stdin=subprocess.DEVNULL)
        publish(root/"descendant.json",{"pid":p.pid})
    if behavior=="delay": time.sleep(.35)
    def supervisor_alive():
        if os.name!="nt" and os.getppid()!=parent:return False
        paths=sorted(root.parents[2].glob("heartbeat-*.json"))
        if not paths:return False
        hb=read(paths[-1]);return hb["run_id"]==ident["run_id"] and -250<=unix_ms()-hb["unix_ms"]<=2500
    def stop_requested():
        path=ctrl/"stop.request"
        return path.exists() and read(path)=={"run_id":ident["run_id"],"nonce":ident["nonce"]}
    if behavior=="never":
        while supervisor_alive() and not stop_requested():time.sleep(.05)
        return 91
    saved=root/"Saved"; saved.mkdir()
    (saved/"fixture.txt").write_text("fixture writer",encoding="utf-8")
    held=None; deadline=0; pos=0; seq=0; last=0; slot=0
    start=time.monotonic(); player=ident["role"]+"-fixture"
    while time.monotonic()-start<120:
        now=time.monotonic()
        if not supervisor_alive() or stop_requested():
            if held:print("shutdown_release",held,flush=True)
            if p is not None:
                p.terminate();p.wait(timeout=3)
            print("fixture_shutdown",flush=True)
            return 0
        if held and now>=deadline:
            print("lease_expired",held,flush=True); held=None
        if held: pos+=1 if held=="right" else -1
        seq+=1
        s={**ident,"seq":seq,"tick":seq,"unix_ms":unix_ms(),"utc":utc(),"phase":"gameplay",
           "player_id":player,"pawn_id":player+":1","pawn_epoch":1,"ready_epoch":1,
           "possessed":True,"input_enabled":True,"local_owned":True,"mapping_ready":True,
           "actual_user_dir":str(root),"actual_saved_dir":str(saved),"actual_log":str(root/"role.log"),
           "legacy_writers_active":False,"writer_paths":[str(saved)],
           "peer_role":{"host":"client","client":"host","standalone":None}[ident["role"]],
           "state":{"position":pos,"held":held,"process_cpu_s":time.process_time()}}
        if behavior=="stale": s["unix_ms"]-=10000
        if behavior=="wrong_nonce": s["nonce"]="wrong"
        publish(ctrl/("state-%06d.json"%seq),s)
        path=ctrl/("command-%06d.json"%(slot+1))
        if path.exists():
            slot+=1
            try:
                c=read(path); reason=command_reason(c,ident,s,last)
            except Exception as e:
                c={}; reason="malformed: "+str(e)
            if reason=="accepted":
                last=c["command_seq"]
                if c["op"] in ("press","hold"):
                    held=c["action"]; deadline=time.monotonic()+c["lease_ms"]/1000
                else: held=None
                print("action",slot,c["op"],c["action"],seq,flush=True)
            a={**ident,"file_seq":slot,"command_seq":c.get("command_seq"),
               "pawn_id":s["pawn_id"],"pawn_epoch":s["pawn_epoch"],"ready_epoch":s["ready_epoch"],
               "accepted":reason=="accepted","reason":reason,"observed_tick":seq}
            publish(ctrl/("ack-%06d.json"%slot),a)
        if behavior=="mutate":
            # Only generated disposable fixture protected file, never user paths.
            (root.parents[2]/"protected"/"sentinel.txt").write_text("changed",encoding="utf-8")
        time.sleep(.04)
    return 92
if __name__=="__main__": sys.exit(main())
