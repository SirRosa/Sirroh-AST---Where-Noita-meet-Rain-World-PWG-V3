"""B035 GT evidence joined to exact B010 projected geometry.
A candidate for review of depth-collapse collision risk, NOT an effective
Chaos pair classifier or a Box2D filter generator. No solver decisions.
"""
import argparse
from collections import Counter
import hashlib
from itertools import combinations
import json
from pathlib import Path
import sys
HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE.parent))
sys.path.insert(0,str(HERE.parent/"M0MassProjection"))
import authored_getup_plan as gp
import geometric_support as gs
import mass_projection as mp
import rig_diagnostic_contract as rd

B010_BLOB="c0f2aa045010ffbc8a3a97745ca5df1ec1c321e5"
def req(ok,why):
    if not ok:raise ValueError(why)
def pair(a,b):return tuple(sorted((a,b)))

def asset_table(raw,names):
    rows=raw.get("authored_pair_policy_not_solver")
    if rows is None:return {}
    req(type(rows) is list and len(rows)==253,"complete actual asset pair table")
    out={}
    for row in rows:
        a,b=row.get("a"),row.get("b")
        req(type(a) is str and type(b) is str and a in names and b in names and a!=b,"asset pair identity")
        k=pair(a,b);present=row.get("asset_disable_entry_present")
        req(k not in out and type(present) is bool,"unique typed asset table entry")
        if present:
            req(type(row.get("asset_disable_entry")) is bool,"actual explicit disable value")
            value=row["asset_disable_entry"]
        else:
            req("asset_disable_entry" not in row,"absent entry has no value")
            value=None
        out[k]={"entryPresent":present,"disableValue":value}
    req(set(out)==set(combinations(sorted(names),2)),"exact asset pair closure")
    return out

def body_shapes(row,raw,peer):
    # All actual shape rows must be attributable to the same independent
    # native actor. Missing ownership, no rows or invalid filter = unknown,
    # never assume shape absence, ignore, collision or material.
    if row["actorId"]["status"]!="MEASURED":return None
    h=row["actorId"]["value"];bone=row["bone"]
    shapes=raw.get("shapes")
    if type(shapes) is not list or not shapes:return None
    out=[]
    for i,s in enumerate(shapes):
        if (s.get("index")!=i or s.get("actual_actor_id")!=h or s.get("original_body_id")!=bone or
            s.get("filter_valid") is not True or s.get("sim_filter_valid") is not True or
            type(s.get("simulation_shape")) is not bool):return None
        try:
            channel=s["object_channel"];block=peer.mask(s["block_mask64"])
            overlap=peer.mask(s["overlap_mask64"]);own=peer.mask(s["channel_mask64"])
        except (ValueError,TypeError,KeyError):return None
        if type(channel) is not int or not 0<=channel<64 or own!=1<<channel or block&overlap:return None
        out.append({"index":i,"simulationShape":s["simulation_shape"],"queryShape":s["query_shape"],
            "channel":channel,"blockMask64":s["block_mask64"],"overlapMask64":s["overlap_mask64"],
            "maskFilterRaw":s["mask_filter"],"flagsRaw":s["filter_flags"]})
    return out

def shape_pair(a,b):
    # Only raw membership comparisons; do not infer native callback semantics.
    block_a=bool(int(a["blockMask64"],16)&(1<<b["channel"]))
    block_b=bool(int(b["blockMask64"],16)&(1<<a["channel"]))
    overlap_a=bool(int(a["overlapMask64"],16)&(1<<b["channel"]))
    overlap_b=bool(int(b["overlapMask64"],16)&(1<<a["channel"]))
    return {"aIndex":a["index"],"bIndex":b["index"],
        "bothSimulationShapes":a["simulationShape"] and b["simulationShape"],
        "aBlocksBBit":block_a,"bBlocksABit":block_b,
        "aOverlapsBBit":overlap_a,"bOverlapsABit":overlap_b,
        "mutualBlockBits":block_a and block_b,
        "maskFilterRaw":[a["maskFilterRaw"],b["maskFilterRaw"]],
        "flagsRaw":[a["flagsRaw"],b["flagsRaw"]]}

