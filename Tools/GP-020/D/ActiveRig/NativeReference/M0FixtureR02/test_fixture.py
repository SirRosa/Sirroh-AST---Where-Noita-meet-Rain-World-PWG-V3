import ast,copy,json,unittest,sys
from pathlib import Path
HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE))
import fixture_contract as c
def example():
    p=c.P;world="/Game/__PWGv3_Tester02_RIG_M0_R02/UEDPIE_0_L_RigNativeReference.L_RigNativeReference";pawn=world+":PersistentLevel.BP_SirrohCharacter_C_0"
    mesh={k:p[k] for k in ("mesh","skeleton","physicsAsset","animClass","meshTemplate")}
    mesh.update(owner=pawn,path=pawn+".SkeletalMesh",class_ignored=None,registered=True,begunPlay=True,bodyCount=23,jointCount=22,boundsMinCm=[-40,-20,0],boundsMaxCm=[40,20,190],visible=True,hiddenInGame=False)
    mesh["class"]="/Script/Engine.SkeletalMeshComponent"
    return {"schema":"GP020-RIG-M0-R02-observed-v1","world":world,"role":"authority_sp","netMode":"NM_Standalone","gameMode":p["gameMode"],"gameInstance":p["gameInstance"],
            "observationSource":"INDEPENDENT_ACTOR_ENUMERATION","placedPawnCount":0,"originalClassCount":1,
            "pawns":[{"class":p["pawnClass"],"path":pawn,"authority":True,"begunPlay":True,"initialized":True,"controllerClass":p["controllerClass"],"controllerPath":world+":PersistentLevel.PlayerController_0","controllerPawnPath":pawn,"locallyControlled":True,"locationCm":[0,0,105],"hiddenInGame":False,"meshes":[mesh]}],
            "visual":{"actors":[{"label":x} for x in p["expectedActors"]],"viewTargetLabel":p["camera"]["label"],"backgroundNoncolliding":True,"floorCollision":True,"bothLightsEnabledPositiveIntensity":True,"pawnBoundsInViewport":True}}
class Contract(unittest.TestCase):
    def test_exact_identity_positive_is_not_visual_or_solver_pass(self):
        r=c.validate_observation(example());self.assertEqual(r["status"],"IDENTITY_READY_FOR_NATIVE_M0");self.assertTrue(r["captureAllowed"]);self.assertFalse(r["visualAcceptance"]);self.assertFalse(r["solverAdmission"])
    def test_absence_and_duplicates(self):
        for count in (0,2):
            x=example();x["pawns"]=x["pawns"]*count;x["originalClassCount"]=count
            self.assertEqual(c.validate_observation(x)["status"],"BLOCKED_FIXTURE")
    def test_wrong_world_mode_or_placement(self):
        for k,v in (("world","/Game/__PWGv3_Tester01_B001/UEDPIE_0_L_NativeReference.L_NativeReference"),("gameMode","/Script/Engine.GameModeBase"),("placedPawnCount",1),("role","client")):
            x=example();x[k]=v
            with self.assertRaises(ValueError):c.validate_observation(x)
    def test_wrong_actor_or_incomplete_init(self):
        for k,v in (("class","/Script/Engine.DefaultPawn"),("controllerClass","/Script/Engine.PlayerController"),("controllerPawnPath","foreign"),("initialized",False),("begunPlay",False)):
            x=example();x["pawns"][0][k]=v
            with self.assertRaises(ValueError):c.validate_observation(x)
    def test_wrong_mesh_or_lineage(self):
        for k,v in (("owner","foreign"),("physicsAsset","foreign"),("meshTemplate","foreign"),("bodyCount",0),("registered",False)):
            x=example();x["pawns"][0]["meshes"][0][k]=v
            with self.assertRaises(ValueError):c.validate_observation(x)
    def test_dark_scene_does_not_infer_pawn_absence(self):
        x=example();x["visual"]["bothLightsEnabledPositiveIntensity"]=False
        r=c.validate_observation(x);self.assertEqual(r["visualStatus"],"VISUAL_FIXTURE_PARTIAL");self.assertEqual(r["count"],1);self.assertTrue(r["captureAllowed"])
    def test_visual_wrong_camera_and_missing_background(self):
        for k,v in (("viewTargetLabel","other"),("backgroundNoncolliding",False),("pawnBoundsInViewport",False)):
            x=example();x["visual"][k]=v
            self.assertEqual(c.validate_observation(x)["visualStatus"],"VISUAL_FIXTURE_PARTIAL")
    def test_fixture_geometry_and_source_no_runtime_spawn(self):
        p=c.P
        self.assertEqual(p["floor"]["location"][2]+p["floor"]["sizeCm"][2]/2,0)
        self.assertGreater(p["playerStart"]["location"][2],86)
        self.assertFalse(p["background"]["collision"]);self.assertEqual(len(p["lights"]),2)
        self.assertEqual(p["camera"]["tag"],"GP020RigM0Camera")
        self.assertEqual(p["camera"]["autoActivate"],"DISABLED_EXACT_CONTROLLER_VIEW_TARGET")
        src=(HERE/"create_rig_fixture.py").read_text(encoding="utf-8");ast.parse(src)
        self.assertNotIn("spawn_actor_from_class(u.Pawn",src);self.assertNotIn("spawn_actor_from_class(pawn",src)
        m=json.loads((HERE/"peer-patch.json").read_text());self.assertEqual(len(m["patches"]),4);self.assertEqual(m["scope"],"REVIEW_ONLY_NOT_RUNTIME")
if __name__=="__main__":unittest.main(verbosity=2)
