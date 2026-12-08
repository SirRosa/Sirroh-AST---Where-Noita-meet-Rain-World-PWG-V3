// CP380: focused wire regression; does not execute old traversal suites.
#include "Physics2D/GP020Terrain/J3TraversalDependency32.h"
#include <iostream>
#include <cstdlib>
namespace C=d32::terrain::j3;
namespace TW=C::traversalwire;
namespace W=d32::wire;
namespace T=pwg::traversal;
#define CHECK(x) do{if(!(x)){std::cerr<<"FAIL line "<<__LINE__<<" "<<#x<<std::endl;return EXIT_FAILURE;}}while(false)
int main(){
    C::TerrainActionDependency d;
    d.scope={17,9,1,1};d.sequence=2;d.start=10;d.expires=20;
    d.definition=1;d.definitionRevision=1;d.asset=1;d.assetRevision=1;d.profile=6;
    d.initial=C::TerrainStartClip{1,0.,1.};
    C::NativeActionTarget32 n;
    auto& a=n.activation;auto& c=a.content;
    c.request={17,9,9,1};c.baseTx=0;c.nextTx=1;c.job=1;c.geometryRevision=1;
    c.origin={{0,0},1,2};c.digest[0]=1;
    a.completedDomainTick=0;a.activationTick=1;a.nativeOutputFrame=1;
    n.body={9,3};n.ref={T::Source::Body,3,9,1,1,.25};
    n.shapeRevision=1;n.capabilities=1;n.localAnchor={-20,10};
    d.nativeFront=n;
    constexpr auto Mode=W::TraversalReceipt::Version2Owners;
    CHECK(!TW::encode(d));
    const auto bytes=TW::encode(d,Mode);CHECK(bytes);
    CHECK(bytes->size()==TW::HeaderBytes+TW::StartBytes+TW::NativeFrontBytes);
    CHECK(!TW::decode(*bytes));CHECK(!TW::decodeReachPreview(*bytes));
    const auto decoded=TW::decode(*bytes,Mode);CHECK(decoded&&decoded->nativeFront);
    CHECK(decoded->nativeFront->body==n.body&&d32::sameRef(decoded->nativeFront->ref,n.ref));
    CHECK(decoded->nativeFront->activation==a&&decoded->nativeFront->capabilities==1);
    CHECK(decoded->nativeFront->localAnchor.x==-20&&decoded->nativeFront->localAnchor.z==10);
    CHECK(TW::encode(*decoded,Mode)==bytes);
    auto truncated=*bytes;truncated.pop_back();CHECK(!TW::decode(truncated,Mode));
    auto trailing=*bytes;trailing.push_back(0);CHECK(!TW::decode(trailing,Mode));
    auto bad=d;bad.nativeFront->ref.bundle=2;CHECK(!TW::encode(bad,Mode));
    bad=d;bad.nativeFront->body.epoch=8;CHECK(!TW::encode(bad,Mode));
    bad=d;bad.nativeFront->capabilities=0;CHECK(!TW::encode(bad,Mode));
    bad=d;bad.initial.reset();CHECK(!TW::encode(bad,Mode));
    bad=d;bad.nativeFront->ref.source=T::Source::Terrain;CHECK(!TW::encode(bad,Mode));
    bad=d;bad.targets[0].emplace();CHECK(!TW::encode(bad,Mode));
    bad=d;bad.nativeFront->ref={T::Source::POI,42,2,1,4,.5};
    const auto poi=TW::encode(bad,Mode);CHECK(poi);
    CHECK(!TW::decode(*poi));
    CHECK(TW::decode(*poi,Mode)->nativeFront->ref.owner==42);
    std::cout<<"NP10 native dependency wire focused checks passed\n";
    return EXIT_SUCCESS;
}
