"""Changed-risk synthetic cases ONLY. No runtime, no prior-suite replay."""
import copy,json,sys,unittest
from pathlib import Path
HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE.parent/"M0FixtureR02"))
from test_fixture import example
import acceptance as a
def pins():return json.loads((HERE/"expected.json").read_text())
def future():
    p=pins();p.update(state="OWNER_BUILD_ACCEPTED_PINS_REVIEW_REQUIRED",runtimeReady=True)
    p["build"]={k:("a"*40 if k in ("sourceCommit","manifestBlob","resultCommit","resultBlob") else "b"*64) for k in p["requiredBuildFields"]}
    p["build"]["status"]="ACCEPTED_NATIVE_BUILD_AND_RESTORE"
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
        p=future();l=launch(p,observed())
        self.assertIn("MISSING",a.mass_witness({},roster,norm,None,l)["status"])
        self.assertIn("NO_ATTRIBUTABLE",a.mass_witness({},{"rawOriginalShapeOwnershipCandidates":[]},norm,None,l)["status"])
        row["actorId"]["status"]="UNAVAILABLE"
        self.assertIn("NO_ATTRIBUTABLE",a.mass_witness({},roster,norm,None,l)["status"])
        row["actorId"]["status"]="MEASURED"
        c=dict(method="INDEPENDENT_SUPPORTED_PELVIS_MASS_READ",pid=l["pid"],run=l["run"],nonce=l["nonce"],
            component=l["meshComponent"],bone="pelvis",readOnly=True,api="SYNTHETIC",evidenceSha256="c"*64,massKg=2.1)
        self.assertFalse(a.mass_witness({},roster,norm,c,l)["calibrationAccepted"])
        with self.assertRaises(ValueError):a.mass_witness({},roster,norm,{**c,"component":l["capsulePath"]},l)
if __name__=="__main__":unittest.main(verbosity=2)
