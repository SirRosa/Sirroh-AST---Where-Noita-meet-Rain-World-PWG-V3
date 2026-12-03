"""R03 offline consumer. No UE/launch/write/admission. All external pins
and evidence must be independently acquired and reviewed, not self-attested.
The pending committed manifest deliberately rejects every runtime receipt.
"""
import argparse, hashlib, json, math, re, sys
from pathlib import Path
HERE=Path(__file__).resolve().parent
for p in (HERE.parent,HERE.parent/"M0FixtureR03",HERE.parent/"M0MassProjection",HERE.parent/"M0ReceiptReview"):
    sys.path.insert(0,str(p))
import roster_contract as rc
import rig_diagnostic_contract as rd
import mass_projection as mp
import review_receipt as rr

def req(ok, why):
    if not ok: raise ValueError(why)
def sha1(v): return type(v) is str and re.fullmatch(r"[a-f0-9]{40}",v) is not None
def sha256(v): return type(v) is str and re.fullmatch(r"[a-f0-9]{64}",v) is not None
def check_hash(data,expected):
    req(type(data) is bytes and sha256(expected) and hashlib.sha256(data).hexdigest()==expected,"independent evidence SHA256")
def load_pins(data,expected_sha):
    check_hash(data,expected_sha)
    p=rr.decode(data)
    baseline=json.loads((HERE/"expected.json").read_text(encoding="utf-8"))
    # Future reviewed pin file may fill ONLY these three fields.
    req({k:v for k,v in p.items() if k not in ("state","runtimeReady","build")}==
        {k:v for k,v in baseline.items() if k not in ("state","runtimeReady","build")},"immutable R03 expected contract")
    return p
def build_pins(p):
    req(p.get("state")=="OWNER_BUILD_ACCEPTED_AND_REPINNED" and p.get("runtimeReady") is True
        and type(p.get("build")) is dict,"B pending: no actual reviewed R03 owner build pins")
    b=p["build"]
    req(set(b)==set(p["requiredBuildFields"]) and b["status"]=="ACCEPTED_NATIVE_BUILD_AND_RESTORE",
        "exact build result fields")
    req(all(sha1(b[k]) for k in ("sourceCommit","manifestBlob","resultCommit","resultBlob"))
        and b["sourceCommit"] not in p["oldSources"],"new exact owner source/result pins")
    owner=p["ownerCandidate"]
    req(b["sourceCommit"]==owner["sourceCommit"] and b["manifestBlob"]==owner["manifestBlob"],"exact independently checked owner source/manifest candidate")
    req(all(sha256(b[k]) for k in ("dllSha256","rawInventorySha256","normalizedInventorySha256","buildLogSha256","restoreReceiptSha256"))
        and b["dllSha256"] not in p["oldDlls"],"new DLL and independent build artifacts required")
    return b
def verify_sources(p,peer_root,spec_bytes):
    # Caller independently verifies GitHub source commit and build result;
    # exact native/receiver bytes are checked here, never a cached module.
    peer_root=Path(peer_root)
    req(len(p["nativeFiles"])==11 and len({x["path"] for x in p["nativeFiles"]})==11,"native closure")
    for x in p["nativeFiles"]:
        req(mp.blob((peer_root/x["path"]).read_bytes())==x["blob"],"source closure: "+x["path"])
    owner=p["ownerCandidate"]
    manifest_bytes=(peer_root/owner["manifestPath"]).read_bytes()
    req(mp.blob(manifest_bytes)==owner["manifestBlob"],"exact owner build-only manifest bytes")
    manifest=rr.decode(manifest_bytes)
    req(manifest.get("candidateSource")==owner["sourceCommit"] and manifest["peer"]["afterTree"]==owner["sourceTree"]
        and manifest["peer"]["receiver"]==p["receiver"] and len(manifest["sourceFiles"])==11
        and {f["sourcePath"]:f["gitBlob"] for f in manifest["sourceFiles"]}=={f["path"]:f["blob"] for f in p["nativeFiles"]},"owner manifest/source closure")
    for f in p["consumerDependencies"]:
        req(mp.blob((HERE.parent/f["path"]).read_bytes())==f["blob"],"exact consumer dependency: "+f["path"])
    receiver=peer_root/p["receiver"]["path"]
    req(mp.blob(receiver.read_bytes())==p["receiver"]["blob"],"exact receiver")
    req(mp.blob(spec_bytes)==p["specBlob"] and mp.blob((HERE.parent/"M0FixtureR03/roster_contract.py").read_bytes())==p["rosterBlob"]
        and mp.blob((HERE.parent/"rig_diagnostic_contract.py").read_bytes())==p["oracleBlob"],"exact RIG consumer inputs")
    return mp.load_receiver(receiver),rr.decode(spec_bytes)
