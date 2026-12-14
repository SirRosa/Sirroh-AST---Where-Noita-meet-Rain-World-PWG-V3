"""Require the complete 64 real engine response entries, not the deprecated flag."""
import argparse,json
from StepCourseContourMutationEvidence import observe

def strict64(result):
    for role in result["roles"].values():
        for tx in ("1","2"):
            a=role["transactions"][tx]["active"]
            role["gates"]["audit64_tx"+tx]=(a.get("checked_channels")=="64" and
                a.get("wrong_mode")==a.get("wrong_response")==a.get("wrong_channel")=="0" and
                a.get("first_wrong_response")=="-1")
    if result["status"]!="PASS_SCOPED_QUERY_LIFECYCLE" or not all(all(v["gates"].values()) for v in result["roles"].values()):
        result["status"]="INCOMPLETE_QUERY_LIFECYCLE"
    return result
if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__);p.add_argument("roles");a=p.parse_args()
    result=strict64(observe(a.roles));print(json.dumps(result,indent=2,allow_nan=False))
    raise SystemExit(0 if result["status"]=="PASS_SCOPED_QUERY_LIFECYCLE" else 1)
