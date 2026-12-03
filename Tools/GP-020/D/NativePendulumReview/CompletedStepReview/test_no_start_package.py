"""Offline synthetic transaction/independent evidence tests. No UE or host calls."""
import copy
import hashlib
import json
import struct
import tempfile
import unittest
import uuid
from pathlib import Path
from unittest.mock import patch
from NoStartPackage import no_start_pins as p, no_start_supervisor as s, no_start_review as rev
import shutdown_control as control

class ExactPath(unittest.TestCase):
    def test_exact_full_retained_batch_transform_and_ast(self):
        candidate=p.read(p.HERE/"clock_batch_no_start_control.py.txt")
        self.assertEqual(len(candidate),16376)
        self.assertEqual(p.digest(candidate),control.CANDIDATE_SHA256)
        self.assertEqual(candidate.count(control.AFTER),1)
        original=candidate.replace(control.AFTER,control.BEFORE,1)
        self.assertEqual(p.digest(original),control.BASE_SHA256)
        self.assertEqual(control.prepare(original),candidate)
        prefix=p.read(p.HERE/"referenceMP05-helper-prefix.py.txt")
        self.assertEqual(len(prefix),5964)
        # Exact prefix bytes retained. Full helper hash is checked against
        # actual local file separately; this suffix is synthetic test data.
        helper=prefix+b"game_settings=u.get_default_object(u.GameMapsSettings)"
        self.assertTrue(p.verify_path(candidate,original,helper,control)["deferred_start_only"])
        with self.assertRaises(ValueError):p.verify_path(candidate,original,helper.replace(b"import unreal",b"import fake",1),control)
    def test_launch_only_identity_path_delta(self):
        orig=["UnrealEditor-Cmd.exe","x.uproject","-UserDir=old","-abslog=old","-ExecutePythonScript=old",
              "-GP020MeasurementRun=old","-GP020MeasurementNonce=old","-GP020Measurement","-GP020MeasurementClock",
              "-nullrhi","-NoCompile","-NoLiveCoding","-EnablePlugins=PythonScriptPlugin,BlueprintAnalyzer,GP020Measurement"]
        args=p.launch_args(orig,Path("new/run"),Path("new/batch.py"),"T03_NOSTART_FIXTURE1","a"*32)
        self.assertEqual(sum(a!=b for a,b in zip(args,orig)),5)
        with self.assertRaises(ValueError):p.launch_args(orig+["-GP020MeasurementRig"],Path("new/run"),Path("new/batch.py"),"T03_NOSTART_FIXTURE1","a"*32)
        with self.assertRaises(ValueError):p.launch_args(orig+["-UserDir=other"],Path("new/run"),Path("new/batch.py"),"T03_NOSTART_FIXTURE1","a"*32)

def fixture():
    identity={"run":"T03_NOSTART_FIXTURE1","nonce":"a"*32}
    state={"phase":"ended","mode":"positive",**identity,
           "binding":{"clock_start":True,"clock_poll":True,"clock_abort":True},
           "fixture":{"world":p.MAP,"map_sha256":p.MAP_SHA},
           "actual_world":{"world":p.WORLD,"authority":True,"mode":"/Script/Engine.GameModeBase"},
           "identity":{"expected":{"mode":"PENDULUM",**identity,"world":p.WORLD,"role":"authority_sp"},
                       "roster":{"components":{str(i):{} for i in range(45)}},"slots":list(range(8)),
                       "independent_mass_kg":{"rod":3.000000238418579,"payload":60.0}},
           "payload_root_observation":{"path":"payload"},"clock_root_paths":{"rod":"rod","payload":"payload"},
           "joint_endpoint_observations":{"AnchorJoint":{"first":"rod","second":"anchor"},"PayloadJoint":{"first":"rod","second":"payload"}},
           "clock_anchor":"anchor","clock_joints":{"AnchorJoint":"j1","PayloadJoint":"j2"},"clock_anchor_token":"b4",
           "clock_expected":{**identity,"world":p.WORLD,"solver_token":"s1","body_tokens":{"rod":"b2","payload":"b3"}},
           "shutdown_control":{"schema":"GP020.ClockNoStartControl.v1","ticker_deltas_s":[.016]*6,"trial_calls":0,"trial_state":"READY",
                               "trial_receipt_count":0,"abort_sent":False,"references_retained":True,"exposure_complete":True}}
    return state,copy.deepcopy(state),identity
