// Reuse the exact accepted fixture, not the prior test matrix.
#define main f5_previous_matrix_not_invoked
#include "../F5/Tests.cpp"
#undef main

static std::string hex_digest(const J::Digest& d){
    std::string out;
    for(auto byte:d){out+="0123456789abcdef"[byte>>4];out+="0123456789abcdef"[byte&15];}
    return out;
}
static void identity(const W::Identity& id,const Snapshot& root){
    std::cout<<"\"world\":"<<root.config().world
        <<",\"config_registry_hash\":\""<<hex_digest(W::identityHash(root.config(),root.registry()))
        <<"\",\"field_epoch\":"<<id.fieldEpoch<<",\"domain_epoch\":"<<id.domainEpoch;
}
static void head(uint64_t tx,uint64_t tick,const J::Digest& record,const J::Digest& root,const F::Ledger& ledger){
    std::cout<<",\"tx\":"<<tx<<",\"tick\":"<<tick
        <<",\"record_hash\":\""<<hex_digest(record)<<"\",\"root_hash\":\""<<hex_digest(root)
        <<"\",\"ledger\":["<<ledger[0]<<","<<ledger[1]<<"]";
}
int main(int argc,char** argv){
    CHECK(argc==3);
    const std::string mode=argv[1];
    const auto dir=F::fs::absolute(argv[2]).lexically_normal();
    Fixture f;
    F::Journal journal(dir,policy,f.id,f.anchor,true);
    if(mode=="produce"){
        CHECK(F::fs::is_empty(dir));
        for(auto from:{uint16_t(0),uint16_t(8)}){
            const auto prior=f.store->read();
            auto candidate=f.candidate(from,false);
            F::Receipt receipt;
            CHECK(journal.append(Server,prior,candidate,receipt)==F::Status::Ok);
            CHECK(receipt.tx==candidate->finalRoot->transaction());
            CHECK(receipt.root==W::rootHash(*candidate->finalRoot));
            CHECK(f.store->read()==prior);
            auto before=counts(*f.anchor),after=counts(*candidate->finalRoot);
            for(size_t i=0;i<2;++i)CHECK(before[i]==after[i]+receipt.ledger[i]);
            f.commitDeferred();
            std::cout<<"{\"kind\":\"receipt\",\"status\":\"Ok\",";
            identity(f.id,*f.store->read());
            head(receipt.tx,f.store->read()->tick(),receipt.record,receipt.root,receipt.ledger);
            std::cout<<"}\n";
        }
    }else if(mode=="recover"){
        // Fresh process, no candidate generation or live publication.
        const auto v=journal.recover(Server);
        CHECK(v.status==F::Status::Ok&&v.root);
        auto before=counts(*f.anchor),after=counts(*v.root);
        for(size_t i=0;i<2;++i)CHECK(before[i]==after[i]+v.ledger[i]);
        std::cout<<"{\"kind\":\"recover\",\"status\":\"Ok\",";
        identity(f.id,*v.root);
        head(v.root->transaction(),v.root->tick(),v.lastRecord,W::rootHash(*v.root),v.ledger);
        std::cout<<",\"tail\":"<<(v.tail?"true":"false")
            <<",\"needs_manifest\":"<<(v.needsManifest?"true":"false")
            <<",\"highest_request\":"<<v.highestRequest<<"}\n";
    }else CHECK(false);
    return 0;
}
