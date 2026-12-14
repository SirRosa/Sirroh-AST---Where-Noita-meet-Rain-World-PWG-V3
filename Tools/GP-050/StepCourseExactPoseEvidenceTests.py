"""Offline regression for strict source-pose witness selection."""
import unittest,copy
from StepCourseExactPoseEvidence import match,NUM
def fixture():
    w=dict(view="host/local",player="256",native=100,render=10,phase=3,
        gait="Run",stance="Stand",movement_state="Move",movement_mode="Ground",foot_mode="1",speed=190.)
    w.update({k:0. for k in NUM});p=dict(w,view="client/host-proxy",render=20,source_pelvis_actor_z=-35.)
    l={"host":["GP050_STEP_AUTO_PHASE phase=3",
        "GP020D32_COMMIT player_id=256 role=3 resim=0 seed_epoch=1 seed_frame=100 x=20",
        "GP050_STEP_SELECTED render=10 native=100 player=256 role=3 setup=1 blend_anim=/Game/Run"],
        "client":["GP050_STEP_REMOTE_PRESENT player=256 frame=100 render=20 generation=2 x=20",
        "GP050_STEP_SELECTED render=20 native=100 player=256 role=1 setup=1 blend_anim=/Game/Run"]}
    return [w,p],l
class Witness(unittest.TestCase):
    def test_exact(self):
        w,l=fixture();q=match(w,l);self.assertEqual(q["n"],1);self.assertEqual(q["medianPelvisDelta"],-35.)
    def test_duplicate_pose(self):
        w,l=fixture();self.assertEqual(match(w+[w[1]],l)["rejected"],{"ambiguous_pose":1})
    def test_wrong_owner(self):
        w,l=fixture();w[1]["player"]="257";self.assertEqual(match(w,l)["n"],0)
    def test_wrong_native(self):
        w,l=fixture();w[1]["native"]=101;self.assertEqual(match(w,l)["n"],0)
    def test_wrong_publication(self):
        w,l=fixture();l["client"][0]=l["client"][0].replace("frame=100","frame=101");self.assertEqual(match(w,l)["rejected"],{"publication_or_authority":1})
    def test_duplicate_authority(self):
        w,l=fixture();l["host"].append(l["host"][1]);self.assertEqual(match(w,l)["n"],0)
    def test_wrong_phase(self):
        w,l=fixture();w[1]["phase"]=5;self.assertEqual(match(w,l)["rejected"],{"phase":1})
    def test_unknown_state(self):
        w,l=fixture();w[0]["stance"]=w[1]["stance"]="missing";self.assertEqual(match(w,l)["rejected"],{"state":1})
    def test_speed(self):
        w,l=fixture();w[1]["speed"]=192.;self.assertEqual(match(w,l)["rejected"],{"speed":1})
    def test_nonfinite(self):
        w,l=fixture();w[1]["source_pelvis_actor_z"]=float("nan");self.assertEqual(match(w,l)["rejected"],{"nonfinite":1})
    def test_different_clip(self):
        w,l=fixture();l["client"][1]=l["client"][1].replace("/Game/Run","/Game/Walk");self.assertEqual(match(w,l)["rejected"],{"clip":1})
    def test_duplicate_clip(self):
        w,l=fixture();l["client"].append(l["client"][1]);self.assertEqual(match(w,l)["n"],0)
    def test_command_line_not_evidence(self):
        w,l=fixture();l["client"][1]="Command Line: "+l["client"][1];self.assertEqual(match(w,l)["n"],0)
if __name__=="__main__":unittest.main()
