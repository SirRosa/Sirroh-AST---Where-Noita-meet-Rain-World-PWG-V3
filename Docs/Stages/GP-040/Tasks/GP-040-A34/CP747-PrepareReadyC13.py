from pathlib import Path
import json, hashlib, shutil
root=Path("D:/0 Sirro/Reports/GP-040-A")
p=Path("D:/PWG");report=Path(__file__).parent
def sha(f):return hashlib.sha256(f.read_bytes()).hexdigest()
prior=root/"CP746/ManualBody4Mutation.py"
assert sha(prior)=="84a70c60a84ded722bf8048e043fbfb1f5f50e27a50f793e2acfd336fc692164"
data=prior.read_text(encoding="utf-8-sig")
def sub(a,b):
 global data
 assert data.count(a)==1,a
 data=data.replace(a,b)
sub("from trial_panel import StopMenu,atomic,durable_bytes,split_log","from trial_panel import atomic,durable_bytes,split_log\nfrom ready_panel import ReadyStopMenu")
sub("CP746-NP10-MANUAL-BODY4-","CP747-NP10-MANUAL-BODY4-") if data.count("CP746-NP10-MANUAL-BODY4-")==1 else None
# The previous script contains the run and output directory strings separately.
data=data.replace("CP746-NP10-MANUAL-BODY4-","CP747-NP10-MANUAL-BODY4-")
assert "CP746-NP10-MANUAL-BODY4-" not in data and data.count("CP747-NP10-MANUAL-BODY4-")==2
sub("'Tools/GP-040/analyze-ik-contact.py','Tools/ManualTrial/c13.example.json'","'Tools/GP-040/analyze-ik-contact.py','Tools/ManualTrial/c13.ready.json','Tools/ManualTrial/ready_panel.py'")
sub("menu=StopMenu(out,run,readjson(p/'Tools/ManualTrial/c13.example.json'))","menu=ReadyStopMenu(out,run,readjson(p/'Tools/ManualTrial/c13.ready.json'))")
start=data.index(" menu.set_stage('CLIENT','Prawe okno:")
end=data.index(" held=None",start)
data=data[:start]+''' # Readiness is an explicit human action, not an engine-start timestamp.
 # The runner keeps both processes live and permits a controlled stop.
 # No capture deadline and no missing-grip verdict while waiting.
 menu.set_stage('AWAIT_READY','Oba okna gotowe. Kliknij Gotowy, gdy możesz przełączyć fokus. Prawe okno: D do ok. x540, puść D; następnie SPACE + D do Body4. Po chwycie puść klawisze.')
 log('MANUAL_READY',host_pid=h['proc'].pid,client_pid=c['proc'].pid,player=client_id,pawnEpoch=client_epoch,
     instruction='Both windows ready. Click Gotowy in panel to start 180 seconds; then right client only: D to x~540 (stop), SPACE+D toward Body4. Host stays still. No automatic gameplay.')
 while menu.ready_request is None:
  check_operator()
  for q in roles:
   assert q['proc'].poll() is None,'UE exited while waiting for operator readiness'
  faults()
  time.sleep(.15)
 check_operator()
 deadline=menu.capture_deadline(180)
 assert deadline is not None
 verdict['operatorReady']=dict(menu.ready_request,captureSeconds=180)
 log('MANUAL_CAPTURE_STARTED',**verdict['operatorReady'])
 menu.set_stage('CLIENT','180 sekund od kliknięcia Gotowy. Prawe okno: D do x540, puść D; SPACE + D do Body4. Po chwycie puść klawisze.')
 # Only an actual offer created after the operator's readiness can trigger
 # mutation. Timestamp is the game log UTC, not the observer's poll time.
 ready_utc=datetime.datetime.fromisoformat(menu.ready_request['utc'])
 def after_ready(line):
  stamp=re.match(r"\\[(\\d{4}\\.\\d{2}\\.\\d{2}-\\d{2}\\.\\d{2}\\.\\d{2}:\\d{3})\\]",line)
  if not stamp:return False
  t=datetime.datetime.strptime(stamp[1],'%Y.%m.%d-%H.%M.%S:%f').replace(tzinfo=datetime.timezone.utc)
  return t>=ready_utc
''' .replace(r"\\", "\\")+data[end:]
# Use actual raw log timestamps and only offers after the click. UE logs UTC
# verified from previous CP746 time and device offset, not local UI time.
sub("  offers=[fields(l) for l in rows(h,'GP040_NATIVE_CATCH_OFFER ') if 'player='+str(client_id)+' ' in l]",'''  offers=[fields(l) for l in native(h).splitlines() if 'GP040_NATIVE_CATCH_OFFER ' in l and 'Command Line:' not in l and 'player='+str(client_id)+' ' in l and after_ready(l)]''')
sub("MANUAL_NOT_RUN: no eligible observed Body4 Attached within 60 seconds","MANUAL_NOT_RUN: no eligible observed Body4 Attached within 180 seconds after operator readiness")
assert data.count("deadline=menu.capture_deadline(180)")==1 and "deadline=time.monotonic()+60\n held=None" not in data
assert data.count("PostMessageW(hwnd,0x10,0,0)")==1
assert not any(x in data for x in ("0x100","0x101","SendInput","keybd_event","mouse_event","-PWGv3GP040Capture"))
compile(data,str(report/"ManualBody4Mutation.py"),"exec")
with (report/"ManualBody4Mutation.py").open("x",encoding="utf-8") as f:f.write(data)
shutil.copyfile(root/"CP746/C13Witness.py",report/"C13Witness.py")
print("READY_OBSERVER_PREPARED",sha(report/"ManualBody4Mutation.py"),sha(report/"C13Witness.py"),sha(p/"Tools/ManualTrial/ready_panel.py"),sha(p/"Tools/ManualTrial/c13.ready.json"),flush=True)
