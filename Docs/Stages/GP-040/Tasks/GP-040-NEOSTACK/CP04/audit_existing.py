"""Read-only evidence audit. No UE, no Lua execution, no profile access."""
import pathlib,json,hashlib
ROOT=pathlib.Path(__file__).resolve().parent
STAGE=pathlib.Path(r"D:/0 Sirro/ATI-H1-20261201/Deployment/Stage/4.0.17/NeoStackAI")
ENGINE=pathlib.Path(r"D:/0 Sirro/UE 5.8.1/UE_5.8/Engine")
RUNS=pathlib.Path(r"D:/0 Sirro/Reports/NeoStack/NativeRuns")
def read(p): return json.loads(p.read_text(encoding="utf-8-sig"))
def sha(p): return hashlib.sha256(p.read_bytes()).hexdigest()
report={"scope":"historical readback audit, not a new isolated runtime test","fixtures":{},"modules":{},"historical_graphs":{}}
for rel in ("Plugins/Animation/ControlRig/Content/Modules/Modules58/Root.uasset",
            "Content/Tutorial/SubEditors/TutorialAssets/Character/TutorialTPP.uasset",
            "Content/Tutorial/SubEditors/TutorialAssets/Character/TutorialTPP_Skeleton.uasset",
            "Content/Tutorial/SubEditors/TutorialAssets/Character/Tutorial_Walk_Fwd.uasset"):
    p=ENGINE/rel
    assert p.is_file(), rel
    report["fixtures"][rel]={"bytes":p.stat().st_size,"sha256":sha(p)}
for m in read(STAGE/"NeoStackAI.uplugin")["Modules"]:
    if m["Name"] in ("NeoStackAI","NSAI_ControlRig_Integration","NSAI_IKRig_Integration"):
        report["modules"][m["Name"]]=m["Type"]
assert len(report["modules"])==3
for run in ("20261207-191311-601d86f0","20261207-192300-f45bbbdb"):
    folder=RUNS/run
    req=read(folder/"request.json")
    assert req["name"]=="execute_script"
    assert "read_graph" in req["arguments"]["script"]
    res=read(folder/"result.json")
    txt="\n".join(x["text"] for x in res["content"] if x.get("type")=="text")
    assert not res.get("isError") and not any(x in txt for x in ("[FAIL]","[ERROR]","<return serialization error:","# ERRORS"))
    payload=json.loads(txt.split("[return]",1)[1].strip())
    graph_data={}
    for name,g in payload.items():
        nodes=g["nodes"];edges=g["connections"]
        handles=[n[0] for n in nodes]
        assert nodes and len(set(handles))==len(handles),(run,name)
        endpoints=sum(e[0] in handles and e[2] in handles for e in edges)
        graph_data[name]={"nodes":len(nodes),"edges":len(edges),"edges_with_both_endpoints_in_export":endpoints}
    report["historical_graphs"][run]={"result_sha256":sha(folder/"result.json"),"graphs":graph_data}
folder=RUNS/"20261207-192217-71feed83"
res=read(folder/"result.json")
txt="\n".join(x["text"] for x in res["content"] if x.get("type")=="text")
assert not res.get("isError") and not any(x in txt for x in ("[FAIL]","[ERROR]","<return serialization error:","# ERRORS"))
data=json.loads(txt.split("[return]",1)[1].strip())
assert all(isinstance(s,str) for s in data["graphs"])
report["historical_graphs"][folder.name]={"result_sha256":sha(folder/"result.json"),"listed_graph_count":len(data["graphs"]),"selected_nodes":{k:len(v) for k,v in data.items() if k!="graphs"}}
report["verdict"]={"historical_read_graph":"PASS_SCOPED","historical_list_graphs":"PASS_SCOPED","new_isolated_IK":"NOT_RUN","new_isolated_RIG":"NOT_RUN"}
(ROOT/"offline-evidence.json").write_text(json.dumps(report,indent=2),encoding="utf-8")
print(json.dumps(report,indent=2))
