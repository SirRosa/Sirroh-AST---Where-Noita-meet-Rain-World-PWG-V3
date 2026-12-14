"""Delta-only tests; synthetic observations are never runtime receipts."""
import hashlib,json,tempfile,unittest
from pathlib import Path
from StepCourseDirectEvidence import verify_role,compare_clips
from StepCourseDirectPair import expired_only
def w(view,render,native,z):
    return dict(view=view,render=render,native=native,player="256",phase=3,
        speed=180,gait="Run",stance="Stand",movement_state="Moving",movement_mode="Ground",
        foot_mode="1",source_pelvis_actor_z=z)
def line(render,native,role,clip="/Game/Actual"):
    return f"GP050_STEP_SELECTED render={render} native={native} player=256 role={role} setup=1 anim=none database=none blend_anim={clip} state=unavailable"
class Tests(unittest.TestCase):
    def test_active_clip_with_unknown_state(self):
        ws=[w("host/local",10,8,2),w("host/local",20,18,4),
            w("client/host-proxy",100,8,-30),w("client/host-proxy",110,18,-28)]
        logs={"host":[line(10,8,3),line(20,18,3)],"client":[line(100,8,1),line(110,18,1)]}
        r=compare_clips(logs,ws);g=next(iter(r["groups"].values()))
        self.assertEqual(g["sharedClips"][0]["proxyMinusHost"],-32)
        self.assertEqual(g["sharedClips"][0]["clip"],"/Game/Actual")
        self.assertEqual(r["missing"],{"state_or_database":4})
    def test_wrong_role_or_duplicate(self):
        ws=[w("client/host-proxy",100,8,-30),w("client/host-proxy",110,18,-28)]
        r=compare_clips({"client":[line(100,8,2),line(110,18,1),line(110,18,1)]},ws)
        self.assertEqual(r["missing"],{"non_unique":2})
        self.assertEqual(r["groups"],{})
    def test_expired_unknown_is_not_active_or_safe(self):
        rej=[("dotnet.exe","42")]
        receipts=[dict(pid=42,status="exited_or_unavailable")]
        self.assertTrue(expired_only(rej,receipts,True,True))
        self.assertFalse(expired_only(rej,receipts,False,True))
        self.assertFalse(expired_only(rej,receipts,True,False))
        self.assertFalse(expired_only(rej,[dict(pid=42,status="UNEXPECTED")],True,True))
        self.assertFalse(expired_only([("UnrealEditor.exe","42")],receipts,True,True))
        self.assertFalse(expired_only(rej,[],True,True))
        self.assertFalse(expired_only(rej+[("KingdomTwoCrowns.exe","43")],receipts,True,True))
    def test_exact_raw_digest_and_identity(self):
        with tempfile.TemporaryDirectory() as tmp:
            root=Path(tmp);folder=root/"host/1";folder.mkdir(parents=True)
            a=dict(pid=123,run="unit",commit="source",side=128)
            (folder/"attempt.json").write_text(json.dumps(a))
            raw=(line(10,8,3)+"\n"+line(20,18,3,"/Game/NotComplete")).encode()
            (folder/"UE.log").write_bytes(raw)
            receipt=dict(role={"host":dict(pid=123,exit=1,logSHA256=hashlib.sha256(raw).hexdigest(),logBytes=len(raw))})
            q,ls=verify_role(root,"host",receipt,("unit","source",128))
            self.assertEqual(q["selectionSummary"],[dict(setup="1",clip="/Game/Actual",n=1)])
            with self.assertRaisesRegex(ValueError,"identity"):verify_role(root,"host",receipt,("wrong","source",128))
            (folder/"UE.log").write_bytes(raw+b"\n")
            with self.assertRaisesRegex(ValueError,"log mismatch"):verify_role(root,"host",receipt,("unit","source",128))
if __name__=="__main__":unittest.main(verbosity=2)
