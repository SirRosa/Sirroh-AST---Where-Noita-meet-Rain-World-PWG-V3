"""B2a runtime specialization of the B1 supervisor (not a replacement).
All live operations require conductor-issued proof and exclusive slot.
Native C2/D2/F3 bridge is authoritative; E owns measurement implementation.
"""
import json, os, re, secrets, subprocess, time, uuid
from pathlib import Path
from datetime import datetime, timezone
from core import (VERSION, ROLES, Input, require, clean_path, child, role_root, digest,
                  write_json, utc, token, argv, validate_isolation_proof, evaluate, verdict,
                  lifecycle_metrics)
from harness import Run, load, unique_json
from b2_bridge import (MAP, PAWN, GI, SCENARIOS, PANEL_POINTS, retry_read, identity,
                       state_record, scoped, full_pair, canvas_point, click_outcome,
                       validate_runtime_config, proof_extension, probe_records, broker_request,
                       measurement_settings, measurement_ack, store_transition, new_lifecycle_pair, render_profile)

import cp19_role_evidence as cp19

UI="Source/Sirroh_Reimagineg_v3/Private/UI/SirrohUISubsystem.cpp"
# DEC-015 approved shared source as independently verified by conductor/F3.
UI_BLOB="fc365214b0a5498607014c12068c0a3553d724b3"

def initial_fixture_evidence(before,after,role,c,scene,rows,prior,bootstrap):
    """First native fixture commit has no reset interval (F service bReset=False).
    This is not a reset timing waiver for an existing fixture."""
    require(bootstrap is True and c["profile"]=="persistence" and
            role==("standalone" if c["mode"]=="sp" else "host"),"initial fixture scope")
    require(scoped(before,"panel") and before["state"].get("fixture_ready") is False
            and before["ready_epoch"]==0 and before["seed"] is None,"not an uninitialized fixture")
    require(scoped(after) and after["state"].get("fixture_ready") is True
            and after["ready_epoch"]==0 and (after["seed"],after["scenario"])==scene
            and after["pawn_epoch"]>before["pawn_epoch"] and after["player_id"]==before["player_id"],
            "initial fixture transition mismatch")
    require(all(before["state"].get(k) and before["state"][k]==after["state"].get(k)
                for k in ("profile_id","persistent_player_id","world_id","session_id"))
            and after["state"].get("persistence_enabled") is True,"initial fixture identity mismatch")
    require(not any(x["operation_id"] not in prior and x.get("operation")=="reset" for x in rows),
            "unexpected native reset interval during first fixture")
    return {"status":"PASS_SCOPED","operation":"initial_fixture","reset_interval":"NOT_APPLICABLE",
            "reason":"native first fixture commit does not emit reset_request/input_ready lifecycle pair",
            "before":before,"after":after,"observed_lifecycle_rows":rows}

