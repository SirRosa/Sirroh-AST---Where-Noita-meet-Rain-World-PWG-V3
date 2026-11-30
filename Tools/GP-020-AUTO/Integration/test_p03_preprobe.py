"""Target only the two actual P03 preprobe blockers. No UE."""
import tempfile,time,unittest
from pathlib import Path
from preprobe import archive_intermediate,wait_job_empty,ALLOWED_INTERMEDIATE
from protocol import read,digest
class FakeAudit:
 def check(self):pass
class FakeJob:
 def __init__(self,states):self.states=iter(states);self.last=1
 def active(self):
  self.last=next(self.states,self.last);return self.last
class Tests(unittest.TestCase):
 def test_bounded_grace(self):
  a=wait_job_empty(FakeJob([1,1,0]),FakeAudit(),time.monotonic()+1)
  self.assertEqual([x["active"] for x in a],[1,1,0])
  with self.assertRaises(RuntimeError):wait_job_empty(FakeJob([1]),FakeAudit(),time.monotonic()+.06)
 def test_preserve_private_files(self):
  with tempfile.TemporaryDirectory() as root:
   r=Path(root)/"role";e=Path(root)/"ev";(r/"Saved").mkdir(parents=True);e.mkdir()
   f=r/"Intermediate/PipInstall/extra_urls.txt";f.parent.mkdir(parents=True);f.write_bytes(b"")
   h=archive_intermediate(r,e)
   self.assertEqual(h,digest(e/"startup-intermediate.json"));self.assertEqual({x.name for x in r.iterdir()},{"Saved"})
   self.assertEqual((e/"startup-intermediate/PipInstall/extra_urls.txt").read_bytes(),b"")
 def test_unknown_denied(self):
  with tempfile.TemporaryDirectory() as root:
   r=Path(root)/"role";e=Path(root)/"ev";(r/"Saved").mkdir(parents=True);e.mkdir()
   f=r/"Intermediate/unknown.txt";f.parent.mkdir(parents=True);f.write_bytes(b"unknown")
   with self.assertRaises(RuntimeError):archive_intermediate(r,e)
   self.assertTrue(f.exists())
if __name__=="__main__":unittest.main(verbosity=2)
