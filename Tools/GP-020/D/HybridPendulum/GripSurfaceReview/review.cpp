// H geometry-only reciprocal witness against an actual Box2D rotating box.
// Same owner and exact H overlay; no AST provider or action authority.
#include "GripSurface32.h"
#include "AuthorityReceipt32.h"
#include <iostream>
using namespace d32;
using namespace d32::topology;
using namespace d32::hybrid;
static Key k(uint64_t i){return {9,i};}
static void check(const char* label,bool pass){
    std::cout<<(pass?"PASS ":"FAIL ")<<label<<std::endl;
    if(!pass)throw std::runtime_error(label);
}
int main(){try{
    Descriptor d;d.epoch=9;d.first=10;d.group=10;d.generation=3;d.feature=42;
    d.geometryRevision=2;d.anchor={0,450};
    World w(9,4,16*1024*1024,121);
    check("actual canonical two-pawn physical fixture",
        w.segment(k(1),{-5000,0},{5000,0})&&w.capsule(k(2),{-180,81},30,80,80)&&w.setPawn(k(2))&&
        w.capsule(k(3),{180,81},30,80,80)&&w.setPawn(k(3))&&stage(w,d,9));
    Session session(w,9,{k(2),k(3)});Coordinator clock(session,9,500);
    Registry reg;reg.geometryRevision=d.geometryRevision;reg.originId=1;reg.terrain={k(1)};
    reg.bodies={k(2),k(3),k(10),k(11),k(12)};reg.joints={k(13),k(14)};
    reg.groups={{d.group,Assembly::HybridPendulum,{k(10),k(11),k(12)},{k(13),k(14)}}};
    reg.members={{256,1,k(2),0,{k(2),0,0,false},0},{257,1,k(3),0,{k(3),0,0,false},0}};
    std::vector<Event> ev;
    unsigned samples=0;float maxNormal=0,maxTangent=0,maxPoint=0,maxVelocity=0,maxOmega=0;
    for(uint64_t frame=1;frame<=90&&samples<16;++frame){
        Input a{k(2),frame<=65?350.f:0.f,0,frame<=65},b{k(3),frame<=65?-350.f:0.f,0,frame<=65};
        auto n=clock.nextNative();
        if(clock.submit(n,a)!=SubmitResult::Accepted||clock.submit(n,b)!=SubmitResult::Accepted||!clock.advance(n,ev))
            throw std::runtime_error("common input");
        reg.members[0].last=a;reg.members[0].lastCommand=frame;
        reg.members[1].last=b;reg.members[1].lastCommand=frame;
        const auto actual=w.pose(k(12));
        if(std::abs(actual.omega)<=.05f)continue;
        maxOmega=std::max(maxOmega,std::abs(actual.omega));
        const auto body=w.nativeBody(k(12));
        b2ShapeId shape{};
        check("actual payload shape is one native polygon",
            b2Body_GetShapes(body,&shape,1)==1&&b2Shape_GetType(shape)==b2_polygonShape);
        const auto polygon=b2Shape_GetPolygon(shape);
        int face=-1;
        for(int i=0;i<polygon.count;++i)
            if(std::abs(polygon.normals[i].x)<.001f&&polygon.normals[i].y>.999f){
                if(face!=-1)throw std::runtime_error("ambiguous top face");face=i;
            }
        check("unique actual top-face normal",face>=0);
        const auto transform=b2Body_GetTransform(body);
        const auto normal=b2RotateVector(transform.q,polygon.normals[face]);
        const XZ tangent{normal.y,-normal.x};
        const auto before=w.stateHash();
        std::optional<GripSurfaceObservation> first[2];
        for(uint64_t recipient:{256ull,257ull}){
            const auto seed=AuthorityReceipt::capture(clock,reg,recipient);
            check("current actual authority receipt for recipient",seed&&seed->frame==w.tick());
            const CommittedIdentity id{d.epoch,w.tick(),w.rev(),d.geometryRevision,1,d.group,d.generation,d.feature,recipient,clock.origin()};
            const GripActorWitness actor{d.epoch,recipient,1,k(recipient==256?2:3)};
            for(uint8_t slot=0;slot<2;++slot){
                const GripKey key{d.group,d.generation,d.feature,k(12),slot};
                auto q=reviewGripSurface(d,*seed,id,Assembly::HybridPendulum,key,actor);
                check("actual role-bound semantic surface returned",bool(q));
                const auto p=b2Body_GetWorldPoint(body,meters(q->selection.grip.local));
                const auto v=cm(b2Body_GetWorldPointVelocity(body,p));
                const auto pos=cm(p);
                maxNormal=std::max(maxNormal,std::hypot(q->outwardNormal.x-normal.x,q->outwardNormal.z-normal.y));
                maxTangent=std::max(maxTangent,std::hypot(q->tangent.x-tangent.x,q->tangent.z-tangent.z));
                maxPoint=std::max(maxPoint,std::hypot(q->selection.grip.position.x-pos.x,q->selection.grip.position.z-pos.z));
                maxVelocity=std::max(maxVelocity,std::hypot(q->selection.grip.pointVelocity.x-v.x,q->selection.grip.pointVelocity.z-v.z));
                // Compare exact local corner against BOTH actual adjacent
                // polygon vertices of the top face, not only an authored box.
                const auto vertex=polygon.vertices[slot==0?((polygon.vertices[face].x<polygon.vertices[(face+1)%polygon.count].x)?face:(face+1)%polygon.count):((polygon.vertices[face].x>polygon.vertices[(face+1)%polygon.count].x)?face:(face+1)%polygon.count)];
                const auto local=meters(q->selection.grip.local);
                check("semantic slot corresponds to actual distinct native top corner",
                    b2Length(b2Sub(local,vertex))<=.0001f);
                if(recipient==256)first[slot]=q;
                else check("both role views share exact physical surface but distinct actor binding",
                    first[slot]&&first[slot]->selection.grip.key==q->selection.grip.key&&
                    nearXZ(first[slot]->selection.grip.position,q->selection.grip.position)&&
                    nearXZ(first[slot]->outwardNormal,q->outwardNormal)&&
                    first[slot]->selection.actor.capsule!=q->selection.actor.capsule);
                ++samples;
            }
            if(samples<=4){
                GripKey key{d.group,d.generation,d.feature,k(12),0};
                auto stale=id;--stale.frame;
                check("stale frame never becomes surface evidence",!reviewGripSurface(d,*seed,stale,Assembly::HybridPendulum,key,actor));
                ++key.generation;
                check("stale grip generation refused",!reviewGripSurface(d,*seed,id,Assembly::HybridPendulum,key,actor));
                --key.generation;key.slot=2;
                check("unregistered corner refused",!reviewGripSurface(d,*seed,id,Assembly::HybridPendulum,key,actor));
                key.slot=0;auto wrong=actor;wrong.player=recipient==256?257:256;
                check("cross-recipient actor refused",!reviewGripSurface(d,*seed,id,Assembly::HybridPendulum,key,wrong));
            }
        }
        check("surface observation leaves existing common world intact",w.stateHash()==before);
    }
    check("actual rotating surface samples and native point/normal agreement",
        samples>=4&&maxOmega>.05f&&maxNormal<=1.e-4f&&maxTangent<=1.e-4f&&maxPoint<=.01f&&maxVelocity<=.01f);
    std::cout<<"H_GRIP_SURFACE_RESULT PASS samples="<<samples<<" max_omega_radps="<<maxOmega
        <<" normal_error="<<maxNormal<<" tangent_error="<<maxTangent
        <<" point_error_cm="<<maxPoint<<" velocity_error_cmps="<<maxVelocity<<std::endl;
    return 0;
}catch(const std::exception& e){std::cerr<<"H_GRIP_SURFACE_ABORT "<<e.what()<<std::endl;return 1;}}
