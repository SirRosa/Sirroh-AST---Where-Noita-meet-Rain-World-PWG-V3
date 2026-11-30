import unittest
from native_session import COMMIT_RESERVE,memory_ok,admission_ok,system_memory
G=1024**3
class ResourceTests(unittest.TestCase):
 def test_boundaries(self):
  c={"min_available_bytes":4*G,"max_private_bytes":23*G}
  def m(a,b):return {"available_bytes":a,"commit_headroom_bytes":b}
  self.assertTrue(admission_ok(c,m(4*G,26*G)))
  self.assertFalse(admission_ok(c,m(4*G,26*G-1)))
  self.assertTrue(admission_ok(c,m(4*G,15*G),11*G))
  self.assertFalse(admission_ok(c,m(4*G,15*G-1),11*G))
  self.assertFalse(memory_ok(c,m(4*G-1,4*G)))
  self.assertFalse(memory_ok(c,m(4*G,3*G-1)))
  self.assertTrue(memory_ok(c,m(4*G,3*G)))
  with self.assertRaises(RuntimeError):admission_ok(c,m(5*G,30*G),24*G)
 def test_actual_windows_query(self):
  m=system_memory()
  self.assertGreater(m["commit_limit_bytes"],0)
  self.assertEqual(m["commit_limit_bytes"]-m["committed_bytes"],m["commit_headroom_bytes"])
  self.assertGreater(m["available_bytes"],0)
  print("SYSTEM_MEMORY",m)
if __name__=="__main__":unittest.main(verbosity=2)
