"""Pure unit tests only: all constructed records are parser samples, never
live observer input. No UE, native build, broker, filesystem publication."""
import copy
import unittest
from datetime import datetime,timezone
import cp19_role_evidence as c

def now():return datetime.now(timezone.utc).isoformat()
def ids(n):return ("%032x"%n)
def state(role,n):
    h=role=="host"
    return dict(role=role,pid=100+n,run_id="unit",nonce=ids(20+n),commit="a"*40,build_id="b"*64,
                player_id=ids(n),pawn_epoch=2,ready_epoch=0,seed=847,scenario="GP010A_Control",
                state=dict(world_id=ids(11),session_id=ids(12),profile_id=ids(30+n),persistent_player_id=ids(40+n)))

class EvidenceTests(unittest.TestCase):
    def setUp(self):
        self.h=state("host",1);self.c=state("client",2)
        self.op=ids(77);self.prior=set()
        row=dict(version=1,role="host",run_id=self.h["run_id"],nonce=self.h["nonce"],
                 operation="save",operation_id=self.op,utc=now(),mono_ms=100,
                 role_evidence=c.role_context(self.h,"host_save"))
        self.a={**row,"event":"save_begin"}
        self.z=copy.deepcopy(row);self.z.update(event="save_end",status="PASS",bytes=200,mono_ms=101)
        self.z["role_evidence"].update(fixture_current=True,commit_readback=True,physical_file="sample")
    def test_exact_save_pair(self):
        self.assertEqual(c.host_pair([self.a,self.z],self.prior,self.h)[1]["operation_id"],self.op)
    def test_reject_missing_duplicate_or_old(self):
        for rows,prior in (([self.z],set()),([self.a,self.z,self.z],set()),([self.a,self.z],{self.op})):
            with self.assertRaises(RuntimeError):c.host_pair(rows,prior,self.h)
    def test_reject_failed_or_mismatched_save(self):
        for key,value in (("fixture_current",False),("commit_readback",False),("connection_id",ids(99)),
                          ("pawn_epoch",3),("ready_epoch",1),("session_id",ids(98))):
            z=copy.deepcopy(self.z);z["role_evidence"][key]=value
            with self.assertRaises(RuntimeError):c.host_pair([self.a,z],set(),self.h)
    def test_snapshot_and_tamper(self):
        ps={r:(s["state"]["profile_id"],s["state"]["persistent_player_id"]) for r,s in (("host",self.h),("client",self.c))}
        body=("PWG3TEST\n1\n"+ids(11)+"\n"+ids(12)+"\n847\nGP010A_Control\n0\n2\n"+
              " ".join(ps["host"])+" -4400 1260 0\n"+" ".join(ps["client"])+" -2400 1260 0\n").encode()
        digest=14695981039346656037
        for b in body:digest=((digest^b)*1099511628211)&((1<<64)-1)
        raw=body+str(digest).encode()+b"\n"
        self.assertEqual(len(c.snapshot_check(raw,self.h,ps,len(raw))),64)
        with self.assertRaises(RuntimeError):c.snapshot_check(raw.replace(b"-4400",b"-4401"),self.h,ps,len(raw))
    def test_denial_actual_role_key(self):
        h,s=self.h,self.c;st=s["state"]
        st["persistence_request_status"]="DENIED"
        st["d2_role_denied_receipt"]="|".join(("client_denied",self.op,s["player_id"],ids(11),ids(12),"2","0"))
        raw=(f"D2_ROLE_WRITE_DENIED observer=host pid={h['pid']} subject=remote connection={s['player_id']} "
             f"pawn_epoch=2 ready_epoch=0 world={ids(11)} session={ids(12)} run=unit nonce={h['nonce']} "
             f"commit={h['commit']} build={h['build_id']} mono_ms=10.0 operation_id={self.op}\n").encode()
        self.assertEqual(c.remote_denial(raw,h,s)["operation_id"],self.op)
        with self.assertRaises(RuntimeError):c.remote_denial(raw+raw,h,s)
        st["d2_role_denied_receipt"]="old"
        with self.assertRaises(RuntimeError):c.remote_denial(raw,h,s)
    def test_real_pair_contract_rejects_mismatches(self):
        from b2_bridge import PAWN,GI
        states={"host":self.h,"client":self.c}
        ps={}
        for role,s in states.items():
            s.update(phase="gameplay",possessed=True,input_enabled=True)
            st=s["state"]
            st.update(physical_probe=True,imc_active=True,legacy_actor_count=0,pawn_class=PAWN,
                      game_instance=GI,panel_open=False,fixture_ready=True,persistence_enabled=True,
                      authority=(role=="host"))
            ps[role]=(st["profile_id"],st["persistent_player_id"])
        for role,other in (("host","client"),("client","host")):
            z=states[other]
            states[role]["state"]["peers"]=[dict(player_id=z["player_id"],pawn_epoch=z["pawn_epoch"],
                                                 profile_id=ps[other][0],persistent_player_id=ps[other][1])]
        self.assertEqual(c.fixture_pair(states,ps,ids(11),ids(12)),states)
        for key,value in (("authority",True),("legacy_actor_count",1),("persistence_enabled",False),
                          ("persistent_player_id",ids(99))):
            a=copy.deepcopy(states);a["client"]["state"][key]=value
            with self.assertRaises(RuntimeError):c.fixture_pair(a,ps,ids(11),ids(12))
        a=copy.deepcopy(states);a["host"]["state"]["peers"][0]["pawn_epoch"]=3
        with self.assertRaises(RuntimeError):c.fixture_pair(a,ps,ids(11),ids(12))
    def test_typed_v2_report_only(self):
        self.assertEqual(c.report(self.h,"host_save",self.op,["savegames","snapshot"])["version"],2)
        with self.assertRaises(RuntimeError):c.report(self.h,"client_denied",self.op,["savegames","snapshot"])
        with self.assertRaises(RuntimeError):c.report(self.c,"client_denied",self.op,["savegames","snapshot"])

if __name__=="__main__":unittest.main()
