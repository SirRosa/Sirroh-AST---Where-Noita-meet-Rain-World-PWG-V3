"""Offline preflight only. No UE/OS mutation or runtime authorization."""
import json,math
from pathlib import Path
ROOT=Path(__file__).parent
MAP="/Game/__PWGv3_Tester03_H_Physical_R01/L_HybridPendulumPhysical"
def req(ok,why):
    if not ok:raise ValueError(why)
def validate_spec(p):
    req(p["schema"]=="GP020-H-PHYSICAL-R01-PROPOSAL" and p["scope"]=="REVIEW_ONLY_NOT_AUTHORIZED" and p["map"]==MAP,"exact new reviewed proposal map")
    req(p["runtime"]=="NM_ListenServer_PLUS_NM_Client_NO_PIE" and p["gameMode"]=="/Script/AST_PWGv3.PWGv3SandboxGameMode" and p["gameInstance"]=="/AST_StateManager/Blueprints/Instance/AST_GameInstance.AST_GameInstance_C" and p["pawnClass"]=="/Game/SirrohIntegration/BP_SirrohCharacter.BP_SirrohCharacter_C","original game mode/AST class")
    req(set(p["requiredOptIn"])=={"PWGv3Sandbox","PWGv3D32","PWGv3D32FixedNP","PWGv3J1Terrain","PWGv3J3TerrainMP","PWGv3J3AttachedPilot","PWGv3J3PhysicalFixturePilot"},"exact flag set")
    req(all(p[k] is True for k in ("noPreplacedPawn","noForcedMovement","noExistingAssetEdit","requiresSeparateConductorDecision","requiresD9ExactMapGateAndCP108Review")),"no widened scope")
    a=p["authored"];c=p["nativeAdmission"]
    req(a=={"floorBottom":2,"floorThickness":1,"overhead":48,"mountX":-640,"standoff":5,"rodHalf":[5,150],"payloadHalf":[100,30]} and c=={"radius":30,"half":86,"mass":80},"exact portable profile, not native observation")
    floor=p["floor"];bg=p["background"];starts=p["playerStarts"]
    top=floor["location"][2]+floor["sizeCm"][2]/2
    req(floor["collision"] is True and top==30 and floor["sizeCm"]==[2560,240,50] and floor["location"]==[0,0,5],"floor exact before activation")
    req(bg["collision"] is False and bg["material"]=="/AST_PWGv3/Materials/M_Back.M_Back","decorative only")
    req(len(starts)==2 and {s["tag"] for s in starts}=={"PWGv3_P1","PWGv3_P2"},"natural start tags")
    req(all(len(s["location"])==3 and all(type(v) in (float,int) and math.isfinite(v) for v in s["location"]) for s in starts),"finite starts")
    req(sorted(tuple(s["location"]) for s in starts)==[(-890,0,126),(-390,0,126)],"exact opposite natural target starts")
    for s in starts:
        x,y,z=s["location"]
        req(abs(x-a["mountX"])>a["payloadHalf"][0]+c["radius"] and abs(x)+c["radius"]<1280 and top<=z-c["half"]<=top+100,"conservative capsule clearance")
    req(abs(starts[0]["location"][0]-starts[1]["location"][0])>140,"ordinary PlayerStart occupancy gate")
    cam=p["camera"]
    req(cam["tag"]=="PWGv3FixtureCamera" and cam["orthoWidthCm"]==2680 and cam["location"]==[0,2000,440] and cam["rotationPitchYawRoll"]==[0,-90,0],"actual expected camera")
    req(len(p["lights"])==2 and all(type(x["intensity"]) in (int,float) and math.isfinite(x["intensity"]) and x["intensity"]>0 for x in p["lights"]),"both positive lights")
    labels=[floor["label"],bg["label"],cam["label"]]+[s["label"] for s in starts]+[l["label"] for l in p["lights"]]
    req(len(set(labels))==7 and set(labels)==set(p["expectedActors"]),"exact seven actor labels, no placed pawn")
    return {"scope":"OFFLINE_PROPOSAL_VALIDATED","nativeExecutionAllowed":False,"actualPawn":False,"actualVisibility":False}
if __name__=="__main__":
    print(json.dumps(validate_spec(json.loads((ROOT/"fixture.json").read_text(encoding="utf-8")))))
