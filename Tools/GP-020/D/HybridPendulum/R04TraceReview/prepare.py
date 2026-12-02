# H-owned reciprocal patch proposal for exact existing CP89 reader.
# Run only in disposable CI peer checkout, never live or on peer branch.
import subprocess,sys
from pathlib import Path
peer=Path(sys.argv[1]).resolve()
def git(*a):
    return subprocess.check_output(["git","-C",str(peer),*map(str,a)],text=True).strip()
if git("rev-parse","HEAD")!="a54add9097354f871a7f28a75c02fe71abf99da9":raise SystemExit("peer pin mismatch")
p=peer/"Tools/GP-020/D/J3AttachedRuntimeEvidence/review.py"
if git("hash-object",p)!="54d1ea47bb340a903fd8724d0530b00826b15dec":raise SystemExit("CP89 blob mismatch")
s=p.read_text(encoding="utf-8")
def once(a,b):
    global s
    if s.count(a)!=1:raise SystemExit("CP89 patch anchor "+a[:80])
    s=s.replace(a,b)
here=Path(__file__).resolve().parent
once("J3H_NP_ARCHIVE|J3H_NP_SERIALIZE_REFUSED|","J3H_NP_TRACE|J3H_NP_OUTPUT|J3H_NP_TICK|J3H_NP_VIEW|J3H_NP_REP_PROPERTY|J3H_NP_ARCHIVE|J3H_NP_SERIALIZE_REFUSED|")
once("def events(text, compact_np5=False):","def events(text, compact_np5=False, send_trace=False):")
once("        if tag in COMPACT_TAGS and not compact_np5:","        if tag in SEND_TRACE_TAGS and not send_trace:\n            continue\n        if tag in COMPACT_TAGS and not compact_np5:")
once("def analyze(host_text, client_text, epoch, host_player, client_player, host_key, client_key, windows=(), compact_np5=False):",(here/"extension.py").read_text(encoding="utf-8")+"def analyze(host_text, client_text, epoch, host_player, client_player, host_key, client_key, windows=(), compact_np5=False, send_trace=False):")
once("    H,C = events(host_text,compact_np5),events(client_text,compact_np5)","    compact_np5=compact_np5 or send_trace\n    H,C = events(host_text,compact_np5,send_trace),events(client_text,compact_np5,send_trace)")
once('    return {"compact_np5": compact_archive(H,C,epoch,client_key) if compact_np5 else None,','    archive=compact_archive(H,C,epoch,client_key) if compact_np5 else None\n    return {"compact_np5": archive,\n            "send_trace":send_trace_inventory(H,C,epoch,client_player,client_key,origin,final_frame,archive) if send_trace else None,')
once('    a=p.parse_args()','    p.add_argument("--send-trace",action="store_true",help="Inventory sampled R04 trace, not an actual send receipt")\n    a=p.parse_args()')
once("compact_np5=a.compact_np5)","compact_np5=a.compact_np5,send_trace=a.send_trace)")
p.write_bytes(s.encode("utf-8"))
(p.parent/"test_send_trace.py").write_bytes((here/"test_send_trace.py").read_bytes())
print("H_CP96_EXISTING_CP89_PATCH_READY")
