"""Exercise the actual Tk panel, not a JSON mock; never starts the game."""
import argparse
import json
from pathlib import Path
from trial_panel import StopMenu, durable_bytes, split_log

parser = argparse.ArgumentParser()
parser.add_argument("out", type=Path)
parser.add_argument("--inspect", action="store_true", help="Leave the real panel open until its stop button is pressed.")
args = parser.parse_args()
args.out.mkdir(parents=True, exist_ok=False)
config = json.loads((Path(__file__).parent / "beam.example.json").read_text(encoding="utf-8"))
config.update(title="PWG — test panelu", geometry="390x390+100+100")
menu = StopMenu(args.out, "CP733-panel-unicode", config)
menu.set_stage("VISUAL", "Test kontrolki: wprowadź komentarz i zakończ próbę.")
comment = "Zażółć gęślą jaźń — belka widoczna.\nŁódź, Śląsk; próba przerwana."
# Use real Text and Checkbutton widgets. Do not write a fake observation file.
menu.buttons["mesh_host"].invoke()
menu.comment.insert("1.0", comment)
menu.pump()
assert json.loads((args.out / "operator-observations.json").read_text(encoding="utf-8"))["comment"] == comment
print("PANEL_WIDGETS_READY", flush=True)
if args.inspect:
    import time
    deadline = time.monotonic() + 120
    while not menu.stop and time.monotonic() < deadline:
        menu.pump()
        time.sleep(.05)
    if not menu.stop:
        menu.finish.invoke()
else:
    menu.finish.invoke()
request = json.loads((args.out / "operator-stop.json").read_text(encoding="utf-8"))
# In inspect mode a human may edit the real controls; preserve their actual
# text instead of treating a legitimate change as a fixture mismatch.
expected_comment = menu.snapshot()["comment"] if args.inspect else comment
expected_checks = menu.snapshot()["checked"]
assert request["comment"] == expected_comment and request["checked"] == expected_checks
if not args.inspect:
    assert request["checked"]["mesh_host"] and not request["checked"]["mesh_client"]
assert request["run"] == menu.run and request["reason"] == "human_stop"
prefix_hash = durable_bytes(args.out / "sample-before-close.log", b"before\n")
sealed = menu.seal(dict(run=menu.run, status="STOP_OPERATOR", reason="test human stop", logSHA256=prefix_hash))
# Read the persisted result while the actual window is still alive.
before = json.loads((args.out / "before-close.json").read_text(encoding="utf-8"))
assert before == sealed and before["comment"] == expected_comment and before["operator"] == expected_checks
assert before["status"] == "STOP_OPERATOR" and before["run"] == menu.run
assert menu.root.winfo_exists()
print("UNICODE_AND_STOP_SAVED_BEFORE_CLOSE", flush=True)
assert split_log(b"before\n", b"before\nafter\n") == b"after\n"
assert split_log(b"x", b"y") is None
result = menu.finish_result(dict(run=menu.run, status="STOP_OPERATOR", cleanupClean=True))
menu.close()
assert json.loads((args.out / "runtime-result.json").read_text(encoding="utf-8")) == result
assert result["comment"] == expected_comment and result["operator"] == expected_checks and result["status"] == "STOP_OPERATOR"
print("PANEL_ACTUAL_WIDGET_STOP_RESULT_PASS", flush=True)
