# CP78: pending admission on the existing structural occupation; no UE activation.
from pathlib import Path
import subprocess,sys
base=Path("Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D")
tools=Path("Tools/GP-020/D")
out=Path(sys.argv[1]);h=Path(sys.argv[2]);rig=Path(sys.argv[3])
def rep(s,a,b,n=1):
    if s.count(a)!=n:raise SystemExit(f"anchor count {s.count(a)} != {n}: {a[:140]}")
    return s.replace(a,b)
def read(rel):p=base/rel;return p,p.read_text(encoding="utf-8")
def save(p,s):p.write_bytes(s.encode("utf-8"))
p=tools/"J3NativeProfileReview/prepare.py"
if subprocess.check_output(["git","hash-object",str(p)],text=True).strip()!="1b92be076121d9fd59458885403c12dfd6f9018e":raise SystemExit("CP77 pin")
subprocess.check_call([sys.executable,str(p),str(out),str(h),str(rig)])

p,s=read("GP020D32/Session32.h")
s=rep(s,"const terrain::JointRuntime* attachedOwner=nullptr;","const terrain::JointRuntime* attachedOwner=nullptr;\n        bool pendingAttached=false;")
s=rep(s,"    bool attachedOccupied()const noexcept", "    bool attachedPending()const noexcept{return rigOccupation_&&rigOccupation_->attachedOwner&&rigOccupation_->pendingAttached;}\n    bool attachedOccupied()const noexcept")
s=rep(s,"(rigOccupation_&&!f.mutations.empty())||", """(rigOccupation_&&!f.mutations.empty())||
           (attachedPending()&&std::any_of(f.inputs.begin(),f.inputs.end(),[](const auto& i){
                return i.targetX!=0||i.jump!=0||i.active;}))||""")
s=rep(s,"if(!healthy()||limitedRig()||tick<=confirmed","if(!healthy()||limitedRig()||attachedPending()||tick<=confirmed")
save(p,s)

p,s=read("GP020D32/Coordinator32.h")
s=rep(s,"    bool attachedOccupied()const noexcept{return session.attachedOccupied();}","    bool attachedOccupied()const noexcept{return session.attachedOccupied();}\n    bool attachedPending()const noexcept{return session.attachedPending();}")
s=rep(s,"        if(!healthy())return SubmitResult::Closed;\n        if(!member(in.pawn)", """        if(!healthy())return SubmitResult::Closed;
        if(attachedPending()&&(in.targetX!=0||in.jump!=0||in.active))return SubmitResult::Invalid;
        if(!member(in.pawn)""")
save(p,s)

p,s=read("GP020Terrain/JointBoundary32.h")
s=rep(s,"(clock.attachedOccupied()&&(candidate||render))", """(clock.attachedOccupied()&&(candidate||render)&&
           !(clock.attachedPending()&&!active_&&w.frame==0&&candidate&&render&&!candidate->id.request.id))""")
save(p,s)

p,s=read("GP020Terrain/JointRuntime32.h")
s=rep(s,"    std::shared_ptr<const j3::AttachedAdmission> attachedProfile_;", """    std::shared_ptr<const j3::AttachedAdmission> attachedProfile_;
    // Immutable initial field preparation + owner roster, not a second
    // transaction or clock. Only the existing occupation reserves ownership.
    struct PendingAttached {
        std::shared_ptr<const j3::AttachedAdmission> contract;
        j::ContentLease content;
        j3::Roster roster;
    };
    std::optional<PendingAttached> pendingAttached_;""")
s=rep(s,"if(interactive())waitingDisplay_=false;","if(boundary_&&boundary_->activeForGameplay())waitingDisplay_=false;")
s=rep(s,"bool interactive()const noexcept{return boundary_&&bool(boundary_->activeForGameplay());}","bool interactive()const noexcept{return !pendingAttached_&&boundary_&&bool(boundary_->activeForGameplay());}")
s=rep(s,"        const bool candidate=renderReady_&&content_&&token_;","""        if(pendingAttached_){
            if(!clock_->attachedPending()||clock_->session.rigOccupation_->attachedOwner!=this||
               (clock_->tick()==0&&(!readyForCommit()||content_!=pendingAttached_->content))||
               (clock_->tick()>0&&(request_||!bundle()||bundle()->bound->source!=pendingAttached_->content))){
                fail();return {j::Code::Poisoned};
            }
        }
        const bool candidate=renderReady_&&content_&&token_;""")
