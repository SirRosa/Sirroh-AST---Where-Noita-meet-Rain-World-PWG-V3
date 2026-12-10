"""Human-only Beam trial control. No game input, process control or video."""
import datetime,hashlib,json,os,pathlib,tkinter as tk
from tkinter import ttk

LABELS={
 "mesh_host":"Belka widoczna — host (lewe okno)",
 "mesh_client":"Belka widoczna — klient (prawe okno)",
 "client_anim_local":"Klient balansuje — prawe okno",
 "client_anim_remote":"Klient balansuje — lewe okno",
 "host_anim_local":"Host balansuje — lewe okno",
 "host_anim_remote":"Host balansuje — prawe okno",
}
def utc():return datetime.datetime.now(datetime.timezone.utc).isoformat()
def atomic(path,data):
 path=pathlib.Path(path);tmp=path.with_name(path.name+".tmp")
 with tmp.open("w",encoding="utf-8") as f:
  json.dump(data,f,indent=2,ensure_ascii=True);f.flush();os.fsync(f.fileno())
 os.replace(tmp,path)
def durable_bytes(path,data):
 with pathlib.Path(path).open("xb") as f:
  f.write(data);f.flush();os.fsync(f.fileno())
 return hashlib.sha256(data).hexdigest()
def split_log(before,after):
 if not after.startswith(before):return None
 return after[len(before):]

class StopMenu:
 def __init__(self,out,run):
  self.out=pathlib.Path(out);self.run=run
  self.stop=False;self.request=None;self.checked={k:False for k in LABELS};self.events=[]
  self.stage="STARTUP";self.root=tk.Tk();self.root.title("PWG — próba Beam")
  self.root.attributes("-topmost",True);self.root.geometry("350x260+8+650")
  self.root.protocol("WM_DELETE_WINDOW",self.request_stop)
  self.root.bind("<Escape>",lambda event:self.request_stop())
  self.notice=tk.StringVar(value="Rozruch. Nie steruj postacią.")
  ttk.Label(self.root,textvariable=self.notice,wraplength=330).pack(anchor="w",padx=8,pady=4)
  self.vars={};self.buttons={}
  for k,label in LABELS.items():
   v=tk.BooleanVar(value=False);self.vars[k]=v
   b=ttk.Checkbutton(self.root,text=label,variable=v,command=lambda k=k:self.confirm(k))
   b.pack(anchor="w",padx=8);self.buttons[k]=b
   b.state(["disabled"])
  self.finish=ttk.Button(self.root,text="Zakończ próbę i zapisz wynik",command=self.request_stop)
  self.finish.pack(fill="x",padx=8,pady=8)
  self.persist();self.pump()
 def persist(self):
  atomic(self.out/"operator-observations.json",dict(run=self.run,stage=self.stage,checked=self.checked,events=self.events,request=self.request))
 def set_stage(self,stage,message):
  self.stage=stage;self.notice.set(message)
  active={"VISUAL":("mesh_host","mesh_client"),"CLIENT":("mesh_host","mesh_client","client_anim_local","client_anim_remote"),"HOST":tuple(LABELS)}.get(stage,())
  for k,b in self.buttons.items():b.state(["!disabled"] if k in active else ["disabled"])
  self.persist();self.pump()
 def confirm(self,key):
  if self.stop:return
  self.checked[key]=bool(self.vars[key].get())
  self.events.append(dict(utc=utc(),stage=self.stage,check=key,observed=self.checked[key]))
  self.persist()
 def request_stop(self):
  if self.stop:return
  # Persist the human request BEFORE the observer stops or either game exits.
  request=dict(utc=utc(),run=self.run,stage=self.stage,reason="human_stop")
  atomic(self.out/"operator-stop.json",request)
  self.request=request;self.stop=True;self.notice.set("Zapisywanie dowodów i zamykanie sesji.")
  self.finish.state(["disabled"])
  self.persist()
 def pump(self):
  self.root.update_idletasks();self.root.update()
 def close(self):
  self.root.destroy()

if __name__=="__main__":
 # Test the actual panel's own callback and durable prefix logic only.
 # This does not open or operate Unreal or any game window.
 import sys
 out=pathlib.Path(sys.argv[1]);out.mkdir(exist_ok=False)
 m=StopMenu(out,"CP729-control-test")
 m.set_stage("VISUAL","Test kontrolki")
 m.buttons["mesh_host"].invoke()
 assert json.loads((out/"operator-observations.json").read_text())["checked"]["mesh_host"]
 m.finish.invoke()
 q=json.loads((out/"operator-stop.json").read_text())
 assert m.stop and q["reason"]=="human_stop" and q["stage"]=="VISUAL"
 assert durable_bytes(out/"pre.log",b"before\n")==hashlib.sha256(b"before\n").hexdigest()
 assert split_log(b"before\n",b"before\nafter\n")==b"after\n" and split_log(b"x",b"y") is None
 m.close();print("BEAM_MENU_CALLBACK_AND_PREFIX_PASS",flush=True)
