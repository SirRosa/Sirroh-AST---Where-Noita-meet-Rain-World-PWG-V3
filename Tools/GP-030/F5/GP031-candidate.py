from pathlib import Path
import hashlib, shutil, difflib, json
root=Path(__file__).resolve().parent
live=Path('D:/PWG/Plugins/AST_PWGv3/Source/AST_PWGv3')
# Only small isolated header copies, never write to live.
priv=root/'candidate/Private'
pub=root/'candidate/Public'
priv.mkdir(parents=True,exist_ok=True); pub.mkdir(parents=True,exist_ok=True)
for p in (live/'Private/Physics2D').rglob('*.h'):
    t=priv/p.relative_to(live/'Private');t.parent.mkdir(parents=True,exist_ok=True);t.write_bytes(p.read_bytes())
for p in (root/'src').rglob('*.h'):
    if p.relative_to(root/'src').parts[0]=='Private':continue
    t=pub/p.relative_to(root/'src');t.parent.mkdir(parents=True,exist_ok=True);t.write_bytes(p.read_bytes())
# Renderer/codec deps not previously copied.
for name in ['WorldField/J1RenderOwner.h','WorldField/ContentAdmissionA.h','WorldField/RasterA2.h','WorldField/J3TransportLimits.h','WorldField/J3ReplicaOwnerA.h']:
    p=live/'Public'/name;t=pub/name;t.parent.mkdir(parents=True,exist_ok=True);t.write_bytes(p.read_bytes())
def rep(s,old,new):
    assert s.count(old)==1,(old,s.count(old))
    return s.replace(old,new,1)
patches=[]
def change(rel, transform):
    f=root/'candidate'/rel
    raw=f.read_bytes();s=raw.decode('utf-8-sig').replace('\r\n','\n');n=transform(s)
    f.write_text(n,encoding='utf-8',newline='\n')
    path='Plugins/AST_PWGv3/Source/AST_PWGv3/'+rel
    patches.append(''.join(difflib.unified_diff(s.splitlines(True),n.splitlines(True),'a/'+path,'b/'+path)))
    return hashlib.sha256(raw).hexdigest()
def owner(s):
    s=rep(s,'ready.ephemeralNoSave()','ready.preparedForCAS()')
    return rep(s,'    j1::Outcome beginInitial(','''    // Trusted cold-start replay only. The caller must supply a record decoded
    // by the exclusive F5 owner against this exact current root, before admission.
    // Reconstruct via the existing worker/store; no second mutable authority.
    j1::Outcome stageRecovered(const j1::BoundLease& expected,uint64_t epoch,
                               j1::Origin origin,const j1::FixtureLimits& limits)override{
        if(!onOwner()||poisoned_||pending_||!expected||!expected->source||!expected->finalRoot)
            return {Code::NotReady,{}};
        const auto base=field_->read();const auto& a=expected->id;const auto& c=a.content;
        if(!epoch||!activeSet_.accepts(origin)||limits.maxOwners!=activeSet_.owners().size()||
           limits.maxResidentChunks!=activeSet_.resident().size()||!limits.maxRuns||
           limits.maxRuns>activeSet_.maxRuns()||limits.maxCells<activeSet_.cells()||
           limits.maxPendingRequests!=1||c.origin!=origin||c.request.world!=base->config().world||
           c.request.fieldEpoch!=fieldEpoch_||c.request.domainEpoch!=epoch||
           expected->source->base!=base||expected->source->id!=c||
           c.baseTx!=base->transaction()||c.baseTx==UINT64_MAX||c.nextTx!=c.baseTx+1||
           expected->finalRoot->transaction()!=c.nextTx||expected->finalRoot->tick()!=a.activationTick||
           a.completedDomainTick==UINT64_MAX||a.activationTick!=a.completedDomainTick+1||
           a.activationTick<=base->tick()||a.nativeOutputFrame<0||c.job<=generation_)
            return {Code::Invalid,{}};
        if(active_){
            if(domainEpoch_!=epoch||origin_!=origin||active_->finalRoot!=base||
               !c.request.id||c.request.id<=highWater_||c.geometryRevision!=active_->id.content.geometryRevision+1)
                return {Code::Conflict,{}};
        }else if(c.baseTx||c.request.id||c.geometryRevision!=1||a.activationTick!=1||
                 (domainEpoch_&&domainEpoch_!=epoch))return {Code::Conflict,{}};
        try{
            j1::Request req;req.key=c.request;req.baseTransaction=c.baseTx;
            req.intentTick=a.completedDomainTick; // historical intent not a new authenticated player action
            if(c.baseTx){
                const auto side=activeSet_.side();
                for(auto key:activeSet_.owners()){
                    const auto& old=*base->chunks().at(key);
                    const auto& next=*expected->finalRoot->chunks().at(key);
                    for(uint16_t z=0;z<side;++z)for(uint16_t x=0;x<side;++x){
                        auto from=old.at(x,z),to=next.at(x,z);
                        if(from==to)continue;
                        auto m=base->registry().find(from);
                        if(!m||!m->solid||to||req.cells.size()>=MaxRequestCells)return {Code::Invalid,{}};
                        req.cells.push_back({{key,x,z},old.stamp(),from});
                    }
                }
                if(req.cells.empty())return {Code::Invalid,{}};
            }
            auto capture=field_->store_->captureForPreparation(base);
            auto available=availableContent();
            if(!capture||available<=ScratchReserve)return {Code::Backpressure,{}};
            auto output=work(*capture,req,origin,c.job,c.geometryRevision,available-ScratchReserve,limits,activeSet_);
            if(output.code!=Code::Ok||!output.content||output.content->id!=c)
                return {Code::Conflict,{}};
            Pending next;next.request=req;next.generation=c.job;
            next.deadline=Clock::now()+timeout_;
            next.mailbox=std::make_shared<Mailbox>();
            next.mailbox->output=std::move(output);next.mailbox->done.store(true,std::memory_order_release);
            domainEpoch_=epoch;origin_=origin;limits_=limits;generation_=c.job;
            highestSeen_=c.request.id;lastRequest_.reset();
            pending_.emplace(std::move(next));
            return {Code::Pending,{}};
        }catch(...){poisoned_=true;return {Code::Poisoned,{}};}
    }
    j1::Outcome beginInitial(''')
