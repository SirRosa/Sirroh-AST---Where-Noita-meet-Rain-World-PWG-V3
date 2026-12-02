import copy
import json
import math
import unittest
from completed_step import *

WORLD="/Game/__PWGv3_Tester01_B001/UEDPIE_0_L_NativeReference.L_NativeReference"
EXPECTED={"world":WORLD,"run":"fixture-run","nonce":"fixture-nonce","solver_token":"solver-1","body_tokens":{"rod":"rod-1","payload":"payload-1"}}
def packet(n=3,dt=1/60):
    # Synthetic data, no actual solver operation.
    p={**copy.deepcopy(EXPECTED),"schema":SCHEMA,"engine_cl":56057345,"solver_source_sha256":SOURCE,
       "evolution_source_sha256":EVOLUTION,"role":"authority_sp","observation_only":True,
       "source_phase":"PT_POST_ADVANCE_BUFFERED","force_free_proven":False,"admission":False,
       "dropped_events":0,"overflow":False,"teardown_invalidated":False,"settings_change_observed":False,"async_results":False,"updates":[]}
    t=.25
    for i in range(n):
        f=10+i;end=t+dt
        events=[]
        for j,phase in enumerate(PHASES):
            e={"phase":phase,"frame":f if j<4 else f+1,"time_s":t if j<4 else end,"outer_dt_s":dt,
               "min_dt_s":1e-6,"max_dt_s":.016667,"max_substeps":16,"solver_token":"solver-1","resim":False,"async_results":False,"threading_mode":"TaskGraph"}
            if j>=4:e["bodies"]=[{"role":role,"body_token":EXPECTED["body_tokens"][role],"valid":True,
               "original_owner_verified":True,"same_solver_verified":True,"state":"DYNAMIC","disabled":False,
               "v_cm_s":[100-i,0,0],"w_rad_s":[0,.3,0]} for role in ROLES]
            events.append(e)
        p["updates"].append({"sequence":i,"events":events})
        t=end
    return p
def run(p):return validate(json.dumps(p),EXPECTED)
def all_events(p):
    for u in p["updates"]:
        yield from u["events"]


def force_packet():
    p=packet()
    p.update(scene_hooks_detached=True,solver_delegates_detached=True,callback_destroyed=True,recorded_updates=3,
             force_contact_schema=FORCE_SCHEMA,contact_absence_proven=False,force_writer_closure_proven=False,force_contact_witness=[],
             control_hooks_detached=True,one_shot_controller=True)
    for u in p["updates"]:
        f=u["events"][0]["frame"]
        def inputs(phase):
            out=[]
            for role in ROLES:
                x={"role":role,"valid":True,"frame":f,"phase":phase,"body_token":EXPECTED["body_tokens"][role],
                   **{k:[0,0,0] for k in INPUT_VECS},**{k:0. for k in INPUT_NUMS},**{k:False for k in INPUT_BOOLS}}
                if phase=="POST_INTEGRATE":x.update(saved_pre_v_cm_s=[0,0,0],saved_pre_w_rad_s=[0,0,0])
                out.append(x)
            return out
        def slots():
            return {**{k:0 for k in LIST_COUNTS},"max_target_raw_component":0.,"overflow":False,"complete_view":True}
        ordinary=slots();ccd=slots()
        if u["sequence"]==2:
            ordinary.update(expected_slots=1,visited_slots=1,rod_payload=1,enabled_target_entries=1,active_target_points=1,max_target_raw_component=1.)
            ccd.update(expected_slots=1,visited_slots=1,rod_payload=1,enabled_target_entries=1,active_target_points=1,max_target_raw_component=1.)
        p["force_contact_witness"].append({"sequence":u["sequence"],"frame":f,"pre_integrate":inputs("PRE_INTEGRATE"),"post_integrate":inputs("POST_INTEGRATE"),
             "post_solve":{"original_pins_verified":True,"complete_views":True,"isolation_proven":False,"frame":f,"allocator_epoch":f,"ordinary":ordinary,"ccd":ccd}})
    return p
