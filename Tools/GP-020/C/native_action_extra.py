from preflight import *
import sys,time,ctypes,os,msvcrt
from datetime import datetime,timezone
B=P/"Saved/ChatGPT/PWGv3/GP-010/20261130-GP020C-MP03"
F=B/"GP-010-F";OUT=F/"regression-mp-1"
sys.path.insert(0,str(F))
from win import Windows
from core import Input,require
w=Windows();orig=w.vk
w.vk=lambda key:0x61 if key=="NumPadOne" else orig(key)
class Existing:
 def __init__(self,pid):self.pid=pid
 def poll(self):
    handle=ctypes.windll.kernel32.OpenProcess(0x1000,False,self.pid)
    if not handle:return -1
    code=ctypes.c_ulong()
    try:
        if not ctypes.windll.kernel32.GetExitCodeProcess(handle,ctypes.byref(code)):return -1
        return None if code.value==259 else code.value
    finally:ctypes.windll.kernel32.CloseHandle(handle)
def read_json(path):
    for _ in range(5):
        try:return json.loads(path.read_text(encoding="utf-8-sig"))
        except (OSError,ValueError):time.sleep(.03)
    return None
def events():
    try:return [json.loads(x) for x in (OUT/"events.jsonl").read_text().splitlines() if x.strip()]
    except (OSError,ValueError):return []
def log(e):
    with (OUT/"native-ragdoll-extra-input.jsonl").open("a",encoding="utf-8") as f:f.write(json.dumps(dict(utc=time.time(),**e))+"\n")
    print(json.dumps(e),flush=True)
role=B/"GP-010-B/roles/host/1"
client=B/"GP-010-B/roles/client/1"
end=time.monotonic()+210
while time.monotonic()<end:
    es=events()
    if any(x.get("kind") in ("failure","final","closed") for x in es):raise RuntimeError("owner stopped")
    f9=next((x for x in reversed(es) if x.get("kind")=="input_event" and x.get("event",{}).get("code")=="F9" and x["event"].get("down")==False),None)
    if f9:
        # The owner is now in a documented 6 s observe-only phase. The
        # F9 up is the release boundary. No key-down outside first 1.5 s.
        if time.time()-f9["utc"]>1.5:raise RuntimeError("missed input window")
        break
    time.sleep(.05)
else:raise RuntimeError("owner did not reach phase")
guard()
q=read_json(role/"bridge/input-ready.json");s=read_json(role/"bridge/state.json");c=read_json(client/"bridge/input-ready.json")
require(q and s and c and s["pawn_id"]==q["pawn_id"] and s["ready_epoch"]==q["ready_epoch"],"fresh ready identity")
for a in (q,s,c):
 require(a["run_id"]=="20261130-GP020C-MP03" and a["build_id"]=="b0cf22314563360ae3204e46dd04982ee370dc3c6628a6586dd6c8560ca10690","run/build")
require(s["state"]["dynamic2d"]["native_reference"] and not s["state"]["dynamic2d"]["active"],"not exclusive native reference")
require(s["state"]["native_ast"]["applied_profile"]=="Kinematic" and s["state"]["native_ast"]["ragdoll_keys"]==["NumPadOne"],"wrong actual profile/action")
require(s["state"]["position_cm"]["x"]<-1000 and s["state"]["grounded"],"not safe runway")
pid=q["pid"];hwnd=f9["event"]["hwnd"]
require(f9["event"]["pid"]==pid and w.foreground()==hwnd and w.owner(hwnd)==pid,"actual foreground ownership")
require(time.time()-f9["utc"]<1.5,"missed idle window")
inp=Input(w,Existing(pid),hwnd,log,guard)
inp.hold(["NumPadOne"],.12)
begin=time.monotonic();last=-1;shot=False
while time.monotonic()-begin<3.6:
    a=read_json(role/"bridge/state.json");b=read_json(client/"bridge/state.json")
    if a and b and a["seq"]!=last:
        last=a["seq"]
        require(a["pid"]==pid and a["run_id"]==q["run_id"] and a["pawn_id"]==q["pawn_id"],"identity drift")
        row={"t":time.monotonic()-begin,"h":a,"c":b}
        with (OUT/"00-native-ragdoll-extra.jsonl").open("a",encoding="utf-8") as f:f.write(json.dumps(row)+"\n")
        if not shot and (a["state"]["movement_state"].lower()=="ragdoll" or a["state"]["native_ast"]["applied_profile"]=="Ragdoll"):
            if w.foreground()==hwnd and w.owner(hwnd)==pid:
                w.capture(hwnd,OUT/"00-native-ragdoll-extra-during.png");shot=True
    time.sleep(.05)
print("EXTRA_NATIVE_ACTION_DONE",flush=True)