def boundary(s):
    s=rep(s,'#include "WorldField/ActiveSetA.h"','#include "WorldField/ActiveSetA.h"\n#include "WorldField/Persistence/F5CommitHooks.h"')
    s=rep(s,'    uint64_t serial=0;','    field::a2::f5::ICommitGate* durability=nullptr;\n    uint64_t serial=0;')
    s=rep(s,'bool mutated=false,committed=false;','bool mutated=false,committed=false,durableArmed=false;')
    s=rep(s,'            if(committed){poison();why=j::Code::Poisoned;}','            if(durableArmed){durability->abandoned();why=j::Code::Poisoned;}\n            if(committed){poison();why=j::Code::Poisoned;}')
    s=rep(s,'            const auto code=fieldOwner.commit(permit,*token);','''            if(durability){
                const auto durable=durability->before(permit,b);
                if(durable!=j::Code::Ok)return reject(durable);
                durableArmed=true;
            }
            const auto code=fieldOwner.commit(permit,*token);''')
    s=rep(s,'            j::CoordinatorAccess::close(permit);staging=false;return j::Code::Ok;','''            if(durability&&!durability->published(b,b->finalRoot))return reject(j::Code::Poisoned);
            durableArmed=false;
            j::CoordinatorAccess::close(permit);staging=false;return j::Code::Ok;''')
    s=rep(s,'field::a2::ActiveSet a=field::a2::ActiveSet::legacy()):','field::a2::ActiveSet a=field::a2::ActiveSet::legacy(),field::a2::f5::ICommitGate* gate=nullptr):')
    s=rep(s,'limits(l),activeSet(std::move(a)){','limits(l),activeSet(std::move(a)),durability(gate){')
    return s
def contract(s):
    s=rep(s,'// J1 only: explicit ephemeral sink, never a durability success claim.\n    bool ephemeralNoSave()const noexcept{return true;}','// Preparation receipts only. Durability, when configured, is checked by the\n    // sole joint coordinator after token seal and immediately before CAS.\n    bool preparedForCAS()const noexcept{return true;}')
    s=rep(s,'    virtual Outcome beginInitial(','    virtual Outcome stageRecovered(const BoundLease&,uint64_t,Origin,const FixtureLimits&){return {Code::Invalid,{}};}\n    virtual Outcome beginInitial(')
    return s