def force_run(p):
    raw=json.dumps(p).encode("utf-8")
    return validate_native_packet(raw,EXPECTED,3,hashlib.sha256(raw).hexdigest(),require_force_contact=True)


def joint_packet():
    p=force_packet()
    p.update(joint_witness_schema="GP020.JointPostSolveWitness.v1",anchor_token="b4")
    for w in p["force_contact_witness"]:
        rows=[]
        for name,other in (("AnchorJoint","b4"),("PayloadJoint",EXPECTED["body_tokens"]["payload"])):
            rows.append({"id":name,"a":EXPECTED["body_tokens"]["rod"],"b":other,"frame":w["frame"],
                         "enabled":True,"broken":False,"breaking":False,"collision_enabled":False,"linear_solver":True,
                         "linear_solver_result_raw":[10.,0.,2.],"angular_solver_result_raw":[0.,0.,0.],
                         "linear_violation_raw":0.,"angular_violation_raw":0.})
        w["joint_post_solve"]={"complete_proxy_view":True,"slots":2,"visited":2,"current_step_writer_proven":False,"rows":rows}
    return p
def joint_run(p,anchor="b4"):
    raw=json.dumps(p).encode("utf-8")
    return validate_native_packet(raw,EXPECTED,3,hashlib.sha256(raw).hexdigest(),
                                  require_force_contact=True,expected_anchor_token=anchor)