s=rep(s,"        last_=result.code;\n        if(!result.stepped", """        if(pendingAttached_){
            result.interactive=false;
            const auto committed=bundle();
            if(!committed||committed->bound->source!=pendingAttached_->content||
               std::none_of(committed->features.begin(),committed->features.end(),[&](const auto& f){
                   return f.feature==pendingAttached_->contract->feature&&f.key==pendingAttached_->contract->binding.anchorFeature&&
                          boundary_->w.bindingValid(f.key);})){
                fail();return {j::Code::Poisoned};
            }
        }
        last_=result.code;
        if(!result.stepped""")
s=rep(s,"        auto p=captureRaw(std::move(registry),player);\n        return p&&wire::encode(*p)?p:std::nullopt;","        if(pendingAttached_||attachedProfile_)return {};\n        auto p=captureRaw(std::move(registry),player);\n        return p&&wire::encode(*p)?p:std::nullopt;")
start="    // Only the trusted common owner may select an immutable attached profile."
end="    std::optional<wire::Packet> captureAttached("
i=s.index(start);k=s.index(end,i)
s=s[:i]+"""    // Trusted owner supplies authored layout and independently selected
    // canonical FeatureKey before the first tick. Existing plan determines
    // exact native segment identity; no guessed key or receipt-derived input.
    bool reserveAttached(j3::AttachedAdmission desired,const j3::Roster& roster,
                         wire::Profile selected,wire::Profile peer){
        if(pendingAttached_||attachedProfile_||!clock_||clock_->tick()!=0||!boundary_||
           !readyForCommit()||!request_||request_->id||!clock_->topologyStable()||
           clock_->nativeOwnerClaimed||clock_->peerOwnerClaimed_||!clock_->inbox.empty()||
           selected!=wire::Profile::Attached||!wire::compatibleProfile(selected,peer)||
           !desired.semanticFeature||!desired.binding.generation||desired.binding.anchorFeature!=Key{}||
           desired.group.kind!=topology::Assembly::HybridPendulum||!desired.group.id)return false;
        const auto& id=content_->id;
        if(desired.world!=id.request.world||desired.fieldEpoch!=id.request.fieldEpoch||
           desired.domainEpoch!=id.request.domainEpoch||desired.origin!=id.origin.revision||
           desired.feature.fieldEpoch!=desired.fieldEpoch||desired.feature.originRevision!=desired.origin)return false;
        try{
            std::vector<Key> caps;
            for(const auto& r:roster){
                if(!r.player||!r.generation||!boundary_->w.bindingValid(r.capsule))return false;
                caps.push_back(r.capsule);
            }
            std::sort(caps.begin(),caps.end(),[](auto a,auto b){return a.id<b.id;});
            if(roster[0].player==roster[1].player||caps!=clock_->session.members())return false;
            for(size_t n=0;n<3;++n)if(desired.bodies[n].key!=desired.group.bodies[n]||
                !boundary_->w.bindingValid(desired.bodies[n].key))return false;
            for(size_t n=0;n<2;++n)if(desired.joints[n].key!=desired.group.joints[n]||
                !boundary_->w.bindingValid(desired.joints[n].key))return false;
            std::vector<JointBoundary::Planned> plan;std::vector<Key> retired;
            if(!boundary_->plan(content_,plan,retired)||!retired.empty())return false;
            auto at=std::find_if(plan.begin(),plan.end(),[&](const auto& p){return p.binding.feature==desired.feature;});
            if(at==plan.end()||std::count_if(plan.begin(),plan.end(),[&](const auto& p){return p.binding.feature==desired.feature;})!=1)return false;
            const auto a=cm(at->native.shape.segment.point1),b=cm(at->native.shape.segment.point2);
            const auto dx=b.x-a.x,dz=b.z-a.z,len2=dx*dx+dz*dz;
            if(!(len2>0)||!topology::bounded(desired.surface))return false;
            const auto t=((desired.surface.x-a.x)*dx+(desired.surface.z-a.z)*dz)/len2;
            if(t<0||t>1||std::hypot(desired.surface.x-a.x-t*dx,desired.surface.z-a.z-t*dz)>.01f)return false;
            const auto x=desired.bodies[0].pose.p.x-desired.surface.x,z=desired.bodies[0].pose.p.z-desired.surface.z;
            const auto len=std::sqrt(len2),normal=(x*dz-z*dx)/len,tangent=(x*dx+z*dz)/len;
            if(!std::isfinite(normal)||!std::isfinite(tangent)||normal<0||normal>10.f||std::abs(tangent)>.01f)return false;
            desired.binding.anchorFeature={desired.domainEpoch,boundary_->w.highWater()+size_t(at-plan.begin())+1};
            auto next=std::make_shared<const j3::AttachedAdmission>(std::move(desired));
            pendingAttached_=PendingAttached{next,content_,roster};
            clock_->session.rigOccupation_=Session::StructuralOccupation{nullptr,0,next->binding.generation,
                next->group.id,next->group.bodies,next->group.joints,false,this,true};
            return true;
        }catch(...){return false;}
    }
    const j3::AttachedAdmission* reservedAttached()const noexcept{return pendingAttached_?pendingAttached_->contract.get():nullptr;}
    // No late adoption. A reserved epoch may finish only after actual
    // existing renderer witness and exact actual capture, at the CURRENT
    // completed common frame (not necessarily frame 1).
    bool finalizeAttached(topology::Registry base,uint64_t player,const j3::Roster& roster,std::vector<Event>& events){
        if(!pendingAttached_||attachedProfile_||!clock_||!clock_->attachedPending()||
           clock_->session.rigOccupation_->attachedOwner!=this||busy()||!boundary_->activeForGameplay())return false;
        const auto& p=*pendingAttached_;auto active=bundle();
        if(!active||active->bound->source!=p.content||base.bodies.size()!=roster.size()||
           !base.groups.empty()||!base.joints.empty())return false;
        for(size_t i=0;i<roster.size();++i){
            const auto& a=roster[i];const auto& b=p.roster[i];
            if(a.player!=b.player||a.generation!=b.generation||a.capsule!=b.capsule||
               a.radius!=b.radius||a.half!=b.half||a.mass!=b.mass||
               std::count(base.bodies.begin(),base.bodies.end(),a.capsule)!=1)return false;
        }
        const auto& g=p.contract->group;
        base.bodies.insert(base.bodies.end(),g.bodies.begin(),g.bodies.end());
        base.joints.assign(g.joints.begin(),g.joints.end());base.groups.push_back(g);
        if(!checkedAttached(std::move(base),player,*p.contract,roster))return false;
        try{
            auto confirmed=clock_->session.confirm(clock_->tick());
            // No correction across the startup-neutral history after opening.
            attachedProfile_=p.contract;clock_->session.rigOccupation_->pendingAttached=false;
            pendingAttached_.reset();events.swap(confirmed);return true;
        }catch(...){fail();return false;}
    }
"""+s[k:]
s=rep(s,"return attachedProfile_?wire::Profile::Attached:wire::Profile::Legacy;","return (attachedProfile_||pendingAttached_)?wire::Profile::Attached:wire::Profile::Legacy;")
s=rep(s,"        if(!attachedProfile_)return capture(std::move(base),player);","        if(pendingAttached_)return {};\n        if(!attachedProfile_)return capture(std::move(base),player);")
save(p,s)
# Exact fixture with controllable visibility and a callback at tick 0 after
# actual attach but BEFORE any field commit or step; no fake clock.
p=out/"generated/fixture.h";s=p.read_text(encoding="utf-8")
s=rep(s,"bool failUpload=false,failVisibility=false;","bool failUpload=false,failVisibility=false,holdVisibility=false;")
s=rep(s,"return failVisibility?j::Code::Invalid:j::Code::Ok;","return failVisibility?j::Code::Invalid:holdVisibility?j::Code::Pending:j::Code::Ok;")
s=rep(s,"    f::a2::J1FieldOwner* owner=nullptr;","    f::a2::J1FieldOwner* owner=nullptr;\n    Mock* mock=nullptr;")
s=rep(s,"const std::function<bool(World&,const j::Root&)>& staged={})","const std::function<bool(World&,const j::Root&)>& staged={},const std::function<bool(Fixture&)>& preflight={},bool hold=false)")
s=rep(s,"runtime=std::make_unique<terrain::JointRuntime>(std::move(own),std::make_unique<R>(std::make_unique<Mock>()),root,","auto backend=std::make_unique<Mock>();mock=backend.get();mock->holdVisibility=hold;\n        runtime=std::make_unique<terrain::JointRuntime>(std::move(own),std::make_unique<R>(std::move(backend)),root,")
s=rep(s,"        auto first=runtime->step(clock->nextNative(),ev);\n        return first.committed&&first.stepped&&present();","        if(preflight&&!preflight(*this))return false;\n        auto first=runtime->step(clock->nextNative(),ev);\n        return first.committed&&first.stepped&&(hold||present());")
save(p,s)
print("CP78_EXACT_STARTUP_RESERVATION_OVERLAY_READY")
