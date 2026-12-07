"""Offline regression only. Never contacts UE or imports real ATI."""
import ast, difflib, hashlib, importlib.util, json, pathlib, sys, types, unittest
from unittest.mock import Mock
ROOT=pathlib.Path(__file__).resolve().parent
DEP=pathlib.Path(r"D:/0 Sirro/ATI-H1-20261201/Deployment")
RUNS=pathlib.Path(r"D:/0 Sirro/Reports/NeoStack/NativeRuns")
SOURCE=DEP/"neostack_native.py"
EXPECTED="65dfddb61e0bbb27631f6172f22e257d4558ab40090f3b747dc326cb02c4604f"
old='    return result, bool(result.get("isError") or "[FAIL]" in txt or "[ERROR]" in txt)'
new='''    failed = bool(result.get("isError") or "[FAIL]" in txt or "[ERROR]" in txt)
    if item["name"] == "execute_script":
        # The Lua wrapper may return these diagnostic markers with no isError.
        # Fail closed; do not retry scripts (they may have side effects).
        failed = failed or any(
            line.startswith("[return] <return serialization error:")
            or line in ("# ERRORS", "[return] # ERRORS")
            for line in (part.strip() for part in txt.splitlines())
        )
    return result, failed'''
def digest(data): return hashlib.sha256(data).hexdigest()
raw=SOURCE.read_bytes()
assert digest(raw)==EXPECTED, "production preimage changed; stop"
original=raw.decode("utf-8")
assert original.count(old)==1
newline="\r\n" if "\r\n" in original else "\n"
candidate=original.replace(old,new.replace("\n",newline))
(ROOT/"neostack_native.py").write_bytes(candidate.encode("utf-8"))
(ROOT/"neostack_native.patch").write_text("".join(difflib.unified_diff(
    original.splitlines(True), candidate.splitlines(True),
    fromfile="a/neostack_native.py",tofile="b/neostack_native.py")),encoding="utf-8",newline="")
def require(ok,msg):
    if not ok: raise RuntimeError(msg)
fake=types.ModuleType("ati_neostack")
fake.PWG=pathlib.Path("D:/PWG")
fake.require=require
fake.current_listener=Mock(return_value=True)
fake.netrows=Mock(return_value=[])
fake.allowed_remote=Mock(return_value=False)
sys.modules["ati_neostack"]=fake
def load(name,source):
    mod=types.ModuleType(name)
    exec(compile(source,name,"exec"),mod.__dict__)
    return mod
baseline=load("baseline",original)
fixed=load("candidate",candidate)
def definitions(source):
    return {n.name:ast.dump(n,include_attributes=False) for n in ast.parse(source).body
            if isinstance(n,(ast.FunctionDef,ast.ClassDef))}
class Regression(unittest.TestCase):
    def call(self,module,result,name="execute_script"):
        rpc=Mock()
        rpc.call.return_value=result
        item={"name":name,"arguments":{"script":"return 1"}}
        actual,failed=module.tool_call(rpc,[{"name":name}],item)
        self.assertIs(actual,result)
        rpc.call.assert_called_once_with("tools/call",item)
        return failed
    def test_real_failures(self):
        for run in ("20261207-191249-cb8a7d54","20261207-192154-5ceaa855",
                    "20261207-132157-f85fe80a","20261207-132219-33877b71"):
            with self.subTest(run=run):
                result=json.loads((RUNS/run/"result.json").read_text(encoding="utf-8-sig"))
                self.assertFalse(self.call(baseline,result))
                self.assertTrue(self.call(fixed,result))
    def test_real_successes(self):
        for run in ("20261207-192217-71feed83","20261207-192300-f45bbbdb",
                    "20261207-132239-be75a83c","20261207-132259-4ae67d93"):
            with self.subTest(run=run):
                result=json.loads((RUNS/run/"result.json").read_text(encoding="utf-8-sig"))
                self.assertFalse(self.call(baseline,result))
                self.assertFalse(self.call(fixed,result))
    def test_existing_failures(self):
        for result in ({"isError":True},{"content":[{"type":"text","text":"[FAIL] failed"}]},
                       {"content":[{"type":"text","text":"[ERROR] failed"}]}):
            self.assertTrue(self.call(fixed,result))
    def test_marker_variants(self):
        for marker in ("[return] <return serialization error: cyclic table>",
                       "[return] <return serialization error: output exceeds 1 MiB>",
                       "# ERRORS", "[return] # ERRORS"):
            self.assertTrue(self.call(fixed,{"content":[{"type":"text","text":"ok\r\n"+marker+"\r\n"}]}))
        for marker in ('[return] {"example":"# ERRORS"}',
                       'documentation mentions return serialization error: value count exceeds 10000',
                       '[return] {"example":"<return serialization error: cyclic table>"}'):
            self.assertFalse(self.call(fixed,{"content":[{"type":"text","text":marker}]}))
    def test_other_tool_unchanged(self):
        self.assertFalse(self.call(fixed,{"content":[{"type":"text","text":"# ERRORS"}]},"ue_toolsets"))
    def test_only_tool_call_changed(self):
        a,b=definitions(original),definitions(candidate)
        self.assertEqual(a.keys(),b.keys())
        self.assertEqual([k for k in a if a[k]!=b[k]],["tool_call"])
    def test_guard_refusal_unchanged(self):
        fake.current_listener.return_value=True
        fake.netrows.return_value=[("local","remote","ESTABLISHED",123)]
        fake.allowed_remote.return_value=False
        for mod in (baseline,fixed):
            with self.assertRaisesRegex(RuntimeError,"non-loopback TCP"):
                mod.guard(123)
        fake.current_listener.return_value=False
        with self.assertRaisesRegex(RuntimeError,"listener not exactly"):
            fixed.guard(123)
    def test_production_unchanged(self):
        self.assertEqual(digest(SOURCE.read_bytes()),EXPECTED)
if __name__=="__main__":
    print("Preimage SHA256:",digest(raw),flush=True)
    print("Candidate SHA256:",digest(candidate.encode("utf-8")),flush=True)
    unittest.main(verbosity=2)
