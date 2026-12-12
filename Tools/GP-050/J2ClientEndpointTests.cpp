// Changed-risk tests only: separate actual host identity and AP-local channel.
#include "Physics2D/GP020Terrain/J3J2PartBridge32.h"
#include <iostream>
namespace X=d32::terrain::j3::gp050join;
namespace T=d32::terrain::j3;
int main(){
    unsigned n=0;
    auto check=[&](bool ok){++n;if(!ok){std::cerr<<"FAIL "<<n<<"\n";std::exit(1);}};
    X::Pin host{{pwg::gp050::ExactIdentity("session"),7,7,9,13},{7,{1,2},3},51,4,8,1};
    auto ap=host;ap.connection={};ap.client={42};
    check(host.valid()&&host.serverEndpoint()&&!host.clientEndpoint());
    check(ap.valid()&&ap.clientEndpoint()&&!ap.serverEndpoint());
    check(host.observes(host.connection)&&!host.observes(ap.client));
    check(ap.observes(ap.client)&&!ap.observes(host.connection));
    check(!ap.observes(X::ClientEndpoint{43})&&!ap.observes(T::PeerConnection{}));
    auto mixed=host;mixed.client=ap.client;check(!mixed.valid());
    auto empty=ap;empty.client={};check(!empty.valid());
    auto wrong=host;wrong.connection.epoch=8;check(!wrong.valid());
    auto partial=ap;partial.connection.principal={1,0};check(!partial.valid());
    const X::control::PartAck ack{2,0};
    const auto a=X::control::encodePartAck(ap,ack),h=X::control::encodePartAck(host,ack);
    check(a&&h&&*a==*h);
    check(X::control::decodePartAck(*a,host,host.connection)==ack);
    check(X::control::decodePartAck(*h,ap,ap.client)==ack);
    check(!X::control::decodePartAck(*h,ap,host.connection));
    check(!X::control::decodePartAck(*a,host,ap.client));
    check(!X::control::decodePartAck(*h,ap,X::ClientEndpoint{43}));
    auto stale=ap;stale.scope.serial++;
    check(!X::control::decodePartAck(*h,stale,stale.client));
    stale=ap;stale.pawnGeneration++;
    check(!X::control::decodePartAck(*h,stale,stale.client));
    stale=ap;stale.scope.generation++;
    check(!X::control::decodePartAck(*h,stale,stale.client));
    check(!X::control::encodePartAck(mixed,ack));
    std::cout<<"J2_CLIENT_ENDPOINT_PASS "<<n<<" checks\n";
}
