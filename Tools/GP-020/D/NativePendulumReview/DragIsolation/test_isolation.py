import copy
import unittest
from isolation import *

class IsolationReview(unittest.TestCase):
    def setUp(self):
        self.pins = dict(SOURCE_PINS)
        self.actor = {"class": DEBUG_ACTOR, "path":"fixture/debug", "component_classes":[DEBUG_COMPONENT], "tick":False, "debug_enabled":False}
        self.part = {"class":DEBUG_COMPONENT,"path":"fixture/debug/render","owner":"fixture/debug",
                     "sim":False,"mass":0.0,"inertia":[0,0,0],"overlap_actors":[],"overlap_components":[],
                     "attach_parent_checked":True,"attach_parent":None,"num_children":0,
                     "body_setup_status":"UNEXPOSED_SOURCE_NULL","valid_body_status":"UNEXPOSED_SOURCE_NULL"}
        self.targets = [
            {"id":"rod","channel":"WORLD_DYNAMIC","all_channel_setter_executed":True,
             "named_all_ignore":True,"sim":True,"invariants":True,"container_readback":{},
             "actual_counterpart_responses":{"PHYSICS_BODY":"IGNORE","HIGH_63":"IGNORE","WORLD_DYNAMIC":"IGNORE"}},
            {"id":"payload","channel":"PHYSICS_BODY","all_channel_setter_executed":True,
             "named_all_ignore":True,"sim":True,"invariants":True,"container_readback":{},
             "actual_counterpart_responses":{"WORLD_DYNAMIC":"IGNORE","HIGH_63":"IGNORE"}}
        ]
        self.others=[{"id":"anchor","channel":"HIGH_63"},{"id":"child","channel":"WORLD_DYNAMIC"}]
        self.flags=dict(source_pins=self.pins,actual_scope_complete=True,effective_owner_proof=True,
                        writer_proof=True,no_overlap=True,no_force=True)
    def scope(self):
        return pair_scope(self.targets,self.others,**self.flags)
    def test_b004_historic_ambiguity_remains_blocked(self):
        # Actual recorded B004 AABB and class only, no live body receipt.
        a={"class":DEBUG_ACTOR,"path":"fixture/debug","component_classes":[DEBUG_COMPONENT]}
        p={"class":DEBUG_COMPONENT,"path":"fixture/debug/render","owner":"fixture/debug"}
        self.assertEqual(physical_clearance(a,p,self.pins,clearance_cm=-1722032.0193374462,geometry_bound_verified=False),"BLOCKED_UNKNOWN_OR_NEAR")
    def test_source_backed_exact_render_fixture(self):
        self.assertEqual(physical_clearance(self.actor,self.part,self.pins,clearance_cm=-1722032.0193374462,geometry_bound_verified=False),"RENDER_ONLY_VERIFIED")
    def test_smart_object_exact_render_fixture(self):
        self.actor.update({"class":SMART_ACTOR,"component_classes":[SMART_COMPONENT]}); self.part["class"]=SMART_COMPONENT
        self.assertTrue(render_only(self.actor,self.part,self.pins))
    def test_unknown_module_or_subclass_not_excluded(self):
        self.part["class"]=DEBUG_COMPONENT+"_Derived"; self.assertFalse(render_only(self.actor,self.part,self.pins))
    def test_extra_actual_component_denied(self):
        self.actor["component_classes"].append("/Script/Engine.BoxComponent"); self.assertFalse(render_only(self.actor,self.part,self.pins))
    def test_bad_source_hash_denied(self):
        self.pins["PhysUtils.cpp"]="wrong"; self.assertFalse(render_only(self.actor,self.part,self.pins))
    def test_live_debug_activation_denied(self):
        self.actor["debug_enabled"]=True; self.assertFalse(render_only(self.actor,self.part,self.pins))
    def test_live_tick_denied(self):
        self.actor["tick"]=True; self.assertFalse(render_only(self.actor,self.part,self.pins))
    def test_real_body_or_physics_state_denied(self):
        self.part["valid_body_status"]="TRUE_READBACK"; self.assertFalse(render_only(self.actor,self.part,self.pins))
    def test_nonnull_body_setup_denied(self):
        self.part["body_setup_status"]="NONNULL_READBACK"; self.assertFalse(render_only(self.actor,self.part,self.pins))
    def test_body_getter_error_not_unexposed(self):
        self.part["body_setup_status"]="ERROR"; self.assertFalse(render_only(self.actor,self.part,self.pins))
    def test_wrong_owner_denied(self):
        self.part["owner"]="other"; self.assertFalse(render_only(self.actor,self.part,self.pins))
    def test_weld_or_unknown_parent_denied(self):
        self.part["attach_parent"]="fixture/other"; self.assertFalse(render_only(self.actor,self.part,self.pins))
        self.part["attach_parent"]=None; self.part["attach_parent_checked"]=False; self.assertFalse(render_only(self.actor,self.part,self.pins))
    def test_falsey_overlap_error_denied(self):
        self.part["overlap_actors"]=None; self.assertFalse(render_only(self.actor,self.part,self.pins))
    def test_real_mass_denied(self):
        self.part["mass"]=1.0; self.assertFalse(render_only(self.actor,self.part,self.pins))
    def test_unknown_physical_geometry_not_cleared_by_render_bounds(self):
        self.assertEqual(physical_clearance({}, {}, self.pins, clearance_cm=9999,geometry_bound_verified=False),"BLOCKED_UNKNOWN_OR_NEAR")
    def test_valid_physical_clearance(self):
        self.assertEqual(physical_clearance({}, {}, self.pins, clearance_cm=1501,geometry_bound_verified=True),"PHYSICAL_OUTSIDE_SWEEP")
        self.assertEqual(physical_clearance({}, {}, self.pins, clearance_cm=1500,geometry_bound_verified=True),"BLOCKED_UNKNOWN_OR_NEAR")
    def test_pair_readback_all_reachable_actual_channels(self):
        self.assertEqual(self.scope(),"PAIR_SCOPE_SOURCE_BACKED")
    def test_complete64_readback(self):
        for t in self.targets:t["container_readback"]={i:"IGNORE" for i in range(64)}
        self.assertEqual(self.scope(),"COMPLETE64_COMPONENT_READBACK")
    def test_32_bit_readback_not_full(self):
        for t in self.targets:t["container_readback"]={i:"IGNORE" for i in range(32)}
        self.assertEqual(self.scope(),"PAIR_SCOPE_SOURCE_BACKED")
    def test_higher_channel_missing(self):
        del self.targets[1]["actual_counterpart_responses"]["HIGH_63"];self.assertEqual(self.scope(),"BLOCKED")
    def test_higher_channel_blocks(self):
        self.targets[0]["container_readback"]={63:"BLOCK"};self.assertEqual(self.scope(),"BLOCKED")
    def test_actual_hidden_object_type_unknown(self):
        self.others[0]["channel"]=None;self.assertEqual(self.scope(),"BLOCKED")
    def test_unknown_shape_owner(self):
        self.flags["effective_owner_proof"]=False;self.assertEqual(self.scope(),"BLOCKED")
    def test_overlapping_or_force_rejected(self):
        self.flags["no_force"]=False;self.assertEqual(self.scope(),"BLOCKED")
        self.flags["no_force"]=True;self.flags["no_overlap"]=False;self.assertEqual(self.scope(),"BLOCKED")
    def test_no_setter_no_admission(self):
        self.targets[1]["all_channel_setter_executed"]=False;self.assertEqual(self.scope(),"BLOCKED")
    def test_no_unknown_writer(self):
        self.flags["writer_proof"]=False;self.assertEqual(self.scope(),"BLOCKED")
    def test_duplicate_identity_rejected(self):
        self.others[0]["id"]="rod";self.assertEqual(self.scope(),"BLOCKED")
    def test_clock_not_inferred(self):
        self.assertEqual(clock_disposition(self.scope(),False,100,100),"BOUND_ONLY")
        self.assertEqual(clock_disposition(self.scope(),True,8,7),"BOUND_ONLY")
        self.assertEqual(clock_disposition(self.scope(),True,8,8),"FIT_EVALUATION_ELIGIBLE")
        self.assertEqual(clock_disposition("BLOCKED",True,8,8),"BLOCKED_ISOLATION")

if __name__=="__main__":
    unittest.main(verbosity=2)
