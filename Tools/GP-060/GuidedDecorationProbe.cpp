#include "WorldField/Plan/G6GuidedWindow.h"
#include "WorldField/Visual/D1DecorationSupport.h"
#include <iostream>
namespace G=pwg::gp060;namespace F=pwg::field;namespace D=F::visual::d1;namespace S=F::visual::showcase;
bool same(const S::Anchor& a,const S::Anchor& b){
 return a.kind==b.kind&&a.cell.chunk==b.cell.chunk&&a.cell.x==b.cell.x&&a.cell.z==b.cell.z&&
   a.x==b.x&&a.z==b.z&&a.width==b.width&&a.height==b.height&&a.salt==b.salt;
}
int main(){
 F::Config cfg{601,2,0x52363047454e31ULL,11,1,10,1,128};
 auto registry=F::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,2500,20,3,0,true},{42,2,1,1000,10,1,0,true}});
 auto biome=G::BiomeConfig::create({1,11,12,100,{7}},{2,21,22,400,{42}},1,180,90,540,0,true);
 auto active=F::a2::ActiveSet::create(cfg,{{-1,-1},{-1,0},{0,-1},{0,0}},512);
 auto shape=G::buildGuidedWindow128(cfg,*registry,*biome,1,1);if(!shape)return 1;
 int lift=0,reason=0;
 auto data=G::admitGuided128(cfg,registry,*shape,*active,1,1,lift,&reason);if(!data)return 2;
 auto field=F::FieldStore::create(cfg,registry,data->cells,active->fieldLimits());if(!field)return 3;
 auto p=field->prepare(field->read(),1,1,{},active->owners());
 if(p.error!=F::PublishError::None||field->commit(p.prepared,1)!=F::PublishError::None)return 4;
 auto root=field->read();auto model=D::BaselineDecorations::capture(*root);
 auto before=model?model->project(*root):std::nullopt;if(!before||before->size()<2)return 5;
 const auto grass=std::find_if(before->begin(),before->end(),[&](const auto& a){
   if(a.kind!=S::Kind::Grass||a.x<-900||a.x>-350||a.cell.z<2)return false;
   auto below=F::offset(a.cell,0,-1,128);return below&&S::occupied(*root,*below)==true;
 });
 if(grass==before->end())return 6;
 auto a=*grass;
 auto p2=field->prepare(root,2,2,{{root->chunks().at(a.cell.chunk)->stamp(),{{a.cell.x,a.cell.z,0}}}});
 if(p2.error!=F::PublishError::None||field->commit(p2.prepared,2)!=F::PublishError::None)return 7;
 auto live=field->read();auto after=model->project(*live);
 const auto recaptured=D::BaselineDecorations::capture(*root);
 auto rebuilt=recaptured?recaptured->project(*live):std::nullopt;
 if(!after||!rebuilt||after->size()!=rebuilt->size()||
    !std::equal(after->begin(),after->end(),rebuilt->begin(),same)||D::BaselineDecorations::capture(*live))return 8;
 const auto contains=[&](const auto& list,const auto& item){return std::any_of(list.begin(),list.end(),[&](const auto& x){return same(x,item);});};
 if(contains(*after,a)||after->size()>=before->size())return 9;
 for(const auto& x:*after)if(!contains(*before,x))return 10;
 int stable=0;
 for(const auto& x:*before)if(std::abs(x.x-a.x)>150.&&S::validAnchor(*live,x)){
     if(!contains(*after,x))return 11;
     ++stable;
 }
 if(!stable)return 12;
 // A separately committed ceiling cut must remove its own hanging root,
 // not just grass. Re-admit the same immutable field without the first cut.
 const auto hanging=std::find_if(before->begin(),before->end(),[](const auto& a){return a.kind==S::Kind::Root;});
 if(hanging==before->end())return 13;
 auto second=F::FieldStore::create(cfg,registry,data->cells,active->fieldLimits());
 if(!second)return 14;
 auto start=second->prepare(second->read(),1,1,{},active->owners());
 if(start.error!=F::PublishError::None||second->commit(start.prepared,1)!=F::PublishError::None)return 15;
 auto top=second->read();const auto hp=hanging->cell;
 auto cut=second->prepare(top,2,2,{{top->chunks().at(hp.chunk)->stamp(),{{hp.x,hp.z,0}}}});
 if(cut.error!=F::PublishError::None||second->commit(cut.prepared,2)!=F::PublishError::None)return 16;
 const auto roofAfter=model->project(*second->read());
 if(!roofAfter||contains(*roofAfter,*hanging)||roofAfter->size()>=before->size())return 17;
 std::cout<<"hanging_root_removed=1 ";
 const auto naive=S::decorations(*live);
 size_t rawNew=0;
 if(naive)for(const auto& x:*naive)if(contains(*after,x)==false&&std::abs(x.x-a.x)<35.&&x.z<a.z)++rawNew;
 std::cout<<"field="<<std::hex<<shape->fingerprint<<std::dec<<" base="<<before->size()<<" after="<<after->size()
     <<" removed="<<before->size()-after->size()<<" far_stable="<<stable<<" raw_near_lower="<<rawNew
     <<" reconstructed_equal=1 no_new_candidates=1 tx2_as_base_rejected=1\n";
 return 0;
}
