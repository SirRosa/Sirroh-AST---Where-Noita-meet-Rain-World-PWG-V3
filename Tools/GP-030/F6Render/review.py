"""F6 R01 actual viewport review. Synthetic images are used only by --self-test."""
from pathlib import Path
from functools import lru_cache
import argparse, hashlib, json, math, statistics, tempfile
from PIL import Image, ImageDraw

CASES={"thin128":(128,10,1,1,26),"thin256":(256,5,4,1,26),
       "radial128":(128,10,1804,4,128),"radial256":(256,5,7232,4,240)}
OWNERS=[(-1,-1),(-1,0),(0,-1),(0,0)]
FIELDS={
 "START":"case side cm trials warmups ortho viewport mode",
 "INIT":"case trial side cm construction_ms derive_request_ms derive_ms derive_complete_commit_ms",
 "ROOT":"case trial phase tx tick digest removed changed rebuilt runs charge",
 "STAMP":"case trial phase x z epoch rev hash",
 "APPLY":"case trial phase frame packet_ms raster_ms texture_component_ms submit_ms total_ms bytes",
 "CAPTURE":"case trial phase request_frame observed_frame elapsed_ms bytes",
 "EDIT":"case trial frame request_ms edit_prepare_commit_ms",
 "REJECT":"case trial preserved rejected_gc old_gc",
 "CLEAN":"case trial components weak_gc used_physical peak_physical used_virtual peak_virtual"}
FIELDS={k:set(v.split()) for k,v in FIELDS.items()}
MASK=(1<<64)-1
FNV0=14695981039346656037
def demand(ok,why):
    if not ok: raise ValueError(why)
def fnv(h,v):
    for shift in range(0,64,8): h=((h^((v>>shift)&255))*1099511628211)&MASK
    return h
def material(case,x,z,edited):
    # Independent physical half-centimetre oracle; x,z here are cell-centre values in cm.
    thin=case.startswith("thin")
    if thin:
        solid=((-400<=x<-200 or 200<=x<400) and -300<=z<300
               or -200<=x<200 and -10<=z<0
               or (-200<=x<-10 or 10<=x<200) and 100<=z<200)
        cut=0<=x<10 and -10<=z<0
    else:
        solid=-480<=x<480 and -480<=z<480
        cut=x*x+z*z<=240*240
    return 0 if not solid or edited and cut else (7 if x<0 else 42)
@lru_cache(maxsize=4)
def expectation(case):
    n,cm,removed,changed,runs=CASES[case]
    h0,h1=FNV0,FNV0; stamps=[{},{}]; count=0; changed_count=0
    for kx in range(-2,2):
        for kz in range(-2,2):
            a=fnv(FNV0,n); b=a; delta=0
            for z in range(n):
                gz=(kz*n+z+0.5)*cm
                for x in range(n):
                    gx=(kx*n+x+0.5)*cm
                    v=material(case,gx,gz,False); w=material(case,gx,gz,True)
                    a=fnv(a,v); b=fnv(b,w);delta+=v!=w
            count+=delta;changed_count+=bool(delta)
            rev=2 if delta else 1
            if (kx,kz) in OWNERS:
                stamps[0][kx,kz]=(1,1,a); stamps[1][kx,kz]=(1,rev,b)
            for value in (kx,kz,1,1,a):h0=fnv(h0,value)
            for value in (kx,kz,1,rev,b):h1=fnv(h1,value)
    demand((count,changed_count)==(removed,changed),"oracle counts")
    return (h0,h1),stamps
def parse_lines(lines,case):
    records={}; final=False
    for line in lines:
        prefixes=("LogTemp: Display: GP030F6 ","LogTemp: Error: GP030F6 ")
        prefix=next((x for x in prefixes if x in line),None)
        if prefix is None:continue
        demand(not final,"record after FINAL")
        parts=line.split(prefix,1)[1].strip().split()
        demand(bool(parts),"empty record")
        kind=parts.pop(0)
        if kind=="FINAL":
            demand(parts and parts.pop(0)=="PASS","native FINAL FAIL")
        data={}
        for token in parts:
            demand(token.count("=")==1,"malformed token")
            k,v=token.split("=");demand(k not in data and v,"duplicate/empty key");data[k]=v
        demand(data.get("case")==case,"wrong case")
        if kind=="FINAL":
            demand(data=={"case":case,"trials":"6"},"FINAL schema");final=True;continue
        demand(kind in FIELDS and set(data)==FIELDS[kind],"unexpected record schema "+kind)
        trial=int(data.get("trial","-1"));phase=data.get("phase","")
        demand((kind=="START" and trial==-1) or (kind!="START" and 0<=trial<6),"trial")
        if "phase" in data:demand(phase in ("before","after"),"phase")
        k=(kind,trial,phase)
        if kind=="STAMP":k+=(int(data["x"]),int(data["z"]))
        demand(k not in records,"duplicate record");records[k]=data
        for name,value in data.items():
            if name.endswith("_ms"):
                f=float(value);demand(math.isfinite(f) and f>=0,"invalid timing "+name)
    demand(final,"no native FINAL PASS")
    return records
