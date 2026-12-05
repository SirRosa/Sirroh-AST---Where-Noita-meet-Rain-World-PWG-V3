#include "Persistence/PWGv3WriterCommitEvidence.h"
#include <iostream>
#include <stdexcept>
namespace P=PWGv3Persistence;
int main(int argc,char** argv)
{
    unsigned checks=0;
    auto check=[&](bool v,const char* label){if(!v)throw std::runtime_error(label);++checks;std::cout<<"PASS "<<label<<'\n';};
    if(argc!=2)return 2;
    const auto project=P::fs::absolute(argv[1]).lexically_normal();
    if(P::fs::exists(project)||!P::fs::create_directory(project))return 3;
    const auto rootFor=[&](const std::string& role) {
        P::Root r{project,project/"Saved"/"ChatGPT"/"PWGv3"/"GP-010"/"D12Offline"/"GP-010-B"/"roles"/role/"1"/"Saved","D12Offline",role,1};
        P::fs::create_directories(r.ActualSaved);return r;};
    const auto policy=[](const P::fs::path& p){return p.is_absolute();};
    const auto host=rootFor("host"),client=rootFor("client"),disabledRoot=rootFor("standalone");
    const std::string world(32,'1'),session(32,'2'),connection(32,'3'),profile(32,'4'),player(32,'5'),token(64,'a');
    P::Store store,remote,disabled;
    check(store.Open(P::Access::ServerInternal,true,host,world,session,policy)==P::Status::Ok,"host real store");
    check(remote.Open(P::Access::ServerInternal,true,client,world,session,policy)==P::Status::Denied,"client root denied");
    check(!P::fs::exists(client.ActualSaved/"PWGv3Persistence"),"client no world directory");
    check(store.IssueGrant(P::Access::ServerInternal,token,connection,profile,player)==P::Status::Ok,"offline fixture grant");
    check(store.RedeemGrant(P::Access::ServerInternal,token,connection)==P::Status::Ok,"offline fixture binding");
    check(store.RedeemGrant(P::Access::ServerInternal,token,connection)==P::Status::Denied,"grant replay denied");
    P::Snapshot s{world,session,"GP010A_Control",847,0,{{profile,player,100,200,0}}};
    check(disabled.Open(P::Access::ServerInternal,false,disabledRoot,world,session,policy)==P::Status::Ok,"disabled store opens");
    const auto disabledSave=disabled.Save(P::Access::ServerOperator,s);
    check(disabledSave.Code==P::Status::Disabled&&!P::fs::exists(disabledRoot.ActualSaved/"PWGv3Persistence"),"disabled store cannot write");
    const auto denial=store.Save(P::Access::Client,s);
    check(denial.Code==P::Status::Denied&&denial.Bytes==0&&denial.PhysicalFile.empty(),"real client access refusal");
    check(!P::ObserveCommittedHostSave(host,s,denial,policy),"denial cannot prove commit");
    const auto saved=store.Save(P::Access::ServerOperator,s);
    check(saved.Code==P::Status::Ok&&saved.Bytes>0,"real host commit");
    check(P::ObserveCommittedHostSave(host,s,saved,policy),"exact real file readback");
    auto wrong=s;wrong.Seed++;
    check(!P::ObserveCommittedHostSave(host,wrong,saved,policy),"different fixture payload denied");
    wrong=s;wrong.SessionId=std::string(32,'6');
    check(!P::ObserveCommittedHostSave(host,wrong,saved,policy),"different session denied");
    auto altered=saved;altered.Bytes++;
    check(!P::ObserveCommittedHostSave(host,s,altered,policy),"wrong byte count denied");
    check(!P::ObserveCommittedHostSave(client,s,saved,policy),"wrong role denied");
    altered=saved;altered.Code=P::Status::IoError;
    check(!P::ObserveCommittedHostSave(host,s,altered,policy),"failed result denied");
    altered=saved;altered.PhysicalFile=host.ActualSaved/"alien.pwg";
    check(!P::ObserveCommittedHostSave(host,s,altered,policy),"wrong destination denied");
    check(!P::ObserveCommittedHostSave(host,s,saved,[](const P::fs::path&){return false;}),"physical policy refusal");
    auto pending=saved.PhysicalFile;pending+=".pending";
    {std::ofstream f(pending,std::ios::binary);f<<"incomplete";}
    check(!P::ObserveCommittedHostSave(host,s,saved,policy),"pending generation denied");
    P::fs::remove(pending);
    check(P::ObserveCommittedHostSave(host,s,saved,policy),"commit remains after pending cleanup");
    {std::fstream f(saved.PhysicalFile,std::ios::binary|std::ios::in|std::ios::out);f.put('!');}
    check(!P::ObserveCommittedHostSave(host,s,saved,policy),"tampered committed bytes denied");
    std::cout<<"CHECKS "<<checks<<"/"<<checks<<'\n';
    return 0;
}
