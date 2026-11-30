"""E2 segmented benchmark scheduling regression; no live game, no simulated PASS."""
import unittest
from unittest.mock import patch
from harness import Run

class FakeInput:
    def __init__(self,runner):
        self.runner=runner;self.held=[]
    def focus(self):pass
    def hold(self,keys,duration):
        r=self.runner;assert not self.held and len(keys)==1
        self.held=keys[:];key=keys[0]
        def event(down):
            r.inputs.append({"role":"standalone","kind":"input","code":key,"down":down,
                             "pid":7,"hwnd":9,"foreground":9,"mono_ns":int(r.clock*1e9)})
        event(True);r.clock+=duration;r.x+=100 if key=="D" else -100
        event(False);self.held=[]

class Segments(unittest.TestCase):
    def make(self,cost=11):
        r=object.__new__(Run);r.clock=0.;r.last_full=0.;r.inputs=[];r.x=-960;r.full=[];r.seq=0
        r.c={"display_profile":"benchmark","bindings":["D","A"]}
        inp=FakeInput(r)
        def guard(full=False,**kw):
            if full or r.clock-r.last_full>=15:
                self.assertEqual(inp.held,[])
                r.full.append(r.clock);r.clock+=cost;r.last_full=r.clock
        def wait(i,seconds,mid=None):
            end=r.clock+seconds
            while r.clock<end:
                guard();r.clock+=min(.1,max(0.,end-r.clock))
        def state(role):
            r.seq+=1
            return {"seq":r.seq,"state":{"position_cm":{"x":r.x,"y":0,"z":88}}}
        r.guard=guard;r.wait_input=wait;r.verify_full=state
        return r,inp
    def run_mode(self,mode,cost=11,capture=False):
        r,inp=self.make(cost);result={};captures=[]
        with patch("harness.time.monotonic",lambda:r.clock):
            r.segmented_benchmark_workload(inp,"standalone",{"workload":mode,"seconds":60,"keys":[]},
                (lambda:captures.append(tuple(inp.held))) if capture else None,result)
        return r,inp,result["workload"],captures
    def test_move_balanced_fixed_pattern_and_guard(self):
        r,inp,w,_=self.run_mode("segmented_move_v1")
        self.assertEqual([x["key"] for x in w["slots"]],["D","A","D","A"]*3)
        self.assertEqual(len(r.inputs),24);self.assertEqual(inp.held,[])
        self.assertAlmostEqual(w["actual_key_down_seconds"],9,places=5)
        self.assertGreaterEqual(w["actual_wall_seconds"],60)
        self.assertGreater(len(r.full),0)
        self.assertFalse(w["continuous_movement"])
    def test_idle_same_slots_and_no_downs(self):
        r,inp,w,_=self.run_mode("segmented_idle_v1")
        self.assertEqual(len(w["slots"]),12);self.assertEqual(r.inputs,[])
        self.assertEqual(w["actual_key_down_seconds"],0)
        self.assertTrue(all(x["key"] is None for x in w["slots"]))
    def test_capture_only_at_released_boundary(self):
        _,_,w,captures=self.run_mode("segmented_move_v1",capture=True)
        self.assertEqual(captures,[()]);self.assertEqual(len(w["slots"]),12)
    def test_slow_guard_is_not_hidden(self):
        r,inp=self.make(22);result={}
        with patch("harness.time.monotonic",lambda:r.clock):
            try:r.segmented_benchmark_workload(inp,"standalone",{"workload":"segmented_move_v1","seconds":60,"keys":[]},None,result)
            except RuntimeError as e:self.assertRegex(str(e),"budget|reserve")
        self.assertEqual(inp.held,[])
        self.assertGreaterEqual(len(r.full),2)
        w=result["workload"]
        if "actual_wall_seconds" in w:self.assertGreaterEqual(w["actual_wall_seconds"],60)
        self.assertLessEqual(len(w["slots"]),12)
    def test_refuse_arbitrary_keys_or_duration(self):
        r,inp=self.make()
        with self.assertRaisesRegex(RuntimeError,"invalid segmented"):
            r.segmented_benchmark_workload(inp,"standalone",{"workload":"segmented_move_v1","seconds":59,"keys":[]},None,{})
        with self.assertRaisesRegex(RuntimeError,"invalid segmented"):
            r.segmented_benchmark_workload(inp,"standalone",{"workload":"segmented_move_v1","seconds":60,"keys":["D"]},None,{})
    def test_failed_guard_propagates_before_any_input(self):
        r,inp=self.make();r.guard=lambda **kw:(_ for _ in ()).throw(RuntimeError("production saves changed"))
        with patch("harness.time.monotonic",lambda:r.clock):
            with self.assertRaisesRegex(RuntimeError,"production saves changed"):
                r.segmented_benchmark_workload(inp,"standalone",{"workload":"segmented_move_v1","seconds":60,"keys":[]},None,{})
        self.assertEqual(r.inputs,[]);self.assertEqual(inp.held,[])
