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
import authored_projection as a
import frame_r03 as f
import anchor_r04 as ar
import planar_reference as pr
import complete_reference as cr
import axes_r05 as ax
import rig_diagnostic_contract as rd
import authored_getup_plan as gp
import geometric_support as gs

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


class B001AuthoredTests(unittest.TestCase):
    def setUp(self):
        repo=HERE.parents[4]
        self.actual=json.loads((repo/"Docs/Stages/GP-020/Tasks/GP-020-RIG/B001-AuthoredRigDescriptor.json").read_text(encoding="utf-8"))
        self.by={b["bone"]:b for b in self.actual["bodies"]}
        self.identity={"originCm":[0,0,0],"axes":[[1,0,0],[0,1,0],[0,0,1]],"uniformScale":1}

    def test_actual_b001_descriptor(self):
        result=a.validate_authored(self.actual)
        self.assertEqual(result["bodyCount"],23)
        self.assertEqual(result["constraintCount"],22)
        self.assertAlmostEqual(result["authoredOverrideSumKg"],72.5)
        self.assertEqual(result["unknownEffectiveMassCount"],23)
        self.assertEqual(result["missingSerializedAnchorA"],6)

    def test_actual_disabled_mass_override_refused(self):
        neck=self.by["neck_02"]
        self.assertFalse(neck["overrideEnabled"])
        neck["authoredMassOverrideKg"]=neck["disabledOverrideValueKg"]
        with self.assertRaises(ValueError): a.validate_authored(self.actual)

    def test_actual_effective_invention_refused(self):
        self.by["pelvis"]["effectiveMassKg"]=5
        with self.assertRaises(ValueError): a.validate_authored(self.actual)

    def test_actual_constraint_missing_reference_refused(self):
        self.actual["joints"][0]["b"]="nonexistent"
        with self.assertRaises(ValueError): a.validate_authored(self.actual)

    def test_actual_limit_cannot_be_promoted(self):
        self.actual["joints"][0]["effectivePlanarLimitRad"]=[-.5,.5]
        with self.assertRaises(ValueError): a.validate_authored(self.actual)

    def test_actual_foot_dimensions_with_synthetic_frames(self):
        foot=self.by["foot_l"]["shape"]
        self.assertEqual(foot["dimensionsCm"],[7,21,10])
        # Synthetic frame deliberately demonstrates why the native bone
        # transform is essential. Neither width is measured native support.
        x=a.project_shape(foot,self.identity)
        self.assertAlmostEqual(x["widthXCm"],7)
        self.assertAlmostEqual(x["heightZCm"],10)
        yaw90=dict(self.identity,axes=[[0,1,0],[-1,0,0],[0,0,1]])
        y=a.project_shape(foot,yaw90)
        self.assertAlmostEqual(y["widthXCm"],21)
        self.assertIsNone(self.actual["supportCandidates"][0]["actualXZSupportWidthCm"])

    def test_actual_hand_oblique_synthetic_frame_hull(self):
        h=self.by["hand_r"]["shape"]
        q=math.sqrt(.5)
        f=dict(self.identity,axes=[[q,q,0],[-.5,.5,q],[.5,-.5,q]])
        projected=a.project_shape(h,f)
        self.assertEqual(projected["type"],"CONVEX_POLYGON")
        self.assertGreaterEqual(len(projected["verticesCm"]),4)
        self.assertLessEqual(len(projected["verticesCm"]),8)
        self.assertLessEqual(projected["widthXCm"],math.hypot(*h["dimensionsCm"]))

    def test_actual_capsule_synthetic_axis_projection(self):
        calf=self.by["calf_l"]["shape"]
        p=a.project_shape(calf,self.identity)
        self.assertAlmostEqual(p["radiusCm"],6.25)
        self.assertAlmostEqual(p["heightZCm"],42)
        f=dict(self.identity,axes=[[1,0,0],[0,0,-1],[0,1,0]])
        p=a.project_shape(calf,f)
        self.assertEqual(p["type"],"CIRCLE")
        self.assertAlmostEqual(p["heightZCm"],12.5)

    def test_projection_refuses_missing_or_nonrigid_frames(self):
        foot=self.by["foot_r"]["shape"]
        for frame in (None,{},dict(self.identity,uniformScale=[1,2,1]),
                      dict(self.identity,axes=[[1,0,0],[0,1,0],[0,0,-1]]),
                      dict(self.identity,axes=[[1,0,0],[1,0,0],[0,0,1]])):
            with self.assertRaises(ValueError):a.project_shape(foot,frame)

    def test_missing_serialized_anchor_cannot_default(self):
        j=next(j for j in self.actual["joints"] if j["aAnchorCm"] is None)
        with self.assertRaises(ValueError):a.anchor_closure(j,self.identity,self.identity)

    def test_anchor_closure_math_on_synthetic_pose(self):
        j={"aAnchorCm":[1,2,3],"bAnchorCm":[0,0,0]}
        b=dict(self.identity,originCm=[1,8,3])
        x=a.anchor_closure(j,self.identity,b)
        self.assertAlmostEqual(x["closureXZCm"],0)
        self.assertAlmostEqual(x["closure3DCm"],6)



