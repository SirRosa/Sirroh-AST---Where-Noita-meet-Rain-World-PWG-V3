#pragma once
// Isolated GP040 Vault5 MP harness geometry. Same authentic contour as
// CP666 near the obstacle, with finite run-out to preserve J2 landmarks.
// No chooser, owner, measurement, input or admission changes.
namespace pwg::field::vault5fixture {
struct Layout {
    int front;
    int inward;
    static constexpr int approachTop=30;
    static constexpr int obstacleTop=120;
    static constexpr int rearFloor=-80;
    static constexpr int width=50;
    static constexpr int recessWidth=20;
    static constexpr int recessTop=50;
    static constexpr int pitEnd=190;
    constexpr int rear()const{return front+inward*width;}
    // Classify the cell midpoint so both mirrored grid profiles agree.
    constexpr int material(int x,int z,int cell)const {
        const int distance2=inward*(2*x+cell-2*front);
        const bool obstacle=distance2>0&&distance2<2*width;
        const bool pit=distance2>2*width&&distance2<2*pitEnd;
        const bool recess=obstacle&&distance2<2*recessWidth&&z>=approachTop&&z<recessTop;
        const int top=obstacle?obstacleTop:pit?rearFloor:approachTop;
        if(z>=top||recess)return 0;
        // Standard material partition at J2's unmodified floor landmarks.
        return obstacle||pit?7:(x<0?7:42);
    }
};
constexpr Layout select(bool autonomous){return {autonomous?210:-210,autonomous?1:-1};}
constexpr int sample(const Layout& l,int along,int z,int cell){
    const int x=l.inward>0?l.front+along:l.front-along-cell;
    return l.material(x,z,cell);
}
constexpr bool contour(const Layout& l,int cell){
    return (cell==5||cell==10)&&
        sample(l,-cell,Layout::approachTop-cell,cell)!=0&&
        sample(l,-cell,Layout::approachTop,cell)==0&&
        sample(l,0,Layout::obstacleTop-cell,cell)==7&&
        sample(l,0,Layout::obstacleTop,cell)==0&&
        sample(l,0,Layout::approachTop,cell)==0&&
        sample(l,Layout::recessWidth-cell,Layout::recessTop-cell,cell)==0&&
        sample(l,0,Layout::recessTop,cell)==7&&
        sample(l,Layout::recessWidth,Layout::approachTop,cell)==7&&
        sample(l,Layout::width-cell,Layout::approachTop,cell)==7&&
        sample(l,Layout::width,Layout::rearFloor-cell,cell)==7&&
        sample(l,Layout::width,Layout::rearFloor,cell)==0&&
        sample(l,Layout::width+50,Layout::rearFloor,cell)==0&&
        sample(l,Layout::pitEnd-cell,Layout::approachTop-cell,cell)==0&&
        sample(l,Layout::pitEnd,Layout::approachTop-cell,cell)!=0;
}
static_assert(contour(select(true),5)&&contour(select(true),10));
static_assert(contour(select(false),5)&&contour(select(false),10));
}
