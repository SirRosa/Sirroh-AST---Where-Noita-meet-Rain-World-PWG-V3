#pragma once
#include "Persistence/PWGv3PersistenceCore.h"
#include <cmath>

namespace PWGv3Persistence
{
// Exact role/operation/fixture binding. Inputs are taken from the actual
// server-owned player and game states, not accepted as identity claims.
inline std::string WriterRoleReceiptKey(const std::string& kind,const std::string& operation,
    const std::string& connection,const std::string& world,const std::string& session,
    std::int32_t pawnEpoch,std::int32_t readyEpoch)
{
    if((kind!="host_save"&&kind!="client_denied")||!ValidId(operation)||!ValidId(connection)||
       !ValidId(world)||!ValidId(session)||pawnEpoch<=0||readyEpoch<0)return {};
    return kind+"|"+operation+"|"+connection+"|"+world+"|"+session+"|"+
        std::to_string(pawnEpoch)+"|"+std::to_string(readyEpoch);
}
inline bool WriterReceiptFresh(double firstSeenSeconds,double nowSeconds)
{
    return std::isfinite(firstSeenSeconds)&&std::isfinite(nowSeconds)&&
           firstSeenSeconds>=0.0&&nowSeconds>=firstSeenSeconds&&nowSeconds-firstSeenSeconds<=120.0;
}
// Read-only evidence of the actual result returned by Store.Save. This does
// not grant storage authority, authenticate a principal or admit gameplay.
inline bool ObserveCommittedHostSave(const Root& root, const Snapshot& snapshot,
                                     const Result& result, const PhysicalPolicy& policy)
{
    if(root.Role!="host" || result.Code!=Status::Ok || !result.Bytes ||
       result.Bytes>MaxBytes || ValidateRoot(root,policy)!=Status::Ok ||
       Validate(snapshot)!=Status::Ok) return false;
    const auto& file=result.PhysicalFile;
    const auto world=root.ActualSaved/"PWGv3Persistence"/"v1"/snapshot.WorldId;
    if(file.parent_path()!=world || !SafePhysical(file,policy)) return false;
    // The writer's generation naming rule; no pending, zero or alien file.
    const auto name=file.filename().native();
    const auto prefix=fs::path("snapshot-").native(), suffix=fs::path(".pwg").native();
    if(name.size()<=prefix.size()+suffix.size() ||
       name.compare(0,prefix.size(),prefix)!=0 ||
       name.compare(name.size()-suffix.size(),suffix.size(),suffix)!=0) return false;
    const auto number=name.substr(prefix.size(),name.size()-prefix.size()-suffix.size());
    if(number.empty() || number.size()>4 || number.front()=='0') return false;
    for(const auto c:number) if(c<'0'||c>'9') return false;
    auto pending=file; pending+=".pending";
    if(!SafePhysical(pending,policy)||!IsAbsent(pending)) return false;
    std::string expected;
    if(Encode(snapshot,expected)!=Status::Ok || expected.size()!=result.Bytes) return false;
    std::error_code ec;
    if(!fs::is_regular_file(file,ec)||ec||fs::file_size(file,ec)!=result.Bytes||ec) return false;
    std::ifstream input(file,std::ios::binary);
    if(!input) return false;
    std::string actual(result.Bytes,'\0');
    return bool(input.read(&actual[0],static_cast<std::streamsize>(actual.size()))) &&
           input.peek()==std::char_traits<char>::eof() && !input.bad() && actual==expected;
}
}