class B2Run(Run):
    def __init__(self,c,project,engine):
        validate_runtime_config(c)
        self.scene=(c["seed"],c["scenario"]);self.epoch=0
        self.principals={};self.world=None;self.session=None
        self.work=None;self.pending_reset=None
        self.cp19_mode=c.get("cp19_bootstrap")==cp19.MODE
        self.cp19_anchor=None;self.cp19_save_attempted=False
        super().__init__(c,project,engine)

    def proof(self):
        a=self.c["isolation_approval"]
        p=child(self.project/a["evidence"],self.project/"Saved/ChatGPT/PWGv3")
        require(p.is_file() and digest(p)==a["sha256"],"approval file hash mismatch")
        v=load(p)
        validate_isolation_proof(v,self.c);proof_extension(v,self.c)
        return v

    def check_preprobe(self,role,attempt):
        key=role+":"+str(attempt)
        require(key in self.c["preprobes"],"no reviewed preprobe for role attempt")
        spec=self.c["preprobes"][key];root=role_root(self.root,role,attempt)
        ev=child(self.project/spec["directory"],self.root.parent)
        require(not ev.is_relative_to(self.root),"probe evidence must be outside B supervisor root")
        verified=child(ev/"verified.json",ev);result=child(ev/"probe-result-private.json",ev)
        sample=child(ev/"probe-synthetic.sav",ev)
        require(digest(verified)==spec["verified_sha256"] and digest(result)==spec["result_sha256"],
                "reviewed preprobe evidence changed")
        v=load(verified);q=load(result)
        require(sample.stat().st_size==v["size"],"probe size")
        probe_records(v,q,root,self.c,role,attempt,digest(sample))
        require({p.name for p in root.iterdir()}=={"Saved"},"role has non-probe root artifacts")
        # No reparse anywhere in approved fresh role tree.
        for p in root.rglob("*"):child(p,root)
        return root

    def prepare_root(self):
        # E may preprobe planned role attempts before the supervisor starts.
        # This is not adoption of a prior run or live PID. Accept ONLY exact
        # reviewed unused role roots; all supervisor/control files must be absent.
        self.proof()
        if self.cp19_mode:
            require(os.name=="nt" and self.project==clean_path(self.c["cp19_scratch_root"]) and
                    self.project==child(self.project,Path("D:/PWGT")),
                    "CP19 requires own exact D:/PWGT scratch project")
        require(self.root.is_dir() and {p.name for p in self.root.iterdir()}=={"roles"},
                "B2 root must contain only approved preprobed roles")
        roles=child(self.root/"roles",self.root)
        actual=set()
        for role in roles.iterdir():
            child(role,roles);require(role.is_dir() and role.name in ROLES,"unexpected preprobed role")
            for attempt in role.iterdir():
                child(attempt,role)
                require(attempt.is_dir() and re.fullmatch(r"[1-9][0-9]?",attempt.name),"unexpected attempt")
                actual.add(role.name+":"+attempt.name)
        require(actual==set(self.c["preprobes"]),"preprobed attempt set differs from approved set")
        for key in sorted(actual):
            role,n=key.split(":");self.check_preprobe(role,int(n))
        # Exclusively reserve run now; any interruption leaves a non-reusable root.
        unique_json(self.root/"supervisor-reservation.json",{"utc":utc(),"run_id":self.c["run_id"],
                    "commit":self.c["build"]["commit"],"pid":os.getpid()})

    def verify_build(self):
        super().verify_build()
        self.proof()
        ui=child(self.project/UI,self.project).read_bytes()
        import hashlib
        blob=hashlib.sha1(("blob %d\0"%len(ui)).encode("ascii")+ui).hexdigest()
        require(blob==UI_BLOB and UI in self.c["build"]["files"],"DEC-015 source not pinned")
        for key in self.c["preprobes"]:
            role,n=key.split(":");self.check_preprobe(role,int(n))

    def preflight(self):
        super().preflight()
        self.work=self.backend.work_area()
        l,t,r,b=self.work
        require(r-l>=1000 and b-t>=600,"unsupported monitor work area")
        if self.c["display_profile"]=="benchmark":
            w,h=self.c["benchmark_resolution"]
            require(w+32<=(r-l)//(2 if self.c["mode"]=="mp" else 1) and h+64<=b-t,
                    "benchmark resolution cannot fit approved non-overlapping layout")

    def read_record(self,path):
        return retry_read(path,self.backend.shared_bytes)

    def read_rows(self,path):
        raw=retry_read(path,self.backend.shared_bytes,json_value=False)
        if raw is None:
            require(not Path(path).exists(),"existing JSONL unreadable after retries")
            return []
        return [json.loads(x) for x in raw.splitlines(keepends=True) if x.strip() and x.endswith(b"\n")]

    def read_state(self,role):
        x=self.children[role];v=self.read_record(x["root"]/"bridge/state.json")
        if v is None:return None
        s=state_record(v,self.c,role,x["process"].pid,x["nonce"],x.get("last_state"))
        if s is not None:x["last_state"]=s
        return s

    def wait_state(self,role,predicate,timeout=30,after=-1):
        end=time.monotonic()+timeout
        while time.monotonic()<end:
            self.guard()
            s=self.read_state(role)
            if s and s["seq"]>after and predicate(s):return s
            time.sleep(.075)
        raise RuntimeError("fresh state timeout: "+role)

    def notice_launch(self,role):
        side={"standalone":"okno gry","host":"lewe okno hosta","client":"prawe okno klienta"}[role]
        # Finish any due full scan before requesting the desktop.
        self.guard()
        self.backend.voice("Zadanie B dwa. Teraz uruchamiam "+side+". Puść klawiaturę i mysz.")
        self.event("desktop_notice",role=role,voice_completed=True)
        end=time.monotonic()+25
        time.sleep(1.5)
        last_idle=None
        while time.monotonic()<end:
            self.guard()
            if time.monotonic()>=end:
                self.event("desktop_idle_timeout",role=role,last_idle_ms=last_idle,guard_overran=True)
                raise RuntimeError("desktop readiness deadline expired during integrity check; no launch")
            last_idle=self.backend.idle_ms()
            if last_idle>=1800:
                for k in self.c["bindings"]+["SHIFT","CTRL","ALT"]:
                    self.backend.pre_down(k)
                self.event("desktop_idle_confirmed",role=role,idle_ms=last_idle)
                return
            time.sleep(.2)
        self.event("desktop_idle_timeout",role=role,last_idle_ms=last_idle,guard_overran=False)
        raise RuntimeError("desktop idle threshold not confirmed; no launch")

    def role_args(self,role,root,nonce):
        args=argv(self.c,self.exe,self.uproject,root,role,nonce)
        l,t,r,b=self.work
        width=(r-l)//2 if self.c["mode"]=="mp" else r-l
        x=l+(width if role=="client" else 0)
        if self.c["display_profile"]=="benchmark":w,h=self.c["benchmark_resolution"]
        else:w,h=width-24,b-t-64
        args=[a for a in args if not a.startswith(("-ResX=","-ResY="))]
        args += ["-ResX="+str(w),"-ResY="+str(h),"-WinX="+str(x+8),"-WinY="+str(t+8),
                 "-d3d12","-nosound","-abslog="+str(root/"UE.log"),"-PWGv3D2WriterPilot"]
        # The F3 read-only sweep is diagnostic overhead, not a benchmark setting.
        if self.c["display_profile"]=="observable":args+=["-PWGv3F2CollisionProbe"]
        if self.c["profile"]=="persistence" and role in ("standalone","host"):
            args+=["-PWGv3Persistence","-PWGv3D2Pilot"]
        if self.cp19_mode:
            args+=list(cp19.J3_FLAGS)
            if role=="client":args+=["-PWGv3D2DenyPilot","-PWGv3CombatRigSlicedStartup"]
        return args

    def eligible(self,role):
        x=self.children[role];p=x["process"];hs=self.backend.windows(p.pid)
        if len(hs)!=1:return None
        try:info=self.backend.window_info(hs[0],p.pid)
        except RuntimeError:return None
        if info["minimized"] or info["cloaked"]:return None
        a,b,w,h=info["rect"];l,t,r,z=self.work
        if w<300 or h<250 or not (a+w>l and a<r and b+h>t and b<z):return None
        return info

    def stable_window(self,role):
        end=time.monotonic()+180;h=None;start=last_good=0;seq=-1;progress=0
        while time.monotonic()<end:
            self.guard();info=self.eligible(role);s=self.read_state(role);now=time.monotonic()
            if not info or (s is not None and not scoped(s)):
                h=None;progress=0
            elif s is None:
                if h and now-last_good>3:h=None;progress=0
            else:
                if h!=info["hwnd"]:h=info["hwnd"];start=now;seq=-1;progress=0
                if s["seq"]>seq:seq=s["seq"];progress+=1;last_good=now
                if now-start>=12 and progress>=6 and now-last_good<=1:
                    self.event("window_eligible",role=role,progress=progress,**info)
                    return h
            time.sleep(.25)
        raise RuntimeError("stable progressing game HWND not observed: "+role)

    def launch(self,role):
        require(role in ROLES and role not in self.children,"role already active")
        self.guard(full=True)
        if role=="client":self.backend.loopback(self.children["host"]["process"].pid,self.c["port"])
        else:require(not self.backend.busy(),"local UE/build slot occupied")
        attempt=self.attempts.get(role,0)+1;root=self.check_preprobe(role,attempt)
        self.attempts[role]=attempt
        # Reserve exactly this fresh attempt, then create bridge/private DACL.
        unique_json(root/"attempt-reservation.json",{"utc":utc(),"role":role,"attempt":attempt})
        (root/"bridge").mkdir();self.backend.private_acl(root/"d2-private")
        nonce=secrets.token_hex(16);args=self.role_args(role,root,nonce)
        unique_json(root/"launch.json",args)
        self.notice_launch(role)
        t=time.monotonic()
        with (root/"stdout.log").open("xb") as log:
            p=subprocess.Popen(args,cwd=str(self.project),stdout=log,stderr=subprocess.STDOUT)
        x={"process":p,"root":root,"nonce":nonce,"attempt":attempt,"hwnd":None,"start":t,"broker_seq":0,
           "last_state":None,"state_seq":-1,"writer":None,"paths":None,"full":None}
        self.children[role]=x;self.job.add(p)
        self.event("launch",role=role,pid=p.pid,attempt=attempt,argv=args)
        x["initial"]=self.wait_state(role,scoped,self.c["ready_timeout_s"])
        # C-scoped possession is not full readiness; persistent broker init/reset follows.
        x["hwnd"]=self.stable_window(role)
        if role=="host":unique_json(root/"loopback.json",self.backend.loopback(p.pid,self.c["port"]))
        self.heartbeat(True)
        return x

    def focus(self,role,phase=None):
        x=self.children[role];h=x["hwnd"];p=x["process"]
        end=time.monotonic()+self.c.get("manual_focus_timeout_s",90);asked=False
        last_seq=-1;progress=0
        while time.monotonic()<end:
            self.guard()
            require(p.poll() is None and self.backend.owner(h)==p.pid and self.backend.windows(p.pid)==[h],
                    "lost owned window")
            info=self.eligible(role);s=self.read_state(role)
            current=bool(info and info["hwnd"]==h and s and
                         (scoped(s,phase) if phase else (scoped(s) or scoped(s,"panel"))))
            if current:
                if s["seq"]>last_seq:last_seq=s["seq"];progress+=1
                if progress>=2 and self.backend.rendered(h,p.pid):
                    if self.backend.foreground()==h and self.backend.idle_ms()>=1500:
                        self.event("foreground_observation",role=role,pid=p.pid,hwnd=h,
                                   activation_source="manual_or_external_observed" if asked else "already_foreground_unattributed",
                                   rendered=True,hung_advisory=info["hung_advisory"],dpi=info["dpi"],rect=info["rect"])
                        return
                    if not asked and self.backend.foreground()!=h:
                        side={"standalone":"okno gry","host":"lewe okno hosta","client":"prawe okno klienta"}[role]
                        self.event("focus_request",role=role,pid=p.pid,hwnd=h,rendered=True)
                        self.backend.voice("Zadanie B dwa. Kliknij proszę "+side+" i puść mysz oraz klawiaturę.")
                        asked=True
            else:progress=0;last_seq=-1
            time.sleep(.2)
        raise RuntimeError("manual focus/render/idle not confirmed: "+role)

    def layout(self):
        l,t,r,b=self.work;mid=l+(r-l)//2
        if self.c["mode"]=="sp" and self.c["display_profile"]=="observable":
            self.focus("standalone","gameplay")
            x=self.children["standalone"];self.backend.maximize(x["hwnd"],x["process"].pid)
        else:
            for role,x in self.children.items():
                a,z=(l,r) if role=="standalone" else ((l,mid) if role=="host" else (mid,r))
                self.backend.place(x["hwnd"],x["process"].pid,(a+8,t+8,z-a-16,b-t-16),
                                   resize=self.c["display_profile"]=="observable")
        time.sleep(.5)
        for role,x in self.children.items():
            i=self.backend.window_info(x["hwnd"],x["process"].pid);a,c,w,h=i["rect"]
            left,right=(l,r) if role=="standalone" else ((l,mid) if role=="host" else (mid,r))
            require(not i["minimized"] and not i["cloaked"] and left<=a<a+w<=right and t<=c<c+h<=b,
                    "owned window outside expected work-area region")
            if self.c["display_profile"]=="benchmark":
                require([w,h]==self.c["benchmark_resolution"] and not i["maximized"],"actual benchmark client size mismatch")
            elif role=="standalone":require(i["maximized"],"observable SP not maximized")
            else:require(not i["maximized"],"MP window maximized")
            self.event("layout",role=role,display_profile=self.c["display_profile"],**i)
        for role,x in self.children.items():
            end=time.monotonic()+15
            while time.monotonic()<end:
                self.guard()
                if self.backend.rendered(x["hwnd"],x["process"].pid):break
                time.sleep(.25)
            else:raise RuntimeError("actual rendered layout not observed: "+role)

    def broker(self,op,**fields):
        role="standalone" if self.c["mode"]=="sp" else "host"
        x=self.children[role];p=x["process"];folder=x["root"]/"d2-private"
        self.guard();x["broker_seq"]+=1;n=x["broker_seq"]
        req=broker_request(role,op,p.pid,self.c["run_id"],x["nonce"],n,fields)
        target=child(folder/"request.json",folder);reply=child(folder/("reply-%d.json"%n),folder)
        require(not target.exists() and not reply.exists(),"broker occupied or replay")
        write_json(target,req)
        # Native current reply schema contains PID/seq/op, not echoed secret/nonce.
        # Private DACL, exact fresh attempt, nonce-bound request, one-time seq and live process bind it.
        end=time.monotonic()+40
        while time.monotonic()<end:
            self.guard();v=self.read_record(reply)
            if v is not None:
                require(v.get("pid")==p.pid and v.get("seq")==n and v.get("op")==op,"broker reply identity")
                self.event("broker_reply",role=role,op=op,seq=n,status=v.get("status"))
                require(v.get("status")=="PASS","actual broker "+str(v.get("status")))
                return v
            time.sleep(.1)
        raise RuntimeError("broker timeout; never replay consumed request: "+op)

    def bind(self,role,principal=None):
        authority="standalone" if self.c["mode"]=="sp" else "host"
        s=self.wait_state(role,scoped);conn=s["player_id"]
        # Independently observe server peer corresponding to this actual local connection.
        self.wait_state(authority,lambda z:scoped(z) and any(p["player_id"]==conn for p in z["state"].get("peers",[])))
        profile,player=principal or (uuid.uuid4().hex,uuid.uuid4().hex)
        grant=secrets.token_hex(32)
        self.broker("issue",connection_id=conn.lower(),token=grant,profile_id=profile,persistent_player_id=player)
        self.broker("redeem",connection_id=conn.lower(),token=grant)
        s=self.wait_state(role,lambda z:scoped(z) and z["state"].get("profile_id")==profile and
                          z["state"].get("persistent_player_id")==player)
        self.principals[role]=(profile,player)
        self.event("synthetic_principal_bound",role=role,connection=conn,pawn_epoch=s["pawn_epoch"])

    def writer_paths(self,role,s):
        x=self.children[role];root=x["root"];save=child(root/"Saved/SaveGames",root)
        require(save.is_dir() and not list(save.rglob("*.sav")),"legacy slot detected")
        store=child(root/"Saved/PWGv3Persistence",root);paths=[save]
        if role=="client" or self.c["profile"]=="ephemeral":
            require(not store.exists(),"unauthorized persistence namespace")
        elif store.exists():
            world=s["state"]["world_id"]
            require(re.fullmatch(r"[a-f0-9]{32}",world),"actual D2 world ID")
            d=child(store/"v1"/world,store)
            require(d.is_dir(),"wrong persistent world directory")
            files=[]
            for f in d.iterdir():
                child(f,d);m=re.fullmatch(r"snapshot-([0-9]+)\.pwg",f.name)
                require(f.is_file() and m and 1<=int(m[1])<=9999 and f.stat().st_size>0,
                        "unexpected/pending persistent file")
                files.append((int(m[1]),f))
            # Native writer observation allows SaveGames plus one actual committed snapshot.
            if files:paths.append(max(files,key=lambda pair:pair[0])[1])
            require(all(p.is_file() and p.parent==d for p in store.rglob("*") if not p.is_dir()),
                    "foreign persistent world content")
        return paths

    def native_probe_log(self,role):
        x=self.children[role];root=x["root"];logpath=child(root/"UE.log",root)
        end=time.monotonic()+20
        while time.monotonic()<end:
            self.guard()
            raw=retry_read(logpath,self.backend.shared_bytes,json_value=False)
            if raw:
                text=raw.decode("utf-8",errors="replace")
                matches=re.findall(r"PWGv3_PHYSICAL_PROBE ok=(\d+) bytes=(\d+) file=([^\r\n]+)",text)
                if "PWGv3_LEGACY_PROFILE_CALLBACK_SUPPRESSED opt_in=1" in text and matches:
                    save=child(root/"Saved/SaveGames",root)
                    require(all(ok=="1" and int(n)>0 and clean_path(f.strip()).parent==save
                                and not Path(f.strip()).exists() for ok,n,f in matches),"actual native physical probe mismatch")
                    return matches
            time.sleep(.25)
        raise RuntimeError("missing actual native probe/DEC-015 log: "+role)

    def verify_full(self,role,s=None):
        x=self.children[role];s=s or self.read_state(role)
        require(s is not None and x["writer"] is not None and x["paths"] is not None,"no current writer/full-ready observation")
        full=self.read_record(x["root"]/"bridge/input-ready.json")
        require(full is not None,"full-ready unavailable")
        # If publication raced ahead of state, take a fresh state again.
        if type(full.get("seq")) is int and full["seq"]>s["seq"]:s=self.read_state(role)
        require(s is not None,"full-ready state unavailable")
        full_pair(full,s,self.c,role,x["process"].pid,x["root"],x["nonce"],self.scene,self.epoch,x["paths"],x["writer"])
        require(full["seq"]>=x["writer"]["min_seq"],"old full-ready publication")
        require(clean_path(full["actual_log"])==clean_path(x["root"]/"UE.log"),"native log path mismatch")
        if self.c["profile"]=="persistence":
            require(self.principals.get(role)==(s["state"].get("profile_id"),s["state"].get("persistent_player_id")),
                    "persistent identity changed")
        return s

    def cp19_pair(self,host_phase="gameplay"):
        def current(z,phase):
            return scoped(z,phase) and z["state"].get("fixture_ready") is True and \
                (z["seed"],z["scenario"],z["ready_epoch"])==(847,"GP010A_Control",0)
        a=self.wait_state("host",lambda z:current(z,host_phase))
        b=self.wait_state("client",lambda z:current(z,"gameplay"))
        # Wait only for replication of the already-bound peer; no mutation/retry.
        a=self.wait_state("host",lambda z:current(z,host_phase) and any(
            x.get("player_id")==b["player_id"] and x.get("pawn_epoch")==b["pawn_epoch"]
            for x in z["state"].get("peers",[])),10)
        b=self.wait_state("client",lambda z:current(z,"gameplay") and any(
            x.get("player_id")==a["player_id"] and x.get("pawn_epoch")==a["pawn_epoch"]
            for x in z["state"].get("peers",[])),10)
        return cp19.fixture_pair({"host":a,"client":b},self.principals,self.world,self.session,host_phase)

    def cp19_before_reset(self):
        require(self.cp19_mode and self.cp19_anchor is None,"CP19 bootstrap already started")
        self.guard(full=True)
        for role,phase in (("host","panel"),("client","gameplay")):
            s=self.wait_state(role,lambda z:scoped(z,phase))
            require(s["state"].get("fixture_ready") is False and s["ready_epoch"]==0 and
                    (s["state"].get("profile_id"),s["state"].get("persistent_player_id"))==self.principals[role] and
                    not s["state"].get("persistence_request_status") and
                    not s["state"].get("d2_role_denied_receipt"),"CP19 not fresh bound initial fixture")
            self.native_probe_log(role)
            require(len(self.writer_paths(role,s))==1,"CP19 existing snapshot or client store")
            require(not (self.children[role]["root"]/"bridge/input-ready.json").exists(),
                    "CP19 premature full-ready")
        root=self.children["host"]["root"]
        log=self.backend.shared_bytes(child(root/"UE.log",root))
        require(b"D2_ROLE_WRITE_DENIED " not in log and not self.store_hashes(),"CP19 old denial/store")
        rows=self.authority_rows()
        require(not any(x.get("operation")=="save" for x in rows),"CP19 old save lifecycle")
        self.cp19_anchor=dict(start=time.monotonic(),log=log,prior={x["operation_id"] for x in rows})
 
    def cp19_publish_roles(self):
        # Independent supervisor: actual native files/logs and bilateral bridge,
        # not a native adapter call or a readiness receipt invented from flags.
        require(self.cp19_mode and self.cp19_anchor and self.cp19_save_attempted,"CP19 no initial save attempt")
        self.guard(full=True)
        probes={role:self.native_probe_log(role) for role in self.children}
        self.wait_state("client",lambda z:scoped(z) and z["state"].get("fixture_ready") is True and
                        z["state"].get("persistence_request_status")=="DENIED" and
                        bool(z["state"].get("d2_role_denied_receipt")),20)
        states=self.cp19_pair()
        host,client=states["host"],states["client"]
        a,z=cp19.host_pair(self.authority_rows(),self.cp19_anchor["prior"],host)
        paths={role:self.writer_paths(role,s) for role,s in states.items()}
        require(len(paths["host"])==2 and len(paths["client"])==1,"CP19 actual writer destinations")
        file=paths["host"][1];root=self.children["host"]["root"]
        expected=child(root/"Saved/PWGv3Persistence/v1"/self.world/"snapshot-1.pwg",root)
        require(file==expected and clean_path(z["role_evidence"]["physical_file"])==file,
                "CP19 first committed snapshot path mismatch")
        raw=self.backend.shared_bytes(file)
        sha=cp19.snapshot_check(raw,host,self.principals,z["bytes"])
        require(self.store_hashes()=={str(file.relative_to(root/"Saved/PWGv3Persistence")):sha},
                "CP19 unexpected host store files or changed snapshot")
        log=self.backend.shared_bytes(child(root/"UE.log",root));prefix=self.cp19_anchor["log"]
        require(log.startswith(prefix),"CP19 host log truncated/replaced")
        denial=cp19.remote_denial(log[len(prefix):],host,client)
        self.guard(full=True)
        latest=self.cp19_pair()
        for role in states:
            require(cp19.role_context(states[role],role)==cp19.role_context(latest[role],role),
                    "CP19 fixture changed during independent observation")
            require(self.writer_paths(role,latest[role])==paths[role],"CP19 writer scope changed")
        require(self.backend.shared_digest(file)==sha and time.monotonic()-self.cp19_anchor["start"]<=110,
                "CP19 stale initial lifecycle or changed physical file")
        reports={"host":cp19.report(latest["host"],"host_save",z["operation_id"],paths["host"]),
                 "client":cp19.report(latest["client"],"client_denied",denial["operation_id"],paths["client"])}
        # Do not publish either role unless both have passed the same independent guard.
        for role,x in self.children.items():
            dest=child(x["root"]/"d2-private/writer-observation.json",x["root"])
            require(x["writer"] is None and not dest.exists() and
                    not (x["root"]/"bridge/input-ready.json").exists(),"CP19 stale/replayed admission")
        unique_json(self.root/"cp19-initial-role-evidence.json",
                    {"scope":"known enforced writer destinations; sampled protected-file equality",
                     "host_lifecycle":[a,z],"client_denial":denial,"states":latest,
                     "snapshot_sha256":sha,"physical_probes":probes,
                     "protected_guard_completed":True,"dec015_blob":UI_BLOB,"reports":reports})
        for role,x in self.children.items():
            dest=child(x["root"]/"d2-private/writer-observation.json",x["root"])
            # Fresh private DACL and exclusive owned attempts are inherited from B2b.
            require(not dest.exists(),"CP19 unexpected observation")
            write_json(dest,reports[role])
            x["writer"]={**reports[role],"min_seq":latest[role]["seq"]+1}
            x["paths"]=paths[role]
        self.event("cp19_role_observations_published",epoch=self.epoch)

    def cp19_observe_full(self,role):
        x=self.children[role];root=x["root"];w=x["writer"]
        require(w and w.get("version")==2,"CP19 missing actual v2 witness; no v1 fallback")
        end=time.monotonic()+40
        while time.monotonic()<end:
            self.guard()
            full=self.read_record(root/"bridge/input-ready.json")
            if full is not None:
                identity(full,self.c,role,x["process"].pid,x["nonce"])
                require(full.get("ready_epoch")==w["ready_epoch"] and full.get("pawn_epoch")==w["pawn_epoch"],
                        "CP19 full-ready from another fixture")
                if full.get("seq",-1)>=w["min_seq"]:
                    require(not (root/"d2-private/writer-observation.json").exists(),"CP19 observation not consumed")
                    s=self.verify_full(role)
                    if "startup_ms" not in x:
                        x["startup_ms"]=(time.monotonic()-x["start"])*1000
                        unique_json(root/"cp19-native-full-ready.json",full)
                    x["full"]=full
                    return s
            time.sleep(.1)
        raise RuntimeError("CP19 native full-ready not observed; no replay")

    def observe_writers(self,role):
        if self.cp19_mode:return self.cp19_observe_full(role)
        x=self.children[role];root=x["root"]
        s=self.wait_state(role,lambda s:scoped(s) and s["state"].get("fixture_ready") is True and
                          s["state"].get("grounded") is True and (s["seed"],s["scenario"],s["ready_epoch"])==(*self.scene,self.epoch))
        require(s["state"].get("persistence_enabled") is (self.c["profile"]=="persistence"),"actual persistence mode mismatch")
        if self.c["profile"]=="persistence":
            require(self.principals.get(role)==(s["state"].get("profile_id"),s["state"].get("persistent_player_id")),
                    "persistent principal changed")
        self.guard(full=True)
        matches=self.native_probe_log(role);paths=self.writer_paths(role,s)
        # Refresh after the log/guard to ensure exact current epoch and connection.
        s=self.wait_state(role,lambda z:scoped(z) and z["state"].get("fixture_ready") is True and
                          (z["seed"],z["scenario"],z["ready_epoch"])==(*self.scene,self.epoch))
        previous=x["writer"]
        if previous and previous["connection_id"]==s["player_id"] and previous["pawn_epoch"]==s["pawn_epoch"] and \
                previous["ready_epoch"]==s["ready_epoch"] and paths==x["paths"]:
            # Panel close may republish full-ready for same valid writer epoch.
            end=time.monotonic()+4
            while time.monotonic()<end:
                self.guard()
                full=self.read_record(root/"bridge/input-ready.json")
                if full is not None:
                    identity(full,self.c,role,x["process"].pid,x["nonce"])
                    if full.get("ready_epoch")==self.epoch and full.get("pawn_epoch")==s["pawn_epoch"]:
                        return self.verify_full(role)
                time.sleep(.1)
        report={"version":1,"pid":x["process"].pid,"nonce":x["nonce"],"run_id":self.c["run_id"],
                "role":role,"commit":self.c["build"]["commit"],"build_id":self.c["build"]["id"],
                "connection_id":s["player_id"],"pawn_epoch":s["pawn_epoch"],"ready_epoch":s["ready_epoch"],
                "scope":"D2_known_writers_observed","legacy_writers_active":False,
                "writer_paths":[str(p) for p in paths]}
        evidence={"report":report,"physical_probes":matches,"dec015_blob":UI_BLOB,
                  "protected_saves_match":True,"observed_state_seq":s["seq"],
                  "paths":[{"path":str(p),"sha256":self.backend.shared_digest(p) if p.is_file() else None,
                            "bytes":p.stat().st_size if p.is_file() else None} for p in paths]}
        unique_json(root/("writer-observation-%d-%d-%d.json"%(self.epoch,s["pawn_epoch"],s["seq"])),evidence)
        dest=child(root/"d2-private/writer-observation.json",root)
        require(not dest.exists(),"unconsumed writer observation; no replay")
        write_json(dest,report)
        x["writer"]={**report,"min_seq":s["seq"]+1};x["paths"]=paths
        end=time.monotonic()+40
        while time.monotonic()<end:
            self.guard();full=self.read_record(root/"bridge/input-ready.json")
            if full is not None:
                identity(full,self.c,role,x["process"].pid,x["nonce"])
                require(full.get("ready_epoch",-1)<=self.epoch,"unexpected future full-ready epoch")
                if full.get("ready_epoch")==self.epoch and full.get("pawn_epoch")==s["pawn_epoch"] and full.get("seq",-1)>=x["writer"]["min_seq"]:
                    z=self.wait_state(role,lambda z:scoped(z),3,after=full["seq"]-1)
                    full_pair(full,z,self.c,role,x["process"].pid,root,x["nonce"],self.scene,self.epoch,paths,x["writer"])
                    require(clean_path(full["actual_log"])==clean_path(root/"UE.log"),"native log path mismatch")
                    unique_json(root/("full-ready-%d-%d-%d.json"%(self.epoch,z["pawn_epoch"],full["seq"])),full)
                    x["full"]=full
                    if "startup_ms" not in x:
                        x["startup_ms"]=(time.monotonic()-x["start"])*1000
                        self.event("startup_to_full_ready",role=role,pid=x["process"].pid,ms=x["startup_ms"])
                    self.event("writer_observed",role=role,paths=len(paths),ready_epoch=self.epoch,pawn_epoch=z["pawn_epoch"])
                    return z
            time.sleep(.1)
        raise RuntimeError("full input-ready not observed after real writer observation: "+role)

    def sync_full(self):
        states={role:self.observe_writers(role) for role in self.children}
        if len(states)==2:
            a,b=states["host"],states["client"]
            require(a["player_id"]!=b["player_id"] and a["state"]["authority"] is True and
                    b["state"]["authority"] is False,"MP local role identity/authority")
            for role,other in (("host",b),("client",a)):
                self.wait_state(role,lambda z:scoped(z) and any(p["player_id"]==other["player_id"] and
                    p["pawn_epoch"]==other["pawn_epoch"] for p in z["state"].get("peers",[])),15)
        if self.pending_reset:
            prior,path,label,initial_before=self.pending_reset
            if initial_before is not None:
                role="standalone" if self.c["mode"]=="sp" else "host"
                # sync_full has already verified the real writer/full-ready for all roles.
                unique_json(path/(label+"-initial-fixture.json"),initial_fixture_evidence(
                    initial_before,states[role],role,self.c,self.scene,self.authority_rows(),prior,True))
                self.event("initial_fixture_observed",role=role,ready_epoch=states[role]["ready_epoch"],
                           pawn_epoch=states[role]["pawn_epoch"],reset_interval="NOT_APPLICABLE")
            else:
                unique_json(path/(label+"-reset-lifecycle.json"),self.await_lifecycle(prior,"reset"))
            self.pending_reset=None
        return states

    def input_for(self,role):
        self.focus(role,"gameplay")
        self.verify_full(role)
        return self.make_input(role,strict=True)

    def make_input(self,role,strict,phase=None):
        x=self.children[role];h=x["hwnd"];p=x["process"]
        def record(e):
            e={"role":role,"attempt":x["attempt"],"utc":utc(),"mono_ns":time.monotonic_ns(),**e}
            self.inputs.append(e);self.event("input_trace",event=e)
        def guard():
            self.guard(input_held=bool(inp.held))
            if strict:self.verify_full(role)
        def down_guard():
            if strict:self.verify_full(role)
            else:
                z=self.read_state(role)
                require(scoped(z,phase),"panel/boot phase no longer valid for input")
        inp=Input(self.backend,p,h,record,guard,down_guard)
        return inp

    def sample(self,role,inp,phase,path,capture=True,wait_ready_epoch=None):
        require(wait_ready_epoch is None,"reset/load must use explicit panel workflow")
        x=self.children[role];end=time.monotonic()+3
        while time.monotonic()<end:
            inp.focus();s=self.verify_full(role)
            if s["seq"]>x["state_seq"]:break
            time.sleep(.025)
        else:raise RuntimeError("no progressing gameplay sample")
        x["state_seq"]=s["seq"];t=time.perf_counter()
        crop=self.backend.capture(inp.h,path/(phase+".png")) if capture else None
        inp.focus()
        unique_json(path/(phase+".json"),{"utc":utc(),"phase":phase,"pid":inp.p.pid,"hwnd":inp.h,
                    "foreground":self.backend.foreground(),"capture_ms":(time.perf_counter()-t)*1000,"capture":crop,"observation":s})
        return s

    def action(self,inp,a,mid=None):
        # F8 is only allowed in bounded panel workflow; generic gameplay cannot
        # enter a different phase or send arbitrary console input.
        require("F8" not in a.get("keys",[]) and a.get("button")!="F8","panel toggle requires panel command")
        return super().action(inp,a,mid)

    def panel_capture(self,role,inp,path,label,s=None):
        inp.focus()
        crop=self.backend.capture(inp.h,path/(label+".png"))
        unique_json(path/(label+".json"),{"utc":utc(),"pid":inp.p.pid,"hwnd":inp.h,
                    "foreground":self.backend.foreground(),"capture":crop,"observation":s})

    def toggle(self,role,want,path,label,bootstrap=False):
        phase="gameplay" if want else "panel"
        self.focus(role,phase);b=self.wait_state(role,lambda z:scoped(z,phase))
        if want and not bootstrap:self.verify_full(role,b)
        inp=self.make_input(role,strict=False,phase=phase)
        try:
            self.panel_capture(role,inp,path,label+"-before",b)
            inp.hold(["F8"],.15)
            s=self.wait_state(role,lambda z:scoped(z,"panel" if want else "gameplay"),20,b["seq"])
            if want:
                end=time.monotonic()+4
                while (self.children[role]["root"]/"bridge/input-ready.json").exists() and time.monotonic()<end:
                    self.guard();time.sleep(.1)
                require(not (self.children[role]["root"]/"bridge/input-ready.json").exists(),"stale full-ready while panel open")
            self.panel_capture(role,inp,path,label+"-after",s)
            return s
        finally:inp.release()

    def authority_rows(self):
        role="standalone" if self.c["mode"]=="sp" else "host"
        x=self.children[role]
        rows=self.read_rows(x["root"]/"bridge/lifecycle.jsonl")
        require(all(r.get("role")==role and r.get("nonce")==x["nonce"] and r.get("run_id")==self.c["run_id"]
                    for r in rows),"lifecycle identity mismatch")
        return rows
    def store_hashes(self):
        role="standalone" if self.c["mode"]=="sp" else "host"
        root=self.children[role]["root"];store=child(root/"Saved/PWGv3Persistence",root)
        out={}
        if store.exists():
            for f in store.rglob("*"):
                child(f,store)
                if f.is_file():
                    require(re.fullmatch(r"snapshot-[0-9]+\.pwg",f.name),"unexpected/pending D2 storage")
                    out[str(f.relative_to(store))]=self.backend.shared_digest(f)
        return out
    def await_lifecycle(self,prior,operation,timeout=10):
        end=time.monotonic()+timeout
        while time.monotonic()<end:
            self.guard()
            pair=new_lifecycle_pair(self.authority_rows(),prior,operation)
            if pair:return pair
            time.sleep(.1)
        raise RuntimeError("missing actual successful lifecycle pair: "+operation)
    def panel_click(self,role,key,path,label,expected=None,load_scene=None,bootstrap=False):
        require(key in PANEL_POINTS,"unknown native hitbox")
        self.focus(role,"panel");b=self.wait_state(role,lambda z:scoped(z,"panel"))
        require(not (self.children[role]["root"]/"bridge/input-ready.json").exists(),"full-ready while panel open")
        p=b["state"]["panel"];prior=p["click_sequence"]
        storage_before=self.store_hashes()
        lifecycle_before={v["operation_id"] for v in self.authority_rows()}
        if key=="Load" and expected in (None,"Load: PASS"):
            require(load_scene is not None and type(load_scene[0]) is int and load_scene[1] in SCENARIOS,
                    "explicit expected restored seed/scenario required")
        if bootstrap=="cp19_save":
            require(self.cp19_mode and self.cp19_anchor and not self.cp19_save_attempted and
                    role=="host" and key=="Save" and expected=="Save: PASS" and
                    self.pending_reset is not None and self.epoch==0 and not storage_before,
                    "CP19 single initial host Save scope")
            self.guard(full=True);self.cp19_pair("panel")
            self.cp19_save_attempted=True
        elif bootstrap:require(role in ("host","standalone") and key in
            ("SeedMinusBig","SeedMinus","SeedPlus","SeedPlusBig","Scenario","Reset"),"bootstrap input scope")
        if key in ("Reset","Load"):require(self.pending_reset is None,"close panel and obtain full-ready before another reset/load")
        inp=self.make_input(role,strict=False,phase="panel")
        try:
            self.panel_capture(role,inp,path,label+"-before",b)
            _,_,w,h=self.backend.rect(inp.h);point,meta=canvas_point(w,h,*PANEL_POINTS[key],self.c["mode"])
            self.event("hitbox_mapping",role=role,key=key,point=point,**meta)
            inp.focus();self.backend.move(inp.h,*point);time.sleep(.12)
            def during():
                try:self.panel_capture(role,inp,path,label+"-during")
                except Exception as e:self.event("during_capture_failed",role=role,label=label,error=str(e))
            inp.hold(["MOUSE_LEFT"],.2,during)
            s=self.wait_state(role,lambda z:click_outcome(z,prior,key) is not None,30,b["seq"])
            status=click_outcome(s,prior,key)
            self.event("physical_panel_status",role=role,key=key,status=status,seed=s["seed"],
                       ready_epoch=s["ready_epoch"],pawn_epoch=s["pawn_epoch"])
            target=expected
            if target is None:
                target={"Reset":"APPLIED: fixture observed","Save":"Save: PASS","Load":"Load: PASS"}.get(key)
            allowed_denial=target in ("DENIED","DENIED: client","DENIED: client cannot select server mode","Save: DISABLED","Load: DISABLED")
            if target is not None and status!=target:
                # Preserve actual terminal result immediately, even when no lifecycle begin exists.
                unique_json(path/(label+"-failure.json"),s)
                raw=retry_read(self.children[role]["root"]/"bridge/lifecycle.jsonl",self.backend.shared_bytes,json_value=False)
                if raw is not None:
                    with (path/(label+"-failure-lifecycle.jsonl")).open("xb") as f:f.write(raw)
                try:self.panel_capture(role,inp,path,label+"-failure-screen",s)
                except Exception as e:self.event("failure_capture_error",role=role,error=str(e))
                raise RuntimeError("actual physical "+status+" (expected "+target+")")
            if key in ("Reset","Load") and not allowed_denial:
                next_scene=(p["seed"],p["scenario"]) if key=="Reset" else tuple(load_scene)
                next_epoch=self.epoch+1 if b["state"].get("fixture_ready") is True else 0
                s=self.wait_state(role,lambda z:scoped(z,"panel") and z["ready_epoch"]==next_epoch and
                    z["pawn_epoch"]>b["pawn_epoch"] and z["player_id"]==b["player_id"] and
                    z["state"].get("fixture_ready") is True and (z["seed"],z["scenario"])==next_scene,30)
                expected_blocks=2 if next_scene[1]==SCENARIOS[0] else 4
                require(s["state"].get("fixture_count")==expected_blocks and
                        len(s["state"].get("fixture_blocks",[]))==expected_blocks and
                        all(v["active"] and v["usable_mesh"] for v in s["state"]["fixture_blocks"]),"actual fixture geometry mismatch")
                self.scene=next_scene;self.epoch=next_epoch
                for other in self.children:
                    if other!=role:
                        self.wait_state(other,lambda z:z["ready_epoch"]==next_epoch and
                            (z["seed"],z["scenario"])==next_scene and z["state"].get("fixture_ready") is True
                            and z["state"].get("fixture_count")==expected_blocks,30)
            elif allowed_denial:
                require(s["ready_epoch"]==b["ready_epoch"] and s["pawn_epoch"]==b["pawn_epoch"],"denied operation changed lifecycle")
            storage_after=self.store_hashes()
            store_transition(storage_before,storage_after,key,status)
            if key=="Save" and status=="Save: PASS":
                unique_json(path/(label+"-lifecycle.json"),self.await_lifecycle(lifecycle_before,"save"))
            if key=="Load" and status=="Load: PASS":
                unique_json(path/(label+"-lifecycle.json"),self.await_lifecycle(lifecycle_before,"load"))
            if key in ("Reset","Load") and not allowed_denial:
                require(self.pending_reset is None,"close panel and obtain full-ready before another reset/load")
                initial_before=None
                if b["state"].get("fixture_ready") is False:
                    require(bootstrap is True and key=="Reset" and self.c["profile"]=="persistence"
                            and role==("standalone" if self.c["mode"]=="sp" else "host")
                            and b["ready_epoch"]==0 and b["seed"] is None and self.epoch==0,
                            "unapproved initial fixture transition")
                    initial_before=b
                self.pending_reset=(lifecycle_before,path,label,initial_before)
            self.panel_capture(role,inp,path,label+"-after",s)
            return s
        finally:inp.release()

    def bootstrap(self):
        # Only persistent pilot needs physical initial fixture setup. Ephemeral
        # initializes native from explicit seed/scenario. Never broker reset.
        role="standalone" if self.c["mode"]=="sp" else "host"
        self.world=uuid.uuid4().hex
        v=self.broker("init",world_id=self.world)
        require(v.get("world_id")==self.world and re.fullmatch(r"[a-f0-9]{32}",v.get("session_id","")),"broker init identity")
        self.session=v["session_id"]
        for target in self.children:self.bind(target)
        path=self.root/"bootstrap";path.mkdir()
        s=self.toggle(role,True,path,"open",bootstrap=True)
        for i in range(100):
            p=s["state"]["panel"];delta=self.c["seed"]-p["seed"]
            if delta==0:break
            key=("SeedPlusBig" if delta>=1000 else "SeedMinusBig" if delta<=-1000 else "SeedPlus" if delta>0 else "SeedMinus")
            s=self.panel_click(role,key,path,"seed-%03d"%i,bootstrap=True)
        else:raise RuntimeError("initial seed requires too many physical clicks; choose practical seed")
        if s["state"]["panel"]["scenario"]!=self.c["scenario"]:
            s=self.panel_click(role,"Scenario",path,"scenario",bootstrap=True)
        require((s["state"]["panel"]["seed"],s["state"]["panel"]["scenario"])==(self.c["seed"],self.c["scenario"]),
                "bootstrap draft differs from approved fixture")
        if self.cp19_mode:
            draft=s["state"]["panel"]
            require((draft.get("start_x"),draft.get("start_z"))==(-440,126),
                    "CP19 exact supported initial fixture draft")
            self.cp19_before_reset()
        self.panel_click(role,"Reset",path,"initial-reset",bootstrap=True)
        if self.cp19_mode:
            self.panel_click(role,"Save",path,"initial-role-save","Save: PASS",bootstrap="cp19_save")
        self.toggle(role,False,path,"close",bootstrap=True)
        if self.cp19_mode:self.cp19_publish_roles()

    def after_launches(self):
        self.layout()
        if self.c["profile"]=="persistence":self.bootstrap()
        self.sync_full()
        self.event("all_roles_full_ready",scene=self.scene,ready_epoch=self.epoch)

    def panel_command(self,q,ident):
        role=q["role"];path=self.root/"tests"/token(ident);path.mkdir(parents=True,exist_ok=False)
        steps=q["steps"];require(isinstance(steps,list) and 1<=len(steps)<=100,"panel sequence")
        require(isinstance(q.get("expected"),list) and q["expected"],"panel requires actual oracle")
        result={"id":ident,"role":role,"status":"BLOCKED","started":utc(),"expected":q["expected"],
                "build":self.c["build"],"run_id":self.c["run_id"],"states":[]}
        offset=len(self.inputs)
        try:
            before=self.verify_full(role);states={"before":before}
            initial={r:self.verify_full(r) for r in self.children}
            self.toggle(role,True,path,"open")
            for i,step in enumerate(steps):
                require(set(step)<= {"key","expected_status","load_scene"},"unknown panel step")
                target=step.get("expected_status")
                # Only expected normal results or documented deliberate denial/disabled; no IO_ERROR-as-PASS.
                require(target is None or target in ("APPLIED: fixture observed","Save: PASS","Load: PASS",
                    "DENIED","DENIED: client","DENIED: client cannot select server mode","Save: DISABLED","Load: DISABLED"),"unapproved expected status")
                z=self.panel_click(role,step["key"],path,"step-%03d"%i,target,step.get("load_scene"))
                result["states"].append(z)
            self.toggle(role,False,path,"close")
            final=self.sync_full();states["after"]=final[role]
            states["during"]=result["states"][-1]
            # Denied client commands must not change authority fixture or committed bytes.
            if role=="client":
                require((initial["host"]["seed"],initial["host"]["scenario"],initial["host"]["ready_epoch"])==
                        (final["host"]["seed"],final["host"]["scenario"],final["host"]["ready_epoch"]),"client changed host fixture")
            result["actual_state"]=states;result["before"]="open-before.png";result["during"]="step-%03d-during.png"%(len(steps)-1)
            result["after"]="close-after.png";result["input_events"]=self.inputs[offset:]
            require(all((path/name).is_file() for name in (result["before"],result["during"],result["after"])),
                    "missing physical capture evidence")
            result.update(evaluate(q["expected"],states));result["status"]=verdict(result)
        except BaseException as e:
            result.update({"status":"FAIL","fault":str(e),"input_events":self.inputs[offset:]})
            raise
        finally:
            result["ended"]=utc();unique_json(path/"result.json",result);self.results.append(result)
        require(result["status"]=="PASS","panel oracle did not match")

    def extra_dispatch(self,op,q,ident):
        require(op=="panel","unknown command")
        return self.panel_command(q,ident)

    def reconnect(self):
        require(not self.cp19_mode,"CP19 initial two-role witness scope; no reconnect/replay")
        old=self.children["client"]["last_state"]
        principal=self.principals.get("client")
        self.check_preprobe("client",self.attempts["client"]+1)
        self.stop_role("client")
        self.launch("client")
        self.layout()
        s=self.wait_state("client",scoped)
        require(s["player_id"]!=old["player_id"],"client connection reused")
        if self.c["profile"]=="persistence":
            require(principal is not None,"missing authorized prior synthetic principal")
            self.wait_state("host",lambda z:scoped(z) and all(v["player_id"]!=old["player_id"] for v in z["state"].get("peers",[])),30)
            self.bind("client",principal)
        self.sync_full()

    def bridge_request(self,role,ident,operation,condition,settings,timeout=30):
        x=self.children[role];folder=child(x["root"]/"bridge",x["root"])
        token(ident);require(operation in ("measure_start","measure_stop"),"bad telemetry operation")
        self.verify_full(role)
        requested=measurement_settings(settings)
        q={"version":VERSION,"nonce":x["nonce"],"interval_id":ident,"op":operation,
           "run_id":self.c["run_id"],"role":role,"condition":condition,"settings":requested}
        req=child(folder/"requests",folder);req.mkdir(exist_ok=True)
        p=child(req/(ident+"-"+operation+".json"),req);ack=child(folder/"acks"/p.name,folder)
        require(not p.exists() and not ack.exists(),"stale/replayed measurement interval")
        write_json(p,q)
        end=time.monotonic()+timeout
        while time.monotonic()<end:
            self.guard();a=self.read_record(ack)
            if a is not None:
                self.event("native_measure_ack",role=role,ack=a)
                measurement_ack(a,q)
                self.verify_full(role)
                if operation=="measure_stop":
                    csv=child(a["csv_path"],folder/"csv")
                    require(csv.name==ident+".csv" and csv.is_file(),"unexpected native CSV")
                    require(render_profile(a.get("actual_render_profile"))==self.benchmark_profiles[role],
                            "actual render profile drift at capture close")
                    first=csv.stat()
                    require(self.backend.shared_digest(csv)==a["csv_sha256"],"closed CSV hash mismatch")
                    time.sleep(.1);second=csv.stat()
                    require((first.st_size,first.st_mtime_ns)==(second.st_size,second.st_mtime_ns)
                            and self.backend.shared_digest(csv)==a["csv_sha256"],"CSV changed after close")
                return a
            time.sleep(.1)
        raise RuntimeError("native measurement acknowledgement timeout: "+operation)
    def benchmark(self,command,ident):
        require(self.c["display_profile"]=="benchmark","benchmark requires independent fixed display profile")
        require("F8" not in command.get("keys",[]),"panel cannot be measured as gameplay")
        self.benchmark_profiles={}
        for role,x in self.children.items():
            i=self.backend.window_info(x["hwnd"],x["process"].pid)
            require(list(i["rect"][2:])==self.c["benchmark_resolution"] and not i["maximized"],"benchmark actual client geometry changed")
            v=self.verify_full(role)
            profile=render_profile(v["state"].get("render_profile"))
            require(profile["settings"]==measurement_settings(command["settings"]),"native effective settings mismatch")
            self.benchmark_profiles[role]=profile
        require(all(p==next(iter(self.benchmark_profiles.values())) for p in self.benchmark_profiles.values()),
                "MP native render profiles differ")
        self.event("benchmark_profile",id=ident,profiles=self.benchmark_profiles,scene=self.scene,epoch=self.epoch)
        return super().benchmark(command,ident)

    def stop_role(self,role):
        x=self.children[role];root=x["root"];p=x["process"]
        super().stop_role(role)
        require(p.poll() is not None,"owned process remains")
        require(not (root/"bridge/input-ready.json").exists() and not (root/"bridge/c-input-ready.json").exists(),
                "native stale readiness remained after exit; evidence retained")
        require(not list((root/"Saved/SaveGames").rglob("*.sav")),"legacy save detected at cleanup")
        if role=="client" or self.c["profile"]=="ephemeral":
            require(not (root/"Saved/PWGv3Persistence").exists(),"unauthorized storage at cleanup")