def sha(p):
    with p.open("rb") as f:return hashlib.file_digest(f,"sha256").hexdigest()
def screen(x,z):
    return int(640+x*1280/2048),int(360-z*1280/2048)
def distance(a,b):return max(abs(x-y) for x,y in zip(a,b))
def pixels(path,case,edited):
    with Image.open(path) as src:
        demand(src.format=="PNG" and src.size==(1280,720),"viewport PNG size/type")
        src.load();image=src.convert("RGB")
    def at(x,z):return image.getpixel(screen(x,z))
    thin=case.startswith("thin")
    refs={0:at(0,500),7:at(-300,0 if thin else 300),42:at(300,0 if thin else 300)}
    demand(min(distance(a,b) for i,a in refs.items() for j,b in refs.items() if i!=j)>=18,"indistinguishable material/air")
    points=[(-300,0),(300,0),(0,500)]
    if thin:points += [(-100,-5),(-5,-5),(5,-5),(100,-5),(0,150),(-50,150),(50,150),(0,50)]
    else:points += [(-60,-60),(60,-60),(-60,60),(60,60),(-300,-300),(300,-300),(-300,300),(300,300),(250,0),(-250,0),(0,500)]
    for x,z in points:
        expected=material(case,x,z,edited)
        observed=at(x,z);dist={k:distance(observed,v) for k,v in refs.items()}
        demand(dist[expected]<=25 and dist[expected]<min(v for k,v in dist.items() if k!=expected),
               f"pixel mismatch {path.name} world=({x},{z}) expected={expected} RGB={observed} distances={dist}")
    return {"sha256":sha(path),"pixels_checked":len(points),"refs":refs}
def validate(log,saved,case):
    n,cm,removed,changed,runs=CASES[case]
    digest,stamps=expectation(case)
    rec=parse_lines(log.read_text(encoding="utf-8",errors="strict").splitlines(),case)
    def take(kind,i=-1,phase="",*extra):
        key=(kind,i,phase)+extra;demand(key in rec,"missing "+str(key));return rec.pop(key)
    def ints(data,**values):
        for k,v in values.items():demand(int(data[k])==v,f"{k} expected {v}, got {data[k]}")
    start=take("START");ints(start,side=n,cm=cm,trials=6,warmups=1,ortho=2048)
    demand(start["viewport"]=="1280x720" and start["mode"]=="SP","wrong viewport/mode")
    trials=[];names=set()
    for i in range(6):
        init=take("INIT",i);ints(init,side=n,cm=cm)
        roots=[];caps=[];applies=[];screens=[]
        for j,phase in enumerate(("before","after")):
            row=take("ROOT",i,phase);roots.append(row)
            ints(row,digest=digest[j],removed=removed if j else 0,changed=changed if j else 0,rebuilt=4 if j else 0)
            if j:ints(row,runs=runs)
            demand(int(row["charge"])>0 and int(row["runs"])>0,"root charge/runs")
            for x,z in OWNERS:
                stamp=take("STAMP",i,phase,x,z);e,rev,h=stamps[j][x,z];ints(stamp,epoch=e,rev=rev,hash=h)
            a=take("APPLY",i,phase);applies.append(a);ints(a,bytes=4*n*n*4)
            total=float(a["total_ms"])
            demand(total+0.001>=sum(float(a[k]) for k in ("packet_ms","raster_ms","texture_component_ms","submit_ms")),"overlapping timing")
            c=take("CAPTURE",i,phase);caps.append(c)
            demand(int(a["frame"])<=int(c["request_frame"])<int(c["observed_frame"]),"frame order")
            path=saved/f"f6-{case}-{i:02d}-{phase}.png";names.add(path.name)
            demand(path.is_file() and path.stat().st_size==int(c["bytes"]),"capture missing/bytes")
            screens.append(pixels(path,case,bool(j)))
        ints(roots[1],tick=int(roots[0]["tick"])+1,tx=int(roots[0]["tx"])+1)
        edit=take("EDIT",i)
        demand(int(caps[0]["observed_frame"])<=int(edit["frame"])<=int(applies[1]["frame"]),"edit order")
        reject=take("REJECT",i);ints(reject,preserved=1,rejected_gc=1,old_gc=1)
        clean=take("CLEAN",i);ints(clean,components=0,weak_gc=1)
        for prefix in ("physical","virtual"):
            demand(0<int(clean["used_"+prefix])<=int(clean["peak_"+prefix]),"memory counters")
        trials.append({"warmup":i==0,"init":init,"roots":roots,"edit":edit,"apply":applies,"captures":caps,"images":screens,"cleanup":clean})
    demand(not rec,"extra records")
    demand({p.name for p in saved.glob("f6-*.png")}==names,"unexpected screenshots")
    def stats(values):
        return {"n":len(values),"p50_ms":statistics.median(values),"max_ms":max(values)}
    measured=trials[1:];summary={}
    for group in ("init","edit"):
        for k in measured[0][group]:
            if k.endswith("_ms"):summary[group+"."+k]=stats([float(v[group][k]) for v in measured])
    for group in ("apply","captures"):
        for j,phase in enumerate(("before","after")):
            for k in measured[0][group][j]:
                if k.endswith("_ms"):summary[group+"."+phase+"."+k]=stats([float(v[group][j][k]) for v in measured])
    return {"case":case,"scope":"SP isolated actual viewport (not physics/MP)","trials":trials,"measured":summary,
            "limitations":["edit_prepare_commit_ms is combined lifecycle call, no independent edit CAS timing",
                           "capture elapsed includes viewport readback and file observation; no GPU/scanout/fence timestamp",
                           "derive is synchronous diagnostic; no UE worker queue or production performance claim"]}
