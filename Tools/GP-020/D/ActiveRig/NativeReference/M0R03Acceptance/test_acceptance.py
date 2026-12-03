"""Changed-risk synthetic cases ONLY. No runtime, no prior-suite replay."""
import copy,json,os,sys,unittest
from pathlib import Path
HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE.parent/"M0FixtureR02"))
from test_fixture import example
import acceptance as a
def pins():return json.loads((HERE/"expected.json").read_text())
def future():
    p=pins();p.update(state="OWNER_BUILD_ACCEPTED_AND_REPINNED",runtimeReady=True)
    p["build"]={k:("a"*40 if k in ("sourceCommit","manifestBlob","resultCommit","resultBlob") else "b"*64) for k in p["requiredBuildFields"]}
    p["build"].update(status="ACCEPTED_NATIVE_BUILD_AND_RESTORE",sourceCommit=p["ownerCandidate"]["sourceCommit"],manifestBlob=p["ownerCandidate"]["manifestBlob"])
    return p
def observed():
    o=example();o["schema"]="GP020-RIG-M0-R03-observed-v1"
    p=o["pawns"][0];m=p["meshes"][0];m.update(visible=False,hiddenInGame=True)
    b=copy.deepcopy(m);b.update(path=p["path"]+".SkeletalMeshComponent_0",mesh=a.rc.A["mesh"],
        skeleton="/Synthetic/Test.SKM_Backpack_Skeleton",physicsAsset="/Synthetic/Test.SKM_Backpack_PhysicsAsset",
        animClass=a.rc.A["animClass"],visible=True,hiddenInGame=False)
    p["meshes"].append(b)
    m["registered"]=None;o["unavailable"]={"mesh.registered":"NOT_UFUNCTION"}
    o.update(capsulePath=p["path"]+".CapsuleComponent",capsuleClass="/Script/Engine.CapsuleComponent",capsuleOwner=p["path"])
    return o
def launch(p,o):
    b=p["build"];pawn=o["pawns"][0]["path"]
    return dict(sourceCommit=b["sourceCommit"],loadedDllSha256=b["dllSha256"],buildResultCommit=b["resultCommit"],
        normalizedInventorySha256=b["normalizedInventorySha256"],mapSha256=p["mapSha256"],engineCL=p["engineCL"],buildId=p["buildId"],
        pid=123,observationPid=123,capturePid=123,loadedModulePath="Plugins/GP020Measurement/Binaries/Win64/UnrealEditor-GP020Measurement.dll",
        captureCount=1,calledWithActualMesh=True,generalMeasurementFlag=True,rigFixtureFlag=True,rosterR03Flag=True,
        clockFlag=False,appearanceOverride=False,physicalMutation=False,rigMeasurementFlag=True,world=o["world"],pawn=pawn,
        meshComponent=pawn+".SkeletalMesh",capsulePath=o["capsulePath"],run="SYNTHETIC",nonce="SYNTHETIC_NONCE")