def bind_launch(p,b,launch,expected,o):
    pawn,roles,roster=rc.select(o)
    req(launch.get("sourceCommit")==b["sourceCommit"] and launch.get("loadedDllSha256")==b["dllSha256"]
        and launch.get("buildResultCommit")==b["resultCommit"] and launch.get("normalizedInventorySha256")==b["normalizedInventorySha256"]
        and launch.get("mapSha256")==p["mapSha256"] and launch.get("engineCL")==p["engineCL"] and launch.get("buildId")==p["buildId"],"exact independently observed new source/module/build/map")
    pid=launch.get("pid")
    req(type(pid) is int and pid>0 and launch.get("observationPid")==pid and launch.get("capturePid")==pid
        and type(launch.get("loadedModulePath")) is str and launch["loadedModulePath"].replace(chr(92),"/").endswith("/Binaries/Win64/UnrealEditor-GP020Measurement.dll"),"same actual process/module")
    req(type(launch.get("captureCount")) is int and launch["captureCount"]==1 and launch.get("calledWithActualMesh") is True
        and all(launch.get(k) is True for k in ("generalMeasurementFlag","rigFixtureFlag","rosterR03Flag"))
        and all(launch.get(k) is False for k in ("clockFlag","appearanceOverride","physicalMutation"))
        and type(launch.get("rigMeasurementFlag")) is bool,"one read-only scoped call")
    req(launch.get("world")==o["world"] and launch.get("pawn")==pawn["path"] and launch.get("meshComponent")==roster["originalMeshPath"],"launch/roster paths")
    req(expected=={"mode":"RIG","run":launch.get("run"),"nonce":launch.get("nonce"),"world":o["world"],"role":"authority_sp"}
        and all(type(expected[k]) is str and re.fullmatch(r"[A-Za-z0-9_-]{1,64}",expected[k]) for k in ("run","nonce")),"independent raw expected identity")
    cap=o.get("capsulePath")
    req(type(cap) is str and cap.startswith(pawn["path"]+".") and cap not in (roster["originalMeshPath"],roster["accessoryPath"])
        and o.get("capsuleOwner")==pawn["path"] and o.get("capsuleClass")=="/Script/Engine.CapsuleComponent"
        and launch.get("capsulePath")==cap,"independent separate capsule binding")
    return pawn,roster
def header(raw,expected,peer):
    req(all(raw.get(k)==expected[k] for k in ("mode","run","nonce"))
        and raw.get("schema")==peer.SCHEMA and raw.get("status")=="PARTIAL_OR_BLOCKED"
        and raw.get("actual_engine_cl")==56057345 and raw.get("expected_engine_cl")==56057345
        and raw.get("filter_layout")==peer.LAYOUT and raw.get("expected_native_baseline")==peer.BASE
        and raw.get("scope")=="GT_SCENE_READ_SNAPSHOT_NOT_SOLVER_STEP" and raw.get("coherence")=="NONCOHERENT_GROUPS_NO_SOLVER_STEP"
        and all(raw.get(k) is False for k in ("admission","force_free_proven","solver_time_verified"))
        and raw.get("solver_time_s") is None and raw.get("solver_dt_s") is None
        and type(raw.get("gt_frame")) is str and re.fullmatch(r"[0-9]{1,20}",raw["gt_frame"]),"raw phase/identity header")
