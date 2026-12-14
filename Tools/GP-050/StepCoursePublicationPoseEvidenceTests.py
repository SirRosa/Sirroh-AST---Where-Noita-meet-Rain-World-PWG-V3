import unittest
from StepCoursePublicationPoseEvidence import associate

H=["GP050_STEP_AUTO_PHASE phase=3",
   "GP020D32_COMMIT player_id=256 role=3 resim=0 seed_epoch=2 seed_frame=100 x=20 vx=80"]
P="GP050_STEP_REMOTE_PRESENT player=256 generation=4 frame=100 render=20 x=20 z=90 floor_only=1"
G="GP050_STEP_GAIT_SELECTION render=20 native=0 player=256 role=1 gait=Run speed=80 vx=80 source_pelvis_actor_z=-38 stance=Stand movement_state=Moving movement_mode=Ground foot_mode=2"
S="GP050_STEP_SELECTED render=20 native=0 player=256 role=1 setup=1 blend_anim=Run"
class PublicationPose(unittest.TestCase):
    def run_rows(self,client,host=H):
        return associate({"host":host,"client":client},"256")
    def test_stale_correction_is_not_publication(self):
        rows,_=self.run_rows([P,G,S])
        self.assertEqual(len(rows),1)
        self.assertEqual((rows[0]["frame"],rows[0]["stepFrame"],rows[0]["phase"]),(100,0,3))
    def test_duplicate_publication(self):
        rows,r=self.run_rows([P,P,G,S])
        self.assertEqual(rows,[]);self.assertEqual(r["non_unique_publication"],1)
    def test_duplicate_authority(self):
        rows,r=self.run_rows([P,G,S],H+[H[-1]])
        self.assertEqual(rows,[]);self.assertEqual(r["non_unique_authority"],1)
    def test_wrong_position(self):
        rows,r=self.run_rows([P.replace("x=20","x=40"),G,S])
        self.assertEqual(rows,[]);self.assertEqual(r["publication_position"],1)
    def test_wrong_velocity(self):
        rows,r=self.run_rows([P,G.replace("vx=80","vx=-80"),S])
        self.assertEqual(rows,[]);self.assertEqual(r["speed"],1)
    def test_nonfinite(self):
        rows,r=self.run_rows([P,G.replace("source_pelvis_actor_z=-38","source_pelvis_actor_z=nan"),S])
        self.assertEqual(rows,[]);self.assertEqual(r["speed"],1)
    def test_wrong_owner(self):
        rows,_=self.run_rows([P.replace("player=256","player=257"),G,S])
        self.assertEqual(rows,[])
    def test_mismatch_clip_frame(self):
        rows,r=self.run_rows([P,G,S.replace("native=0","native=1")])
        self.assertEqual(rows,[]);self.assertEqual(r["pose_clip_identity"],1)
if __name__=="__main__":unittest.main()