class TestCompletedStep(unittest.TestCase):
    def test_exact_completed_intervals(self):
        r=run(packet())
        self.assertEqual(r["completedIntervals"],3)
        self.assertAlmostEqual(r["elapsedIntegrationS"],.05)
        self.assertEqual(r["samples"][2]["endFrame"],13)
        self.assertFalse(r["nativeAttestationVerified"]);self.assertFalse(r["admission"])
        self.assertFalse(r["forceFreeProven"]);self.assertIsNone(r["calibratedDamping"])
    def test_variable_dt_actual_source_time(self):
        p=packet(2);u=p["updates"][1];t=u["events"][0]["time_s"];dt=.0125
        for i,e in enumerate(u["events"]):
            e["outer_dt_s"]=dt;e["time_s"]=t if i<4 else t+dt
        self.assertAlmostEqual(run(p)["elapsedIntegrationS"],1/60+.0125)
    def test_minimum_equality_skipped(self):
        p=packet(1,1e-6)
        with self.assertRaises(ValueError):run(p)
    def test_clipped_single_callback_never_passes(self):
        p=packet(1,.01666700000001)
        with self.assertRaises(ValueError):run(p)
        p=packet(1,.0333333)
        with self.assertRaises(ValueError):run(p)
    def test_maximum_equality_full_step(self):
        self.assertAlmostEqual(run(packet(1,.016667))["elapsedIntegrationS"],.016667)
    def test_nonpositive_max_source_branch(self):
        p=packet(1,.025)
        for e in all_events(p):e["max_dt_s"]=0
        self.assertEqual(run(p)["completedIntervals"],1)
    def test_two_inner_steps_not_one(self):
        p=packet(1);events=p["updates"][0]["events"];events[4:4]=copy.deepcopy(events[1:4])
        with self.assertRaises(ValueError):run(p)
    def test_missing_postadvance_or_postintegrate(self):
        for i in (2,4,5):
            p=packet();p["updates"][0]["events"].pop(i)
            with self.assertRaises(ValueError):run(p)
    def test_reordered_events(self):
        p=packet();e=p["updates"][0]["events"];e[4],e[5]=e[5],e[4]
        with self.assertRaises(ValueError):run(p)
    def test_frame_skip_and_duplicate_sequence(self):
        p=packet();p["updates"].pop(1)
        with self.assertRaises(ValueError):run(p)
        p=packet();p["updates"][1]["sequence"]=0
        with self.assertRaises(ValueError):run(p)
    def test_frame_phase_and_clock_mismatch(self):
        p=packet();p["updates"][0]["events"][-1]["frame"]=10
        with self.assertRaises(ValueError):run(p)
        p=packet();p["updates"][0]["events"][-1]["time_s"]+=.01
        with self.assertRaises(ValueError):run(p)
    def test_phase_dt_and_settings_drift(self):
        for k,v in [("outer_dt_s",.015),("min_dt_s",.001),("max_dt_s",.02),("max_substeps",1)]:
            p=packet();p["updates"][0]["events"][1][k]=v
            with self.assertRaises(ValueError):run(p)
        p=packet()
        for e in p["updates"][1]["events"]:e["max_dt_s"]=.02
        with self.assertRaises(ValueError):run(p)
    def test_resim_or_wrong_solver(self):
        for k,v in [("resim",True),("solver_token","another")]:
            p=packet();p["updates"][0]["events"][-1][k]=v
            with self.assertRaises(ValueError):run(p)
    def test_dropped_overflow_teardown(self):
        for k,v in [("dropped_events",1),("overflow",True),("teardown_invalidated",True),("settings_change_observed",True)]:
            p=packet();p[k]=v
            with self.assertRaises(ValueError):run(p)
    def test_stale_identity_and_alias(self):
        p=packet();p["nonce"]="wrong"
        with self.assertRaises(ValueError):run(p)
        p=packet();p["updates"][0]["events"][-1]["bodies"][0]["body_token"]="old-incarnation"
        with self.assertRaises(ValueError):run(p)
        p=packet();p["updates"][0]["events"][-1]["bodies"][1]["role"]="rod"
        with self.assertRaises(ValueError):run(p)
    def test_body_invalid_owner_disabled_or_sleep(self):
        for k,v in [("valid",False),("same_solver_verified",False),("original_owner_verified",False),("disabled",True),("state","SLEEPING")]:
            p=packet();p["updates"][0]["events"][-1]["bodies"][0][k]=v
            with self.assertRaises(ValueError):run(p)
    def test_velocity_buffering_drift(self):
        p=packet();p["updates"][0]["events"][-1]["bodies"][0]["v_cm_s"][0]=99
        with self.assertRaises(ValueError):run(p)
    def test_invalid_finite_and_typed_data(self):
        for v in [True,-1,0,float("nan"),float("inf")]:
            p=packet(1)
            for e in all_events(p):e["outer_dt_s"]=v
            with self.assertRaises(ValueError):run(p)
        p=packet();p["updates"][0]["events"][-1]["bodies"][0]["w_rad_s"]=[0,True,0]
        with self.assertRaises(ValueError):run(p)
    def test_zero_step_and_gt_or_claimed_admission(self):
        for k,v in [("source_phase","GT_SNAPSHOT"),("force_free_proven",True),("admission",True)]:
            p=packet();p[k]=v
            with self.assertRaises(ValueError):run(p)
        p=packet(0)
        with self.assertRaises(ValueError):run(p)
    def test_json_duplicate_nonfinite(self):
        for raw in ['{"a":1,"a":2}','{"a":NaN}']:
            with self.assertRaises(ValueError):strict_load(raw)
    def test_zero_time_rounding_at_large_clock_rejected(self):
        p=packet(1)
        for e in all_events(p):e["time_s"]=1e20
        with self.assertRaises(ValueError):run(p)
    def test_async_or_threading_drift_rejected(self):
        p=packet();p["async_results"]=True
        with self.assertRaises(ValueError):run(p)
        for k,v in [("async_results",True),("threading_mode","DedicatedThread"),("threading_mode","SingleThread")]:
            p=packet();p["updates"][0]["events"][1][k]=v
            with self.assertRaises(ValueError):run(p)
        p=packet()
        for e in all_events(p):e["threading_mode"]="SingleThread"
        self.assertEqual(run(p)["completedIntervals"],3)
    def test_nonzero_initial_sequence_and_wrong_body_order(self):
        p=packet()
        for u in p["updates"]:u["sequence"]+=1
        with self.assertRaises(ValueError):run(p)
        p=packet()
        for e in all_events(p):
            if "bodies" in e:e["bodies"].reverse()
        with self.assertRaises(ValueError):run(p)
    def test_overflow_integer_invalid(self):
        p=packet()
        p["updates"][0]["events"][4]["bodies"][0]["v_cm_s"][0]=10**400
        with self.assertRaises(ValueError):run(p)
    def test_native_packet_hash_target_and_lifecycle(self):
        p=packet()
        p.update(scene_hooks_detached=True,solver_delegates_detached=True,callback_destroyed=True,recorded_updates=3)
        def native(q,target=3,sha=None):
            raw=json.dumps(q).encode("utf-8")
            return validate_native_packet(raw,EXPECTED,target,sha or hashlib.sha256(raw).hexdigest())
        r=native(p)
        self.assertTrue(r["nativePacketConsistencyChecked"])
        self.assertFalse(r["nativeAttestationVerified"])
        self.assertFalse(r["admission"])
        for k in ("scene_hooks_detached","solver_delegates_detached","callback_destroyed","recorded_updates"):
            q=copy.deepcopy(p);q.pop(k)
            with self.assertRaises(ValueError):native(q)
        with self.assertRaises(ValueError):native(p,sha="0"*64)
        with self.assertRaises(ValueError):native(p,target=2)
        q=copy.deepcopy(p);q["updates"].pop()
        with self.assertRaises(ValueError):native(q)

    def test_force_witness_window_and_partial_evidence(self):
        p=force_packet()
        r=force_run(p)["forceContactWitness"]
        self.assertEqual(r["validInputRows"],12)
        self.assertEqual(r["completePostSolveViews"],3)
        self.assertEqual(r["targetCandidateUpdates"],1)
        self.assertFalse(r["contactAbsenceProven"]);self.assertFalse(r["admission"])
        p["force_contact_witness"][0]["pre_integrate"][0]={"role":"rod","valid":False}
        p["force_contact_witness"][1]["post_solve"]={"original_pins_verified":False,"complete_views":False,"isolation_proven":False}
        r=force_run(p)["forceContactWitness"]
        self.assertEqual(r["missingInputRows"],1);self.assertEqual(r["incompletePostSolveViews"],1)
    def test_force_witness_association_and_missing_sidecar(self):
        for k,v in (("sequence",1),("frame",11)):
            p=force_packet();p["force_contact_witness"][0][k]=v
            with self.assertRaises(ValueError):force_run(p)
        p=force_packet();p["force_contact_witness"].pop()
        with self.assertRaises(ValueError):force_run(p)
        p=force_packet()
        for k in ("force_contact_schema","force_contact_witness","contact_absence_proven","force_writer_closure_proven"):p.pop(k)
        with self.assertRaises(ValueError):force_run(p)
    def test_force_witness_body_order_frame_and_fake_zero(self):
        p=force_packet();p["force_contact_witness"][0]["pre_integrate"].reverse()
        with self.assertRaises(ValueError):force_run(p)
        for k,v in (("frame",11),("body_token","another"),("phase","POST_INTEGRATE"),("valid",False),("linear_drag",True)):
            p=force_packet();p["force_contact_witness"][0]["pre_integrate"][0][k]=v
            with self.assertRaises(ValueError):force_run(p)
        p=force_packet();p["force_contact_witness"][0]["post_integrate"][0].pop("saved_pre_v_cm_s")
        with self.assertRaises(ValueError):force_run(p)
    def test_force_witness_contact_roster_and_bounds(self):
        for k,v in (("visited_slots",1),("null_slots",1),("enabled_target_entries",1),("active_target_points",1),("max_target_raw_component",1),("complete_view",False)):
            p=force_packet();p["force_contact_witness"][0]["post_solve"]["ordinary"][k]=v
            with self.assertRaises(ValueError):force_run(p)
        p=force_packet();c=p["force_contact_witness"][0]["post_solve"];c["ordinary"].update(expected_slots=4097,overflow=True,complete_view=False);c["complete_views"]=False
        self.assertEqual(force_run(p)["forceContactWitness"]["incompletePostSolveViews"],1)
        p=force_packet();c=p["force_contact_witness"][0]["post_solve"];c["ordinary"].update(expected_slots=1,visited_slots=1,null_slots=1,complete_view=False);c["complete_views"]=False
        self.assertEqual(force_run(p)["forceContactWitness"]["incompletePostSolveViews"],1)
    def test_force_witness_no_false_isolation_or_writer_closure(self):
        for k in ("contact_absence_proven","force_writer_closure_proven"):
            p=force_packet();p[k]=True
            with self.assertRaises(ValueError):force_run(p)
        for k in ("control_hooks_detached","one_shot_controller"):
            p=force_packet();p[k]=False
            with self.assertRaises(ValueError):force_run(p)
        p=force_packet();p["force_contact_witness"][0]["post_solve"]["isolation_proven"]=True
        with self.assertRaises(ValueError):force_run(p)
        p=force_packet();p["force_contact_witness"][0]["post_integrate"][0]["saved_pre_v_cm_s"]=[999,0,0]
        self.assertEqual(force_run(p)["forceContactWitness"]["savedPreVelocityMismatchRows"],1)


    def test_native_joint_pair_raw_only(self):
        p=joint_packet()
        r=joint_run(p)["forceContactWitness"]["jointPostSolve"]
        self.assertEqual(r["boundPairUpdates"],3)
        self.assertFalse(r["currentStepWriterProven"])
        p["force_contact_witness"][0]["joint_post_solve"]["rows"][1]["broken"]=True
        p["force_contact_witness"][1]["joint_post_solve"]["rows"][0]["collision_enabled"]=True
        r=joint_run(p)["forceContactWitness"]["jointPostSolve"]
        self.assertEqual(r["disabledOrBrokenUpdates"],1);self.assertEqual(r["collisionEnabledUpdates"],1)
    def test_native_joint_identity_and_order(self):
        p=joint_packet()
        with self.assertRaises(ValueError):joint_run(p,anchor=None)
        with self.assertRaises(ValueError):joint_run(p,anchor=EXPECTED["body_tokens"]["rod"])
        with self.assertRaises(ValueError):joint_run(p,anchor="another")
        for key,val in (("id","Other"),("a","b4"),("b",EXPECTED["body_tokens"]["rod"]),("frame",-1)):
            p=joint_packet();p["force_contact_witness"][0]["joint_post_solve"]["rows"][0][key]=val
            with self.assertRaises(ValueError):joint_run(p)
        p=joint_packet();p["force_contact_witness"][0]["joint_post_solve"]["rows"].reverse()
        with self.assertRaises(ValueError):joint_run(p)
    def test_native_joint_unbound_and_overflow(self):
        p=joint_packet();w=p["force_contact_witness"][0]["joint_post_solve"]
        w.update(complete_proxy_view=False,slots=4097,visited=0,rows=[])
        self.assertEqual(joint_run(p)["forceContactWitness"]["jointPostSolve"]["missingPairUpdates"],1)
        w["visited"]=1
        with self.assertRaises(ValueError):joint_run(p)
        p=joint_packet();p["force_contact_witness"][0]["joint_post_solve"]["complete_proxy_view"]=False
        with self.assertRaises(ValueError):joint_run(p)
        p=joint_packet();p["force_contact_witness"][0]["joint_post_solve"]["slots"]=3
        with self.assertRaises(ValueError):joint_run(p)
    def test_native_joint_no_false_writer_or_partial_window(self):
        p=joint_packet();p["force_contact_witness"][0]["joint_post_solve"]["current_step_writer_proven"]=True
        with self.assertRaises(ValueError):joint_run(p)
        p=joint_packet();p["force_contact_witness"][0].pop("joint_post_solve")
        with self.assertRaises(ValueError):joint_run(p)
        p=joint_packet();p["force_contact_witness"][0]["joint_post_solve"]["rows"][0]["linear_solver_result_raw"]=[True,0,0]
        with self.assertRaises(ValueError):joint_run(p)
if __name__=="__main__":unittest.main(verbosity=2)
