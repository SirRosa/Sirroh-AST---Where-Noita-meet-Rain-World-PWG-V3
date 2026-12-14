"""New CP177 branch witness checks. Not runtime acceptance."""
import unittest
from StepCourseMP import locomotion_branch_observe as observe
TRIAL="GP050_LOCOMOTION_BRANCH_TRIAL before=1 actual=0 net=3"
SEL="GP050_STEP_SELECTED render=5 native=4 player=256 role=3 setup=0 anim=/Game/Walk database=/Game/DB"
GAIT="GP050_STEP_GAIT_SELECTION render=5 native=4 player=256 role=3 speed=100"
class TestBranch(unittest.TestCase):
    def test_exact(self):
        r=observe("\n".join((TRIAL,SEL,GAIT)))
        self.assertEqual(r,dict(branchTrials=[("1","0","3")],branchMoving=1,branchMM=1,branchSelected=1))
    def test_wrong_role_frame_and_duplicate(self):
        for rows in ([SEL.replace("role=3","role=1")],[SEL.replace("native=4","native=3")],[SEL,SEL]):
            r=observe("\n".join((TRIAL,*rows,GAIT)))
            self.assertEqual((r["branchMoving"],r["branchMM"],r["branchSelected"]),(1,0,0))
    def test_inactive_or_unselected(self):
        r=observe("\n".join((TRIAL,SEL.replace("setup=0","setup=1"),GAIT)))
        self.assertEqual(r["branchMM"],0)
        r=observe("\n".join((TRIAL,SEL.replace("/Game/Walk","none"),GAIT)))
        self.assertEqual((r["branchMM"],r["branchSelected"]),(1,0))
    def test_command_line_not_witness(self):
        r=observe("\n".join(("Command Line: "+TRIAL,SEL,GAIT.replace("speed=100","speed=0"))))
        self.assertEqual(r["branchTrials"],[]);self.assertEqual(r["branchMoving"],0)
if __name__=="__main__":unittest.main(verbosity=2)
