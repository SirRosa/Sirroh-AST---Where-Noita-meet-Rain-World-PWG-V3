"""Optional offline postprocessing of the EXISTING immutable RIG M0 R02.
No new test prerequisite, no capture, no engine/host writes. External
Tester observations and hashes must already have been independently obtained.
"""
import argparse
import json
from pathlib import Path
import sys
HERE=Path(__file__).resolve().parent
for directory in ("M0ReceiptReview","M0PairEvidence","M0MassProjection"):
    sys.path.insert(0,str(HERE.parent/directory))
import review_receipt as rr
import mass_projection as mp
import pair_evidence as pe

def req(ok,why):
    if not ok:raise ValueError(why)
def process(control_raw,control_observation,control_launch,control_expected,
            positive_raw,positive_observation,positive_launch,positive_expected,
            spec_bytes,descriptor_bytes,receiver,cpp):
    req(control_launch.get("rigMeasurementFlag") is False and
        positive_launch.get("rigMeasurementFlag") is True,"separate negative then positive flags")
    # PID is OS-recyclable; independent process/restore verification is
    # the Tester's obligation. A different PID alone is not that proof.
    req(control_expected.get("run")!=positive_expected["raw_expected"].get("run") and
        control_expected.get("nonce")!=positive_expected["raw_expected"].get("nonce"),
        "fresh independent control and positive run/nonce")
    req(control_launch.get("rawSha256")!=positive_launch.get("rawSha256"),"distinct raw captures")
    control=rr.review(control_raw,control_observation,control_launch,control_expected,receiver,cpp)
    positive=rr.review(positive_raw,positive_observation,positive_launch,positive_expected["raw_expected"],receiver,cpp)
    req(control["status"]=="CONTROL_SCOPE_REJECTION_ONLY" and
        positive["status"]=="POSITIVE_NATIVE_GUARD_IDENTITY_ONLY","exact native control and positive guard evidence")
    expected=positive_expected["rig_expected"]
    req(expected["native_paths"]=={"world":positive_launch["world"],"pawn":positive_launch["pawn"],
        "mesh_component":positive_launch["meshComponent"]},"same positive expected native paths for every consumer")
    # Keep a partial native guard result useful even when a later
    # normalization prerequisite is missing. Return the actual error,
    # never substitute empty fabricated measurements.
    mass,pairs=None,None;gaps=[]
    try:
        mass=mp.extract(positive_raw,positive_launch["rawSha256"],spec_bytes,positive_expected,receiver)
    except (ValueError,TypeError,KeyError,OverflowError) as e:
        gaps.append({"stage":"MASS_AND_JOINT","reason":str(e)})
    try:
        pairs=pe.extract(positive_raw,positive_launch["rawSha256"],spec_bytes,descriptor_bytes,positive_expected,receiver)
    except (ValueError,TypeError,KeyError,OverflowError) as e:
        gaps.append({"stage":"PAIR_EVIDENCE","reason":str(e)})
    if mass is not None:req(mass["rawSha256"]==positive["rawSha256"],"mass source hash drift")
    if pairs is not None:req(pairs["rawSha256"]==positive["rawSha256"],"pair source hash drift")
    return {"schema":"GP020-RIG-M0-B039-OFFLINE-BUNDLE-v1",
        "status":"PARSED_SCOPED_PARTIAL_WITH_GAPS" if gaps else "PARSED_SCOPED_PARTIAL",
        "control":control,"positive":positive,"massAndJointReview":mass,"pairEvidence":pairs,
        "processingGaps":gaps,"sameCompletedStepProven":False,"visualAcceptance":False,
        "runtimeAttestationVerifiedByThisTool":False,"restoreVerifiedByThisTool":False,
        "nativeParameterAcceptance":False,"solverAdmission":False}

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    for name in ("control-raw","control-observation","control-launch","control-expected",
                 "positive-raw","positive-observation","positive-launch","positive-expected",
                 "spec","descriptor","receiver","cpp"):
        parser.add_argument("--"+name,type=Path,required=True)
    a=parser.parse_args()
    rd=lambda p:p.read_bytes()
    obj=lambda p:rr.decode(rd(p))
    result=process(rd(a.control_raw),rd(a.control_observation),obj(a.control_launch),obj(a.control_expected),
        rd(a.positive_raw),rd(a.positive_observation),obj(a.positive_launch),obj(a.positive_expected),
        rd(a.spec),rd(a.descriptor),a.receiver,a.cpp)
    print(json.dumps(result,indent=2,allow_nan=False))
if __name__=="__main__":main()
