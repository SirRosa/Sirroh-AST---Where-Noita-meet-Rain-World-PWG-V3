"""Offline only: no real ATI import, no UE/transport, no rejected request replay."""
import ast, contextlib, difflib, hashlib, pathlib, re, sys, types, unittest
from unittest.mock import Mock, patch
ROOT=pathlib.Path(__file__).resolve().parent
DEP=pathlib.Path(r"D:/0 Sirro/ATI-H1-20261201/Deployment")
SOURCE=DEP/"neostack_native.py"
COMP=DEP/"ati_neostack.py"
PINS={SOURCE:"241831c8300af3db8af2160a56c77efd3f1cfbbc2ac7d4761398699dc765ed3f",
      COMP:"a2a423ede301c00067cfa2f0fcdd15702637fa13f5d8006cc239989237a6060e"}
def sha(raw): return hashlib.sha256(raw).hexdigest()
def check():
    for path,want in PINS.items():
        assert sha(path.read_bytes())==want, "preimage mismatch: "+str(path)
check()
raw=SOURCE.read_bytes()
original=raw.decode("utf-8")
nl="\r\n" if "\r\n" in original else "\n"
old="""    req(256<=a.max_output<=65536,"output limit 256..65536")
    with ati.lock():"""
new="""    req(256<=a.max_output<=65536,"output limit 256..65536")
    if a.op=="call":
        # Validate the local request identifier before any MCP connection.
        # Preserve ATI's exact allow-list; never strip paths/extensions.
        try:
            request_name=ati.named(a.request)
        except RuntimeError as e:
            raise RuntimeError("invalid --request name; expected bare identifier (1..48 ASCII letters/digits, underscore or hyphen; starts alphanumeric; no .json or path)") from e
    with ati.lock():"""
old2='f=ati.relfile(REPORT,"Requests/"+ati.named(a.request)+".json")'
new2='f=ati.relfile(REPORT,"Requests/"+request_name+".json")'
assert original.count(old.replace("\n",nl))==1 and original.count(old2)==1
candidate=original.replace(old.replace("\n",nl),new.replace("\n",nl)).replace(old2,new2)
(ROOT/"neostack_native.py").write_bytes(candidate.encode("utf-8"))
(ROOT/"neostack_native.patch").write_text("".join(difflib.unified_diff(
    original.splitlines(True),candidate.splitlines(True),
    fromfile="a/neostack_native.py",tofile="b/neostack_native.py")),encoding="utf-8",newline="")
# Extract the exact unchanged validator from the hash-pinned companion, not its runtime.
tree=ast.parse(COMP.read_bytes())
nodes=[n for n in tree.body if (isinstance(n,ast.FunctionDef) and n.name in ("named","require"))
       or (isinstance(n,ast.Assign) and any(isinstance(t,ast.Name) and t.id=="NAME" for t in n.targets))]
assert len(nodes)==3
fake=types.ModuleType("ati_neostack")
fake.re=re
exec(compile(ast.Module(body=nodes,type_ignores=[]),"<pinned validator>","exec"),fake.__dict__)
fake.PWG=pathlib.Path("D:/PWG")
fake.lock=Mock(side_effect=contextlib.nullcontext)
fake.relfile=Mock(side_effect=RuntimeError("STOP_BEFORE_FILE_READ"))
def load(name,source):
    mod=types.ModuleType(name)
    with patch.dict(sys.modules,{"ati_neostack":fake}):
        exec(compile(source,name,"exec"),mod.__dict__)
    mod.connect=Mock(return_value=(Mock(),[]))
    mod.run_dir=Mock(return_value=ROOT)
    mod.test=Mock()
    return mod
baseline=load("baseline",original)
fixed=load("candidate",candidate)
def run(mod,argv):
    fake.lock.reset_mock();fake.relfile.reset_mock()
    mod.connect.reset_mock();mod.run_dir.reset_mock()
    with patch.object(sys,"argv",["neostack_native.py"]+argv):
        mod.main()
def defs(src):
    return {n.name:ast.dump(n,include_attributes=False) for n in ast.parse(src).body if isinstance(n,ast.FunctionDef)}
class Regression(unittest.TestCase):
    def call(self,mod,name):
        return run(mod,["call","--pid","1","--request",name])
    def test_exact_validator_contract(self):
        for name in ("probe","a1-test_2","X"*48):
            self.assertEqual(fake.named(name),name)
        for name in ("probe.json","D:/example/probe.json","../probe","_probe","-probe","a b","a.b","a/b","a\\b","a"*49,"ą",""):
            with self.subTest(name=name),self.assertRaisesRegex(RuntimeError,"invalid owner/workspace"):
                fake.named(name)
    def test_old_rejection_after_rpc(self):
        with self.assertRaisesRegex(RuntimeError,"invalid owner/workspace"):
            self.call(baseline,"probe.json")
        baseline.connect.assert_called_once_with(1)
        baseline.run_dir.assert_called_once()
        fake.relfile.assert_not_called()
    def test_new_rejection_before_any_rpc(self):
        for name in ("probe.json","D:/example/probe.json","../probe","a"*49,"_probe","ą","a b",""):
            with self.subTest(name=name):
                with self.assertRaisesRegex(RuntimeError,"invalid --request name"):
                    self.call(fixed,name)
                fixed.connect.assert_not_called()
                fixed.run_dir.assert_not_called()
                fake.lock.assert_not_called()
                fake.relfile.assert_not_called()
    def test_valid_local_names_unchanged(self):
        for name in ("probe","a1-test_2","X"*48):
            for mod in (baseline,fixed):
                with self.subTest(name=name,mod=mod.__name__):
                    with self.assertRaisesRegex(RuntimeError,"STOP_BEFORE_FILE_READ"):
                        self.call(mod,name)
                    mod.connect.assert_called_once_with(1)
                    fake.relfile.assert_called_once_with(mod.REPORT,"Requests/"+name+".json")
    def test_refusal_propagates_no_retry(self):
        fixed.connect.side_effect=RuntimeError("PWG has non-loopback TCP; do not make MCP call")
        try:
            with self.assertRaisesRegex(RuntimeError,"non-loopback TCP"):
                self.call(fixed,"probe")
            fixed.connect.assert_called_once_with(1)
            fake.relfile.assert_not_called()
            fixed.run_dir.assert_not_called()
        finally:
            fixed.connect.side_effect=None
    def test_other_functions_unchanged(self):
        a,b=defs(original),defs(candidate)
        self.assertEqual(a.keys(),b.keys())
        self.assertEqual([k for k in a if a[k]!=b[k]],["main"])
    def test_list_connect_unchanged(self):
        for mod in (baseline,fixed):
            with patch.object(mod,"run_dir",Mock(side_effect=RuntimeError("STOP_BEFORE_OUTPUT"))):
                with self.assertRaisesRegex(RuntimeError,"STOP_BEFORE_OUTPUT"):
                    run(mod,["list","--pid","1"])
                mod.connect.assert_called_once_with(1)
    def test_pins_unchanged(self):
        check()
if __name__=="__main__":
    print("Preimage SHA256",sha(raw),flush=True)
    print("Candidate SHA256",sha(candidate.encode("utf-8")),flush=True)
    unittest.main(verbosity=2)