def negative(raw):
    req(raw.get("issues")==["RIG_SCOPE_NOT_ENABLED"] and all(raw.get(k)==[] for k in ("bodies","components","constraints"))
        and not any(k in raw for k in ("world","role","pawn","mesh_component","rendered_pose","rig_component_roster","rig_roster_scope")),"negative early rejection only")
def fresh(n,m):
    req(n["run"]!=m["run"] and n["nonce"]!=m["nonce"] and n["rawSha256"]!=m["rawSha256"],"distinct N/M runs, nonces and raw captures")
def visual(roster):
    # Human review of actual viewport pixels and lighting is mandatory.
    if not roster["naturalOriginalVisibleProperties"]:return "FAIL_ORIGINAL_HIDDEN"
    if not roster["visualFixtureMetadataReady"]:return "PARTIAL_SCENE_METADATA"
    return "PENDING_INDEPENDENT_NATURAL_PIXEL_AND_LIGHTING_REVIEW"
def mass_witness(raw,roster,normalized,control,launch):
    row=next((x for x in normalized["bodies"] if x["bone"]=="pelvis"),None)
    candidates=roster["rawOriginalShapeOwnershipCandidates"]
    # Alias rejection is the normalizer's independent actor proof; raw
    # shape candidate alone is insufficient. Native CP11 source already
    # performs GetBoneMass(pelvis,false) as a separate GT read. Never
    # invent a second getter or substitute a value from a different packet.
    valid=row is not None and row["actorId"]["status"]=="MEASURED" and row["massKg"]["status"]=="MEASURED" and "pelvis" in candidates
    if not valid:return {"status":"PARTIAL_NO_ATTRIBUTABLE_PELVIS_MASS"}
    native_control=raw.get("positive_control_separate_read")
    value=native_control.get("pelvis_get_bone_mass_unscaled_kg") if isinstance(native_control,dict) else None
    if type(value) not in (int,float) or not math.isfinite(value) or value<=0:
        return {"status":"PARTIAL_NATIVE_SEPARATE_MASS_CONTROL_MISSING_OR_INVALID"}
    measured=row["massKg"]["value"]
    out={"status":"TWO_NATIVE_READS_PENDING_INDEPENDENT_REVIEW","nativeMassKg":measured,
         "controlMassKg":value,"differenceKg":measured-value,"calibrationAccepted":False}
    if not isinstance(control,dict):return out
    req(control.get("method")=="INDEPENDENT_REVIEW_OF_SUPPORTED_PELVIS_MASS_READ" and control.get("pid")==launch["pid"]
        and control.get("run")==launch["run"] and control.get("nonce")==launch["nonce"]
        and control.get("component")==launch["meshComponent"] and control.get("bone")=="pelvis"
        and control.get("readOnly") is True and control.get("api")=="USkeletalMeshComponent::GetBoneMass(pelvis,false)"
        and control.get("evidenceSha256")==launch["rawSha256"] and sha256(control["evidenceSha256"])
        and type(control.get("massKg")) in (int,float) and control["massKg"]==value,"separate supported pelvis mass evidence binding")
    out["status"]="TWO_NATIVE_READS_CROSSBOUND_TO_REPORTED_REVIEW_NOT_CALIBRATION"
    return out
