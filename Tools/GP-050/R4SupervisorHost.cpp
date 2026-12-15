// Standalone, independently operated Windows R4 authority. No elevation,
// installation, directory creation, ACL changes or WAL access. The operator
// must separately provision the protected namespace and service principal.
#include "WorldField/Persistence/F5DurableRotationSupervisor.h"
#include "WorldField/Persistence/F5RotationSupervisorWin32.h"
#include "WorldField/ScaledFixtureA.h"
#include "WorldField/Visual/SceneMode.h"
#include <aclapi.h>
#include <sddl.h>
#include <iostream>
#include <charconv>
#include <cwchar>
#include "R4ServiceLifecycle.h"
#include "R4TestVolume.h"
namespace F=pwg::field;namespace Q=F::a2::f5;namespace W=Q::W;
namespace S=Q::supervisorwin;
static const Q::fs::path Root=r4volume::DefaultRoot;
static const Q::fs::path Store=Root/"R4-Trust";
static bool trustedSid(PSID sid){
 return sid&&::IsValidSid(sid)&&
   (::IsWellKnownSid(sid,WinLocalSystemSid)||::IsWellKnownSid(sid,WinBuiltinAdministratorsSid));
}
static bool trustedAncestorSid(PSID sid){
 if(trustedSid(sid))return true;
 PSID raw=nullptr;
 if(!sid||!::ConvertStringSidToSidW(L"S-1-5-80-956008885-3418522649-1831038044-1853292631-2271478464",&raw))return false;
 const bool same=::EqualSid(raw,sid)!=FALSE;::LocalFree(raw);return same;
}
static bool exactUserSid(PSID sid){
 DWORD names=0,domains=0;SID_NAME_USE type{};
 ::LookupAccountSidW(nullptr,sid,nullptr,&names,nullptr,&domains,&type);
 if(!names||names>1024||domains>1024)return false;
 std::vector<wchar_t> name(names),domain(std::max(DWORD(1),domains));
 return ::LookupAccountSidW(nullptr,sid,name.data(),&names,domain.data(),&domains,&type)&&type==SidTypeUser;
}
static bool protectedAcl(const Q::fs::path& p,bool inside,bool root){
 PSID owner=nullptr;PACL dacl=nullptr;PSECURITY_DESCRIPTOR sd=nullptr;
 auto err=::GetNamedSecurityInfoW(const_cast<wchar_t*>(p.c_str()),SE_FILE_OBJECT,
    OWNER_SECURITY_INFORMATION|DACL_SECURITY_INFORMATION,&owner,nullptr,&dacl,nullptr,&sd);
 struct Release{PSECURITY_DESCRIPTOR p;~Release(){if(p)::LocalFree(p);}} release{sd};
 if(err!=ERROR_SUCCESS||!sd||!dacl||!::IsValidAcl(dacl))return false;
 if(!(inside?trustedSid(owner):trustedAncestorSid(owner)))return false;
 SECURITY_DESCRIPTOR_CONTROL ctrl{};DWORD rev=0;
 if(!::GetSecurityDescriptorControl(sd,&ctrl,&rev)||(root&&!(ctrl&SE_DACL_PROTECTED)))return false;
 // Inside the authority namespace ONLY SYSTEM/Admin may have allow ACEs.
 // On ancestors reject untrusted delete-child/ownership/DACL rights.
 for(DWORD i=0;i<dacl->AceCount;++i){
   void* raw=nullptr;if(!::GetAce(dacl,i,&raw)||!raw)return false;
   auto* head=static_cast<ACE_HEADER*>(raw);
   if(head->AceType==ACCESS_DENIED_ACE_TYPE)continue;
   if(head->AceType!=ACCESS_ALLOWED_ACE_TYPE)return false;
   auto* ace=static_cast<ACCESS_ALLOWED_ACE*>(raw);
   auto sid=reinterpret_cast<PSID>(&ace->SidStart);
   if(!::IsValidSid(sid))return false;
   if(inside?trustedSid(sid):trustedAncestorSid(sid))continue;
   if(inside)return false;
   if(!(head->AceFlags&INHERIT_ONLY_ACE)&&
     (ace->Mask&(GENERIC_ALL|DELETE|FILE_DELETE_CHILD|WRITE_DAC|WRITE_OWNER)))return false;
 }
 return true;
}
static bool physical(const Q::fs::path& p){
 if(!p.is_absolute()||p!=p.lexically_normal()||::GetDriveTypeW(p.root_path().c_str())!=DRIVE_FIXED)return false;
 bool inside=false;
 for(auto q=p;;q=q.parent_path()){if(q==Root){inside=true;break;}if(q==q.parent_path())break;}
 if(!inside&&p!=Root.parent_path()&&p!=Root.root_path())return false;
 auto a=::GetFileAttributesW(p.c_str());
 if(a==INVALID_FILE_ATTRIBUTES){
   auto e=::GetLastError();
   return inside&&p!=Root&&p!=Store&&(e==ERROR_FILE_NOT_FOUND||e==ERROR_PATH_NOT_FOUND);
 }
 return !(a&FILE_ATTRIBUTE_REPARSE_POINT)&&protectedAcl(p,inside,p==Root);
}
// The SCM ImagePath is the configuration (no mutable sidecar). Require a
// trusted owner and reject all untrusted configuration/ownership writers.
static bool protectedConfigAcl(PSECURITY_DESCRIPTOR sd,DWORD writes){
 PSID owner=nullptr;PACL acl=nullptr;BOOL present=FALSE,defaulted=FALSE;
 if(!sd||!::GetSecurityDescriptorOwner(sd,&owner,&defaulted)||!trustedAncestorSid(owner)||
    !::GetSecurityDescriptorDacl(sd,&present,&acl,&defaulted)||!present||!acl||!::IsValidAcl(acl))return false;
 for(DWORD i=0;i<acl->AceCount;++i){
   void* raw=nullptr;if(!::GetAce(acl,i,&raw)||!raw)return false;
   auto* head=static_cast<ACE_HEADER*>(raw);
   if(head->AceType==ACCESS_DENIED_ACE_TYPE)continue;
   if(head->AceType!=ACCESS_ALLOWED_ACE_TYPE)return false;
   auto* ace=static_cast<ACCESS_ALLOWED_ACE*>(raw);
   auto sid=reinterpret_cast<PSID>(&ace->SidStart);
   if(!::IsValidSid(sid))return false;
   if(!trustedAncestorSid(sid)&&!(head->AceFlags&INHERIT_ONLY_ACE)&&
      (ace->Mask&(writes|DELETE|WRITE_DAC|WRITE_OWNER|GENERIC_WRITE|GENERIC_ALL)))return false;
 }
 return true;
}
static bool protectedServiceConfig(const r4volume::Selection& selected,wchar_t** argv){
 const std::wstring name=L"PWG-R4-Test";
 struct ScHandle{SC_HANDLE h;~ScHandle(){if(h)::CloseServiceHandle(h);}};
 ScHandle scm{::OpenSCManagerW(nullptr,nullptr,SC_MANAGER_CONNECT)};
 if(!scm.h)return false;
 ScHandle service{::OpenServiceW(scm.h,name.c_str(),READ_CONTROL|SERVICE_QUERY_CONFIG)};
 if(!service.h)return false;
 DWORD needed=0;
 ::QueryServiceObjectSecurity(service.h,OWNER_SECURITY_INFORMATION|DACL_SECURITY_INFORMATION,nullptr,0,&needed);
 if(!needed||needed>65536)return false;
 std::vector<unsigned char> sd(needed);
 if(!::QueryServiceObjectSecurity(service.h,OWNER_SECURITY_INFORMATION|DACL_SECURITY_INFORMATION,sd.data(),needed,&needed)||
    !protectedConfigAcl(sd.data(),SERVICE_CHANGE_CONFIG))return false;
 needed=0;::QueryServiceConfigW(service.h,nullptr,0,&needed);
 if(!needed||needed>65536)return false;
 std::vector<unsigned char> buf(needed);auto* cfg=reinterpret_cast<QUERY_SERVICE_CONFIGW*>(buf.data());
 if(!::QueryServiceConfigW(service.h,cfg,needed,&needed)||cfg->dwServiceType!=SERVICE_WIN32_OWN_PROCESS||
    cfg->dwStartType!=SERVICE_DEMAND_START||!cfg->lpServiceStartName||!r4volume::eq(cfg->lpServiceStartName,L"LocalSystem")||
    !cfg->lpBinaryPathName)return false;
 std::wstring expected=L"\""+selected.exe().wstring()+L"\"";
 for(int i=1;i<11;++i){expected+=L" ";expected+=argv[i];}
 if(expected!=cfg->lpBinaryPathName)return false;
 // Check the actual SCM backing configuration key and its ancestors. No
 // registry writes or exemptions; failure leaves the service stopped.
 const wchar_t* keys[]={L"SYSTEM",L"SYSTEM\\CurrentControlSet",L"SYSTEM\\CurrentControlSet\\Services",
                       L"SYSTEM\\CurrentControlSet\\Services\\PWG-R4-Test"};
 for(const auto key:keys){
   HKEY handle=nullptr;
   if(::RegOpenKeyExW(HKEY_LOCAL_MACHINE,key,0,READ_CONTROL|KEY_QUERY_VALUE,&handle)!=ERROR_SUCCESS)return false;
   struct RegHandle{HKEY h;~RegHandle(){::RegCloseKey(h);}} reg{handle};
   PSECURITY_DESCRIPTOR raw=nullptr;
   const DWORD err=::GetSecurityInfo(handle,SE_REGISTRY_KEY,OWNER_SECURITY_INFORMATION|DACL_SECURITY_INFORMATION,
                                    nullptr,nullptr,nullptr,nullptr,&raw);
   struct Release{PSECURITY_DESCRIPTOR p;~Release(){if(p)::LocalFree(p);}} release{raw};
   if(err!=ERROR_SUCCESS||!protectedConfigAcl(raw,KEY_SET_VALUE|KEY_CREATE_SUB_KEY|KEY_CREATE_LINK))return false;
 }
 return true;
}
// Partition mode shares a disk with other volumes. Reject an untrusted
// raw-device writer; do not infer raw access protection from NTFS ACLs.
static bool protectedRawDevice(const std::wstring& name){
 r4volume::Handle h(::CreateFileW(name.c_str(),READ_CONTROL,FILE_SHARE_READ|FILE_SHARE_WRITE,
   nullptr,OPEN_EXISTING,0,nullptr));
 if(!h.valid())return false;
 PSECURITY_DESCRIPTOR raw=nullptr;
 const DWORD err=::GetSecurityInfo(h.value,SE_FILE_OBJECT,OWNER_SECURITY_INFORMATION|DACL_SECURITY_INFORMATION,
                                   nullptr,nullptr,nullptr,nullptr,&raw);
 struct Release{PSECURITY_DESCRIPTOR p;~Release(){if(p)::LocalFree(p);}} release{raw};
 return err==ERROR_SUCCESS&&protectedConfigAcl(raw,FILE_WRITE_DATA|FILE_APPEND_DATA|FILE_WRITE_EA|FILE_WRITE_ATTRIBUTES|FILE_DELETE_CHILD);
}
static std::optional<r4volume::Facts> observeTestVolume(const r4volume::Selection& selected){
 const auto root=selected.volumeRoot();
 auto f=r4volume::observe(selected,protectedAcl(root,true,true),r4volume::exactPath(selected,root));
 if(f&&selected.sharedPartition){
   const auto disk=L"\\\\.\\PhysicalDrive"+std::to_wstring(f->disk);
   f->rawProtected=protectedRawDevice(disk)&&protectedRawDevice(selected.guid.substr(0,selected.guid.size()-1));
   for(const auto drive:{L"C:\\",L"D:\\"}){
     auto guid=r4volume::mappedGuid(drive);
     auto extent=guid?r4volume::volumeExtent(*guid):std::nullopt;
     if(!extent||(extent->disk==f->disk&&!protectedRawDevice(guid->substr(0,guid->size()-1))))f->rawProtected=false;
   }
 }
 return f;
}
// The selected volume has a strictly protected root, unlike the default
// ancestor policy. The same ACL check is used for every descendant.
class TestBoundary {
 const r4volume::Selection selected_;
 const r4volume::Facts initial_;
 const std::string expectedConfig_;
 std::atomic<bool> denied_{false};
 bool fail(){denied_.store(true);return false;}
public:
 TestBoundary(r4volume::Selection selected,r4volume::Facts initial,std::string config):
   selected_(std::move(selected)),initial_(std::move(initial)),expectedConfig_(std::move(config)){}
 bool live(){
   if(denied_.load())return false;
   const auto root=selected_.volumeRoot();
   auto now=observeTestVolume(selected_);
   const Q::fs::path guidRoot(selected_.guid);
   if(!now||!r4volume::accepts(selected_,*now)||!r4volume::unchanged(initial_,*now)||
      !r4volume::exactPath(selected_,guidRoot)||!protectedAcl(guidRoot,true,true))return fail();
   const auto namespaceRoot=selected_.guidRoot(),exe=selected_.guidExe(),config=namespaceRoot/L"R4VolumeConfig.txt";
   if(!r4volume::exactPath(selected_,namespaceRoot)||!protectedAcl(namespaceRoot,true,true)||
      !r4volume::exactPath(selected_,exe)||!protectedAcl(exe,true,false)||
      !r4volume::exactPath(selected_,config)||!protectedAcl(config,true,false))return fail();
   std::error_code ec;
   if(!Q::fs::is_regular_file(config,ec)||ec||Q::fs::file_size(config,ec)!=expectedConfig_.size()||ec)return fail();
   std::string actual(expectedConfig_.size(),'\0');
   std::ifstream in(config,std::ios::binary);
   if(!in.read(actual.data(),static_cast<std::streamsize>(actual.size()))||
      in.peek()!=std::char_traits<char>::eof()||in.bad()||actual!=expectedConfig_)return fail();
   return true;
 }
 bool physical(const Q::fs::path& p){
   if(!live()||!p.is_absolute()||p!=p.lexically_normal())return fail();
   const auto root=selected_.guidRoot(),store=selected_.guidStore(),exe=selected_.guidExe();
   if(p==Q::fs::path(selected_.guid))return true;
   bool inside=false;
   for(auto q=p;;q=q.parent_path()){if(q==store){inside=true;break;}if(q==q.parent_path())break;}
   if(!inside&&p!=root&&p!=exe&&p!=root/L"R4VolumeConfig.txt")return fail();
   auto a=::GetFileAttributesW(p.c_str());
   if(a==INVALID_FILE_ATTRIBUTES){
     auto e=::GetLastError();
     if(inside&&p!=store&&e==ERROR_FILE_NOT_FOUND)return live();
     return fail();
   }
   if((a&FILE_ATTRIBUTE_REPARSE_POINT)||!r4volume::exactPath(selected_,p)||
      !protectedAcl(p,true,p==root))return fail();
   if((p==root||p==store)&&!(a&FILE_ATTRIBUTE_DIRECTORY))return fail();
   if(p==exe&&(a&FILE_ATTRIBUTE_DIRECTORY))return fail();
   return live();
 }
};
static std::optional<uint64_t> number(const wchar_t* p){
 std::string s;for(;*p;++p){if(*p<L'0'||*p>L'9')return {};s.push_back(char(*p));}
 uint64_t n=0;auto r=std::from_chars(s.data(),s.data()+s.size(),n);
 return r.ec==std::errc{}&&r.ptr==s.data()+s.size()?std::optional<uint64_t>(n):std::nullopt;
}
// The SCM service name and all authority configuration are fixed at process
// launch. SCM StartService arguments never override the configured identity.
static wchar_t ServiceName[]=L"PWG-R4-Test";
static void serviceEvent(const std::string& message,WORD type) noexcept {
 try {
   const std::wstring wide(message.begin(),message.end());
   HANDLE event=::RegisterEventSourceW(nullptr,ServiceName);
   if(!event)return;
   LPCWSTR strings[]={wide.c_str()};
   // No event-source registration, registry changes, or extra files.
   (void)::ReportEventW(event,type,0,1,nullptr,1,0,strings,nullptr);
   ::DeregisterEventSource(event);
 }catch(...){}
}
static void marker(const std::string& message,r4service::Control* service,WORD type=EVENTLOG_INFORMATION_TYPE){
 if(type==EVENTLOG_ERROR_TYPE)std::cerr<<message<<std::endl;
 else std::cout<<message<<std::endl;
 if(service)serviceEvent(message,type);
}
static int runAuthority(const std::wstring& mode,int argc,wchar_t** argv,r4service::Control* control){
 if(!S::systemProcess(::GetCurrentProcess())){marker("R4_AUTHORITY_DENIED service principal",control,EVENTLOG_ERROR_TYPE);return 3;}
 // Service entry additionally requires the genuine noninteractive session.
 if(control){DWORD session=0;if(!::ProcessIdToSessionId(::GetCurrentProcessId(),&session)||session!=0)return 3;}
 auto world=number(argv[2]),seed=number(argv[3]),epoch=number(argv[4]),side=number(argv[5]);
 if(!world||!*world||!seed||!epoch||!*epoch||!side||(*side!=128&&*side!=256))return 2;
 PSID raw=nullptr;if(!::ConvertStringSidToSidW(argv[6],&raw))return 2;
 struct ReleaseSid{PSID p;~ReleaseSid(){::LocalFree(p);}} host{raw};
 if(!::IsValidSid(raw)||trustedSid(raw)||!exactUserSid(raw))return 2;
 W::Identity id;id.config.world=*world;id.config.generatorVersion=1;id.config.generatorHash=F::visual::ShowcaseGeneratorHash;id.config.seed=*seed;
 id.fieldEpoch=id.domainEpoch=*epoch;id.origin={{0,0},1,2};
 id.registry=F::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,2500,20,3,0,true},{42,2,1,1000,10,1,0,true}});
 auto active=F::a2::scaledfixture::SelectFixture(id.config,uint16_t(*side));
 if(!active)return 2;id.active=*active;id.generalizedMaterials=true;
 Q::fs::path storePath=Store,guidVolumeRoot;
 Q::P::PhysicalPolicy policy=physical;
 std::unique_ptr<TestBoundary> boundary;
 if(argc==11){
   const std::wstring_view flag(argv[7]);
   if(!control||(flag!=L"--test-volume"&&flag!=L"--test-partition"))return 2;
   auto selected=r4volume::select(argv[8],argv[9],argv[10],flag==L"--test-partition");
   if(!selected)return 2;
   const auto volumeRoot=selected->volumeRoot();
   auto initial=observeTestVolume(*selected);
   if(!initial||!r4volume::accepts(*selected,*initial)){
     marker("R4_AUTHORITY_DENIED dedicated volume",control,EVENTLOG_ERROR_TYPE);return 4;
   }
   // Immutable sidecar on the same protected volume duplicates the exact
   // identity/configuration in ImagePath; mode alone may change while stopped.
   std::string config=selected->sharedPartition?"R4-SVC1-test-partition-v2\n":"R4-SVC1-test-volume-v1\n";
   for(int i=2;i<11;++i){
     if(i!=2)config+=' ';
     for(const wchar_t* c=argv[i];*c;++c){if(*c<32||*c>126)return 2;config+=char(*c);}
   }
   config+='\n';
   if(selected->sharedPartition)config+=r4volume::partitionBinding(*initial);
   boundary=std::make_unique<TestBoundary>(*selected,*initial,std::move(config));
   policy=[&](const Q::fs::path& path){return boundary->physical(path);};
   auto module=r4volume::modulePath();
   if(!module||!r4volume::exactPath(*selected,*module)||!r4volume::eq(module->wstring(),selected->exe().wstring())||
      !Q::SafeGuidVolumePhysical(selected->guidExe(),policy,selected->guidVolumeRoot())||!protectedServiceConfig(*selected,argv)){
     marker("R4_AUTHORITY_DENIED protected executable or SCM configuration",control,EVENTLOG_ERROR_TYPE);return 4;
   }
   storePath=selected->guidStore();
   guidVolumeRoot=selected->guidVolumeRoot();
 }
 const bool pathSafe=boundary?Q::SafeGuidVolumePhysical(storePath,policy,guidVolumeRoot):Q::P::SafePhysical(storePath,policy);
 if(!id.valid()||!pathSafe||!Q::fs::is_directory(storePath)){
   marker("R4_AUTHORITY_DENIED protected namespace",control,EVENTLOG_ERROR_TYPE);return 4;
 }
 if(control&&control->stopping())return 0;
 if(mode==L"preflight"){
   marker("R4_AUTHORITY_PREFLIGHT_READY",control);
   if(control)control->markReady();
   return 0;
 }
 Q::DurableRotationTrustSupervisor store(storePath,policy,id,guidVolumeRoot);
 if(mode==L"provision-fresh"){
   if(!store.ProvisionFresh())return 5;
   if(boundary&&!boundary->live())return 4;
   marker("R4_AUTHORITY_GENESIS_VERIFIED",control);
   if(control)control->markReady();
   return 0;
 }
 auto snapshot=store.Load(id);
 if(!snapshot||!Q::DecodeSupervisorSnapshot(*snapshot,id)){marker("R4_AUTHORITY_DENIED unprovisioned or invalid state",control,EVENTLOG_ERROR_TYPE);return 5;}
 if(boundary&&!boundary->live())return 4;
 if(control&&control->stopping())return 0;
 S::LocalAuthorityEndpoint endpoint;
 if(!endpoint.open(raw)){marker("R4_AUTHORITY_DENIED endpoint",control,EVENTLOG_ERROR_TYPE);return 6;}
 marker("R4_AUTHORITY_READY generation="+std::to_string(snapshot->generation),control);
 if(control)control->markReady();
 // Stop admits no new iterations after observing the request. An in-flight
 // bounded pipe exchange and any outstanding durable CAS drain naturally.
 // Store destruction waits for pending CAS work; never terminate its thread.
 while(!control||!control->stopping()){
   if(boundary&&!boundary->live())return 4;
   bool endpointFault=false;
   (void)endpoint.serveOne(id,store,1000,control?&endpointFault:nullptr);
   if(boundary&&!boundary->live())return 4;
   if(endpointFault){marker("R4_AUTHORITY_DENIED endpoint fault",control,EVENTLOG_ERROR_TYPE);return 6;}
 }
 return 0;
}