class R03FrameTests(unittest.TestCase):
    def assertVec(self,a,b):
        for x,y in zip(a,b):self.assertAlmostEqual(x,y,places=7)
    def test_ue_yaw_pitch_roll_conventions(self):
        for rot,p,expected in [([0,90,0],[1,0,0],[0,1,0]),
                               ([90,0,0],[1,0,0],[0,0,1]),
                               ([0,0,90],[0,1,0],[0,0,-1])]:
            self.assertVec(a.transform(p,f.from_rotator([0,0,0],rot,[1,1,1])),expected)
    def test_composition_order_and_scaling(self):
        parent=f.from_rotator([10,0,0],[0,90,0],[2,2,2])
        child=f.from_rotator([3,0,0],[0,0,0],[1,1,1])
        p=[1,2,3]
        self.assertVec(a.transform(p,f.compose(parent,child)),a.transform(a.transform(p,child),parent))
        self.assertVec(a.transform([0,0,0],f.compose(parent,child)),[10,6,0])
    def test_quat_normalization_rejects_bad_transform(self):
        for q,s in [([0,0,0,0],[1,1,1]),([0,0,0,1],[1,2,1]),([0,0,0,1],[-1,-1,-1])]:
            with self.assertRaises(ValueError):f.from_quat([0,0,0],q,s)
    def test_native_math_source_route_mock(self):
        class V:
            def __init__(self,x,y,z):self.x=x;self.y=y;self.z=z
        class R:
            # Mock native MakeRotator parameter order (roll,pitch,yaw).
            def __init__(self,roll,pitch,yaw):self.pitch=pitch;self.yaw=yaw;self.roll=roll
        class T:
            def __init__(self,l,r,s):
                self.translation=l;self.scale3d=s
                x,y,z,w=f.rotator_quat(f.rotator(r))
                self.rotation=SimpleNamespace(x=x,y=y,z=z,w=w)
            def transform_location(self,p):return V(*a.transform(f.vec(p),f.from_native(self)))
        u=SimpleNamespace(Vector=V,Rotator=R,Transform=T)
        self.assertEqual(f.preflight_math(u)["status"],"PASS")
        class Bad(T):
            def transform_location(self,p):return V(0,0,0)
        with self.assertRaises(ValueError):f.preflight_math(SimpleNamespace(Vector=V,Rotator=R,Transform=Bad))
        with self.assertRaises(ValueError):f.preflight_math(SimpleNamespace(Vector=V,Rotator=R))
    def test_existing_samples_no_invented_capsule_frame(self):
        by={"pelvis":{"shape":{"type":"BOX","dimensionsCm":[2,3,4],"centerInBoneCm":[0,0,0],"ueRotatorDegrees":[0,0,0]}}}
        rep={"samples":[{"time_s":0,"bones":{"pelvis":{"translation":[1,2,3],"rotation":[0,0,0,1],"scale":[1,1,1]}}}]}
        p=f.reuse_samples(rep,None,by)[0]["bones"]["pelvis"]
        self.assertIn("componentFrame",p);self.assertNotIn("capsuleFrame",p)
        p=f.reuse_samples(rep,f.IDENTITY,by)[0]["bones"]["pelvis"]
        self.assertEqual(p["pelvisRelativeXZCm"],[0,0])
    def test_missing_anchor_requires_actual_value(self):
        j={"aAnchorCm":None,"bAnchorCm":[1,2,3],"aPrimary":[1,0,0],"aSecondary":[0,1,0],"bPrimary":[1,0,0],"bSecondary":[0,1,0]}
        class I:
            def __init__(self,missing=False):self.missing=missing
            def get_editor_property(self,k):
                vals={"pos1":[0,0,0],"pos2":[1,2,3],"pri_axis1":[1,0,0],"sec_axis1":[0,1,0],"pri_axis2":[1,0,0],"sec_axis2":[0,1,0]}
                if k=="pos1" and self.missing:raise AttributeError(k)
                x,y,z=vals[k];return SimpleNamespace(x=x,y=y,z=z)
        out,obs=f.resolve_anchor(I(),j)
        self.assertEqual(out["aAnchorCm"],[0,0,0])
        self.assertIsNone(j["aAnchorCm"])
        with self.assertRaises(AttributeError):f.resolve_anchor(I(True),j)
        with self.assertRaises(ValueError):f.resolve_anchor(I(),dict(j,bAnchorCm=[3,2,1]))
    def test_missing_bindings_fail_before_assets(self):
        with self.assertRaises(ValueError):f.pose_bindings(SimpleNamespace(AnimPoseExtensions=SimpleNamespace(),AnimPoseSpaces=SimpleNamespace()))
    def test_b002_sample_identity_requires_exact_times(self):
        bones={b:{} for b in ["pelvis","spine_05","foot_l","foot_r","calf_l","calf_r","thigh_l","thigh_r","hand_l","hand_r","lowerarm_l","lowerarm_r","upperarm_l","upperarm_r"]}
        packet={"chooser":{"object":"/Game/Characters/UEFN_Mannequin/Animations/Ragdoll/CHT_GetUpMontages.CHT_GetUpMontages",
            "authored_representative":{"montage":"/Game/AM_M_ragdoll_getup_roll_L.AM_M_ragdoll_getup_roll_L",
                "segment":{"sequence":"/Game/M_ragdoll_getup_roll_L.M_ragdoll_getup_roll_L"},
                "samples":[{"time_s":x,"bones":bones} for x in [0,1.25,2.5]]}}}
        self.assertEqual(len(f.reuse_b002(packet)["samples"]),3)
        packet["chooser"]["authored_representative"]["samples"][1]["time_s"]=1
        with self.assertRaises(ValueError):f.reuse_b002(packet)