def review(p,raw_bytes,obs_bytes,launch,expected,rig_expected,control,peer,spec):
    b=build_pins(p)
    check_hash(raw_bytes,launch["rawSha256"]);check_hash(obs_bytes,launch["observationSha256"])
    o=rr.decode(obs_bytes);raw=peer.load(raw_bytes)
    pawn,roster=bind_launch(p,b,launch,expected,o)
    header(raw,expected,peer)
    out={"rawSha256":launch["rawSha256"],"run":expected["run"],"nonce":expected["nonce"],
         "sourceCommit":b["sourceCommit"],"dllSha256":b["dllSha256"],"mapSha256":p["mapSha256"],"pid":launch["pid"],
         "B":"PINS_MATCH_REPORTED_BUILD_NOT_EXTERNAL_ATTESTATION","I":"INDEPENDENT_REPORTED_ROSTER_ONLY",
         "N":"NOT_RUN_THIS_PACKET","M":"NOT_RUN_THIS_PACKET","V":visual(roster),"R":"PENDING_EXTERNAL_RESTORE_REVIEW",
         "Vd":"NOT_AUTHORIZED","independentUnavailable":roster["independentUnavailable"],
         "runtimeAttestationVerified":False,"visualAcceptance":False,"solverAdmission":False}
    if not launch["rigMeasurementFlag"]:
        negative(raw);out["N"]="EXACT_EARLY_REJECTION_PACKET";return out
    req(not any(i.startswith(rr.FATAL_PREFIX+("RIG_R03_",)) for i in raw.get("issues",[])),"native guard rejected")
    checked=rc.review_native(o,raw)
    original=next(m for m in pawn["meshes"] if m["path"]==launch["meshComponent"])
    req(all(raw.get(k)==original[j] for k,j in (("mesh","mesh"),("skeleton","skeleton"),("physics_asset","physicsAsset"),("animation_class","animClass")))
        and raw.get("mesh_template_verified")==rc.P["meshTemplate"],"native original asset/template cross-binding")
    ident=rig_expected["identity"]
    req(rig_expected.get("scope")=="M0" and ident["sourceCommit"]==b["sourceCommit"]
        and ident["candidateDllSha256"]==b["dllSha256"] and ident["run"]==expected["run"]
        and ident["nonce"]==expected["nonce"] and ident["role"]==expected["role"] and ident["engineCL"]==p["engineCL"]
        and rig_expected.get("native_paths")=={"world":o["world"],"pawn":pawn["path"],"mesh_component":launch["meshComponent"]},"new R03 oracle binding")
    out.update(I="POSTGUARD_ROSTER_PACKET_MATCH",nativeRoster=checked)
    # A physical normalization failure is NOT an identity or visibility
    # failure. Retain the checked identity; never claim an M measurement
    # from malformed/absent physical data or an oracle rejection.
    try:
        structure=peer.validate(raw,expected)
        for c in raw["components"]:
            if c["path"]==o["capsulePath"]:req(c.get("class")==o["capsuleClass"],"raw capsule class")
        norm=peer.normalize_rig(raw,spec,expected,rig_expected)
        oracle=rd.validate(norm,spec,rig_expected)
        witness=mass_witness(raw,checked,norm,control,launch)
        out.update(M="PARTIAL_READONLY_GT_EVIDENCE",structure=structure,
                   oracle=oracle,normalized=norm,massControl=witness,
                   capsule=mp.read_capsule(raw,{"capsule_path":o["capsulePath"]},[]))
    except (ValueError,TypeError,KeyError,OverflowError) as e:
        out.update(M="REJECTED_OR_INCOMPLETE_PHYSICAL_PACKET",physicalGap=str(e))
    return out
def main():
    a=argparse.ArgumentParser(description=__doc__)
    for k in ("pins","raw","observation","launch","expected","rig-expected","mass-control","peer","spec"):
        a.add_argument("--"+k,type=Path,required=k not in ("rig-expected","mass-control"))
    a.add_argument("--pins-sha256",required=True)
    for k in ("launch","expected","rig-expected","mass-control"):
        a.add_argument("--"+k+"-sha256",required=k in ("launch","expected"))
    opt=a.parse_args()
    p=load_pins(opt.pins.read_bytes(),opt.pins_sha256);build_pins(p)
    peer,spec=verify_sources(p,opt.peer,opt.spec.read_bytes())
    def decode(f,h):
        if f is None:
            req(h is None,"digest without evidence file");return None
        data=f.read_bytes();check_hash(data,h);return rr.decode(data)
    print(json.dumps(review(p,opt.raw.read_bytes(),opt.observation.read_bytes(),decode(opt.launch,opt.launch_sha256),decode(opt.expected,opt.expected_sha256),
        decode(opt.rig_expected,opt.rig_expected_sha256),decode(opt.mass_control,opt.mass_control_sha256),peer,spec),indent=2,allow_nan=False))
if __name__=="__main__":main()