static wchar_t** ServiceArgs=nullptr;
static int ServiceArgc=0;
static std::wstring ServiceMode;
static std::atomic<int> ServiceExit{r4service::WorkerFailure};
struct ServiceContext {
 r4service::Control control;
 SERVICE_STATUS_HANDLE handle=nullptr;
 bool publish(r4service::Status s) const noexcept {
   SERVICE_STATUS st{};
   st.dwServiceType=SERVICE_WIN32_OWN_PROCESS;
   switch(s.phase){
     case r4service::Phase::StartPending:st.dwCurrentState=SERVICE_START_PENDING;break;
     case r4service::Phase::Running:
       st.dwCurrentState=SERVICE_RUNNING;st.dwControlsAccepted=SERVICE_ACCEPT_STOP|SERVICE_ACCEPT_SHUTDOWN;break;
     case r4service::Phase::StopPending:st.dwCurrentState=SERVICE_STOP_PENDING;break;
     case r4service::Phase::Stopped:st.dwCurrentState=SERVICE_STOPPED;break;
   }
   st.dwCheckPoint=s.checkpoint;
   st.dwWaitHint=s.checkpoint?10000:0;
   st.dwWin32ExitCode=s.result?ERROR_SERVICE_SPECIFIC_ERROR:ERROR_SUCCESS;
   st.dwServiceSpecificExitCode=DWORD(s.result);
   return ::SetServiceStatus(handle,&st)!=FALSE;
 }
};
static DWORD WINAPI serviceControl(DWORD code,DWORD,LPVOID,LPVOID context){
 auto& c=static_cast<ServiceContext*>(context)->control;
 switch(code){
   case SERVICE_CONTROL_STOP:case SERVICE_CONTROL_SHUTDOWN:c.requestStop();return NO_ERROR;
   case SERVICE_CONTROL_INTERROGATE:return NO_ERROR; // SCM retains the last published status.
   default:return ERROR_CALL_NOT_IMPLEMENTED;
 }
}
static void WINAPI serviceMain(DWORD argc,LPWSTR* argv){
 ServiceContext ctx;
 ctx.handle=::RegisterServiceCtrlHandlerExW(ServiceName,serviceControl,&ctx);
 if(!ctx.handle){ServiceExit=r4service::StatusFailure;return;}
 const bool exactStart=argc==1&&argv&&argv[0]&&_wcsicmp(argv[0],ServiceName)==0;
 const int result=r4service::run(ctx.control,[&](r4service::Control& c){
   if(!exactStart)return 2;
   return runAuthority(ServiceMode,ServiceArgc,ServiceArgs,&c);
 },[&](r4service::Status s){
   if(s.phase==r4service::Phase::Stopped){
     if(s.result)serviceEvent("R4_SERVICE_FAILED code="+std::to_string(s.result),EVENTLOG_ERROR_TYPE);
     else serviceEvent("R4_SERVICE_STOPPED code=0",EVENTLOG_INFORMATION_TYPE);
     ServiceExit=s.result;
   }
   return ctx.publish(s);
 });
 ServiceExit=result;
}
int wmain(int argc,wchar_t** argv){
 if(argc!=7&&argc!=11){
   std::cerr<<"R4 authority: mode world seed epoch side authorized-host-SID (preprovisioned namespace only)\n";
   return 2;
 }
 const std::wstring mode=argv[1];
 if(mode==L"serve"||mode==L"provision-fresh"||mode==L"preflight")
   return argc==7?runAuthority(mode,argc,argv,nullptr):2;
 if(mode!=L"service-serve"&&mode!=L"service-provision-fresh"&&mode!=L"service-preflight")return 2;
 // Do not invoke SCM or touch the namespace from a developer process.
 DWORD session=0;
 if(!S::systemProcess(::GetCurrentProcess())||!::ProcessIdToSessionId(::GetCurrentProcessId(),&session)||session!=0){
   std::cerr<<"R4_AUTHORITY_DENIED service principal\n";return 3;
 }
 if(argc==11){
   const std::wstring_view flag(argv[7]);
   if((flag!=L"--test-volume"&&flag!=L"--test-partition")||!r4volume::select(argv[8],argv[9],argv[10],flag==L"--test-partition"))return 2;
 }
 ServiceArgs=argv;ServiceArgc=argc;ServiceMode=mode.substr(8);
 SERVICE_TABLE_ENTRYW table[]={{ServiceName,serviceMain},{nullptr,nullptr}};
 if(!::StartServiceCtrlDispatcherW(table)){
   std::cerr<<"R4_SERVICE_DISPATCH_FAILED "<<::GetLastError()<<std::endl;
   return r4service::StatusFailure;
 }
 return ServiceExit.load();
}