def runtime(s):
    s=rep(s,'    j::Root initial_;','    j::Root initial_;\n    field::a2::f5::ICommitGate* durability_=nullptr;\n    std::optional<j::ActivationId> replayExpected_;')
    s=rep(s,'public:\n    JointRuntime(','''    bool stageNextReplay(){
        if(!durability_||!durability_->replaying()||request_||replayExpected_)return false;
        auto record=durability_->nextReplay();
        if(!record||!record->bound||!record->bound->source)return false;
        const auto& id=record->bound->id;
        // A terrain-only bounded startup replay; never an attached rig, old
        // dynamic player save or arbitrary history/late-join reconstruction.
        // Fail closed on an excessive or differently mapped native timeline.
        if(id.activationTick>3600||(clock_&&id.completedDomainTick<clock_->tick()))return false;
        auto out=field_->stageRecovered(record->bound,id.content.request.domainEpoch,id.content.origin,limits_);
        if(out.code!=j::Code::Pending)return false;
        replayExpected_=id;request_=id.content.request;
        deadline_=Time::now()+Timeout;last_=j::Code::Pending;return true;
    }
public:
    JointRuntime(''')
    s=rep(s,'field::a2::ActiveSet active=field::a2::ActiveSet::legacy()):','field::a2::ActiveSet active=field::a2::ActiveSet::legacy(),field::a2::f5::ICommitGate* gate=nullptr):')
    s=rep(s,'initial_(std::move(initial)),limits_(limits),','initial_(std::move(initial)),durability_(gate),limits_(limits),')
    s=rep(s,'            auto out=field_->beginInitial(domainEpoch,origin,limits_);','''            if(durability_&&durability_->replaying()){
                if(!stageNextReplay()||replayExpected_->content.request.domainEpoch!=domainEpoch||
                   replayExpected_->content.request.fieldEpoch!=fieldEpoch||replayExpected_->content.origin!=origin){
                    fail();return false;
                }
                return true;
            }
            if(durability_&&!durability_->readyForAdmission()){fail();return false;}
            auto out=field_->beginInitial(domainEpoch,origin,limits_);''')
    s=rep(s,'            if(!request_)return present==','            if(!request_&&durability_&&durability_->replaying()&&!stageNextReplay()){fail();return last_;}\n            if(!request_)return present==')
    s=rep(s,'        try{boundary_=std::make_unique<JointBoundary>(clock,*field_,*renderer_,initial_,limits_,activeSet_);','        if(replayExpected_&&replayExpected_->nativeOutputFrame!=clock.nextNative()){fail();return false;}\n        try{boundary_=std::make_unique<JointBoundary>(clock,*field_,*renderer_,initial_,limits_,activeSet_,durability_);')
    s=rep(s,'return boundary_?boundary_->committed():nullptr;','return boundary_&&(!durability_||durability_->readyForAdmission())?boundary_->committed():nullptr;')
    s=rep(s,'return !pendingAttached_&&boundary_&&bool(boundary_->activeForGameplay());','return !pendingAttached_&&boundary_&&(!durability_||durability_->readyForAdmission())&&bool(boundary_->activeForGameplay());')
    s=rep(s,'return healthy()&&boundary_?&boundary_->w:nullptr;','return healthy()&&boundary_&&(!durability_||durability_->readyForAdmission())?&boundary_->w:nullptr;')
    s=rep(s,'        const bool candidate=renderReady_&&content_&&token_;','''        bool candidate=renderReady_&&content_&&token_;
        const bool replay=durability_&&durability_->replaying();
        if(replay){
            if(!replayExpected_||attachedProfile_||pendingAttached_||clock_->structuralOccupied()||
               clock_->tick()>replayExpected_->completedDomainTick){fail();return {j::Code::Poisoned};}
            if(clock_->tick()<replayExpected_->completedDomainTick)candidate=false;
            else if(!candidate||native!=replayExpected_->nativeOutputFrame){fail();return {j::Code::Poisoned};}
            clock_->inbox.erase(native); // no old or current player inputs during replay
        }''')
    s=rep(s,'        if(result.committed){\n            if(loss)','        if(replay&&candidate&&!result.committed){fail();return {j::Code::Poisoned};}\n        if(result.committed){\n            replayExpected_.reset();\n            if(loss)')
    s=rep(s,'        last_=result.code;\n        if(!result.stepped','        if(durability_&&!durability_->readyForAdmission())result.interactive=false;\n        last_=result.code;\n        if(!result.stepped')
    return s
manifest={'GP020GP030J1.h':change('Public/Integration/GP020GP030J1.h',contract),'JointRuntime32.h':change('Private/Physics2D/GP020Terrain/JointRuntime32.h',runtime),'J1FieldOwner.h':change('Public/WorldField/J1FieldOwner.h',owner),'JointBoundary32.h':change('Private/Physics2D/GP020Terrain/JointBoundary32.h',boundary)}
(root/'F5-joint-candidate.patch').write_text(''.join(patches),encoding='utf-8',newline='\n')
(root/'F5-joint-preimages.json').write_text(json.dumps(manifest,indent=2))
print(manifest)
