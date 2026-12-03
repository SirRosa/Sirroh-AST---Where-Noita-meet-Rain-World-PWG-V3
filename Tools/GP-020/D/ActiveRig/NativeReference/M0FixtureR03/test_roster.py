"""Changed-risk controls for B039 accessory identity; synthetic observations."""
import copy,json,sys,tempfile,unittest
from pathlib import Path
HERE=Path(__file__).resolve().parent
PEER=Path(sys.argv.pop(1)).resolve()
sys.path.insert(0,str(HERE.parent/"M0FixtureR02"))
from test_fixture import example
# Resolve the R03 helper, not the same-named archived R02 helper.
import importlib.util
helper=importlib.util.spec_from_file_location("rig_r03_prepare_peer",HERE/"prepare_peer.py")
pp=importlib.util.module_from_spec(helper);helper.loader.exec_module(pp)
import roster_contract as rc
def observed():
    o=example();o["schema"]="GP020-RIG-M0-R03-observed-v1"
    p=o["pawns"][0];m=p["meshes"][0];m["visible"]=False;m["hiddenInGame"]=True
    a=copy.deepcopy(m);a.update(path=p["path"]+".SkeletalMeshComponent_0",mesh=rc.A["mesh"],
        skeleton="/Synthetic/Test/SKM_Backpack_Skeleton.SKM_Backpack_Skeleton",
        physicsAsset="/Synthetic/Test/SKM_Backpack_PhysicsAsset.SKM_Backpack_PhysicsAsset",
        animClass=rc.A["animClass"],visible=True,hiddenInGame=False)
    # These synthetic full asset paths are NOT asserted to be B039 paths.
    p["meshes"].append(a)
    for k in ("initialized","begunPlay"):p[k]=None
    for k in ("registered","begunPlay","meshTemplate","bodyCount","jointCount"):m[k]=None
    o["unavailable"]={k:"NOT_UFUNCTION" for k in ("pawn.initialized","pawn.begunPlay","mesh.registered",
          "mesh.begunPlay","mesh.meshTemplate","mesh.bodyCount","mesh.jointCount")}
    return o
def raw(o):
    p,by,v=rc.select(o);rows=[]
    for role,m in by.items():
        rows.append({**{k:m[k] for k in ("path","owner","class","mesh","skeleton","physicsAsset","animClass")},
                     "role":role,"registered":True,"begunPlay":True,"physicalReadSelected":role=="ORIGINAL"})
    return {"mode":"RIG","world":o["world"],"role":o["role"],"pawn":p["path"],"mesh_component":v["originalMeshPath"],
          "rig_roster_scope":"R03_ORIGINAL_PLUS_ONE_KNOWN_ACCESSORY","rig_component_roster":rows,
          "rig_accessory_measurement_excluded":True,"rig_accessory_physical_independence_proven":False,
          "components":[{"path":v["originalMeshPath"],"owner":p["path"]}],"bodies":[]}
