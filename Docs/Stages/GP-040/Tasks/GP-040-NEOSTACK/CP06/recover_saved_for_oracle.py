"""Independent forensic cold-read fixture, NOT acceptance of unclean NeoStack exit.
Do not modify original stage_oracle gate or repeat any tool call."""
import shutil,json,sys
from prepare_cp06 import ROOT,NEO,ORACLE,read,hashes,sha,require
from run_neo_fixture import census
def main():
    census()
    s=read(ROOT/"neo-run-state.json")
    require(s["exit"]==1 and s["completed"]==["01_fixture.lua","02_retarget.lua","03_readback.lua"],"unexpected receipt")
    require(not s["error"] and not s["guard_failure"] and s["config_unchanged"],"failed or refused operation")
    src=NEO/"Content/_CP06";dst=ORACLE/"Content/_CP06"
    expected={"SK_Src.uasset","SK_Tgt.uasset","IKR_Src.uasset","IKR_Tgt.uasset","IKR_Solve.uasset","RTG_Test.uasset","AS_Walk_Tgt.uasset"}
    assets=hashes(src)
    require(set(assets)==expected and hashes(NEO/"Content")==s["assets"],"saved package drift")
    require(not dst.exists() and not (ROOT/"oracle-assets.json").exists(),"no overwrites")
    log=(ROOT/"neo-ue.log").read_text(encoding="utf-8",errors="replace")
    for f in expected:
        require(any("LogSavePackage: Moving " in line and "NeoFixture/Content/_CP06/"+f in line for line in log.splitlines()),"missing save log "+f)
    ret=read(ROOT/"02_retarget.lua.readback.json")["result"]
    require(ret["engine_path"]=="RunBatchRetarget" and ret["count"]==1 and ret["assets"][0]["saved"] is True and ret["assets"][0]["bone_track_count"]>0,"invalid retarget result")
    shutil.copytree(src,dst);require(hashes(dst)==assets,"copy mismatch")
    (ROOT/"oracle-assets.json").write_text(json.dumps(assets,indent=2),encoding="utf-8")
    (ROOT/"cold-read-recovery.json").write_text(json.dumps({"scope":"independent inspection; producer shutdown FAIL","source_exit":s["exit"],"source_pid":s["pid"],"assets":assets,"source_receipt_sha256":sha(ROOT/"neo-run-state.json"),"log_sha256":sha(ROOT/"neo-ue.log")},indent=2),encoding="utf-8")
    print("COLD_READ_STAGED",len(assets),"producer_exit",s["exit"])
if __name__=="__main__":
    try:main()
    except Exception as e:print("STOP:",str(e));sys.exit(1)
