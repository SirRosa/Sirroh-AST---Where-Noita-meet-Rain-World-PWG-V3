// Scoped C10 original zero-radius downward Beam trace in the existing native world.
// No shape creation, pose write, impulse, command or replication.
#pragma once
#include <box2d/box2d.h>
#include <cmath>

namespace d32 {
inline bool FirstNativeBeamHit32(b2BodyId Pawn,b2BodyId Beam,b2Vec2 Start,b2Vec2 Delta) {
    if(!b2Body_IsValid(Pawn)||!b2Body_IsValid(Beam)||B2_ID_EQUALS(Pawn,Beam)||
       !b2Body_IsEnabled(Pawn)||!b2Body_IsEnabled(Beam)||b2Body_GetType(Beam)!=b2_staticBody||
       !std::isfinite(Start.x)||!std::isfinite(Start.y)||!std::isfinite(Delta.x)||
       !std::isfinite(Delta.y)||Delta.x!=0.f||Delta.y>=0.f)return false;
    const auto World=b2Body_GetWorld(Pawn);
    if(b2StoreWorldId(World)!=b2StoreWorldId(b2Body_GetWorld(Beam)))return false;
    struct Query {
        b2BodyId pawn,beam;
        b2Vec2 start;
        bool overlap=false,invalid=false;
        float nearestBeam=2.f,nearestOther=2.f;
    } Q{Pawn,Beam,Start};
    // Native scope uses ordinary collision shapes. Ignore only the querying
    // pawn and nonblocking sensors. Test the start point too: ray casting
    // alone ignores initial overlap and could see through an enclosing body.
    const auto Filter=b2DefaultQueryFilter();
    b2World_OverlapAABB(World,Start,{{-.000001f,-.000001f},{.000001f,.000001f}},Filter,
        [](b2ShapeId Shape,void* Context)->bool{
            auto& C=*static_cast<Query*>(Context);
            if(!b2Shape_IsValid(Shape)){C.invalid=true;return false;}
            const auto Body=b2Shape_GetBody(Shape);
            if(!B2_ID_EQUALS(Body,C.pawn)&&!b2Shape_IsSensor(Shape)&&b2Shape_TestPoint(Shape,C.start)){
                C.overlap=true;return false;
            }
            return true;
        },&Q);
    if(Q.invalid||Q.overlap)return false;
    b2World_CastRay(World,Start,Delta,Filter,
        [](b2ShapeId Shape,b2Pos,b2Vec2 Normal,float Fraction,void* Context)->float{
            auto& C=*static_cast<Query*>(Context);
            if(!b2Shape_IsValid(Shape)||!std::isfinite(Fraction)||Fraction<0.f||Fraction>1.f||
               !std::isfinite(Normal.x)||!std::isfinite(Normal.y)){C.invalid=true;return 0.f;}
            const auto Body=b2Shape_GetBody(Shape);
            if(B2_ID_EQUALS(Body,C.pawn)||b2Shape_IsSensor(Shape))return 1.f;
            // Keep both minima; a competing hit at the same fraction is
            // ambiguous and must not depend on broadphase visitation order.
            auto& Nearest=(B2_ID_EQUALS(Body,C.beam)&&Normal.y>.99f)?C.nearestBeam:C.nearestOther;
            if(Fraction<Nearest)Nearest=Fraction;
            return 1.f;
        },&Q);
    return !Q.invalid&&Q.nearestBeam<=1.f&&Q.nearestBeam+1.e-6f<Q.nearestOther;
}
} // namespace d32