def extract(raw_bytes,raw_sha256,spec_bytes,descriptor_bytes,expect,receiver_path):
    req(type(raw_bytes) is bytes and rd.digest(raw_sha256) and hashlib.sha256(raw_bytes).hexdigest()==raw_sha256,
        "independent raw hash")
    req(mp.blob(spec_bytes)==mp.SPEC_BLOB and mp.blob(descriptor_bytes)==B010_BLOB,"exact B010/spec bytes")
    peer=mp.load_receiver(receiver_path);raw=peer.load(raw_bytes);spec=json.loads(spec_bytes)
    e=expect["rig_expected"];identity=e["identity"]
    req(e["scope"]=="M0" and identity["sourceCommit"]==mp.NATIVE_SOURCE and
        identity["candidateDllSha256"]==mp.NATIVE_DLL and identity["role"]=="authority_sp","exact B035 M0")
    normalized=peer.normalize_rig(raw,spec,expect["raw_expected"],e)
    rd.validate(normalized,spec,e)
    by={b["bone"]:b for b in normalized["bodies"]};native={b["id"]:b for b in raw["bodies"]}
    descriptor=json.loads(descriptor_bytes);tree=gp.Tree(descriptor)
    req(set(by)==set(tree.bodies),"exact authored and native roster")
    # Exact B010 bind geometry, not a reconstruction of actual current
    # native shape dimensions/pose. No derived collision policy.
    theta={n:0. for n in tree.bodies}
    geo=gs.geometry_report(tree,theta,tree.fk(theta))
    geo_by={pair(x["a"],x["b"]):x for x in geo["pairs"]}
    table=asset_table(raw,set(by))
    shapes={name:body_shapes(row,native.get(name,{}),peer) for name,row in by.items()}
    rawj={x["id"]:x for x in raw["constraints"]}
    joints={}
    for row in spec["constraintIds"]:
        k=pair(row["child"],row["parent"])
        j=mp.read_joint(row,rawj.get(row["template"]),by,peer)
        joints[k]=None if j["proxy"] is None else {
            "template":j["template"],
            "nativeProxyCollisionEnabled":j["proxy"]["flags"]["native_proxy_collision_enabled"],
            "profileDisableCollision":j["proxy"]["flags"]["profile_disable_collision"],
            "activeSolverConstraintProven":False}
    rows=[]
    for k in combinations(sorted(by),2):
        a,b=k;g=geo_by[k];aa,bb=shapes[a],shapes[b]
        sp=None if aa is None or bb is None else [shape_pair(x,y) for x in aa for y in bb]
        mutual=None if sp is None else any(x["mutualBlockBits"] and x["bothSimulationShapes"] for x in sp)
        asset=table.get(k);joint=joints.get(k)
        # Contrasting reports are useful for owner review, not proof of
        # conflicting solver state. Asset and proxy data are separate GT reads.
        flags=[]
        if asset and asset["disableValue"] is True and mutual is True:
            flags.append("ASSET_DISABLED_BUT_MUTUAL_BLOCK_BITS")
        if joint and joint["nativeProxyCollisionEnabled"]==joint["profileDisableCollision"]:
            flags.append("GT_PROXY_AND_PROFILE_COLLISION_FLAGS_DIFFER")
        if joint and asset and asset["disableValue"] is True and joint["nativeProxyCollisionEnabled"] is True:
            flags.append("ASSET_DISABLED_BUT_GT_PROXY_COLLISION_ENABLED")
        overlap=g["signedProjectedSeparationCm"] < -gs.EPS
        rows.append({"a":a,"b":b,"authoredBindProjectedOverlap":overlap,
            "authoredBindSeparationCm":g["signedProjectedSeparationCm"],
            "authoredBindYGapCm":g["authoredBindYGapCm"],"directJoint":g["directJoint"],
            "assetTable":asset,"gtJointProxy":joint,"shapePairBitObservations":sp,
            "anyMutualBlockSimulationBits":mutual,"reviewFlags":flags,
            "effectivePairDecision":"UNKNOWN","actualContact":"NOT_RUN","solverAdmission":False})
    risk=[x for x in rows if x["authoredBindProjectedOverlap"]]
    return {"schema":"GP020-RIG-M0-B010-PAIR-EVIDENCE-v1","nativeSource":mp.NATIVE_SOURCE,
        "rawSha256":raw_sha256,"scope":"GT_RAW_FILTER_AND_AUTHORED_GEOMETRY_REVIEW",
        "shapeRosterKnownCount":sum(s is not None for s in shapes.values()),
        "assetTableRowsObserved":len(table),"orderedGTProxyRowsObserved":sum(j is not None for j in joints.values()),
        "pairCount":len(rows),"shapeBitPairCount":sum(r["shapePairBitObservations"] is not None for r in rows),
        "authoredBindOverlapCount":len(risk),
        "authoredBindNonadjacentOverlapCount":sum(not r["directJoint"] for r in risk),
        "authoredBindDepthSeparatedOverlapCount":sum(r["authoredBindYGapCm"]>gs.EPS for r in risk),
        "authoredOverlapWithMutualBlockSimulationBits":sum(r["anyMutualBlockSimulationBits"] is True for r in risk),
        "effectivePairDecisionsKnown":0,"coherentCompletedStep":False,
        "runtimeAttestationVerifiedByThisTool":False,"solverAdmission":False,"rows":rows}

def main():
    p=argparse.ArgumentParser(description=__doc__)
    for name in ("raw","expected","spec","descriptor","peer-receiver"):
        p.add_argument("--"+name,type=Path,required=True)
    p.add_argument("--raw-sha256",required=True);a=p.parse_args()
    print(json.dumps(extract(a.raw.read_bytes(),a.raw_sha256,a.spec.read_bytes(),
        a.descriptor.read_bytes(),json.loads(a.expected.read_bytes()),a.peer_receiver),indent=2,allow_nan=False))
if __name__=="__main__":main()