def expected(l):return dict(mode="RIG",run=l["run"],nonce=l["nonce"],world=l["world"],role="authority_sp")
class Tests(unittest.TestCase):
    def test_pending_refuses(self):
        with self.assertRaises(ValueError):a.build_pins(pins())
    def test_old_build_rejected(self):
        for k,values in (("sourceCommit",pins()["oldSources"]),("dllSha256",pins()["oldDlls"])):
            for v in values:
                p=future();p["build"][k]=v
                with self.assertRaises(ValueError):a.build_pins(p)
    def test_wrong_new_owner_source_or_manifest_rejected(self):
        for k in ("sourceCommit","manifestBlob"):
            p=future();p["build"][k]="f"*40
            with self.assertRaises(ValueError):a.build_pins(p)
    def test_expected_contract_hash_and_immutability(self):
        p=pins();raw=json.dumps(p).encode();h=a.hashlib.sha256(raw).hexdigest()
        self.assertEqual(a.load_pins(raw,h),p)
        with self.assertRaises(ValueError):a.load_pins(raw,"0"*64)
        p["mapSha256"]="0"*64;raw=json.dumps(p).encode()
        with self.assertRaises(ValueError):a.load_pins(raw,a.hashlib.sha256(raw).hexdigest())
    def test_bind_new_build_capsule_and_scope(self):
        p=future();o=observed();l=launch(p,o);e=expected(l)
        self.assertEqual(a.bind_launch(p,a.build_pins(p),l,e,o)[1]["independentUnavailable"],["mesh.registered"])
        for k,v in (("loadedDllSha256",pins()["oldDlls"][0]),("capturePid",456),("rosterR03Flag",False),
            ("appearanceOverride",True),("capsulePath",l["meshComponent"]),("nonce","OTHER")):
            q={**l,k:v}
            with self.assertRaises(ValueError):a.bind_launch(p,a.build_pins(p),q,e,o)
    def test_hidden_and_missing_light_never_visual_pass(self):
        o=observed();r=a.rc.select(o)[2]
        self.assertEqual(a.visual(r),"FAIL_ORIGINAL_HIDDEN")
        o["pawns"][0]["meshes"][0].update(visible=True,hiddenInGame=False)
        self.assertTrue(a.visual(a.rc.select(o)[2]).startswith("PENDING_"))
        o["visual"]["bothLightsEnabledPositiveIntensity"]=False
        self.assertEqual(a.visual(a.rc.select(o)[2]),"PARTIAL_SCENE_METADATA")
    def test_negative_rejects_identity_leak(self):
        raw=dict(issues=["RIG_SCOPE_NOT_ENABLED"],bodies=[],components=[],constraints=[])
        a.negative(raw)
        with self.assertRaises(ValueError):a.negative({**raw,"rig_component_roster":[]})
    def test_freshness(self):
        n=dict(run="N",nonce="N",rawSha256="a"*64);m=dict(run="M",nonce="M",rawSha256="b"*64)
        a.fresh(n,m)
        for k in n:
            with self.assertRaises(ValueError):a.fresh(n,{**m,k:n[k]})
    def test_mass_requires_attribution_and_independent_control(self):
        row={"bone":"pelvis","actorId":{"status":"MEASURED"},"massKg":{"status":"MEASURED","value":2.0}}
        norm={"bodies":[row]};roster={"rawOriginalShapeOwnershipCandidates":["pelvis"]}
        p=future();l=launch(p,observed());l["rawSha256"]="c"*64
        raw={"positive_control_separate_read":{"pelvis_get_bone_mass_unscaled_kg":2.1}}
        self.assertIn("MISSING",a.mass_witness({},roster,norm,None,l)["status"])
        self.assertIn("PENDING",a.mass_witness(raw,roster,norm,None,l)["status"])
        self.assertIn("NO_ATTRIBUTABLE",a.mass_witness(raw,{"rawOriginalShapeOwnershipCandidates":[]},norm,None,l)["status"])
        row["actorId"]["status"]="UNAVAILABLE"
        self.assertIn("NO_ATTRIBUTABLE",a.mass_witness(raw,roster,norm,None,l)["status"])
        row["actorId"]["status"]="MEASURED"
        c=dict(method="INDEPENDENT_REVIEW_OF_SUPPORTED_PELVIS_MASS_READ",pid=l["pid"],run=l["run"],nonce=l["nonce"],
            component=l["meshComponent"],bone="pelvis",readOnly=True,api="USkeletalMeshComponent::GetBoneMass(pelvis,false)",evidenceSha256=l["rawSha256"],massKg=2.1)
        self.assertFalse(a.mass_witness(raw,roster,norm,c,l)["calibrationAccepted"])
        for k,v in (("component",l["capsulePath"]),("massKg",2.5),("evidenceSha256","d"*64)):
            with self.assertRaises(ValueError):a.mass_witness(raw,roster,norm,{**c,k:v},l)

# The existing peer's synthetic shape is used solely as input to NEW
# end-to-end changed-risk checks. Its old test suite is not executed.
OLD_PEER=Path(sys.argv.pop(1)).resolve()
PEER=Path(sys.argv.pop(1)).resolve()
ROOT=HERE.parents[5]
RECEIVER=PEER/"Tools/GP-020/D/NativePendulumReview/SharedMeasurement/measurement_receipt.py"
SPEC_BYTES=(ROOT/"Docs/Stages/GP-020/Tasks/GP-020-RIG/RIG-DiagnosticRequirements-v1.json").read_bytes()
os.environ["GP020_RIG_REFERENCE"]=str(ROOT)
sys.path.insert(0,str(RECEIVER.parent))
from test_measurement_receipt import rig,packet
peer=a.mp.load_receiver(RECEIVER)
spec=json.loads(SPEC_BYTES)
def positive_fixture():
    p=future();o=observed();l=launch(p,o)
    raw,oracle=rig();l.update(run=raw["run"],nonce=raw["nonce"])
    oracle["identity"].update(sourceCommit=p["build"]["sourceCommit"],candidateDllSha256=p["build"]["dllSha256"])
    pawn,roles,result=a.rc.select(o)
    raw.update(rig_roster_scope="R03_ORIGINAL_PLUS_ONE_KNOWN_ACCESSORY",rig_accessory_measurement_excluded=True,
        rig_accessory_physical_independence_proven=False,
        rig_component_roster=[{**{k:m[k] for k in ("path","owner","class","mesh","skeleton","physicsAsset","animClass")},
          "role":role,"registered":True,"begunPlay":True,"physicalReadSelected":role=="ORIGINAL"} for role,m in roles.items()],
        positive_control_separate_read={"pelvis_get_bone_mass_unscaled_kg":3.0})
    return p,o,l,raw,oracle