class B004PlanarAndAnchorTests(unittest.TestCase):
    def setUp(self):
        repo=HERE.parents[4]
        d=repo/"Docs/Stages/GP-020/Tasks/GP-020-RIG"
        self.desc=json.loads((d/"B001-AuthoredRigDescriptor.json").read_text(encoding="utf-8"))
        self.plan=json.loads((d/"B004-PlanarReference.json").read_text(encoding="utf-8"))
        self.j=next(j for j in self.desc["joints"] if j["id"]==ar.CONTROL)
    def row(self,j,override=None,outer=ar.ASSET):
        vals={"JointName":'"'+j["authoredJointName"]+'"',"ConstraintBone1":'"'+j["a"]+'"',"ConstraintBone2":'"'+j["b"]+'"'}
        for k,target in ar.FIELDS.items():
            v=j[target]
            if v is not None:vals[k]="(X=%s,Y=%s,Z=%s)"%tuple(v)
        vals["ProfileInstance"]='(Test=(Pos1=(X=999,Y=999,Z=999)),Name="quoted,inside")'
        if override:
            for k,v in override.items():
                if v is None:vals.pop(k,None)
                else:vals[k]=v
        return "LogExec: 0) PhysicsConstraintTemplate "+outer+":"+j["id"]+".DefaultInstance = ("+",".join(k+"="+v for k,v in vals.items())+")"
    def test_actual_planar_static_descriptor(self):
        self.assertEqual(pr.validate(self.plan,self.desc),{"bodies":23,"knownPairs":16,"blockedPairs":6,"components":7,"solverAdmission":False})
    def test_planar_rejects_missing_anchor_promotion(self):
        j=next(j for j in self.plan["joints"] if j["status"]=="BLOCKED_NATIVE_POS1")
        j["aLocalAuthoredCm"]=[0,0,0]
        with self.assertRaises(ValueError):pr.validate(self.plan,self.desc)
    def test_planar_rejects_runtime_or_mass(self):
        self.plan["bodies"][0]["effectiveMassKg"]=1
        with self.assertRaises(ValueError):pr.validate(self.plan,self.desc)
    def test_exact_native_command_only(self):
        self.assertEqual(ar.command(ar.CONTROL),"GETALL /Script/Engine.PhysicsConstraintTemplate DefaultInstance OUTER="+ar.ASSET+" NAME="+ar.CONTROL)
        for bad in ("PhysicsConstraintTemplate_999","SET x y",""):
            with self.assertRaises(ValueError):ar.command(bad)
    def test_control_export_parser(self):
        v=ar.parse_export(self.row(self.j),self.j)
        self.assertEqual(v["aAnchorCm"],self.j["aAnchorCm"])
        self.assertEqual(v["bAnchorCm"],self.j["bAnchorCm"])
    def test_missing_explicit_pos1_never_inferred(self):
        j=next(j for j in self.desc["joints"] if j["id"]==ar.MISSING[0])
        with self.assertRaises(ValueError):ar.parse_export(self.row(j),j)
        # Synthetic nonzero returned value demonstrates direct read, not guessed zero.
        v=ar.parse_export(self.row(j,{"Pos1":"(X=0.25,Y=-1.5,Z=2.0)"}),j)
        self.assertEqual(v["aAnchorCm"],[.25,-1.5,2])
    def test_wrong_outer_duplicate_wrong_bone_or_truncation(self):
        for s in (self.row(self.j,outer="/Game/Other.Other"),self.row(self.j)+"\n"+self.row(self.j),
                  self.row(self.j,{"ConstraintBone1":'"wrong"'}),self.row(self.j)[:-3],
                  self.row(self.j,{"Pos2":"(X=0,Y=0,Z=0)"}),self.row(self.j,{"Pos1":"(X=0,Y=0)"})):
            with self.assertRaises(ValueError):ar.parse_export(s,self.j)
    def test_native_export_vector_formats(self):
        self.assertEqual(ar.vector("X=1.5 Y=-2e-3 Z=+0"),[1.5,-.002,0])
        for bad in ("(X=0,Y=0)","(X=0,Y=0,Z=nan)","X=1,Y=2,Z=3,other=4"):
            with self.assertRaises(ValueError):ar.vector(bad)
    def test_log_slice_requires_markers(self):
        with tempfile.TemporaryDirectory() as td:
            p=Path(td)/"log"
            start="OLD DATA\n";row=self.row(self.j)
            p.write_text(start+"GP020_RIG_GETALL_BEGIN_"+ar.CONTROL+"\n"+row+"\nGP020_RIG_GETALL_END_"+ar.CONTROL+"\n",encoding="utf-8")
            self.assertEqual(ar.parse_export(ar.log_window(p,len(start),ar.CONTROL),self.j)["aAnchorCm"],self.j["aAnchorCm"])


