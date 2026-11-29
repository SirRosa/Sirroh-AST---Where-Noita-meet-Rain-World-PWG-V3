"""E2-only targeted SP restore of the accepted B2b SP-P02 snapshot.
No generic broker extension, arbitrary import path, native or production change.
Uses unchanged B2 guards, writer observations, physical panel workflow and job.
"""
import argparse, hashlib, json, os, re, sys, time, uuid
from pathlib import Path
SOURCE="20261129-GP010B2b-SP-P02"
DEST="20261130-GP010E2-SP-P01"
CANDIDATE="463bb7e7f622392f0c9e5766e6c8c577e1f9f880"
DLL="8037b4305a012f7e5d8472e730176f41d1f2ed87a4ac1b1bfc442e47f377053d"
SNAP="d975493d235612e285b4f2c522ae6083e8863046007b99065d31a755922157e4"
INDEX="d79fefbbd448849acc6bbaa3b796d2ba9a77336d7a85365b748a21edce3f76f3"
RESULT="6f65a4a6c52b7b5a9ae9898ebf48abfb83d5d796a8b6b023a58969fddc1bc02a"
SAVE="d2535fbdaed138e50746afcb8e5a95f43d08b600398c8e7c9342ff2adb2a0683"
CFG="f2f6a0e4abdc99441f4e7e7175b6427963bb10b8230ac27afc9022e7b6d2bc6c"
APPROVAL="00dda5598ada088c1c76b0f44562ad93378185fa221c54e4f44982845d3a4866"
def require(v,m):
    if not v:raise RuntimeError(m)
def sha(b):return hashlib.sha256(b).hexdigest()
def digest(p):return sha(p.read_bytes())
def load(p):return json.loads(p.read_text(encoding="utf-8-sig"))
def hexid(v):return isinstance(v,str) and re.fullmatch(r"[a-f0-9]{32}",v) is not None
def safe(p,root):
    require(p.is_relative_to(root),"unexpected path")
    for x in (p,*p.parents):
        if x.exists():require(not x.is_symlink() and not getattr(x.lstat(),"st_file_attributes",0)&1024,"reparse")
    return p
def source_bundle(project):
    root=project/"Saved/ChatGPT/PWGv3/GP-010"/SOURCE
    b=safe(root/"GP-010-B",project);e=safe(root/"GP-010-E",project)
    for f,h in [(b/"index.json",INDEX),(b/"result.json",RESULT),(b/"tests/P02-save/result.json",SAVE),(e/"conductor-live-config.json",CFG),(e/"conductor-live-approval.json",APPROVAL)]:
        require(digest(safe(f,root))==h,"source proof hash mismatch")
    index=load(b/"index.json")
    require(len(index)==144,"source index count")
    for v in index:
        f=safe(b/v["path"],b);require(f.is_file() and f.stat().st_size==v["bytes"] and digest(f)==v["sha256"],"source index mismatch")
    t=load(b/"result.json");require(t["status"]=="COMPLETE" and t["integrity"]=="PASS" and not t["owned_remaining"] and not t["cleanup_errors"] and t["exits"]==[x for x in t["exits"] if x["role"]=="standalone" and x["attempt"]==1 and x["pid"]==4712 and x["exit"]==0] and len(t["exits"])==1,"source not cleanly closed")
    c=load(e/"conductor-live-config.json")
    require(c["build"]["commit"]==CANDIDATE and c["build"]["id"]==DLL and c["profile"]=="persistence" and c["mode"]=="sp" and c["seed"]==1000 and c["scenario"]=="GP010A_Control","source build/profile")
    r=load(b/"tests/P02-save/result.json");require(r["status"]=="PASS","source save not PASS")
    a=r["actual_state"]["after"];s=a["state"];require(a["pid"]==4712 and a["seed"]==1000 and a["scenario"]=="GP010A_Control" and s["persistence_enabled"],"source state")
    world,session=s["world_id"],s["session_id"]
    principal=(s["profile_id"],s["persistent_player_id"])
    require(all(hexid(x) for x in (world,session,*principal)) and len({world,session,*principal})==4,"source IDs")
    snapshot=safe(b/"roles/standalone/1/Saved/PWGv3Persistence/v1"/world/"snapshot-1.pwg",b)
    data=snapshot.read_bytes();require(len(data)==206 and sha(data)==SNAP,"source snapshot bytes")
    lines=data.decode("ascii").splitlines()
    require(len(lines)==10 and lines[:6]==["PWG3TEST","1",world,session,"1000","GP010A_Control"] and lines[7]=="1","source grammar")
    player=lines[8].split();require(len(player)==5 and tuple(player[:2])==principal,"source principal record")
    x,z,marker=map(int,player[2:]);pos=s["position_cm"]
    require(abs(x/10-pos["x"])<=.11 and abs(z/10-pos["z"])<=.11 and pos["y"]==0 and marker==s["persistence_marker"],"source position/marker")
    transfer={"source_run":SOURCE,"source_pid":4712,"source_closed":True,"source_index_sha256":INDEX,"source_result_sha256":RESULT,"source_save_sha256":SAVE,"snapshot_sha256":SNAP,"snapshot_bytes":len(data),"source_snapshot":str(snapshot.relative_to(project)),"world_id":world,"source_session":session,"principal":list(principal),"expected_cm":{"x":x/10,"y":0,"z":z/10},"marker":marker,"destination_run":DEST,"destination_role":"standalone","destination_attempt":1,"candidate":CANDIDATE,"dll":DLL,"scope":"E2 delegated targeted import before grants only"}
    return transfer,data,c
