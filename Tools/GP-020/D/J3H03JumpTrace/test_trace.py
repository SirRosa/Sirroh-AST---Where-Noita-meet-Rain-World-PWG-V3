import unittest
from review import assess,parse
from manifest import patch,unpatch,once

def line(kind,**row):
    return "H03J_"+kind+" "+" ".join(f"{k}={v}" for k,v in row.items())+"\n"

def fixture(*,edge=1,auth_edge=1,jump=480,applied=1,missing=0,duplicate=0,action=1,key=1,gate="forwarded",client_role=257,resim=0,wrong_epoch=1,omit=False):
    a=u=c=""
    ident=dict(player=257,generation=3,epoch=1,capsule=2)
    for f in range(101,111):
        n=1000+f
        active=f==103
        a+=line("AUTH",**ident,common=f-1,native=n-1,target_native=n,resim=0,cmd=1,edge=auth_edge if active else 0,held=auth_edge if active else 0,intent_z=jump if active else 0,support=5,jump=jump if active else 0,accepted=0 if active and duplicate else 1,duplicate=duplicate if active else 0)
        u+=line("USED",**ident,common=f,native=n,source_native=n,missing=missing if active else 0,jump=jump if active and not missing else 0,witness=1,held=int(active and jump>0),applied=applied if active else 0,z=116,vz=0)
        if omit and active:continue
        c+=line("CLIENT",**{**ident,"player":client_role,"epoch":wrong_epoch},common=f,native=n-1,engine=f,resim=resim,cmd=1,edge=edge if active else 0,held=edge if active else 0,intent_z=jump if active else 0,support=5,prior_jump=0,next_jump=jump if active else 0,z=116,vz=0)
    for f in range(100,111):
        c+=line("ACTION",player=257,generation=3,engine=f,space=int(f==103),mapping=1,instance=1,event=action if f==103 else 0,value=1 if f==103 and action else 0,bp_edge=-1,paused=0)
    if key:
        for ev,f in [(0,103),(1,104)]:
            c+=line("KEY",player=257,generation=3,engine=f,event=ev,gate="received")
            c+=line("KEY",player=257,generation=3,engine=f,event=ev,gate=gate)
    return a+u,c
def run(*,rise=0,hits=0,motion=0,**kw):
    h,c=fixture(**kw)
    return assess(h,c,player=257,generation=3,epoch=1,capsule=2,first=100,last=110,posted=True,matched_frames=list(range(101,111)),rise_cm=rise,contact_pairs=hits,body_motion_cm=motion)
class Review(unittest.TestCase):
    def test_b045_no_markers(self):
        self.assertEqual(assess("","",player=257,generation=1,epoch=1,capsule=2,first=1844,last=1944,posted=True,matched_frames=list(range(1845,1945)),rise_cm=0,contact_pairs=0,body_motion_cm=0),"TRACE_COVERAGE_INCOMPLETE")
    def test_posted_not_received(self):self.assertEqual(run(key=0),"POSTED_NO_CONTROLLER_RECEIPT")
    def test_guard(self):self.assertEqual(run(gate="not_interactive"),"CONTROLLER_GATE_DENIED")
    def test_no_action(self):self.assertEqual(run(action=0,edge=0),"FORWARDED_NO_ACTION_OBSERVED")
    def test_ongoing_is_not_started_or_triggered(self):self.assertEqual(run(action=4,edge=0),"FORWARDED_NO_ACTION_OBSERVED")
    def test_started_without_trigger(self):self.assertEqual(run(action=2,edge=0),"ACTION_NO_MOVER_EDGE")
    def test_action_not_consumed(self):self.assertEqual(run(edge=0),"ACTION_NO_MOVER_EDGE")
    def test_no_authority_edge(self):self.assertEqual(run(auth_edge=0),"CLIENT_EDGE_NO_AUTHORITY_EDGE")
    def test_no_submit(self):self.assertEqual(run(jump=0),"AUTHORITY_EDGE_NO_JUMP_SUBMIT")
    def test_duplicate_not_admitted(self):self.assertEqual(run(duplicate=1),"AUTHORITY_EDGE_NO_JUMP_SUBMIT")
    def test_missing(self):self.assertEqual(run(missing=1),"SUBMITTED_NO_CONSUMPTION")
    def test_admitted_no_rise(self):self.assertEqual(run(),"ADMITTED_NO_RISE_APPLIED")
    def test_not_applied(self):self.assertEqual(run(applied=0),"ADMITTED_NO_RISE_NOT_APPLIED")
    def test_rise_no_contact(self):self.assertEqual(run(rise=40),"RISE_NO_CONTACT")
    def test_contact(self):self.assertEqual(run(rise=40,hits=2,motion=1),"CONTACT_OBSERVED")
    def test_contact_no_motion(self):self.assertEqual(run(rise=40,hits=2),"CONTACT_NO_PAYLOAD_RESPONSE")
    def test_wrong_role(self):self.assertEqual(run(client_role=256),"TRACE_COVERAGE_INCOMPLETE")
    def test_stale_epoch(self):self.assertEqual(run(wrong_epoch=2),"TRACE_COVERAGE_INCOMPLETE")
    def test_resim_only(self):self.assertEqual(run(resim=1),"TRACE_COVERAGE_INCOMPLETE")
    def test_missing_marker(self):self.assertEqual(run(omit=True),"TRACE_COVERAGE_INCOMPLETE")
    def test_duplicate_forward(self):
        h,c=fixture()
        self.assertEqual(assess(h+h,c,player=257,generation=3,epoch=1,capsule=2,first=100,last=110,posted=True,matched_frames=list(range(101,111)),rise_cm=0,contact_pairs=0,body_motion_cm=0),"TRACE_INVALID")
    def test_duplicate_key(self):
        with self.assertRaises(ValueError):parse("H03J_AUTH player=257 player=256","AUTH")
    def test_transform_reversible(self):
        self.assertEqual(unpatch(patch("aa bb",[("aa","aax"),("bb","bby")]),[("aa","aax"),("bb","bby")]),"aa bb")
        with self.assertRaises(ValueError):once("a a","a","b")
if __name__=="__main__":unittest.main()
