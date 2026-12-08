"""Copy saved new fixture assets into independent native project, after clean editor exit."""
import json,shutil,sys
from prepare_cp06 import ROOT,NEO,ORACLE,read,hashes,require,sha
def main():
    state=read(ROOT/"neo-run-state.json")
    require(state["completed"]==["01_fixture.lua","02_retarget.lua","03_readback.lua"] and state["exit"]==0 and not state["error"] and not state["guard_failure"],"no accepted NeoStack run")
    src=NEO/"Content/_CP06";dst=ORACLE/"Content/_CP06"
    require(not dst.exists(),"oracle assets already present")
    expected={"SK_Src.uasset","SK_Tgt.uasset","IKR_Src.uasset","IKR_Tgt.uasset","IKR_Solve.uasset","RTG_Test.uasset","AS_Walk_Tgt.uasset"}
    assets=hashes(src)
    require(expected<=set(assets),"fixture not saved")
    require(all(p.endswith((".uasset",".uexp",".ubulk")) for p in assets),"unexpected fixture file")
    require(hashes(NEO/"Content")==state["assets"],"NeoStack content changed since exit")
    shutil.copytree(src,dst);require(hashes(dst)==assets,"oracle copy mismatch")
    (ROOT/"oracle-assets.json").write_text(json.dumps(assets,indent=2),encoding="utf-8")
    print("ORACLE_STAGED",len(assets))
if __name__=="__main__":
    try:main()
    except Exception as e:print("STOP:",str(e));sys.exit(1)
