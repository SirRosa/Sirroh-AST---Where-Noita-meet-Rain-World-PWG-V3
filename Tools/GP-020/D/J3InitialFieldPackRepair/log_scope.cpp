// Portable regression of exact corrected UE_LOG control flow.
// Models compound-block macro shape only, NOT actual UE compile.
#include <cstdint>
#include <vector>
#include <string>
#include <iostream>
using int64=int64_t;using int32=int32_t;
#define TEXT(x) x
#define UE_LOG(category,verbosity,format,...) { observed.emplace_back(format); }
struct ID{uint64_t transaction;};
struct HeaderType{ID id;};
static std::vector<std::string> run(bool packed,uint64_t tx){
    HeaderType Header{{tx}};
    std::vector<std::string> observed;
#include "CP105LogArms.inl"
    return observed;
}
int main(){
    auto a=run(true,1),b=run(true,2),c=run(false,1),d=run(false,2);
    if(a.size()!=1||a[0].find("J3_INITIAL_FIELD_UNPACK")!=0||
       b.size()!=1||b[0].find("J3_REPAIR_UNPACK")!=0||!c.empty()||!d.empty())return 1;
    std::cout<<"CP105_LOG_SCOPE_RESULT 4/4 PASS"<<std::endl;
}
