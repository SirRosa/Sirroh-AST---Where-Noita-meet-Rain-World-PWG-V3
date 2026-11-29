import json,hashlib
from pathlib import Path
from b2_bridge import measurement_ack,render_profile
from core import csv_metrics,metric_records
R=Path(__file__).resolve().parent
E=R.parent
assert hashlib.sha256((R/"core.py").read_bytes()).hexdigest()=="6cd31020cce6f9b9f904577de08b23a652b656c67c4c656b7b95ab0a60d91941"
assert hashlib.sha256((R/"b2_bridge.py").read_bytes()).hexdigest()=="faf389232582ce8477d7013b057394e75d8ee805642b218d7ceb15d688503174"
def read(p):return json.loads(p.read_text(encoding="utf-8-sig"))
def digest(p):return hashlib.sha256(p.read_bytes()).hexdigest()
root=E.parent/"GP-010-B"/"roles"/"standalone"/"5"/"bridge"
out=[]
for request in sorted((root/"requests").glob("*.json")):
 msg=read(request);ack=read(root/"acks"/request.name)
 if msg["interval_id"]=="mixed-menu" and msg["op"]=="measure_stop":
  assert ack["status"]=="FAIL" and ack["window"]["contains_menu"] is True
  assert ack["window"]["contains_loading"] is False and ack["window"]["phase"]=="invalid"
  assert ack["e_world_hooks_at_close"]==0 and ack["metrics_io_error"] is False and ack["settings_drift"] is False
  assert digest(Path(ack["csv_path"]))==ack["csv_sha256"]
  try:measurement_ack(ack,msg)
  except RuntimeError as err:
   assert "actual native measurement failure" in str(err)
   out.append(dict(id=msg["interval_id"],op=msg["op"],verdict="EXPECTED_REJECTION",frames=ack["window"]["frame_count"],csv_sha256=ack["csv_sha256"]))
  else:raise RuntimeError("mixed accepted")
  continue
 measurement_ack(ack,msg);render_profile(ack["actual_render_profile"])
 row=dict(id=msg["interval_id"],op=msg["op"],verdict="PASS")
 if msg["op"]=="measure_stop":
  start=read(root/"acks"/(msg["interval_id"]+"-measure_start.json"))
  assert start["actual_render_profile"]==ack["actual_render_profile"]
  csv=Path(ack["csv_path"]);assert csv==root/"csv"/(msg["interval_id"]+".csv")
  assert digest(csv)==ack["csv_sha256"]
  parsed=csv_metrics(csv,"gameplay")
  assert parsed["metrics"]["FrameTime"]["n"]==ack["window"]["frame_count"] and digest(csv)==ack["csv_sha256"]
  records=[json.loads(line) for line in (root/"metrics.jsonl").read_text(encoding="utf-8").splitlines() if line.strip()]
  metrics=metric_records(records,"standalone",msg["nonce"],"gameplay",msg["interval_id"])
  assert metrics["rejected"]==0
  row.update(frames=ack["window"]["frame_count"],csv_sha256=ack["csv_sha256"],frame=parsed["metrics"]["FrameTime"],network_status=metrics["network_status"])
 out.append(row)
assert sum(x["verdict"]=="PASS" for x in out)==3
assert sum(x["verdict"]=="EXPECTED_REJECTION" for x in out)==1
(R/"actual-mixed-review.json").write_text(json.dumps(out,indent=2))
for r in out:print(json.dumps(r))
print("B2A_MIXED_REVIEW_PASS=3 EXPECTED_REJECTION=1")