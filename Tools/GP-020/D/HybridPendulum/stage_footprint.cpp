// Only authored initial placement; owner canonical cells, geometry and
// world identity are deliberately NOT replaced or simulated here.
#include "StageFootprint32.h"
#include <iostream>
using namespace d32;using namespace d32::hybrid;
int main(){
    int n=0,f=0;auto check=[&](const char* l,bool ok){++n;f+=!ok;std::cout<<(ok?"PASS ":"FAIL ")<<l<<"\n";};
    Descriptor d;d.epoch=9;d.first=10;d.group=7;d.generation=3;d.feature=1;d.geometryRevision=1;
    // CP72 fixed canonical field fixture generates floor z=20..30 cm,
    // derived owners -1/0 at z=0 with side128 and 10cm cells.
    const RectCm admitted{{-1280,0},{1280,1280}};
    d.anchor={-640,20};auto low=attachedFootprints(d);
    check("CP72 underside fixture valid descriptor but outside owner region",low&&!inside((*low)[0].bounds,admitted)&&!inside((*low)[1].bounds,admitted));
    if(low)std::cout<<"CP72_authored_payload_z="<<(*low)[1].bounds.lo.z<<","<<(*low)[1].bounds.hi.z<<"\n";
    // Hypothetical authored overhead underside, NOT actual field fixture.
    d.anchor={-640,650};auto high=attachedFootprints(d);
    check("overhead authored layout inside derived owner region",high&&inside((*high)[0].bounds,admitted)&&inside((*high)[1].bounds,admitted));
    if(!high)return 1;
    auto clear=solidCellPenetrationCm((*high)[0],{{-650,650},{-640,660}});
    check("flush top hinge contact no deep penetration",clear&&*clear<=.01f);
    auto deep=solidCellPenetrationCm((*high)[0],{{-645,490},{-635,500}});
    check("solid cell fully inside narrow rod detected",deep&&*deep>1);
    auto bob=solidCellPenetrationCm((*high)[1],{{-650,310},{-640,320}});
    check("solid cell fully inside payload detected",bob&&*bob>1);
    auto far=solidCellPenetrationCm((*high)[1],{{-650,20},{-640,30}});
    check("existing floor not inside overhead payload",far&&*far<=.01f);
    check("malformed cell refused",!solidCellPenetrationCm((*high)[1],{{-640,300},{-650,310}}));
    d.angle=.3f;auto tilted=attachedFootprints(d);
    check("rotated body bounds include actual rotated authored shape",tilted&&(*tilted)[0].bounds.hi.x-(*tilted)[0].bounds.lo.x>80);
    if(tilted){
        // Under a wide overhead face a rotated rod top corner intrudes;
        // test a bounded cell at the authored hinge (no universal clearance).
        auto p=solidCellPenetrationCm((*tilted)[0],{{-650,650},{-640,660}});
        check("rotated top corner intrusion measured",p&&*p>.01f);
        std::cout<<"rotated_hinge_cell_penetration_cm="<<(p?*p:-1)<<"\n";
    }
    d.rodContact=false;check("legacy noncontact descriptor refused",!attachedFootprints(d));
    std::cout<<"HYBRID_FOOTPRINT_RESULT "<<n-f<<"/"<<n<<(f?" FAIL":" PASS")<<"\n";return f?1:0;
}