class B008CompleteReferenceTests(unittest.TestCase):
    def setUp(self):
        d=HERE.parents[4]/"Docs/Stages/GP-020/Tasks/GP-020-RIG"
        self.original=json.loads((d/"B001-AuthoredRigDescriptor.json").read_text(encoding="utf-8"))
        self.b004=json.loads((d/"B004-PlanarReference.json").read_text(encoding="utf-8"))
        self.p=json.loads((d/"B008-CompleteAuthoredReference.json").read_text(encoding="utf-8"))
    def test_actual_complete_reference(self):
        self.assertEqual(cr.validate(self.p,self.b004,self.original),{"bodies":23,"anchors":22,"orientationPairs":20,"components":1,"aabbCandidates":85,"depthSeparated":40,"solverAdmission":False})
    def test_reject_invented_orientation(self):
        j=next(j for j in self.p["joints"] if j["id"] in cr.MISSING_AXES)
        j["authoredLocalFields"]["aPrimary"]=[1,0,0]
        with self.assertRaises(ValueError):cr.validate(self.p,self.b004,self.original)
    def test_reject_missing_receipt_and_tampered_axis(self):
        q=copy.deepcopy(self.p)
        j=next(j for j in q["joints"] if j["id"] in cr.NEW_ANCHORS)
        j["sourceLogWindowSha256"]=None
        with self.assertRaises(ValueError):cr.validate(q,self.b004,self.original)
        j=next(j for j in self.p["joints"] if j["id"] in cr.NEW_ANCHORS)
        j["aFrame"]["primaryInCapsule"]=[0,1,0]
        with self.assertRaises(ValueError):cr.validate(self.p,self.b004,self.original)
    def test_reject_false_contact_policy(self):
        self.p["overlapReview"]["policy"]="all_depth_separated_ignore"
        with self.assertRaises(ValueError):cr.validate(self.p,self.b004,self.original)
    def test_reject_changed_geometry_and_live_admission(self):
        q=copy.deepcopy(self.p);q["bodies"][0]["widthXCm"]+=1
        with self.assertRaises(ValueError):cr.validate(q,self.b004,self.original)
        self.p["solverAdmission"]=True
        with self.assertRaises(ValueError):cr.validate(self.p,self.b004,self.original)
    def test_principal_inertia_uses_measured_axes_and_units(self):
        ident=[[1.,0.,0.],[0.,1.,0.],[0.,0.,1.]]
        self.assertAlmostEqual(cr.planar_inertia([100,200,300],ident,[0,1,0]),.02)
        theta=math.sqrt(.5);rot=[[theta,theta,0],[-theta,theta,0],[0,0,1]]
        self.assertAlmostEqual(cr.planar_inertia([100,200,300],rot,[0,1,0]),.015)
        with self.assertRaises(ValueError):cr.planar_inertia([0,200,300],ident,[0,1,0])
        with self.assertRaises(ValueError):cr.planar_inertia([100,200,300],None,[0,1,0])
    def test_axis_probe_allowlist_no_accepted_r04_commands(self):
        for jid in ax.IDS:self.assertTrue(ax.command(jid).endswith("NAME="+jid))
        for jid in (ar.CONTROL,*ar.MISSING,"SET A B"):
            with self.assertRaises(ValueError):ax.command(jid)
    def test_new_axis_explicit_parser(self):
        j=next(j for j in self.original["joints"] if j["id"]==ax.IDS[0])
        vals={"JointName":'"'+j["authoredJointName"]+'"',"ConstraintBone1":'"'+j["a"]+'"',"ConstraintBone2":'"'+j["b"]+'"'}
        for k,target in ar.FIELDS.items():
            if j[target] is not None:vals[k]="(X=%s,Y=%s,Z=%s)"%tuple(j[target])
        def row():
            return "LogExec: 0) PhysicsConstraintTemplate "+ar.ASSET+":"+j["id"]+".DefaultInstance = ("+",".join(k+"="+v for k,v in vals.items())+")"
        with self.assertRaises(ValueError):ax.parse(row(),j)
        # Synthetic values only; actual source axes remain unknown until read.
        vals["PriAxis1"]="(X=0,Y=1,Z=0)";vals["SecAxis1"]="(X=0,Y=0,Z=1)"
        self.assertEqual(ax.parse(row(),j)["aPrimary"],[0,1,0])
        vals["SecAxis1"]=vals["PriAxis1"]
        with self.assertRaises(ValueError):ax.parse(row(),j)