class Tests(unittest.TestCase):
    def test_exact_native_patch_and_old_guard_retained(self):
        with tempfile.TemporaryDirectory() as td:
            out=Path(td)/"fresh";data=pp.prepare(PEER,out).decode()
            self.assertIn('else if(Meshes.Num()!=1||Meshes[0]!=Mesh)',data)
            self.assertIn('Candidate->GetPhysicsAsset()!=AccessoryMesh->GetPhysicsAsset()',data)
            self.assertIn('TEXT("GP020RigRosterR03")',data)
            self.assertIn('TEXT("rig_accessory_physical_independence_proven"),false',data)
            self.assertNotIn("SetVisibility(",data);self.assertNotIn("SetHiddenInGame(",data)
    def test_observed_roster_hidden_original_separate(self):
        o=observed();p,by,v=rc.select(o)
        self.assertEqual(v["visualStatus"],"ORIGINAL_MESH_HIDDEN_PROPERTY_OBSERVED")
        self.assertFalse(v["visualAcceptance"]);self.assertFalse(v["runtimeAdmission"])
        self.assertEqual(len(v["independentUnavailable"]),7)
        self.assertFalse(v["originalR02ContractPassed"])
        o["pawns"][0]["meshes"].reverse()
        self.assertEqual(rc.select(o)[2],v)
    def test_visible_backpack_does_not_make_original_visible(self):
        o=observed();o["pawns"][0]["meshes"][1]["visible"]=True
        self.assertFalse(rc.select(o)[2]["naturalOriginalVisibleProperties"])
        o["pawns"][0]["meshes"][0].update(visible=True,hiddenInGame=False)
        self.assertEqual(rc.select(o)[2]["visualStatus"],"READY_FOR_INDEPENDENT_IMAGE_REVIEW")
        self.assertFalse(rc.select(o)[2]["visualAcceptance"])
    def test_missing_duplicate_third_or_unknown_component_refused(self):
        for kind in ("missing","duplicate","third","unknown"):
            o=observed();m=o["pawns"][0]["meshes"]
            if kind=="missing":m.pop()
            elif kind=="duplicate":m[1]=copy.deepcopy(m[0])
            elif kind=="third":m.append(copy.deepcopy(m[1]))
            else:m[1]["mesh"]="/Foreign/Accessory.Accessory"
            with self.assertRaises(ValueError):rc.select(o)
    def test_owner_class_asset_and_suffix_refused(self):
        for key,value in (("owner","foreign"),("class","foreign"),("skeleton","/X.Wrong"),
             ("physicsAsset","/X.Wrong"),("animClass","foreign"),("path","foreign")):
            o=observed();o["pawns"][0]["meshes"][1][key]=value
            with self.assertRaises(ValueError):rc.select(o)
        o=observed();o["pawns"][0]["meshes"][1]["path"]=o["pawns"][0]["path"]+".SkeletalMeshComponent_fake"
        with self.assertRaises(ValueError):rc.select(o)
    def test_native_full_paths_and_original_selection(self):
        o=observed();p=raw(o);x=rc.review_native(o,p)
        self.assertTrue(x["nativeRosterMatched"]);self.assertFalse(x["actualIndependentMassCalibrationProven"])
        p["rig_component_roster"][1]["physicsAsset"]="/Other/SKM_Backpack_PhysicsAsset.SKM_Backpack_PhysicsAsset"
        with self.assertRaises(ValueError):rc.review_native(o,p)
        p=raw(o);p["rig_component_roster"][1]["physicalReadSelected"]=True
        with self.assertRaises(ValueError):rc.review_native(o,p)
        p=raw(o);del p["rig_roster_scope"]
        with self.assertRaises(ValueError):rc.review_native(o,p)
    def test_excluded_accessory_never_physical_rows(self):
        o=observed();p=raw(o);a=rc.select(o)[2]["accessoryPath"]
        p["components"].append({"path":a,"owner":o["pawns"][0]["path"]})
        with self.assertRaises(ValueError):rc.review_native(o,p)
        p=raw(o);p["bodies"].append({"id":"backpack","component":a})
        with self.assertRaises(ValueError):rc.review_native(o,p)
    def test_unknown_shape_ownership_not_calibrated(self):
        o=observed();p=raw(o);b={"id":"pelvis","component":p["mesh_component"],"snapshot_handle_id":"h0",
            "valid_body":True,"original_handle_present":True,"original_component_matches":True,
            "welded":False,"weld_root_id":"pelvis","shapes":[{"original_body_id":"pelvis","actual_actor_id":"h0"}]}
        p["bodies"]=[b]
        self.assertEqual(rc.review_native(o,p)["rawOriginalShapeOwnershipCandidates"],["pelvis"])
        b["shapes"].append({"original_body_id":"","actual_actor_id":"h0"})
        self.assertEqual(rc.review_native(o,p)["rawOriginalShapeOwnershipCandidates"],[])
    def test_unknown_does_not_hide_false_native_or_independent(self):
        o=observed();o["pawns"][0]["initialized"]=False
        with self.assertRaises(ValueError):rc.select(o)
        o=observed();p=raw(o);p["rig_component_roster"][0]["registered"]=False
        with self.assertRaises(ValueError):rc.review_native(o,p)
if __name__=="__main__":unittest.main(verbosity=2)
