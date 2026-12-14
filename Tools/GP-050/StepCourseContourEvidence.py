"""Verify the actual cooked contour/query witness, not merely registration."""
import argparse,collections,hashlib,json,math
from pathlib import Path
from StepCourseSprintEvidence import fields

def observe(root):
    root=Path(root)
    receipt=json.loads((root/"direct-receipt.json").read_bytes())
    result={}
    for role in ("host","client"):
        blob=(root/role/"1/UE.log").read_bytes()
        if hashlib.sha256(blob).hexdigest()!=receipt["role"][role]["logSHA256"]:
            raise ValueError("unbound log "+role)
        cooks=[];probes=[];contacts=[]
        for line in blob.decode("utf-8-sig",errors="replace").splitlines():
            if "Command Line:" in line:continue
            for tag,items in (("GP050_CONTOUR_COOK",cooks),("GP050_CONTOUR_PROBE",probes),("GP050_STEP_RENDER_CONTACT",contacts)):
                if tag+" " in line:items.append(fields(line,tag+" "))
        valid_cook={r["tx"] for r in cooks if r["gameworld"]=="1" and int(r["trimeshes"])>0}
        valid_probe={r["tx"] for r in probes if r["component_hit"]==r["world_hit"]==r["exact_component"]=="1"
                     and all(math.isfinite(float(r[k])) and 0<=float(r[k])<=.1 for k in ("point_error","world_point_error"))}
        result[role]=dict(cooks=cooks,probes=probes,verifiedTx=sorted(valid_cook&valid_probe),
            ueContacts=len(contacts),ueHits=sum(r["hit"]=="1" for r in contacts))
    # One contour witness on each role is necessary, not sufficient for natural locomotion.
    passed=all(v["verifiedTx"] and v["ueHits"] for v in result.values())
    return dict(run=receipt["run"],source=receipt["source"],status="QUERY_OBSERVED" if passed else "NO_QUERY_ACCEPTANCE",roles=result)
if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__);p.add_argument("roles",nargs="+");a=p.parse_args()
    for path in a.roles:print(json.dumps(observe(path),indent=2,allow_nan=False))