class RigDiagnosticContractTests(unittest.TestCase):
    def setUp(self):
        d=HERE.parents[4]/"Docs/Stages/GP-020/Tasks/GP-020-RIG"
        self.spec=json.loads((d/"RIG-DiagnosticRequirements-v1.json").read_text(encoding="utf-8"))
        self.frame=copy.deepcopy(f.IDENTITY)
        self.id={"engineCL":56057345,"candidateDllSha256":"a"*64,"sourceCommit":"b"*40,"run":"fixture","nonce":"nonce","worldId":"world","pawnId":"pawn","incarnation":"epoch1","role":"authority_sp"}
        self.binding={k:self.spec["assets"][k] for k in ("pawnClass","mesh","skeleton","physicsAsset","animationClass")}
        self.binding.update(componentOwnerId="pawn",componentPath="fixture:mesh")
        self.expected={"scope":"M1","identity":self.id,"binding":self.binding}
        def m(v):return {"status":"MEASURED","value":copy.deepcopy(v),"source":"synthetic"}
        def n(reason="unsupported"):return {"status":"UNAVAILABLE","value":None,"source":"synthetic","reason":reason}
        self.m=m;self.n=n
        bodies=[]
        for i,b in enumerate(self.spec["bodyIds"]):
            aid="actor"+str(i);bid="body"+str(i)
            shape={"id":"shape"+str(i),"actualActorId":aid,"originalOwnerId":bid,"geometryType":"CAPSULE",
                   "localFrame":m(self.frame),"geometry":m({"kind":"CAPSULE","dimensionsCm":[2,3]}),
                   "effectiveFilter":m({"objectType":1,"responses":[2]*64,"layout":"synthetic","queryWords":["0x00000000"],"simulationWords":["0x00000000"]}),
                   "flags":m({"query":True,"simulation":True}),"material":m({"friction":.5,"restitution":0}),
                   "boundsWorldCm":m({"min":[-1,-1,-1],"max":[1,1,1]})}
            bodies.append(dict(b,state="SIMULATED",actorId=m(aid),bodyInstanceId=m(bid),weldParentId={"status":"NOT_APPLICABLE","value":None,"source":"synthetic","reason":"PROVEN_NO_WELD"},
                massKg=m(1),principalInertiaKgCm2=m([1,2,3]),massFrameWorld=m(self.frame),bodyFrameWorld=m(self.frame),
                linearVelocityCmS=m([0,0,0]),angularVelocityRadS=m([0,0,0]),profile=m("synthetic"),
                physicalProperties=m({"gravity":True,"linearDamping":.1,"angularDamping":.2,"dof":"synthetic"}),shapes=m([shape])))
        by={b["bone"]:b["actorId"]["value"] for b in bodies};joints=[]
        for i,j in enumerate(self.spec["constraintIds"]):
            axes=["X","Y","Z","Swing1","Swing2","Twist"]
            limits=[{"axis":x,"motion":"LOCKED","limit":None,"unit":"cm" if x in axes[:3] else "rad"} for x in axes]
            drives={"angularMode":"SLERP","groups":[{"group":x,"positionEnabled":False,"velocityEnabled":False,"positionStrength":0,"velocityStrength":0,"maxForce":0,"unitReceipt":"synthetic"} for x in ("X","Y","Z","Swing","Twist","SLERP")],
                    "linearPositionTargetCm":[0,0,0],"linearVelocityTargetCmS":[0,0,0],"angularOrientationTargetQuat":[0,0,0,1],"angularVelocityTargetRaw":[0,0,0],"angularVelocityUnitReceipt":"synthetic"}
            joints.append(dict(j,state="VALID_ACTIVE",instanceId=m("joint"+str(i)),actualActorIds=m([by[j["child"]],by[j["parent"]]]),
               childLocalFrame=m(self.frame),parentLocalFrame=m(self.frame),profile=m("synthetic"),limits=m(limits),disableCollision=m(True),drives=m(drives),
               solverFlags=m({"projection":False,"shockPropagation":False,"massConditioning":False}),appliedReaction=n()))
        pairs=[{"a":b["bone"],"b":c["bone"],"decision":"ALLOWED","source":"synthetic"} for i,b in enumerate(bodies) for c in bodies[i+1:]]
        self.p={"schema":"GP020-RIG-NORMALIZED-DIAGNOSTIC-v1","solverAdmission":False,"scope":"M1","identity":copy.deepcopy(self.id),"binding":copy.deepcopy(self.binding),
                "timing":{"phase":"GT_SNAPSHOT","coherence":"COHERENT_EXTERNAL_SNAPSHOT","sequence":1,"resim":None,"solverFrame":None,"substep":None,"solverDtS":None,"solverTimeS":None,"phaseEvidenceSha256":None},
                "overflow":False,"droppedSamples":0,"bodies":bodies,"constraints":joints,"pairDecisions":pairs,
                "capsule":{"separate":True,"actorId":"capsule","state":m({"radiusCm":30,"halfHeightCm":86,"profile":"synthetic","simulation":False,"collisionEnabled":True,"worldFrame":self.frame})},
                "contacts":n(),"pose":n(),"action":n()}
    def check(self):return rd.validate(self.p,self.spec,self.expected)
    def test_synthetic_parameter_fields_only(self):
        r=self.check();self.assertTrue(r["parameterFieldsComplete"]);self.assertFalse(r["solverAdmission"]);self.assertFalse(r["solverClockFieldsPresent"])
    def test_wrong_role_world_owner_or_asset(self):
        for key in ("worldId","pawnId","nonce","incarnation","role"):
            p=copy.deepcopy(self.p);p["identity"][key]="wrong"
            with self.assertRaises(ValueError):rd.validate(p,self.spec,self.expected)
        self.p["binding"]["componentOwnerId"]="wrong"
        with self.assertRaises(ValueError):self.check()
    def test_invalid_body_no_numeric_defaults(self):
        self.p["bodies"][0]["state"]="INVALID"
        with self.assertRaises(ValueError):self.check()
    def test_missing_mass_frame_is_partial(self):
        self.p["bodies"][0]["massFrameWorld"]=self.n("unreflected")
        self.assertFalse(self.check()["parameterFieldsComplete"])
    def test_duplicate_actor_shape_and_wrong_constraint_endpoints(self):
        p=copy.deepcopy(self.p);p["bodies"][1]["shapes"]["value"][0]["id"]=p["bodies"][0]["shapes"]["value"][0]["id"]
        with self.assertRaises(ValueError):rd.validate(p,self.spec,self.expected)
        self.p["constraints"][0]["actualActorIds"]["value"].reverse()
        with self.assertRaises(ValueError):self.check()
    def test_incomplete_filter64_unknown_pair_and_overflow(self):
        p=copy.deepcopy(self.p);p["bodies"][0]["shapes"]["value"][0]["effectiveFilter"]["value"]["responses"].pop()
        with self.assertRaises(ValueError):rd.validate(p,self.spec,self.expected)
        self.p["pairDecisions"][0]["decision"]="UNKNOWN"
        self.assertFalse(self.check()["parameterFieldsComplete"])
        self.p["pairDecisions"][0]["decision"]="ALLOWED";self.p["overflow"]=True
        self.assertFalse(self.check()["parameterFieldsComplete"])
    def test_game_time_not_solver_time(self):
        self.p["timing"]["solverDtS"]=.016
        with self.assertRaises(ValueError):self.check()
    def test_original_shape_owner_not_physics_actor(self):
        b=self.p["bodies"][0];b["shapes"]["value"][0]["originalOwnerId"]=b["actorId"]["value"]
        self.assertFalse(self.check()["parameterFieldsComplete"])
    def test_noncoherent_receipt_not_coherent(self):
        self.p["timing"]["coherence"]="NONCOHERENT"
        self.assertTrue(self.check()["parameterFieldsComplete"])
        self.assertFalse(self.check()["coherentParameterSnapshot"])
    def test_drive_groups_and_invalid_reaction(self):
        p=copy.deepcopy(self.p);p["constraints"][0]["drives"]["value"]["groups"][-1]["group"]="Swing1"
        with self.assertRaises(ValueError):rd.validate(p,self.spec,self.expected)
        j=self.p["constraints"][0];j["state"]="BROKEN";j["appliedReaction"]=self.m({"linearRaw":[0,0,0],"angularRaw":[0,0,0],"unitReceipt":"synthetic"})
        with self.assertRaises(ValueError):self.check()
    def test_capsule_separate_and_no_destructive_action(self):
        p=copy.deepcopy(self.p);p["capsule"]["actorId"]=p["bodies"][0]["actorId"]["value"]
        with self.assertRaises(ValueError):rd.validate(p,self.spec,self.expected)
        self.p["action"]=self.m({"mode":"synthetic","profile":"synthetic","rootMotionConsumedByObserver":True})
        with self.assertRaises(ValueError):self.check()