def variants(data,session):
    require(hexid(session) and data.startswith(b"PWG3TEST\n1\n"),"unexpected source header")
    wrong_session=("0" if session[0]!="0" else "1")+session[1:]
    bad_version=data.replace(b"PWG3TEST\n1\n",b"PWG3TEST\n2\n",1)
    wrong_sha=("0" if sha(data)[0]!="0" else "1")+sha(data)[1:]
    return [("wrong_hash",data,wrong_sha,session,"DENIED"),("wrong_session",data,sha(data),wrong_session,"DENIED"),("wrong_version",bad_version,sha(bad_version),session,"BAD_VERSION"),("valid",data,sha(data),session,"PASS")]
def selftest(project):
    transfer,data,c=source_bundle(project);v=variants(data,transfer["source_session"])
    require([x[4] for x in v]==["DENIED","DENIED","BAD_VERSION","PASS"],"variant expected status")
    require(v[0][2]!=sha(data) and v[1][3]!=transfer["source_session"] and v[2][1]!=data and v[2][2]==sha(v[2][1]) and v[3][1:4]==(data,sha(data),transfer["source_session"]),"variant fields")
    try:variants(b"not valid",transfer["source_session"])
    except RuntimeError:pass
    else:raise RuntimeError("invalid input accepted")
    print("SOURCE_144_REHASH_PASS VARIANTS_4_PASS INVALID_HEADER_REJECTED",flush=True)
