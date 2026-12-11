#pragma once
#include "J3ClientDomain32.h"
namespace d32::terrain::j3 {
// Explicit opt-in authored body fixture, shared by the existing spawn owner
// and the local replica. This is not a general POI catalogue and is never
// constructed from a topology receipt. NP10 pilot uses the existing 30cm
// showcase floor, both scaled profiles and the fixed two-capsule roster.
struct AuthoredNativeBox32 {
    uint64_t id;
    XZ center,half;
    float mass;
    uint64_t capabilities;
};
inline constexpr std::array<AuthoredNativeBox32,2> AuthoredNativeBoxes32{{
    {3,{-700,150},{45,100},40,1},
    {4,{700,150},{45,100},160,1}
}};
inline std::optional<ObjectAdmission> authoredNativeBodyAdmission32(
        uint64_t world,uint64_t epoch,const Roster& roster,bool vaultRunFixture=false,bool extendedRunFixture=false){
    if(vaultRunFixture&&extendedRunFixture)return {};
    if(!world||!epoch||roster[0].capsule!=Key{epoch,1}||
       roster[1].capsule!=Key{epoch,2}||!roster[0].player||!roster[1].player||
       roster[0].player==roster[1].player||!roster[0].generation||!roster[1].generation)return {};
    ObjectAdmission out;out.world=world;out.fieldEpoch=epoch;out.domainEpoch=epoch;
    for(const auto& spec:AuthoredNativeBoxes32){
        const Key key{epoch,spec.id};
        const XZ half=cm(meters(spec.half));
        topology::Body body;body.key=key;body.shape=topology::Shape::Box;
        body.half=half;body.mass=spec.mass;body.friction=.25f;body.lock=false;
        // Explicit harness layout only: leave the original +/-700 cm
        // dynamic bodies untouched for the normal C13/Catch fixture.
        // Vault12's authored run-out extends beyond 700 cm.
        const XZ center=extendedRunFixture?XZ{spec.center.x<0?-1210.f:1210.f,spec.center.z}:
            vaultRunFixture?XZ{spec.center.x<0?-1120.f:1120.f,spec.center.z}:spec.center;
        body.pose.p=cm(meters(center));
        out.objects.push_back({{key,body.shape,half,1,spec.capabilities},body});
    }
    return out.valid()?std::optional<ObjectAdmission>(std::move(out)):std::nullopt;
}
inline std::optional<ObjectAdmission> authoredMovingPlatformAdmission32(uint64_t world,uint64_t epoch,const Roster& roster){
    auto out=authoredNativeBodyAdmission32(world,epoch,roster);if(!out)return {};
    out->objects.clear();topology::Body b;b.key={epoch,3};b.shape=topology::Shape::RidePlatform;b.half=cm(meters(ride32::half));b.mass=0;b.friction=.25f;b.lock=true;b.pose.p=ride32::initial;
    out->objects.push_back({{b.key,b.shape,b.half,1,0},b});return out->valid()?std::move(out):std::nullopt;
}
}