def selftest():
    # Deliberately synthetic parser fixtures: not UE/native evidence.
    case="thin128";n,cm,removed,changed,runs=CASES[case];digest,stamps=expectation(case)
    with tempfile.TemporaryDirectory() as d:
        folder=Path(d);log=folder/"test.log";lines=[]
        def record(kind,**data):lines.append("LogTemp: Display: GP030F6 "+kind+" "+" ".join(f"{k}={v}" for k,v in {"case":case,**data}.items()))
        record("START",side=n,cm=cm,trials=6,warmups=1,ortho=2048,viewport="1280x720",mode="SP")
        colors={0:(12,33,65),7:(66,58,48),42:(137,91,43)}
        for i in range(6):
            record("INIT",trial=i,side=n,cm=cm,construction_ms=1,derive_request_ms=1,derive_ms=1,derive_complete_commit_ms=1)
            for j,phase in enumerate(("before","after")):
                if j:record("EDIT",trial=i,frame=10,request_ms=1,edit_prepare_commit_ms=1)
                record("ROOT",trial=i,phase=phase,tx=4+j,tick=4+j,digest=digest[j],removed=removed if j else 0,changed=changed if j else 0,rebuilt=4 if j else 0,runs=runs,charge=100)
                for x,z in OWNERS:
                    e,rev,h=stamps[j][x,z];record("STAMP",trial=i,phase=phase,x=x,z=z,epoch=e,rev=rev,hash=h)
                record("APPLY",trial=i,phase=phase,frame=10 if j else 1,packet_ms=1,raster_ms=1,texture_component_ms=1,submit_ms=1,total_ms=5,bytes=4*n*n*4)
                im=Image.new("RGB",(1280,720),colors[0]);draw=ImageDraw.Draw(im)
                for z in range(-300,300,10):
                    for x in range(-400,400,10):
                        mat=material(case,x+5,z+5,bool(j))
                        if mat:
                            x0,y0=screen(x,z+10);x1,y1=screen(x+10,z)
                            draw.rectangle((x0,y0,x1-1,y1-1),fill=colors[mat])
                path=folder/f"f6-{case}-{i:02d}-{phase}.png";im.save(path)
                record("CAPTURE",trial=i,phase=phase,request_frame=11 if j else 2,observed_frame=12 if j else 3,elapsed_ms=1,bytes=path.stat().st_size)
            record("REJECT",trial=i,preserved=1,rejected_gc=1,old_gc=1)
            record("CLEAN",trial=i,components=0,weak_gc=1,used_physical=10,peak_physical=11,used_virtual=20,peak_virtual=21)
        lines.append("LogTemp: Display: GP030F6 FINAL PASS case=thin128 trials=6")
        lines.insert(0,"LogInit: Command Line: -GP030F6 -GP030F6Case=thin128")
        log.write_text("\n".join(lines));demand(validate(log,folder,case)["measured"]["edit.request_ms"]["n"]==5,"sample count")
        for bad in (lines[:-1], lines[:2]+[lines[1]]+lines[2:], [v.replace("warmups=1","warmups=1 warmups=1") for v in lines],
                    [v.replace("request_ms=1","request_ms=nan") for v in lines], [v.replace("FINAL PASS","FINAL FAIL") for v in lines],
                    [v.replace("digest="+str(digest[1]),"digest=1") for v in lines]):
            log.write_text("\n".join(bad))
            try:validate(log,folder,case)
            except ValueError:pass
            else:raise AssertionError("invalid log accepted")
        log.write_text("\n".join(lines));path=folder/"f6-thin128-00-after.png"
        with Image.open(path) as im:wrong=im.copy()
        wrong.putpixel(screen(5,-5),colors[42]);wrong.save(path)
        # Direct pixel oracle must reject corruption, independent of file-size mismatch.
        try:pixels(path,case,True)
        except ValueError:pass
        else:raise AssertionError("bad pixel accepted")
    print("F6_RENDER_REVIEW SELFTEST PASS (synthetic parser fixtures only)")
if __name__=="__main__":
    ap=argparse.ArgumentParser();ap.add_argument("--self-test",action="store_true");ap.add_argument("--case",choices=CASES);ap.add_argument("--log",type=Path);ap.add_argument("--saved",type=Path);ap.add_argument("--out",type=Path)
    a=ap.parse_args()
    if a.self_test:selftest()
    else:
        demand(all((a.case,a.log,a.saved,a.out)),"case/log/saved/out required")
        a.out.write_text(json.dumps(validate(a.log,a.saved,a.case),indent=2),encoding="utf-8")
