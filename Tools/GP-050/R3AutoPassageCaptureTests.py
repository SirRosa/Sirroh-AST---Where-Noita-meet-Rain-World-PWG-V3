"""Delta-only cutoff tests. Synthetic markers are not runtime evidence."""
import datetime as dt
import unittest
from R3Capture import passage_cutoff, UTC

T=dt.datetime(2026,1,1,tzinfo=UTC)
def mark(n):
    return (T+dt.timedelta(seconds=n),{"complete":"1","tx":"4"},"unit fixture")
def snapshot(h=(),c=(),accept=()):
    return {"host":{"GP050_R3_AUTO_PASSAGE":list(h),"GP050_D1_ACCEPT":list(accept)},
            "client":{"GP050_R3_AUTO_PASSAGE":list(c)}}
class TestCutoff(unittest.TestCase):
    def test_wait_for_both_and_settle(self):
        now=T+dt.timedelta(seconds=9)
        self.assertIsNone(passage_cutoff(snapshot([mark(3)]),T,now))
        self.assertIsNone(passage_cutoff(snapshot([mark(3)],[mark(8)]),T,now))
        self.assertEqual(passage_cutoff(snapshot([mark(3)],[mark(6)]),T,now),now)
    def test_requires_live_grant(self):
        self.assertIsNone(passage_cutoff(snapshot([mark(3)],[mark(6)]),None,T+dt.timedelta(seconds=9)))
    def test_duplicate(self):
        with self.assertRaisesRegex(RuntimeError,"duplicate"):
            passage_cutoff(snapshot([mark(3),mark(3)],[mark(6)]),T,T+dt.timedelta(seconds=9))
    def test_no_mutation(self):
        with self.assertRaisesRegex(RuntimeError,"tool acceptance"):
            passage_cutoff(snapshot([mark(3)],[mark(6)],[mark(7)]),T,T+dt.timedelta(seconds=9))
    def test_stale(self):
        with self.assertRaisesRegex(RuntimeError,"predates"):
            passage_cutoff(snapshot([mark(-1)],[mark(6)]),T,T+dt.timedelta(seconds=9))
    def test_future(self):
        with self.assertRaisesRegex(RuntimeError,"future"):
            passage_cutoff(snapshot([mark(3)],[mark(10)]),T,T+dt.timedelta(seconds=9))
if __name__=="__main__":unittest.main(verbosity=2)