def main():
    p=argparse.ArgumentParser()
    p.add_argument("--project",type=Path,required=True);p.add_argument("--engine",type=Path)
    p.add_argument("--stage",type=Path);p.add_argument("--config",type=Path)
    p.add_argument("--selftest",action="store_true")
    a=p.parse_args()
    if a.selftest:selftest(a.project);return 0
    require(os.name=="nt" and a.stage and a.config and a.engine,"required live settings")
    sys.path.insert(0,str(a.stage))
    from b2_runtime import B2Run
    from core import child, write_json
    from harness import unique_json
    from b2_bridge import scoped, SCENARIOS
    from win import Windows
    class RestoreRun(B2Run):
        def proof(self):
            proof=super().proof()
            require(self.c["run_id"]==DEST and self.c["mode"]=="sp" and self.c["profile"]=="persistence" and self.c["display_profile"]=="observable" and self.c["port"]==17798 and self.c["build"]["commit"]==CANDIDATE and self.c["build"]["id"]==DLL,"restore exact destination scope")
            transfer=proof.get("e2_restore");require(isinstance(transfer,dict) and set(transfer)=={"manifest","sha256","adapter_sha256"},"restore proof missing")
            file=child(self.project/transfer["manifest"],self.root.parent/"GP-010-E")
            require(digest(file)==transfer["sha256"] and digest(Path(__file__))==transfer["adapter_sha256"],"restore proof/adapter hash")
            self.transfer_file=file
            return proof
        def preflight(self):
            super().preflight()
            self.transfer,self.data,source_config=source_bundle(self.project)
            require(self.transfer==load(self.transfer_file) and source_config["build"]==self.c["build"],"transfer revalidation")
            require(not self.backend.busy(),"source or foreign UE active")
        def import_case(self,label,data,checksum,session,expected):
            require(set(self.children)=={"standalone"} and not self.principals and self.world==self.transfer["world_id"],"import must precede grants")
            x=self.children["standalone"];p=x["process"];folder=x["root"]/"d2-private"
            self.guard();x["broker_seq"]+=1;n=x["broker_seq"]
            target=child(folder/"request.json",folder);reply=child(folder/("reply-%d.json"%n),folder)
            require(not target.exists() and not reply.exists(),"broker occupied or replay")
            req={"version":1,"pid":p.pid,"run_id":self.c["run_id"],"nonce":x["nonce"],"seq":n,"op":"import","bytes_hex":data.hex(),"sha256":checksum,"source_session":session}
            before=self.store_hashes()
            require(not before,"destination contains a committed snapshot before import")
            write_json(target,req)
            end=time.monotonic()+40
            while time.monotonic()<end:
                self.guard();v=self.read_record(reply)
                if v is not None:
                    require(v.get("pid")==p.pid and v.get("seq")==n and v.get("op")=="import","import reply identity")
                    actual=v.get("status")
                    self.event("e2_import_reply",case=label,seq=n,status=actual,expected=expected)
                    require(actual==expected,"native import "+label+" unexpected "+str(actual))
                    after=self.store_hashes()
                    if expected!="PASS":require(after==before,"denied import changed storage")
                    else:
                        snapshot=child(x["root"]/"Saved/PWGv3Persistence/v1"/self.world/"snapshot-1.pwg",x["root"])
                        require(snapshot.read_bytes()==self.data and v.get("bytes")==len(self.data),"import bytes mismatch")
                    return
                time.sleep(.1)
            raise RuntimeError("import timeout; never replay consumed request")
        def bootstrap(self):
            role="standalone"
            require(set(self.children)=={role} and not self.principals,"fresh standalone only")
            self.world=self.transfer["world_id"]
            v=self.broker("init",world_id=self.world)
            require(v.get("world_id")==self.world and hexid(v.get("session_id")) and v["session_id"]!=self.transfer["source_session"],"new session identity")
            self.session=v["session_id"]
            for case in variants(self.data,self.transfer["source_session"]):self.import_case(*case)
            self.bind(role,tuple(self.transfer["principal"]))
            path=self.root/"bootstrap";path.mkdir()
            s=self.toggle(role,True,path,"open",bootstrap=True)
            for i in range(100):
                delta=self.c["seed"]-s["state"]["panel"]["seed"]
                if delta==0:break
                key=("SeedPlusBig" if delta>=1000 else "SeedMinusBig" if delta<=-1000 else "SeedPlus" if delta>0 else "SeedMinus")
                s=self.panel_click(role,key,path,"seed-%03d"%i,bootstrap=True)
            else:raise RuntimeError("initial seed requires too many physical clicks")
            if s["state"]["panel"]["scenario"]!=self.c["scenario"]:
                s=self.panel_click(role,"Scenario",path,"scenario",bootstrap=True)
            require((s["state"]["panel"]["seed"],s["state"]["panel"]["scenario"])==(self.c["seed"],self.c["scenario"]),"bootstrap draft differs")
            self.panel_click(role,"Reset",path,"initial-reset",bootstrap=True)
            self.toggle(role,False,path,"close",bootstrap=True)
    return RestoreRun(load(a.config),a.project,a.engine).execute()
if __name__=="__main__":sys.exit(main())
