#include "fixture.h"
#include "J3TransferWindow32.h"
#include "J3ExactReceipt32.h"
#include <chrono>
using TP=std::chrono::steady_clock::time_point;
static void transport(){
    using W=c::TransferWindow;using A=c::AckProgress;using R=c::TransferRecovery;using D=R::Admit;
    W window;
    check("zero and oversize transfers rejected",!window.begin(0,25)&&!window.begin(1,65));
    check("25-part measured startup payload window admitted",window.begin(1,25));
    unsigned rounds=0,parts=0;bool bound=true,acks=true;
    while(!window.complete()&&rounds<26){
        std::vector<uint16_t> batch;while(auto i=window.next())batch.push_back(*i);
        bound&=batch.size()<=4&&window.outstanding()<=4;
        if(batch.empty())break;
        ++rounds;
        for(auto index:batch){++parts;auto status=window.ack(1,index);acks&=status==(parts==25?A::Complete:A::Progress);}
    }
    check("25 parts finish in seven modeled ACK waves with 64 KiB cap",rounds==7&&parts==25&&bound&&acks&&window.complete());
    check("duplicate final ACK cannot grant extra credit",window.ack(1,24)==A::Ignored&&!window.next());
    window.retire();
    check("retired same serial cannot reopen",!window.begin(1,25)&&window.ack(1,0)==A::Ignored);
    check("fresh window exact ordering",window.begin(2,3)&&window.next()==0&&window.next()==1&&window.ack(2,1)==A::Invalid&&window.ack(3,0)==A::Invalid);
    check("old ACK does not release current outstanding",window.ack(1,0)==A::Ignored&&window.outstanding()==2);
    check("valid ACK and replay idempotent",window.ack(2,0)==A::Progress&&window.ack(2,0)==A::Ignored&&window.outstanding()==1);
    check("cannot install before all ACKs",!window.complete()&&window.ack(2,2)==A::Invalid);
    check("exact complete new transaction",window.next()==2&&window.ack(2,1)==A::Progress&&window.ack(2,2)==A::Complete&&window.complete());
    R recovery;
    TP now{};
    check("new session serial starts at one",recovery.classify(2)==D::Rejected&&recovery.start(1)&&recovery.classify(1)==D::Current);
    check("new serial cannot replace unfinished transfer",recovery.classify(2)==D::Rejected&&!recovery.start(2));
    check("explicit resync retires old serial once",recovery.request(now)&&!recovery.request(now)&&recovery.waiting()&&recovery.classify(1)==D::Stale);
    check("replacement wait bounded",!recovery.expired(now+std::chrono::seconds(9))&&recovery.expired(now+std::chrono::seconds(10)));
    check("replacement must be consecutive",!recovery.start(3)&&recovery.start(2)&&!recovery.waiting()&&recovery.classify(1)==D::Stale);
    check("second recovery allowed then limit",recovery.request(now)&&recovery.start(3)&&!recovery.request(now));
    recovery.installed();
    check("installation retires old serial and resets retry budget",recovery.classify(3)==D::Stale&&!recovery.request(now)&&recovery.start(4)&&recovery.request(now));
    recovery.close();
    check("closed generation cannot consume or reopen",recovery.classify(5)==D::Rejected&&!recovery.start(5)&&!recovery.request(now));
    // Simulate actual framing and corruption with queued parts from the old serial.
    std::vector<uint8_t> payload(c::PartMax*3+13,42);
    c::TransferId id{17,1,9,257,1,1,1};
    std::vector<std::pair<c::PartHeader,std::vector<uint8_t>>> fragments;
    bool emitted=c::emitField(id,payload,[&](auto h,auto b){fragments.emplace_back(h,std::vector<uint8_t>(b.begin(),b.end()));return true;});
    c::FieldAssembler assembler(id);R recover;using P=c::PartStatus;
    check("actual multi-part framing and recovery setup",emitted&&fragments.size()==4&&recover.start(1)&&assembler.accept(fragments[0].first,fragments[0].second,now)==P::Pending);
    auto conflict=fragments[0].second;conflict[0]^=1;
    check("corruption invalidates partial assembly",assembler.accept(fragments[0].first,conflict,now)==P::Conflict&&recover.request(now));
    assembler.discard();
    check("old queued fragments ignored during replacement wait",recover.classify(fragments[1].first.id.serial)==D::Stale&&recover.classify(fragments[3].first.id.serial)==D::Stale&&!assembler.take());
    check("fresh serial admitted without old data",recover.start(2));
    bool ok=true;for(size_t i=0;i<fragments.size();++i){auto h=fragments[i].first;h.id.serial=2;ok&=assembler.accept(h,fragments[i].second,now)==(i+1==fragments.size()?P::Complete:P::Pending);}
    check("complete replacement is exact original payload",ok&&assembler.take()==std::optional<std::vector<uint8_t>>(payload));
}
static void prediction(){
    Fixture server,local;
    check("independent native fixture",server.init()&&local.init()&&server.step(60)&&local.step(60));
    auto packet=server.packet();auto installed=local.installed(c::FieldInstall::Snapshot);
    auto bytes=packet?wire::encode(*packet):std::nullopt;
    c::ClientDomain domain(257);
    check("exact confirmation test initial authority",bytes&&domain.receive(*bytes,roster,installed)==c::Receive::Reseeded);
    c::ExactReceiptInbox inbox;
    // Confirm independently reconstructed exact native oracle receipts, not
    // forged local authority. Both worlds consume identical neutral inputs.
    auto oracle=topology::FrozenDomain::fromAuthority(packet->seed);
    check("separate solver oracle created",bool(oracle));
    const auto first=packet->seed.frame;
    bool advanced=true,confirmed=true,noRollback=true;
    std::optional<wire::Bytes> previous;
    for(uint64_t i=1;i<=93;++i){
        if(!domain.advance({k(2),0,0,false},roster,installed)||
           !oracle->step(first+i,{{k(1),0,0,false},{k(2),0,0,false}})){advanced=false;break;}
        if(i%9==0){
            auto a=wire::encode({packet->geometry,oracle->receipt()});
            auto predicted=wire::encode({packet->geometry,*domain.receipt()});
            const auto before=domain.receipt()->frame;
            if(!a||!predicted||!inbox.offer(before,*predicted,*a)||inbox.takeThrough(before-1)){confirmed=false;break;}
        }
        // Real historical receipt, three forward steps ahead of it. Exact
        // confirmation must not truncate those already retained native steps.
        if(i>=12&&i%9==3){
            const auto before=domain.receipt()->frame;const auto history=domain.frames();
            auto next=inbox.takeThrough(before);
            if(!next||!domain.confirmExact(*next,roster,installed)||domain.authority()->seed.frame!=before-3){confirmed=false;break;}
            noRollback&=domain.receipt()->frame==before&&domain.frames()==history;
            previous=std::move(next);
        }
    }
    check("93 real solver steps sustain original thirty-frame lead via lagged exact confirmations",advanced&&confirmed&&domain.receipt()->frame==first+93&&domain.authority()->seed.frame==first+90);
    check("confirmation never truncates history or changes current pose",noRollback);
    check("same frame mailbox replay cannot create new confirmation",previous&&!inbox.offer(first+90,*previous,*previous)&&!inbox.takeThrough(first+90));
    auto forged=*wire::decode(*previous);forged.seed.bodies[1].pose.p.x+=1;
    auto wrong=wire::encode(forged);
    check("changed predicted/authority bytes not offered",wrong&&!inbox.offer(first+91,*previous,*wrong));
    check("forged exact frame denied by native history",wrong&&!domain.confirmExact(*wrong,roster,installed)&&domain.authority()->seed.frame==first+90);
    check("old receipt cannot move confirmed watermark backwards",!domain.confirmExact(*bytes,roster,installed)&&domain.authority()->seed.frame==first+90);
    check("no fresh confirmed bytes cannot extend horizon",domain.confirmExact(*previous,roster,installed));
    bool lead=true;for(uint64_t i=3;i<c::ClientDomain::maxLead();++i)lead&=domain.advance({k(2),0,0,false},roster,installed);
    check("unchanged thirty-frame cap still enforced",lead&&!domain.advance({k(2),0,0,false},roster,installed)&&domain.receipt()->frame==first+120);
    auto lost=installed;lost.observedRender.reset();
    check("lost render witness closes confirmation path",!domain.confirmExact(*previous,roster,lost)&&!domain.ready());
    c::ClientDomain departed(257);
    check("new independent client test admission",departed.receive(*bytes,roster,installed)==c::Receive::Reseeded);
    auto wrongRoster=roster;++wrongRoster[1].generation;
    check("changed real generation closes old history",!departed.confirmExact(*bytes,wrongRoster,installed)&&!departed.ready()&&departed.receive(*bytes,roster,installed)==c::Receive::Rejected);
}
int main(){try{transport();prediction();std::cout<<"J3_FOLLOWTHROUGH_RESULT "<<total<<"/"<<total<<" PASS"<<std::endl;return 0;}catch(const std::exception& e){std::cerr<<"J3_FOLLOWTHROUGH_ABORT "<<e.what()<<std::endl;return 1;}}
