from pathlib import Path
import hashlib,json,shutil
root=Path(r'D:/PWG/Plugins/AST_PWGv3/Source/AST_PWGv3')
o=Path(r'D:/0 Sirro/Reports/GP-040-A/CP463');o.mkdir(exist_ok=False)
rel='Private/WorldField/Traversal/NativeDependencyAdmission32.h'
raw=(root/rel).read_bytes();s=raw.decode().replace('\r\n','\n')
def repl(a,b):
 global s
 assert s.count(a)==1,(a[:120],s.count(a));s=s.replace(a,b)
repl('#include "NativeObjectInventory32.h"','#include "NativeObjectInventory32.h"\n#include "Traversal/GroundObstacleMeasure.h"')
repl('        const auto& drive=step.drive.command;','        auto drive=step.drive.command;')
repl('''        stage("intended_clearance");
        if(!clear(center_+wanted*(1./60.)))return {};
        stage("native_binding");''','''        auto delta=wanted*(1./60.);
        const auto& fieldView=field_.field->view();
        const auto& geometry=field_.field->geometry();
        auto terrainClear=[&](tr::Vec2 movement){
            return tr::sweepCapsulePath(fieldView,cap_,{{center_,0},{center_+movement,0}},geometry,1).evidence.status;
        };
        stage("intended_terrain_sweep");
        auto terrain=terrainClear(delta);
        // Original ground Mantle may first request inward floor motion.
        // Reuse the already verified AST ground contact projection; only
        // a real canonical upward floor can remove the downward component.
        // No projection onto a native obstacle, no clearance bypass, and
        // no relaxation for airborne Body Catch or attached Grip.
        if(terrain==tr::Availability::Removed&&target_.ref.source==tr::Source::POI&&
           drive.mode==tr::DriveMode::Supported&&step.next.ticket.phase==tr::Phase::Approach&&
           (action_.definition.asset==1||action_.definition.asset==2)&&delta.z<0.){
            const int side=action_.definition.id%2?1:-1;
            const auto floor=tr::constrainGroundApproach(fieldView,cap_,geometry,center_,delta,
                {evidence_.anchor.x,evidence_.anchor.z},side);
            if(floor.status==tr::Availability::Valid&&floor.blocked==2&&
               floor.delta.x==delta.x&&floor.delta.z==0.){
                delta=floor.delta;
                drive.relativeVelocity=delta*60.;
                terrain=terrainClear(delta);
            }
        }
        if(terrain!=tr::Availability::Valid)return {};
        stage("intended_moving_sweep");
        if(moving_.sweepAtFrame(cap_,center_,center_+delta)!=tr::Availability::Valid)return {};
        stage("native_binding");''')
a=o/'preimage'/rel;b=o/'staged'/rel
a.parent.mkdir(parents=True,exist_ok=True);b.parent.mkdir(parents=True,exist_ok=True)
a.write_bytes(raw);b.write_bytes((s.replace('\n','\r\n') if b'\r\n' in raw else s).encode())
sha=lambda f:hashlib.sha256(f.read_bytes()).hexdigest()
(o/'staged-pins.json').write_text(json.dumps({rel:{'preimage':sha(a),'staged':sha(b)}},indent=2))
shutil.copytree(root/'Private',o/'include/Private',ignore=shutil.ignore_patterns('*.cpp','*.inl'))
shutil.copy2(b,o/'include'/rel)
# Use the CP461 graph benchmark together with the existing actual native
# solver fixture to validate this changed owner gate.
s=(o.parent/'CP461/NativeGraphCostFixture.cpp').read_text()
a="    CHECK(beginFrame->drive&&beginFrame->drive->poi);"
b=a+'''
    // Reproduce the Ground Mantle initial authored interval with a
    // downward floor component; owner must project only the real floor
    // tangent, not remove the native-support sweep. No product input/pose write.
    auto down=beginAction(start->plan(),start->definition(),clip,start->view(),*start);
    CHECK(down.status==ActionStatus::Ready&&down.drive.status==DriveStatus::Ready);
    down.drive.command.relativeVelocity={-5.,-30.};
    const char* projectedReason=nullptr;
    auto projected=start->accept(down,&projectedReason);
    CHECK(projected&&projected->drive&&projectedReason&&std::string(projectedReason)=="ready");
    CHECK(std::abs(projected->drive->command.relativeVelocity.x+5.)<1.e-9&&projected->drive->command.relativeVelocity.z==0.);
    // The projected frame has the same independently validated immutable
    // local proof and is valid at exactly the accepted tick.
    CHECK(D::validAcceptedTraversal(*projected,p1,offer.start));
'''
# Find actual variable name and fixture beginAction site explicitly.
assert s.count(a)==1
import re
m=re.search(r'const auto (\w+)=TW::NativeFrontStep::prepare\(offer,def,\*closure,\*admission,\*p,roster,1,p1,frame,coverage,nullptr,bind\);',s)
assert m,m
b=b.replace('start->',m[1]+'->').replace('*start)', '*'+m[1]+')')
s=s.replace(a,b)
(o/'NativeGroundFloorFixture.cpp').write_text(s,encoding='utf-8')
cmd=(o.parent/'CP461/graph-cost.cmd').read_text().replace('CP461/NativeGraphCostFixture','CP463/NativeGroundFloorFixture').replace('/I"D:/PWG/Plugins/AST_PWGv3/Source/AST_PWGv3/Private"','/I"D:/0 Sirro/Reports/GP-040-A/CP463/include/Private"').replace('/I"D:/PWG/Plugins/AST_PWGv3/Source/AST_PWGv3/Private/WorldField/Traversal"','/I"D:/0 Sirro/Reports/GP-040-A/CP463/include/Private/WorldField/Traversal"')
(o/'floor-test.cmd').write_text(cmd)
print('CP463 floor tangent stage only')