class B010GetupPlanTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        d=HERE.parents[4]/"Docs/Stages/GP-020/Tasks/GP-020-RIG"
        cls.b001=json.loads((d/"B001-AuthoredRigDescriptor.json").read_text(encoding="utf-8"))
        cls.b004=json.loads((d/"B004-PlanarReference.json").read_text(encoding="utf-8"))
        cls.b008=json.loads((d/"B008-CompleteAuthoredReference.json").read_text(encoding="utf-8"))
        cls.p=json.loads((d/"B010-CompleteAuthoredReference.json").read_text(encoding="utf-8"))
    def test_b010_complete_basis(self):
        self.assertEqual(gp.validate_b010(self.p,self.b008,self.b004,self.b001),{"bodies":23,"anchorPairs":22,"orientationPairs":22,"solverAdmission":False})
    def test_b010_no_promotion_or_unmeasured_axes(self):
        p=copy.deepcopy(self.p);p["solverAdmission"]=True
        with self.assertRaises(ValueError):gp.validate_b010(p,self.b008,self.b004,self.b001)
        p=copy.deepcopy(self.p);j=next(j for j in p["joints"] if j["id"] in cr.MISSING_AXES);j["orientationSupplement"]["logWindowSha256"]="0"*64
        with self.assertRaises(ValueError):gp.validate_b010(p,self.b008,self.b004,self.b001)
    def test_exact_reference_forward_kinematics(self):
        tree=gp.Tree(self.p);theta={b:0. for b in tree.bodies};pos=tree.fk(theta)
        ref=tree.bodies["pelvis"]["referenceOriginXZCm"]
        self.assertLess(tree.closure(pos,theta),1e-10)
        self.assertLess(max(math.dist(pos[b],gp.sub(tree.bodies[b]["referenceOriginXZCm"],ref)) for b in pos),1e-5)
    def test_actual_sparse_targets_anchor_preserving_and_not_live(self):
        result=gp.report(self.p)
        self.assertEqual([x["timeS"] for x in result["samples"]],[0,1.25,2.5])
        self.assertEqual(result,gp.report(self.p))
        for s in result["samples"]:
            self.assertLess(s["maxAnchorClosureCm"],1e-10)
            self.assertLessEqual(s["finalSquaredErrorCm2"],s["initialSquaredErrorCm2"])
            self.assertGreaterEqual(s["maxObservedPositionErrorCm"]+1e-8,s["lowerBoundMaxPositionErrorCm"])
            self.assertFalse(s["solverAdmission"]);self.assertFalse(s["effectiveLimitsKnown"])
            self.assertIn("hand_l",s["orientationUnconstrainedByDescendantTargets"])
            print("GETUP_TARGET",s["timeS"],"rms_cm",s["rmsObservedPositionErrorCm"],"max_cm",s["maxObservedPositionErrorCm"],"lower_bound_cm",s["lowerBoundMaxPositionErrorCm"],"anchor_closure_cm",s["maxAnchorClosureCm"])
    def test_missing_and_nonfinite_fail_closed(self):
        tree=gp.Tree(self.p)
        for targets in ({"pelvis":[1,0],"foot_l":[1,1]},{"pelvis":[0,0],"foot_l":[float("nan"),1]},{"pelvis":[0,0],"foreign":[0,1]}):
            with self.assertRaises(ValueError):tree.fit(targets)
        with self.assertRaises(ValueError):tree.fit({"pelvis":[0,0],"foot_l":[1,1]},sweeps=0)


