"""Only offline synthetic and mock tests. Never imports Unreal."""
import copy
import json
import math
from pathlib import Path
import tempfile
import unittest
from types import SimpleNamespace
import native_capture as c
import sample_authored as s
import validate_reference as v
import package_hashes as h

HERE = Path(__file__).parent

class RefObject:
    def __init__(self, path, **props):
        self.path = path
        self.props = props
    def get_path_name(self):
        return self.path
    def get_editor_property(self, name):
        if name not in self.props:
            raise AttributeError(name)
        return self.props[name]

class ToolsTests(unittest.TestCase):
    def setUp(self):
        self.packet = json.loads((HERE / "schema-example.json").read_text(encoding="utf-8"))
    def test_synthetic_explicit(self):
        self.assertEqual(v.validate(self.packet, True), [])
        self.assertIn("synthetic is not native evidence", v.validate(self.packet))
    def test_missing_body_measurement(self):
        self.packet["bodies"][0]["mass_kg"] = None
        self.assertIn("a mass", v.validate(self.packet, True))
    def test_nonfinite_inertia(self):
        self.packet["bodies"][0]["principal_inertia_kg_m2"][0] = float("nan")
        self.assertIn("a inertia", v.validate(self.packet, True))
    def test_duplicate_body(self):
        self.packet["bodies"][1]["id"] = "a"
        self.assertIn("unique body", v.validate(self.packet, True))
    def test_foreign_constraint(self):
        self.packet["constraints"][0]["b"] = "missing"
        errors = v.validate(self.packet, True)
        self.assertIn("j closure", errors)
        self.assertIn("constraint closure disconnected", errors)
    def test_changed_package(self):
        self.packet["evidence"]["mesh"]["post_sha256"] = "2"*64
        self.assertIn("package pre/post unchanged mesh", v.validate(self.packet, True))
    def test_missing_action(self):
        self.packet["action"] = {"state":"UNKNOWN"}
        self.assertIn("authored action unknown", v.validate(self.packet, True))
    def test_explicit_absent_action(self):
        self.packet["action"] = {"state":"EXPLICITLY_ABSENT","absence_reason":"synthetic absence","refs":["graph"]}
        self.assertEqual(v.validate(self.packet, True), [])
    def test_sample_order_and_frame(self):
        self.packet["action"]["samples"].reverse()
        self.packet["action"]["space"]="API_RETURNED_UNVERIFIED"
        errors=v.validate(self.packet, True)
        self.assertIn("ordered action sample",errors)
        self.assertIn("authored sample frame/root",errors)
    def test_unknown_evidence(self):
        self.packet["bodies"][0]["refs"]=["does-not-exist"]
        self.assertIn("a evidence refs",v.validate(self.packet,True))
    def test_facing_and_relative_projection(self):
        self.assertAlmostEqual(v.angle_xz([0,2,1],[-1,12,0],1), math.pi/2)
        self.assertAlmostEqual(v.angle_xz([0,2,1],[1,12,0],-1), math.pi/2)
        self.assertAlmostEqual(v.relative_target([0,0,1],[0,0,1],[0,0,1],[-1,0,0],1,.1),math.pi/2+.1)
        with self.assertRaises(ValueError):
            v.angle_xz([0,1,0],[1,0,0],1)
    def test_read_missing_and_nonfinite(self):
        x=RefObject("/Synthetic/Test.Test",mass=3,bad=float("inf"))
        self.assertEqual(c.fields(x,("mass","bad","missing")),{"read":{"mass":3},"unavailable":{"bad":"ValueError","missing":"AttributeError"}})
    def test_geometry_missing_no_default(self):
        self.assertEqual(c.geometry(RefObject("/Synthetic/Test.Test")),{"unavailable":"AttributeError"})
    def test_physics_asset_raw_not_live(self):
        p=c.physics_asset(RefObject("/Synthetic/Physics.Physics",skeletal_body_setups=[],constraint_setup=[]))
        self.assertEqual(p["evidence_kind"],"AUTHORED_REFLECTED_NOT_LIVE")
        self.assertEqual(p["bodies"],[])
    def test_guard_good_and_bad(self):
        with tempfile.TemporaryDirectory() as td:
            project=Path(td)/"Isolated"
            saved=project/"Saved"
            saved.mkdir(parents=True)
            u=SimpleNamespace(Paths=SimpleNamespace(convert_relative_path_to_full=lambda p:p,
                project_saved_dir=lambda:str(saved),project_dir=lambda:str(project)),
                UnrealEditorSubsystem=object,
                get_editor_subsystem=lambda t:SimpleNamespace(get_editor_world=lambda:RefObject("/Temp/Map")),
                PluginBlueprintLibrary=SimpleNamespace(get_enabled_plugin_names=lambda:[]))
            out=saved/"GP020RigNativeReference"/"run"
            self.assertEqual(c.guard(u,str(saved),str(project),str(out))[0],out.resolve())
            for bad in (saved/"not-allowed",project/"GP020RigNativeReference"/"run"):
                with self.assertRaises(ValueError):
                    c.guard(u,str(saved),str(project),str(bad))
            with self.assertRaises(ValueError):
                c.guard(u,str(saved),str(project/"wrong"),str(out))
            out.mkdir(parents=True)
            with self.assertRaises(ValueError):
                c.guard(u,str(saved),str(project),str(out))
    def test_sampling_plan_validation(self):
        plan={"schema":"gp020-rig-authored-sample-v1","asset":"/Synthetic/A.A","graph_sha256":"a"*64,"bones":["a"],"times_s":[0,.5]}
        self.assertEqual(s.check_plan(plan)[2],[0,.5])
        for bad in ([1,0],[0,0],[False,1],[0,float("nan")]):
            p=dict(plan,times_s=bad)
            with self.assertRaises(ValueError):
                s.check_plan(p)
    def test_capture_no_api_no_native_pass(self):
        with tempfile.TemporaryDirectory() as td:
            u=SimpleNamespace(SystemLibrary=SimpleNamespace(get_engine_version=lambda:"synthetic"),
                              load_asset=lambda path:None)
            p=c.capture(u,Path(td)/"new","/Temp/Fixture")
            self.assertEqual(p["status"],"COLLECTED_REVIEW_REQUIRED")
            self.assertTrue(all(x["status"]=="UNAVAILABLE" for x in p["graphs"]))
            self.assertTrue(p["gaps"])
    def test_provenance_requires_graph_and_animation_package(self):
        self.packet["transition"]["refs"]=["review"]
        del self.packet["evidence"]["animation"]
        errors=v.validate(self.packet,True)
        self.assertIn("transition requires GRAPH",errors)
        self.assertIn("animation package receipt",errors)
    def test_package_hash_read_only_change_detection(self):
        with tempfile.TemporaryDirectory() as td:
            root=Path(td).resolve()
            source=root/"Content"
            source.mkdir()
            p=source/"Mesh.uasset"
            q=source/"Mesh.uexp"
            p.write_bytes(b"fixture")
            q.write_bytes(b"sidecar")
            spec={"schema":"gp020-rig-package-plan-v1","roots":[str(source)],
                  "packages":[{"object":"/Synthetic/Mesh.Mesh","files":[str(p),str(q)]}]}
            before=h.snapshot(spec)
            after=h.snapshot(spec)
            self.assertEqual(h.compare(before,after)["status"],"UNCHANGED")
            self.assertEqual(p.read_bytes(),b"fixture")
            q.write_bytes(b"modified")
            self.assertEqual(h.compare(before,h.snapshot(spec))["status"],"CHANGED")
            self.assertNotEqual(before["packages"][0]["bundle_sha256"],h.snapshot(spec)["packages"][0]["bundle_sha256"])
    def test_package_hash_refuses_external_and_duplicate(self):
        with tempfile.TemporaryDirectory() as td:
            root=Path(td).resolve()
            source=root/"Content"
            source.mkdir()
            p=root/"outside.uasset"
            p.write_bytes(b"fixture")
            spec={"schema":"gp020-rig-package-plan-v1","roots":[str(source)],
                  "packages":[{"object":"/Synthetic/Mesh.Mesh","files":[str(p)]}]}
            with self.assertRaises(ValueError):
                h.snapshot(spec)
            p=source/"Mesh.uasset";p.write_bytes(b"fixture")
            spec["packages"][0]["files"]=[str(p),str(p)]
            with self.assertRaises(ValueError):
                h.snapshot(spec)
    def test_sampling_mock_missing_bone(self):
        class Anim(RefObject):
            def get_play_length(self):return 1
        seq=Anim("/Synthetic/A.A")
        u=SimpleNamespace(AnimationSequence=Anim,load_asset=lambda p:seq,
                          AnimationLibrary=SimpleNamespace(get_bone_names=lambda a:["real"]))
        plan={"schema":"gp020-rig-authored-sample-v1","asset":"/Synthetic/A.A","graph_sha256":"a"*64,"bones":["unknown"],"times_s":[0,.5]}
        with self.assertRaises(ValueError):
            s.sample(u,plan)

if __name__ == "__main__":
    unittest.main()