LOG="M0_PIE_REQUESTED\nBeginTearingDown for /Game/__PWGv3_Tester01_B001/UEDPIE_0_L_NativeReference\nCmd: QUIT_EDITOR\nLogExit: Preparing to exit.\nLogExit: Exiting.\nLog file closed"
def verdict(**changes):
    st,prior,identity=fixture()
    args=dict(state=st,prior=prior,identity=identity,clock_artifacts=[],log=LOG,
              process={"pid":123,"exit":0,"timeout":False,"forced_cleanup":False},
              crash_evidence=False,signature=None,exact_path=True,process_proof=True,module_proof=True,restore_proof=True,
              evidence_refs={k:["synthetic raw evidence reference"] for k in control.REQUIRED_EXTERNAL})
    args.update(changes);return rev.evaluate(**args)

class Evidence(unittest.TestCase):
    def test_clean_inconclusive(self):
        x=verdict();self.assertEqual(x["status"],"CONTROL_CLEAN_INCONCLUSIVE");self.assertFalse(x["rootCauseProven"] or x["m0aAdmitted"])
    def test_matching_crash(self):
        x=verdict(process={"pid":123,"exit":3,"timeout":False,"forced_cleanup":False},crash_evidence=True,signature=control.R04_SIGNATURE)
        self.assertEqual(x["status"],"MATCHING_CRASH_WITHOUT_ACTIVATION");self.assertTrue(x["activationNotNecessaryForReproducedSignature"])
        self.assertFalse(x["rootCauseProven"] or x["m0aAdmitted"] or x["m0pMeasurementsChanged"])
    def test_other_missing_contradictory_crash(self):
        for exit_code,crash,sig in ((3,True,None),(3,True,{**control.R04_SIGNATURE,"operation":"write"}),(0,True,control.R04_SIGNATURE)):
            x=verdict(process={"pid":123,"exit":exit_code,"timeout":False,"forced_cleanup":False},crash_evidence=crash,signature=sig)
            self.assertEqual(x["status"],"CONTROL_OTHER_OR_UNRESOLVED_SHUTDOWN_FAILURE")
    def test_invalid_evidence(self):
        for change in ({"exact_path":False},{"module_proof":False},{"process_proof":False},{"restore_proof":False},
                       {"clock_artifacts":["clock-0001-start.json"]},{"log":"bad shutdown"},
                       {"evidence_refs":{}},{"process":{"pid":123,"exit":3,"timeout":True,"forced_cleanup":True}}):
            self.assertFalse(verdict(**change)["validControl"],change)
    def test_bad_fixture_or_exposure(self):
        for field in ("fixture","joint_endpoint_observations","clock_expected"):
            st,_,_=fixture();st[field]={};self.assertFalse(verdict(state=st)["validControl"],field)
        st,_,_=fixture();st["shutdown_control"]["ticker_deltas_s"]=[.01]*5
        self.assertFalse(verdict(state=st)["validControl"])
        st,_,_=fixture();st["shutdown_control"]["trial_calls"]=1
        self.assertFalse(verdict(state=st)["validControl"])
    def test_forced_exit_and_restore_failure_never_match(self):
        for opts in ({"restore_proof":False},{"process":{"pid":123,"exit":3,"timeout":False,"forced_cleanup":True}}):
            x=verdict(crash_evidence=True,signature=control.R04_SIGNATURE,**opts);self.assertFalse(x["validControl"]);self.assertFalse(x["matchingSignature"])

def synthetic_dump():
    # Only module and exception metadata. No real dump or user memory.
    raw=bytearray(1024)
    raw[:4]=b"MDMP";struct.pack_into("<II",raw,8,2,32)
    struct.pack_into("<III",raw,32,4,220,64);struct.pack_into("<III",raw,44,6,168,288)
    struct.pack_into("<I",raw,64,2)
    pybase=0x10000000;plbase=0x20000000;fault=0x30000000
    rows=[("python311.dll",pybase,6111232,0x5967e9,0x65c2ad06,control.R04_SIGNATURE["python_pdb_guid"]),
          ("UnrealEditor-PythonScriptPlugin.dll",plbase,2625536,0x27f6c9,0,control.R04_SIGNATURE["plugin_pdb_guid"])]
    cursor=480
    for i,(name,base,size,check,stamp,guid) in enumerate(rows):
        off=68+108*i;n=name.encode("utf-16-le");nr=cursor;struct.pack_into("<I",raw,cursor,len(n));raw[cursor+4:cursor+4+len(n)]=n;cursor+=4+len(n)
        cv=b"RSDS"+uuid.UUID(guid).bytes_le+struct.pack("<I",1);cr=cursor;raw[cursor:cursor+len(cv)]=cv;cursor+=len(cv)
        struct.pack_into("<QIIII",raw,off,base,size,check,stamp,nr);struct.pack_into("<II",raw,off+76,len(cv),cr)
    struct.pack_into("<I",raw,288,7336);struct.pack_into("<I",raw,296,0xc0000005)
    struct.pack_into("<Q",raw,312,pybase+0xd8b06);struct.pack_into("<I",raw,320,2);struct.pack_into("<QQ",raw,328,0,fault)
    lines=["python311 0x%x + %x"%(pybase,x) for x in control.R04_SIGNATURE["python_rvas"]]
    lines+=["UnrealEditor-PythonScriptPlugin 0x%x + %x"%(plbase,x) for x in control.R04_SIGNATURE["plugin_rvas"]]
    xml=("<FGenericCrashContext><RuntimeProperties><ProcessId>123</ProcessId><CrashType>Crash</CrashType><EngineVersion>5.8.1-56057345</EngineVersion>"
         "<ErrorMessage>Unhandled Exception: EXCEPTION_ACCESS_VIOLATION reading address 0x%x</ErrorMessage><PCallStack>%s</PCallStack></RuntimeProperties></FGenericCrashContext>"%(fault,"\n".join(lines))).encode()
    return xml,bytes(raw)