def run(p,o,l,raw,oracle):
    enc=lambda x:json.dumps(x,allow_nan=False).encode()
    rb,ob=enc(raw),enc(o);l={**l,"rawSha256":a.hashlib.sha256(rb).hexdigest(),"observationSha256":a.hashlib.sha256(ob).hexdigest()}
    return a.review(p,rb,ob,l,expected(l),oracle,None,peer,spec)
class Chain(unittest.TestCase):
    def test_same_packet_actual_receiver_normalizer_oracle_contract(self):
        p,o,l,raw,oracle=positive_fixture()
        x=run(p,o,l,raw,oracle)
        self.assertEqual(x["I"],"POSTGUARD_ROSTER_PACKET_MATCH")
        self.assertEqual(x["M"],"PARTIAL_READONLY_GT_EVIDENCE")
        self.assertEqual(x["V"],"FAIL_ORIGINAL_HIDDEN")
        self.assertEqual(x["massControl"]["controlMassKg"],3)
        self.assertEqual(x["oracle"]["knownPairs"],0)
        self.assertFalse(x["solverAdmission"]);self.assertFalse(x["visualAcceptance"])
    def test_wrong_role_full_path_and_old_oracle_dll_reject(self):
        p,o,l,raw,oracle=positive_fixture()
        raw["rig_component_roster"][1]["physicsAsset"]="/Wrong/SKM_Backpack_PhysicsAsset.SKM_Backpack_PhysicsAsset"
        with self.assertRaises(ValueError):run(p,o,l,raw,oracle)
        p,o,l,raw,oracle=positive_fixture();raw["rig_component_roster"][1]["physicalReadSelected"]=True
        with self.assertRaises(ValueError):run(p,o,l,raw,oracle)
        p,o,l,raw,oracle=positive_fixture();oracle["identity"]["candidateDllSha256"]=p["oldDlls"][0]
        with self.assertRaises(ValueError):run(p,o,l,raw,oracle)
    def test_invalid_or_missing_physical_fields_preserve_identity_not_M(self):
        p,o,l,raw,oracle=positive_fixture()
        raw["bodies"][0]["valid_body"]=False # invalid numeric defaults => structural reject
        x=run(p,o,l,raw,oracle)
        self.assertEqual(x["I"],"POSTGUARD_ROSTER_PACKET_MATCH");self.assertEqual(x["M"],"REJECTED_OR_INCOMPLETE_PHYSICAL_PACKET")
        self.assertEqual(x["V"],"FAIL_ORIGINAL_HIDDEN")
        p,o,l,raw,oracle=positive_fixture()
        pelvis=next(b for b in raw["bodies"] if b["id"]=="pelvis")
        pelvis["shapes"][0]["original_body_id"]=""
        x=run(p,o,l,raw,oracle)
        self.assertEqual(x["massControl"]["status"],"PARTIAL_NO_ATTRIBUTABLE_PELVIS_MASS")
    def test_negative_actual_receipt_shape_not_postguard_identity(self):
        p,o,l,raw,oracle=positive_fixture();l["rigMeasurementFlag"]=False
        raw=packet("RIG");raw.pop("world");raw.pop("role");raw["issues"]=["RIG_SCOPE_NOT_ENABLED"]
        x=run(p,o,l,raw,None)
        self.assertEqual(x["N"],"EXACT_EARLY_REJECTION_PACKET");self.assertEqual(x["I"],"INDEPENDENT_REPORTED_ROSTER_ONLY")
        self.assertEqual(x["M"],"NOT_RUN_THIS_PACKET")
    def test_old_peer_source_closure_rejected_without_patch_replay(self):
        with self.assertRaisesRegex(ValueError,"source closure"):
            a.verify_sources(pins(),OLD_PEER,SPEC_BYTES)
    def test_exact_integrated_owner_manifest_and_source_closure(self):
        checked,s=a.verify_sources(pins(),PEER,SPEC_BYTES)
        self.assertEqual(checked.BASE,peer.BASE);self.assertEqual(s,spec)
        self.assertFalse(pins()["runtimeReady"]);self.assertIsNone(pins()["build"])
if __name__=="__main__":unittest.main(verbosity=2)
