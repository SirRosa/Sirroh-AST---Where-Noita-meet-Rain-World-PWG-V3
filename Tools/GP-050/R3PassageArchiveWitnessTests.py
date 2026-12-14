"""R3 archive witness tests: no lock deletion or mutation of any real journal."""
import hashlib,tempfile,unittest
from pathlib import Path
from unittest.mock import patch
from R3PassageArchiveWitness import witness
class Archive(unittest.TestCase):
    def setUp(self):
        self.temp=tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.root=Path(self.temp.name)
        self.f=self.root/"4.manifest";self.f.write_bytes(b"fixture")
        self.prefix={self.f.name:hashlib.sha256(b"fixture").hexdigest()}
    def test_exact_prefix_no_lock(self):
        self.assertTrue(witness(self.root,self.prefix)["prefixUnchanged"])
    def test_empty_persistent_lock(self):
        lock=self.root/".writer.lock";lock.touch()
        q=witness(self.root,self.prefix)
        self.assertTrue(q["prefixUnchanged"]);self.assertTrue(q["writerLock"]["readable"])
        self.assertTrue(lock.is_file())
    def test_nonempty_lock_denied(self):
        (self.root/".writer.lock").write_bytes(b"invalid")
        self.assertFalse(witness(self.root,self.prefix)["prefixUnchanged"])
    def test_unreadable_lock_denied(self):
        (self.root/".writer.lock").touch()
        with patch("R3PassageArchiveWitness.C.shared_bytes",side_effect=PermissionError()):
            self.assertFalse(witness(self.root,self.prefix)["prefixUnchanged"])
    def test_changed_prefix_denied(self):
        self.f.write_bytes(b"modified")
        self.assertEqual(witness(self.root,self.prefix)["changed"],["4.manifest"])
        self.assertFalse(witness(self.root,self.prefix)["prefixUnchanged"])
    def test_extra_transaction_denied(self):
        (self.root/"5.record").write_bytes(b"unexpected")
        self.assertEqual(witness(self.root,self.prefix)["extra"],["5.record"])
        self.assertFalse(witness(self.root,self.prefix)["prefixUnchanged"])
    def test_missing_prefix_denied(self):
        self.f.unlink()
        self.assertEqual(witness(self.root,self.prefix)["missing"],["4.manifest"])
        self.assertFalse(witness(self.root,self.prefix)["prefixUnchanged"])
    def test_extra_directory_denied(self):
        (self.root/"unknown").mkdir()
        self.assertFalse(witness(self.root,self.prefix)["prefixUnchanged"])
if __name__=="__main__":unittest.main()