class B010GeometricSupportTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        d=HERE.parents[4]/"Docs/Stages/GP-020/Tasks/GP-020-RIG"
        cls.p=json.loads((d/"B010-CompleteAuthoredReference.json").read_text(encoding="utf-8"))
        cls.result=gs.report(cls.p)
    def test_exact_rounded_convex_distance(self):
        def circ(x,r=1):return ([[x,0.]],r)
        self.assertAlmostEqual(gs.signed_separation(circ(0),circ(3)),1)
        self.assertAlmostEqual(gs.signed_separation(circ(0),circ(1)),-1)
        self.assertAlmostEqual(gs.signed_separation(circ(0),circ(0)),-2)
        square=([[-1,-1],[1,-1],[1,1],[-1,1]],0.)
        self.assertAlmostEqual(gs.signed_separation(square,circ(0,.5)),-1.5)
        self.assertAlmostEqual(gs.signed_separation(square,circ(2,.5)),.5)
        self.assertAlmostEqual(gs.signed_separation(([[0,-2],[0,2]],.25),circ(1,.5)),.25)
        self.assertAlmostEqual(gs.signed_separation(square,([[0,-2],[0,2]],0.)),-1.)
    def test_distance_rotation_translation_swap_invariant(self):
        p=([[-1,-1],[1,-1],[1,1],[-1,1]],.3)
        q=([[2.5,-1],[2.5,2]],.4)
        want=gs.signed_separation(p,q)
        def move(s):return ([gp.add(gp.rotate(v,.69),[300,-217]) for v in s[0]],s[1])
        self.assertAlmostEqual(gs.signed_separation(move(p),move(q)),want,places=10)
        self.assertAlmostEqual(gs.signed_separation(q,p),want,places=10)
    def test_actual_reference_exact_pair_closure_and_no_filter_inference(self):
        self.assertEqual(self.result["sourceB010Sha256"],"7be412498267ab3d4f858e00cebfa146e7d1661e60a07661682bf7bbf3dd2805")
        for t,g in [("bind",self.result["bind"])]+[(x["timeS"],x["geometry"]) for x in self.result["sparseFittedSamples"]]:
            self.assertEqual(len(g["pairs"]),253)
            self.assertEqual(len({(p["a"],p["b"]) for p in g["pairs"]}),253)
            self.assertTrue(all(p["effectivePairDecision"]=="UNKNOWN" for p in g["pairs"]))
            self.assertTrue(g["nonpenetratingVirtualPlane"])
            self.assertEqual(g["actualLoadedSupport"],"UNKNOWN")
            self.assertFalse(g["solverAdmission"])
            self.assertEqual(g["directJointOverlapPairs"]+g["nonadjacentOverlapPairs"],g["projectedOverlapPairs"])
            print("GEOMETRY",t,"overlaps",g["projectedOverlapPairs"],"nonadjacent",g["nonadjacentOverlapPairs"],"max_cm",g["maxProjectedOverlapCm"],"touching",g["supportCandidatesFeetHands"])
    def test_dual_sole_real_authored_geometry(self):
        d=self.result["finalDualSole"]
        self.assertEqual(d["status"],"DUAL_SOLE_GEOMETRIC_CANDIDATE")
        self.assertLess(d["maxAnchorClosureCm"],1e-8)
        self.assertFalse(d["solverAdmission"]);self.assertFalse(d["effectiveLimitsKnown"])
        self.assertEqual(set(d["geometry"]["supportCandidatesFeetHands"]),{"foot_l","foot_r"})
        self.assertTrue(all(v["levelSole"]["spanCm"]>0 for v in d["legs"]))
        g=d["geometry"]
        print("DUAL_SOLE","rms_cm",d["rmsObservedPositionErrorCm"],"max_cm",d["maxObservedPositionErrorCm"],"floor_cm",d["virtualFloorZCm"],"closure_cm",d["maxAnchorClosureCm"],"foot_spans_cm",[x["levelSole"]["spanCm"] for x in d["legs"]],"below_floor",g["belowVirtualPlane"],"overlaps",g["projectedOverlapPairs"],"nonadjacent",g["nonadjacentOverlapPairs"],"max_overlap_cm",g["maxProjectedOverlapCm"])
    def test_unreachable_and_wrong_geometry_rejected(self):
        tree=gp.Tree(self.p);s=self.p["authoredSparseAction"]["times"][-1]
        targets={x["bone"]:x["pelvisRelativeXZCm"] for x in s["targets"]}
        fit=tree.fit(targets);targets["foot_l"]=[10000,0]
        self.assertEqual(gs.dual_sole(tree,fit,targets)["status"],"TARGET_X_UNREACHABLE")
        with self.assertRaises(ValueError):gs.core({"type":"CIRCLE","aCm":[0,0],"bCm":[1,0],"radiusCm":1})
        with self.assertRaises(ValueError):gs.core({"type":"CAPSULE","aCm":[0,0],"bCm":[1,0],"radiusCm":-1})

if __name__ == "__main__":
    unittest.main()
