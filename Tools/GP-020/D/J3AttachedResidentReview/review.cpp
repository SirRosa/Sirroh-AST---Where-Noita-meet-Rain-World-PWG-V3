// Real canonical resident overhead fixture; still portable, no UE/MP.
#include "fixture.h"
#include "StageFootprint32.h"
using P=wire::Profile;
using namespace d32::topology;
// Read-only actual current owner data + independently committed coverage.
// No new field owner or solver. Reject unknown/non-derived coverage.
static bool clear(const hybrid::Descriptor& d,const j::Root& actual,const j::Root& coverage){
    auto boxes=hybrid::attachedFootprints(d);
    if(!boxes||!actual||!coverage||actual->config().world!=coverage->config().world||
       actual->config().side!=128||coverage->config().side!=128||
       uint64_t(actual->config().cellCmNumerator)!=10ULL*actual->config().cellCmDenominator||
       uint64_t(coverage->config().cellCmNumerator)!=10ULL*coverage->config().cellCmDenominator)return false;
    size_t visited=0,solid=0;
    for(const auto& b:*boxes){
        int64_t x0=int64_t(std::floor(b.bounds.lo.x/10)),x1=int64_t(std::floor(b.bounds.hi.x/10)),
                z0=int64_t(std::floor(b.bounds.lo.z/10)),z1=int64_t(std::floor(b.bounds.hi.z/10));
        for(auto z=z0;z<=z1;++z)for(auto x=x0;x<=x1;++x){
            if(++visited>65536)return false;
            auto sx=f::split(x,128),sz=f::split(z,128);f::Key key{sx.first,sz.first};
            if(!coverage->derivedReady(key))return false;
            auto a=actual->chunks().find(key),c=coverage->chunks().find(key);
            if(a==actual->chunks().end()||c==coverage->chunks().end()||a->second->stamp()!=c->second->stamp())return false;
            auto id=a->second->at(sx.second,sz.second);
            if(id!=c->second->at(sx.second,sz.second))return false;
            const auto* mat=actual->registry().find(id);if(!mat)return false;
            if(mat->solid){
                ++solid;auto dep=hybrid::solidCellPenetrationCm(b,{{float(x*10),float(z*10)},{float((x+1)*10),float((z+1)*10)}});
                if(!dep||*dep>.01f)return false;
            }
        }
    }
    std::cout<<"CP74 actual resident cells "<<visited<<" solid "<<solid<<"\n";return visited>0;
}
int main(){try{
    Fixture scout;check("canonical two-slab fixture installed",scout.init());
    auto legacy=scout.packet();check("actual canonical authority geometry",bool(legacy));
    auto active=scout.runtime->bundle();
    const terrain::FeatureBinding* feature=nullptr;XZ surface{};
    for(const auto& f:active->features){
        auto it=std::find_if(legacy->seed.segments.begin(),legacy->seed.segments.end(),[&](const auto& x){return x.key==f.key;});
        if(it!=legacy->seed.segments.end()&&std::abs(it->a.z-600)<.001f&&std::abs(it->b.z-600)<.001f&&
           it->b.x-it->a.x>100&&it->a.x<0){feature=&f;surface={(it->a.x+it->b.x)*.5f,it->a.z};break;}
    }
    check("actual overhead feature independently resolved",feature&&scout.runtime->support(feature->feature,active)==feature->key);
    hybrid::Descriptor d;d.epoch=9;d.first=10;d.group=7;d.generation=3;d.feature=61;d.geometryRevision=1;
    d.anchor={surface.x,surface.z-5};
    auto coverage=active->bound->finalRoot;
    check("entire authored rod/payload footprint is in verified derived cells",clear(d,coverage,coverage));
    auto buried=d;buried.anchor.z=605;
    check("buried rod against actual overhead rejected",!clear(buried,coverage,coverage));
    auto outside=d;outside.anchor.z=15;
    check("old CP72 below-derived footprint correctly rejected",!clear(outside,coverage,coverage));
    auto layout=hybrid::describe(d);check("authored layout",bool(layout));
    auto footprints=hybrid::attachedFootprints(d);
    check("payload lies in actual two-owner domain above floor",footprints&&(*footprints)[1].bounds.lo.z>30&&(*footprints)[1].bounds.hi.z<600);
    Fixture authority;
    check("actual staging owner clears exact cell bytes and actual pawn bounds before creating H",
        authority.init(500,[&](World& w,const j::Root& staging){
            if(!clear(d,staging,coverage))return false;
            for(const auto& b:*footprints)for(const auto& p:legacy->seed.bodies){
                if(p.shape!=Shape::Capsule||!w.bindingValid(p.key))return false;
                const auto pose=w.pose(p.key);
                if(b.bounds.lo.x<pose.p.x+p.half.x&&b.bounds.hi.x>pose.p.x-p.half.x&&
                   b.bounds.lo.z<pose.p.z+p.half.z&&b.bounds.hi.z>pose.p.z-p.half.z)return false;
            }
            return hybrid::stage(w,d,9);
        }));
    auto installed=authority.runtime->bundle();
    auto native=authority.runtime->support(feature->feature,installed);
    check("actual H world resolves same feature with independent native key",bool(native)&&native->id!=d.feature);
    auto reg=authority.registry();
    for(const auto& b:layout->bodies)reg.bodies.push_back(b.key);
    for(const auto& q:layout->joints)reg.joints.push_back(q.key);
    auto group=layout->group;group.id=d.group;group.kind=Assembly::HybridPendulum;reg.groups.push_back(group);
    auto contract=std::make_shared<const c::AttachedAdmission>(c::AttachedAdmission{
        installed->bound->id.content.request.world,installed->bound->id.content.request.fieldEpoch,9,
        installed->bound->id.content.origin.revision,{d.generation,*native},feature->feature,surface,group,layout->bodies,layout->joints});
    check("common authority admits actual overhead closure",authority.runtime->admitAttached(reg,257,*contract,roster,P::Attached,P::Attached));
    auto packet=authority.runtime->captureAttached(reg,257,roster,P::Attached,P::Attached);
    auto bytes=packet?wire::encode(*packet,P::Attached):std::nullopt;
    c::ClientDomain client(257,contract,P::Attached,P::Attached);
    auto local=scout.installed(c::FieldInstall::Snapshot);
    check("independent canonical client admits complete attached overhead domain",bytes&&client.receive(*bytes,roster,local)==c::Receive::Reseeded);
    check("no synthetic semantic ID used as actual native segment key",packet&&packet->assembly->anchorFeature==*native&&d.feature!=native->id);
    std::cout<<"CP74_RESIDENT_RESULT "<<total<<"/"<<total<<" PASS\n";return 0;
}catch(const std::exception& e){std::cerr<<"CP74_RESIDENT_ABORT "<<e.what()<<"\n";return 1;}}