class Crash(unittest.TestCase):
    def test_matching_normalized_not_absolute_aslr(self):
        xml,dmp=synthetic_dump();self.assertEqual(rev.normalized_signature(xml,dmp,123),control.R04_SIGNATURE)
    def test_bad_dump_stack_process(self):
        xml,dmp=synthetic_dump()
        for a,b,pid in ((xml,dmp[:100],123),(xml,dmp,999),(xml.replace(b"d8b06",b"d8b07",1),dmp,123)):
            with self.assertRaises((ValueError,KeyError,struct.error)):rev.normalized_signature(a,b,pid)

class Transaction(unittest.TestCase):
    def run_case(self,damage=False,runner_error=False,restore_drift=False):
        with tempfile.TemporaryDirectory() as tmp:
            root=Path(tmp)/"archive";root.mkdir();proj=Path(tmp)/"project";(proj/"Plugins").mkdir(parents=True);(proj/"Content").mkdir()
            (root/p.R04/"NormalizedPackage").mkdir(parents=True);(root/p.R04/"NormalizedPackage/x").write_bytes(b"fixture plugin")
            (root/p.B030/"fixture-retained").mkdir(parents=True);(root/p.B030/"fixture-retained/L_NativeReference.umap").write_bytes(b"fixture map")
            before={"normal":{"x":p.digest(b"fixture plugin")},"protected":{"x":"y"}}
            class V:
                def verify_tree(self,where,normal):
                    if {x.name:p.sha(x) for x in where.iterdir()}!=normal:raise ValueError("changed synthetic tree")
                    return {"files":19}
            t=root/"new";calls=[];snapshots=[]
            def snap(w,r):
                snapshots.append(True);return {"normal":before["normal"],"protected":{"x":"changed"}} if restore_drift and len(snapshots)>1 else copy.deepcopy(before)
            def runner(*args):
                calls.append(True)
                if damage:(proj/"Plugins/GP020Measurement/x").write_bytes(b"changed")
                if runner_error:raise RuntimeError("synthetic process failure")
                return {"pid":123,"exit":3,"timeout":False,"forced_cleanup":False}
            def inputs(*args):return (Path("synthetic"),)*3
            empty={"command":s.CENSUS,"returncode":0,"stdout":"","stderr":""}
            with patch.object(p,"PROJECT",proj),patch.object(p,"MAP_SHA",p.digest(b"fixture map")),patch.object(p,"snapshot",snap),patch.object(s,"census",lambda:empty),patch.object(s,"copy_inputs",inputs):
                rec=s.transaction(t,root,{"v":V()},"T03_NOSTART_FIXTURE1","a"*32,"b"*64,"c"*64,runner=runner)
            self.assertEqual(len(calls),1);self.assertEqual(rec["launch_attempts"],1)
            self.assertEqual(rec["restored"],not damage and not restore_drift)
            self.assertEqual((proj/"Plugins/GP020Measurement").exists(),damage)
            self.assertFalse((proj/"Content/__PWGv3_Tester01_B001").exists())
            self.assertTrue((t/"fixture-retained/L_NativeReference.umap").is_file())
            self.assertEqual(p.load(t/"supervisor-receipt.json"),rec)
            if runner_error:self.assertIn("error",rec)
            else:self.assertEqual(rec["process"]["exit"],3)
    def test_expected_crash_still_restores(self):self.run_case()
    def test_restore_failure_preserves_changed_live_tree(self):self.run_case(damage=True)
    def test_runner_error_still_restores(self):self.run_case(runner_error=True)
    def test_restore_snapshot_inequality(self):self.run_case(restore_drift=True)
    def test_census_fail_closed(self):
        for raw in ({"command":s.CENSUS,"returncode":1,"stdout":"","stderr":""},{"command":s.CENSUS,"returncode":0,"stdout":"{conflict}","stderr":""}):
            self.assertFalse(s.empty_census(raw))

if __name__=="__main__":unittest.main(verbosity=2)
