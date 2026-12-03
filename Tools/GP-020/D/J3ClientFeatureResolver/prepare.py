"""DEC-020 isolated portable resolver overlay on exact CP110 preimages.
Do not run in live UE project. Keep R07 reconstruction immutable.
"""
from pathlib import Path
import hashlib

BASE=Path("Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/GP020Terrain")
def blob(data):return hashlib.sha1(b"blob "+str(len(data)).encode()+b"\0"+data).hexdigest()
def replace(s,a,b):
    if s.count(a)!=1:raise RuntimeError("nonunique anchor: "+a)
    return s.replace(a,b,1)
def patch(name,pin,edits):
    p=BASE/name
    data=p.read_bytes()
    if blob(data)!=pin:raise RuntimeError("wrong preimage "+name)
    s=data.decode("utf-8")
    for a,b in edits:s=replace(s,a,b)
    p.write_bytes(s.encode("utf-8"))
    print("CP112_OVERLAY",name,pin,blob(p.read_bytes()))

def main():
    patch("J3ClientDomain32.h","d218b9f825fb5700bdf8a4736c0005681cbabaa8",[
        ("    std::vector<topology::Segment> runs_;","    struct ExactRun {j::FeatureKey feature;f::Run descriptor;topology::Segment shape;};\n    std::vector<ExactRun> runs_;"),
        ("                for(const auto& r:geometry.value->runs){","                for(size_t i=0;i<geometry.value->runs.size();++i){\n                    const auto& r=geometry.value->runs[i];const auto& d=contour->runs[i];"),
        ("                    out->runs_.push_back(s);","                    out->runs_.push_back({{id.request.fieldEpoch,key,manifest.halo,d.a,d.direction,id.origin.revision},d,s});"),
        ("sameShape(s,runs_[i])","sameShape(s,runs_[i].shape)"),
        ("    const j::BoundLease& bound()const noexcept{return bound_;}","""    static bool sameRun(const f::Run& a,const f::Run& b)noexcept{
        return a.ghostBefore==b.ghostBefore&&a.a==b.a&&a.b==b.b&&a.ghostAfter==b.ghostAfter&&a.direction==b.direction;
    }
    // Only the current accepted packet may supply an app key; geometry is derived locally.
    std::optional<Key> exactSegment(const j::FeatureKey& feature,const f::Run& descriptor,const wire::Packet& authority)const{
        if(!matches(authority))return {};
        const ExactRun* selected=nullptr;
        for(const auto& run:runs_)if(run.feature==feature){
            if(selected||!sameRun(run.descriptor,descriptor))return {};
            selected=&run;
        }
        if(!selected)return {};
        const topology::Segment* segment=nullptr;
        for(const auto& s:authority.seed.segments)if(sameShape(s,selected->shape)){
            if(segment)return {};
            segment=&s;
        }
        if(!segment||!segment->key.id||segment->key.epoch!=authority.seed.epoch)return {};
        return segment->key;
    }
    const j::BoundLease& bound()const noexcept{return bound_;}"""),
        ("    ContactView ground(Key k,const Roster& roster,const InstalledField& installed){","""    std::optional<Key> support(const j::BoundLease& lease,const j::FeatureKey& feature,const f::Run& run,
                               const Roster& roster,const InstalledField& installed){
        if(!lease||!checkLocal(roster,installed)||pending_||!geometry_||lease!=geometry_->bound())return {};
        const auto* packet=gate_.receipt();
        if(!packet)return {};
        auto key=geometry_->exactSegment(feature,run,*packet);
        if(!key||!world_->binding(*key))return {};
        // Confirm the same app-key segment still exists in the actual current local seed.
        const auto& live=world_->receipt();
        const auto current=std::find_if(live.segments.begin(),live.segments.end(),[&](const auto& s){return s.key==*key;});
        const auto auth=std::find_if(packet->seed.segments.begin(),packet->seed.segments.end(),[&](const auto& s){return s.key==*key;});
        if(current==live.segments.end()||auth==packet->seed.segments.end()||
           current->oneSided!=auth->oneSided||current->friction!=auth->friction||
           !wire::eq(current->a,auth->a)||!wire::eq(current->b,auth->b)||
           !wire::eq(current->ghostBefore,auth->ghostBefore)||!wire::eq(current->ghostAfter,auth->ghostAfter))return {};
        return key;
    }
    ContactView ground(Key k,const Roster& roster,const InstalledField& installed){""")
    ])
    patch("J3ReplicaDomain32.h","85ec2e0dc1cbe60a0efa49f9aa8fdc6bb5e567cf",[
        ("    ContactView ground(Key key,const Roster& roster){","""    std::optional<Key> support(const j::BoundLease& lease,const j::FeatureKey& feature,const f::Run& expected,const Roster& roster){
        if(!lease||!interactive()||!field_||lease!=committedBound()||lease->finalRoot!=committedRoot())return {};
        f::Run actual;
        if(!field_->resolveFeature(lease->finalRoot,feature,actual)||!GeometryClosure::sameRun(actual,expected))return {};
        return active_->support(lease,feature,actual,roster,installed());
    }
    ContactView ground(Key key,const Roster& roster){""")
    ])
    patch("J3ReplicaUE.h","69ac76989b2004ba9ceaa7514469b292c2b13a7e",[
        ("    d32::ContactView Ground(d32::Key Key,const C::Roster& Roster){","""    std::optional<d32::Key> Support(const J::BoundLease& Lease,const J::FeatureKey& Feature,const pwg::field::Run& Expected,const C::Roster& Roster){
        if(!IsInGameThread()||!Interactive()||!Lease||Lease!=Bound())return {};
        return Domain->support(Lease,Feature,Expected,Roster);
    }
    d32::ContactView Ground(d32::Key Key,const C::Roster& Roster){""")
    ])
if __name__=="__main__":main()
