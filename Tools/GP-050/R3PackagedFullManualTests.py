"""Offline readiness tests, no real game, source, save or archive mutation."""
import tempfile,unittest
from pathlib import Path
from R3PackagedFullManual import marks
class Oracle:
    def marked(self,text,name,**fields):
        return [r for r in text if r[0]==name and all(r[1].get(k)==v for k,v in fields.items())]
class Readiness(unittest.TestCase):
    def setUp(self):
        self.temp=tempfile.TemporaryDirectory();self.addCleanup(self.temp.cleanup)
        self.wal=Path(self.temp.name);self.e=Oracle()
        self.h=[("GP050_F5_PUBLISHED",dict(tx=5)),("J2_VIEWPORT_OBSERVED",dict(result=1,tx=5))]
        self.c=[("GP050_TOOL_OUTCOME",dict(seq=1,status=1,request=4,tx=5)),("J2_VIEWPORT_OBSERVED",dict(result=1,tx=5))]
        for ext in ("record","commit","manifest"):(self.wal/("5."+ext)).touch()
    def test_all_actual_indicators_required(self):
        self.assertTrue(marks(self.e,self.h,self.c,self.wal))
    def test_no_owner_ack(self):
        self.assertFalse(marks(self.e,self.h,self.c[1:],self.wal))
    def test_no_host_viewport(self):
        self.assertFalse(marks(self.e,self.h[:1],self.c,self.wal))
    def test_no_client_viewport(self):
        self.assertFalse(marks(self.e,self.h,self.c[:1],self.wal))
    def test_wrong_transaction(self):
        self.c[0][1]["tx"]=4
        self.assertFalse(marks(self.e,self.h,self.c,self.wal))
    def test_missing_durable_manifest(self):
        (self.wal/"5.manifest").unlink()
        self.assertFalse(marks(self.e,self.h,self.c,self.wal))
if __name__=="__main__":unittest.main()
