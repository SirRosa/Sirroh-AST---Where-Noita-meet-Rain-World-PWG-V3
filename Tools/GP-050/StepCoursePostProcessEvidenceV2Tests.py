import unittest
from StepCoursePostProcessEvidenceV2 import accept_row,compare
def row(off=False,role="1"):
    return dict(render="100",role=role,trial=str(int(off)),present="1",fresh="1",
        disabled=str(int(off)),eligible=str(int(not off)),owns_disable=str(int(off)),
        **{"class":"ABP_Post_C"},bone_frame="99",bone_rev="8",anim_update="10",post_update="20")
class Witness(unittest.TestCase):
    def test_baseline(self):self.assertTrue(accept_row(row(False,"3"),False,"3",100))
    def test_variant(self):self.assertTrue(accept_row(row(True),True,"1",100))
    def test_variant_host_unchanged(self):
        r=row(False,"3");r["trial"]="1";self.assertTrue(accept_row(r,True,"3",100))
    def test_preexisting_disabled(self):
        r=row(True);r["owns_disable"]="0";self.assertFalse(accept_row(r,True,"1",100))
    def test_old_marker(self):
        r=row(True);del r["fresh"];self.assertFalse(accept_row(r,True,"1",100))
    def test_stale(self):
        r=row(True);r["fresh"]="0";self.assertFalse(accept_row(r,True,"1",100))
    def test_wrong_role(self):self.assertFalse(accept_row(row(True),True,"3",100))
    def test_missing_post(self):
        r=row(True);r["present"]="0";self.assertFalse(accept_row(r,True,"1",100))
    def test_eligible(self):
        r=row(True);r["eligible"]="1";self.assertFalse(accept_row(r,True,"1",100))
    def test_old_bone(self):
        r=row(True);r["bone_frame"]="97";self.assertFalse(accept_row(r,True,"1",100))
    def test_future_bone(self):
        r=row(True);r["bone_frame"]="101";self.assertFalse(accept_row(r,True,"1",100))
    def test_uninitialized_post(self):
        r=row(True);r["post_update"]="-1";self.assertFalse(accept_row(r,True,"1",100))
    def test_bad_numeric(self):
        r=row(True);r["bone_frame"]="bad";self.assertFalse(accept_row(r,True,"1",100))
    def test_no_pair(self):
        a=dict(source="a",build="b",side=128,run="1",variant=False,pairs=[])
        b=dict(a,run="2",variant=True)
        self.assertEqual(compare(a,b)["status"],"NO_COMPARABLE_FRESH_PAIR")
    def test_wrong_build(self):
        a=dict(source="a",build="b",side=128,run="1",variant=False,pairs=[])
        b=dict(a,run="2",variant=True,build="c")
        with self.assertRaises(ValueError):compare(a,b)
if __name__=="__main__":unittest.main()
