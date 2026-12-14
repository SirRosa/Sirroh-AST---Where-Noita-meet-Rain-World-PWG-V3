"""Unit tests for exact-key selection correlation, not runtime acceptance."""
import unittest
from StepCourseSelectedAnimEvidence import match,summarize

def w(view,render,native,z):
    return dict(view=view,render=render,native=native,player="256",phase=3,
        speed=180,gait="Run",stance="Stand",movement_state="Moving",movement_mode="Ground",
        foot_mode="1",source_pelvis_actor_z=z)
def line(render,native,role,anim="/Game/Walk",db="/Game/DB",setup="0",player="256"):
    return f"GP050_STEP_SELECTED render={render} native={native} player={player} role={role} setup={setup} anim={anim} database={db}"
class Tests(unittest.TestCase):
    def setUp(self):
        self.ws=[w("host/local",10,8,2),w("host/local",20,18,4),
            w("client/host-proxy",100,8,-30),w("client/host-proxy",110,18,-28)]
        self.logs={"host":[line(10,8,3),line(20,18,3)],
            "client":[line(100,8,1),line(110,18,1)]}
    def test_shared(self):
        g,m=match(self.logs,self.ws);self.assertEqual(m,{})
        r=next(iter(summarize(g).values()))
        self.assertEqual(r["proxyMinusHost"],-32)
        self.assertEqual(r["sharedSelections"][0]["proxyMinusHost"],-32)
    def test_different(self):
        self.logs["client"]=[line(100,8,1,"/Game/Other"),line(110,18,1,"/Game/Other")]
        r=next(iter(summarize(match(self.logs,self.ws)[0]).values()))
        self.assertEqual(r["sharedSelections"],[])
        self.assertEqual(r["proxy"][0]["anim"],"/Game/Other")
    def test_blend_stack_active(self):
        for role,rows in self.logs.items():
            self.logs[role]=[r.replace("setup=0","setup=1").replace("anim=/Game/Walk database=/Game/DB","anim=none database=none")+" blend_anim=/Game/Actual state=LocomotionLoop" for r in rows]
        g,m=match(self.logs,self.ws);self.assertEqual(m,{})
        r=next(iter(summarize(g).values()))
        self.assertEqual(r["sharedSelections"][0]["anim"],"/Game/Actual")
        self.assertEqual(r["sharedSelections"][0]["database"],"LocomotionLoop")
    def test_missing(self):
        self.logs["client"]=[]
        g,m=match(self.logs,self.ws);self.assertEqual(m,{"client/host-proxy/non_unique":2})
        self.assertEqual(summarize(g),{})
    def test_stale_and_duplicate(self):
        self.logs["client"]=[line(100,9,1),line(110,18,1),line(110,18,1),
            line(100,8,2),line(100,8,1,player="257")]
        g,m=match(self.logs,self.ws);self.assertEqual(m,{"client/host-proxy/non_unique":2})
        self.assertEqual(summarize(g),{})
    def test_unavailable_not_shared(self):
        self.logs={"host":[line(10,8,3,"none"),line(20,18,3,"none")],
            "client":[line(100,8,1,"none"),line(110,18,1,"none")]}
        g,m=match(self.logs,self.ws);self.assertEqual(sum(m.values()),4)
        self.assertEqual(next(iter(summarize(g).values()))["sharedSelections"],[])
if __name__=="__main__":unittest.main(verbosity=2)
