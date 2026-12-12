#include "Physics2D/GP020Terrain/J3J2ControlWire32.h"
#include "WorldField/ScaledFixtureA.h"
#include "WorldField/Visual/SceneMode.h"
#include <fstream>
#include <iostream>
namespace C=pwg::gp050::catchup;namespace F=pwg::field;namespace Q=F::a2::f5;namespace W=F::a2::j3wire;namespace T=d32::terrain::j3;namespace X=T::gp050join;namespace Ctrl=X::control;
Q::Bytes read(const Q::fs::path& p){std::ifstream in(p,std::ios::binary);if(!in)throw std::runtime_error("input");return Q::Bytes(std::istreambuf_iterator<char>(in),{});}
int main(int argc,char** argv){
 try{
 unsigned checks=0;auto check=[&](bool ok){if(!ok)throw std::runtime_error("check "+std::to_string(checks+1));++checks;};
 check(argc==2);Q::fs::path dir(argv[1]);
 auto reg=F::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,2500,20,3,0,true},{42,2,1,1000,10,1,0,true}});
 F::Config cfg;cfg.world=17;cfg.generatorVersion=1;cfg.generatorHash=F::visual::ShowcaseGeneratorHash;cfg.seed=847;
 auto active=F::a2::scaledfixture::SelectFixture(cfg,128);check(bool(reg)&&bool(active));
 W::Identity id{cfg,reg,1,1,{{0,0},1,2},*active,true};check(id.valid());
 auto raw=read(dir/"1.record");check(Q::sealed(raw));
 W::Reader reader{std::span<const uint8_t>(raw).subspan(176)};
 auto size=reader.u(4);check(reader.ok&&size<=reader.bytes.size()-reader.pos);
 auto packet=reader.bytes.subspan(reader.pos,size_t(size));
 auto initial=C::Codec::decode(packet,id,{},true);check(initial.status==W::Status::Ok&&bool(initial.value));
 auto decoded=Q::decode(raw,id,initial.value->bound()->source->base,{});check(bool(decoded));
 auto receipt=Q::decodeWitnessV2(read(dir/"1.manifest"),*reg);check(bool(receipt));
 X::Pin host{{pwg::gp050::ExactIdentity("J2-compact-test"),1,1,3,9},{1,{1,41},18},17,41,7,10};
 auto client=host;client.connection={};client.client={99};
 X::Ready ready{host,*receipt,decoded->bound->id,10};auto local=ready;local.pin=client;
 auto h=Ctrl::encodeReady(ready,id),c=Ctrl::encodeReady(local,id);check(h&&c&&*h==*c);
 X::Barrier b{ready,ready.content.activationTick+1,19,ready.content.nativeOutputFrame+1,T::payloadHash(Q::Bytes{1,2,3})};
 auto full=Ctrl::encodeBarrier(b,id),compact=Ctrl::encodeCompactBarrier(b,id);
 check(full&&compact&&compact->size()<full->size());
 auto got=Ctrl::decodeCompactBarrier(*compact,client,client.client,id,local);
 auto expected=b;expected.ready=local;check(got&&*got==expected);
 auto wrong=local;wrong.head.root[0]^=1;check(!Ctrl::decodeCompactBarrier(*compact,client,client.client,id,wrong));
 wrong=local;wrong.wireSerial++;check(!Ctrl::decodeCompactBarrier(*compact,client,client.client,id,wrong));
 check(!Ctrl::decodeCompactBarrier(*compact,client,X::ClientEndpoint{100},id,local));
 auto bad=*compact;bad[7]=1;check(!Ctrl::decodeCompactBarrier(bad,client,client.client,id,local));
 bad=*compact;bad[9+host.scope.session.bytes+64]^=1;check(!Ctrl::decodeCompactBarrier(bad,client,client.client,id,local));
 bad=*compact;bad.push_back(0);check(!Ctrl::decodeCompactBarrier(bad,client,client.client,id,local));
 for(size_t n=0;n<compact->size();++n)check(!Ctrl::decodeCompactBarrier(std::span<const uint8_t>(*compact).first(n),client,client.client,id,local));
 std::cout<<"CP74_COMPACT_PASS checks="<<checks<<" old_bytes="<<full->size()<<" new_bytes="<<compact->size()<<std::endl;
 return 0;
 }catch(const std::exception& e){std::cerr<<e.what()<<std::endl;return 2;}
}
