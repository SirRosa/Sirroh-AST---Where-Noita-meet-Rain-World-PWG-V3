"""Real Tk controls: no game process, keyboard injection or fake observations."""
import json, sys, time
from pathlib import Path
from ready_panel import ReadyStopMenu
out=Path(sys.argv[1]);out.mkdir(parents=True,exist_ok=False)
cfg=dict(title="Test Gotowy — bez gry", geometry="390x390+100+100", labels={"held":"Chwyt"}, stages={"CLIENT":["held"]})
m=ReadyStopMenu(out,"CP747-ready-test",cfg)
assert m.ready_button.instate(["disabled"])
assert m.capture_deadline(180) is None
m.set_stage("AWAIT_READY","Oczekiwanie na gotowość")
assert m.ready_button.instate(["!disabled"]) and m.finish.instate(["!disabled"])
# No elapsed-time countdown until the real control is invoked.
for _ in range(10):
    m.pump();time.sleep(.03)
    assert m.capture_deadline(180) is None
assert not (out/"operator-ready.json").exists()
m.ready_button.invoke()
t=m.ready_monotonic;deadline=m.capture_deadline(180)
assert deadline-t==180 and 179<deadline-time.monotonic()<=180
assert m.ready_button.instate(["disabled"])
m.ready_button.invoke();assert m.ready_monotonic==t
m.set_stage("CLIENT","180 sekund")
m.comment.insert("1.0","Łódź — próba przerwana")
m.finish.invoke()
assert m.stop and m.finish.instate(["disabled"])
sealed=m.seal(dict(run=m.run,status="STOP_OPERATOR"))
assert sealed["operatorObservation"]["ready"]["reason"]=="human_ready"
assert sealed["comment"]=="Łódź — próba przerwana"
m.finish_result(dict(run=m.run,status="STOP_OPERATOR"));m.close()
# Stop while waiting, without ever starting the clock.
wait=out/"stop-before-ready";wait.mkdir()
m=ReadyStopMenu(wait,"CP747-wait-stop",cfg);m.set_stage("AWAIT_READY","Oczekiwanie")
m.finish.invoke();assert m.stop and m.capture_deadline(180) is None
assert not (wait/"operator-ready.json").exists()
m.seal(dict(run=m.run,status="STOP_OPERATOR"));m.finish_result(dict(run=m.run,status="STOP_OPERATOR"));m.close()
print("READY_GATE_WIDGET_PASS countdown=180 duplicate=blocked pre_ready_stop=PASS UTF8=PASS",flush=True)
