import ast,tempfile,unittest
from pathlib import Path
from prepare_launcher import PATCHES,transform,prepare,OLD_RUN
# A syntactically valid synthetic harness containing the exact archive anchors.
def fixture():
    stop=PATCHES[1][0]
    return ('import argparse\nfrom pathlib import Path\nimport re\nap=argparse.ArgumentParser()\na=ap.parse_args()\n'
            'def guard():\n    require(not '+stop+'.exists(),"guard")\n'
            'def launch(role):\n    args=["-PWGv3J3AttachedPilot"]\n'+PATCHES[2][0]+
            '    return args\n'
            'def close(p):\n    p.wait(3 if '+stop+'.exists() else 35)\n'
            'if '+stop+'.exists():\n    pass\n').encode()
class Package(unittest.TestCase):
    def test_exact_transform(self):
        raw=fixture();out=transform(raw)
        ast.parse(out.decode())
        self.assertNotIn(OLD_RUN.encode(),out)
        self.assertEqual(out.count(b'a.run/"resource.stop"'),3)
        self.assertIn(b'--h03-jump-trace',out)
        self.assertIn(b'args+=["-PWGv3H03JumpTrace"]',out)
        self.assertIn(b'a.attempt==1',out)
        self.assertIn(b'a.run.endswith("-CP113-H03JumpTrace")',out)
        for old,new,n in reversed(PATCHES):
            self.assertEqual(out.count(new.encode()),n)
            out=out.replace(new.encode(),old.encode())
        self.assertEqual(raw,out)
    def test_missing_anchor(self):
        with self.assertRaises(ValueError):transform(fixture().replace(PATCHES[0][0].encode(),b""))
    def test_extra_anchor(self):
        with self.assertRaises(ValueError):transform(fixture()+PATCHES[1][0].encode())
    def test_wrong_archive_hash(self):
        with tempfile.TemporaryDirectory() as root:
            p=Path(root);src=p/"old"/"runner.py";src.parent.mkdir();src.write_bytes(fixture())
            dst=p/"new.py"
            with self.assertRaises(ValueError):prepare(src,dst)
            self.assertFalse(dst.exists())
    def test_existing_destination(self):
        with tempfile.TemporaryDirectory() as root:
            p=Path(root);src=p/"source.py";src.write_bytes(fixture());dst=p/"old.py";dst.write_bytes(b"keep")
            with self.assertRaises(ValueError):prepare(src,dst)
            self.assertEqual(dst.read_bytes(),b"keep")
    def test_old_archive_destination(self):
        with tempfile.TemporaryDirectory() as root:
            p=Path(root);src=p/"old"/"runner.py";src.parent.mkdir();src.write_bytes(fixture())
            with self.assertRaises(ValueError):prepare(src,src.parent/"other.py")
if __name__=="__main__":unittest.main()
