from pathlib import Path
import hashlib,json,shutil
root=Path(r'D:/PWG/Plugins/AST_PWGv3/Source/AST_PWGv3')
o=Path(r'D:/0 Sirro/Reports/GP-040-A/CP469');o.mkdir(exist_ok=False)
files={}
def repl(name,a,b):
 if name not in files:
  raw=(root/name).read_bytes();files[name]=(raw,raw.decode().replace('\r\n','\n'))
 raw,s=files[name];assert s.count(a)==1,(name,a,s.count(a));files[name]=(raw,s.replace(a,b))
h='Private/WorldField/Traversal/NativeDependencyAdmission32.h'
p='Public/Traversal/MovingFeatureView.h'
repl(p,'// Conservative clearance against an obstacle whose entire shape is enclosed by', '''// Ground Mantle approach must brake in the actual body-local outward
// direction before crossing the authored final hang plane. Keep all
// native clearance and actual microstep collision checks. This changes
// only the inward velocity component of a Supported approach; it does not
// create motion or grant contact. Same 1g conservative braking policy as
// the existing Catch acquisition bound.
inline Vec2 boundNativeMantleApproach(Vec2 center,Vec2 hang,const Anchor& top,int side,Vec2 requested){
    const Vec2 outward{side*top.nz,-side*top.nx};
    const double inward=-dot(requested,outward);
    if(inward<=0.)return requested;
    const double remaining=std::max(0.,dot(center-hang,outward));
    const double limit=std::min(remaining*60.,std::sqrt(2.*981.*remaining));
    return requested+outward*std::max(0.,inward-limit);
}
// Conservative clearance against an obstacle whose entire shape is enclosed by''')
repl(h,'''        auto wanted=drive.relativeVelocity;
        if(drive.mode==tr::DriveMode::Grip)''','''        if(target_.ref.source==tr::Source::POI&&drive.mode==tr::DriveMode::Supported&&
           step.next.ticket.phase==tr::Phase::Approach&&(action_.definition.asset==1||action_.definition.asset==2)){
            const int side=action_.definition.id%2?1:-1;
            drive.relativeVelocity=tr::boundNativeMantleApproach(center_,hang_,evidence_.anchor,side,drive.relativeVelocity);
        }
        auto wanted=drive.relativeVelocity;
        if(drive.mode==tr::DriveMode::Grip)''')
pins={}
for name,(raw,s) in files.items():
 a=o/'preimage'/name;b=o/'staged'/name
 a.parent.mkdir(parents=True,exist_ok=True);b.parent.mkdir(parents=True,exist_ok=True)
 a.write_bytes(raw);b.write_bytes((s.replace('\n','\r\n') if b'\r\n' in raw else s).encode())
 pins[name]={'preimage':hashlib.sha256(raw).hexdigest(),'staged':hashlib.sha256(b.read_bytes()).hexdigest()}
(o/'staged-pins.json').write_text(json.dumps(pins,indent=2))
shutil.copytree(root/'Private',o/'include/Private',ignore=shutil.ignore_patterns('*.cpp','*.inl'))
shutil.copytree(root/'Public',o/'include/Public',ignore=shutil.ignore_patterns('*.cpp','*.inl'))
for rel in pins:
 dest=o/'include'/rel;dest.parent.mkdir(parents=True,exist_ok=True);shutil.copy2(o/'staged'/rel,dest)
s=(o.parent/'CP465/NativeGroundContactFixture.cpp').read_text()
a="    CHECK(frame.field);"
b=a+'''
    // Exact authored hang plane, both sides and rotated native support.
    // Inward only: preserve the tangent and never add energy. This is an
    // approach bound, NOT a proof of future clearance or acquisition.
    for(int dir:{-1,1})for(double angle:{0.,.05,-.05,.2,-.2}){
        const Anchor top{0,0,-std::sin(angle),std::cos(angle),0,0};
        const Vec2 outward{dir*top.nz,-dir*top.nx},tangent{top.nx,top.nz};
        const Vec2 hang=outward*52.32+tangent*(-77.52);
        for(double dist:{-5.,0.,.01,1.,5.,20.,40.}){
            const auto center=hang+outward*dist;
            const auto request=outward*(-200.)+tangent*37.;
            const auto v=boundNativeMantleApproach(center,hang,top,dir,request);
            const auto remaining=std::max(0.,dist);
            CHECK(-dot(v,outward)<=std::min(remaining*60.,std::sqrt(2.*981.*remaining))+1.e-8);
            CHECK(std::abs(dot(v,tangent)-37.)<1.e-8);
            CHECK(std::hypot(v.x,v.z)<=std::hypot(request.x,request.z)+1.e-8);
            const auto away=outward*50.+tangent*37.;
            const auto same=boundNativeMantleApproach(center,hang,top,dir,away);
            CHECK(same.x==away.x&&same.z==away.z);
        }
    }
'''
assert s.count(a)==1;s=s.replace(a,b)
(o/'NativeMantleApproachBrakeFixture.cpp').write_text(s,encoding='utf-8')
cmd=(o.parent/'CP465/contact-test.cmd').read_text().replace('CP465/NativeGroundContactFixture','CP469/NativeMantleApproachBrakeFixture').replace('CP465/include/Private','CP469/include/Private').replace('CP465/include/Public','CP469/include/Public')
(o/'brake-test.cmd').write_text(cmd)
print('CP469 staged only',json.dumps(pins))
