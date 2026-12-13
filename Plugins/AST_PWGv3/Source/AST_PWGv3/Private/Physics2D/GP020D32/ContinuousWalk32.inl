// Included in World32's private owner. Experimental, disabled by default.
// Continuous motion is integrated by the existing native solver; no root
// transform/velocity writes, contact fabrication, or animation-side authority.
    static float continuousBlend(float u){
        u=std::clamp(u,0.f,1.f);return u*u*u*(10.f+u*(-15.f+6.f*u));
    }
    static float continuousDerivative(float u){
        u=std::clamp(u,0.f,1.f);return 30.f*u*u*(1.f-u)*(1.f-u);
    }
    static float continuousHeight(const ContinuousStepState& p,float u){
        u=std::clamp(u,0.f,1.f);
        if(p.kind==4)return continuousBlend(u<=.5f?2.f*u:2.f*(1.f-u));
        return p.kind==1?1.f-std::pow(1.f-u,float(p.curvePower)):continuousBlend(u);
    }
    static float continuousSlope(const ContinuousStepState& p,float u){
        u=std::clamp(u,0.f,1.f);
        if(p.kind==4)return (u<=.5f?2.f:-2.f)*continuousDerivative(u<=.5f?2.f*u:2.f*(1.f-u));
        return p.kind==1?float(p.curvePower)*std::pow(1.f-u,float(p.curvePower-1)):continuousDerivative(u);
    }
    static float continuousTargetHeight(const ContinuousStepState& p){return p.base+(p.kind==4?0.f:p.rise);}
    static float continuousSpeedLimit(float span,float rise,uint8_t kind){
        // A bump climbs and descends in a single stride; use the half-span
        // acceleration limit rather than treating it as one upward step.
        const float travel=kind==4?span*.5f:span;
        return travel*std::sqrt(9.81f/(6.f*std::max(.025f,std::abs(rise))))*.95f;
    }
    bool continuousFloor(b2BodyId pawn,b2Filter filter,float x,float base,float& z,Key& key,float depth=.55f)const{
        struct Q{b2BodyId pawn;b2Filter filter;float fraction=2.f;Key key{};bool blocked=false;};
        Q q{pawn,filter};
        b2World_CastRay(w,{x,base+.52f},{0,-depth},b2QueryFilter{filter.categoryBits,filter.maskBits},
            [](b2ShapeId shape,b2Pos,b2Vec2 n,float f,void* raw)->float{
                auto& q=*static_cast<Q*>(raw);
                const auto body=b2Shape_GetBody(shape);
                if(B2_ID_EQUALS(body,q.pawn)||b2Shape_IsSensor(shape))return -1.f;
                const auto shapeFilter=b2Shape_GetFilter(shape);
                if(!(shapeFilter.maskBits&q.filter.categoryBits)||!(q.filter.maskBits&shapeFilter.categoryBits))return -1.f;
                const auto* r=static_cast<const Record*>(b2Shape_GetUserData(shape));
                const bool valid=r&&b2Body_GetType(body)==b2_staticBody&&n.y>=.7f&&f>0.f;
                if(f<q.fraction-1.e-6f){q.fraction=f;q.key=valid?r->key:Key{};q.blocked=!valid;}
                else if(std::abs(f-q.fraction)<=1.e-6f){
                    q.blocked|=!valid;
                    if(valid&&(!q.key.id||r->key.id<q.key.id))q.key=r->key;
                }
                return 1.f;
            },&q);
        if(q.fraction>1||q.blocked||!q.key.id)return false;
        z=base+.52f-depth*q.fraction;key=q.key;return std::isfinite(z);
    }
    bool continuousClear(b2BodyId pawn,b2Filter filter,const b2Capsule& cap,b2Vec2 a,b2Vec2 b)const{
        const b2Vec2 points[]={cap.center1,cap.center2};
        const auto proxy=b2MakeProxy(points,2,cap.radius-stepSkin);
        return stepCapsuleCast(pawn,filter,proxy,a,b2Sub(b,a)).fraction>=.99f;
    }
    bool continuousStateValid(const ContinuousStepState& p,const b2Capsule& cap,b2Vec2 pos)const{
        if(p.phase<1||p.phase>2||p.kind>4||p.stance>1||(p.phase==2&&p.stance!=1)||p.geometry!=revision||p.ticks>1200||
           p.lower.epoch!=epoch||p.upper.epoch!=epoch||!p.lower.id||!p.upper.id||
           !find(p.lower)||!find(p.upper)||p.lower==p.upper||
           (p.dir!=1.f&&p.dir!=-1.f))return false;
        for(float x:{p.start,p.edge,p.base,p.rise,p.lowerX,p.upperX,p.speedLimit,p.half,p.lowerHeight,pos.x,pos.y})
            if(!std::isfinite(x))return false;
        const float span=(p.edge-p.start)*p.dir;
        const float half=cap.radius+.5f*b2Length(b2Sub(cap.center2,cap.center1));
        const float stepLimit=std::min(.40f,half*.48f);
        const bool geometry=p.kind==4?
            (p.curvePower==0&&span>=.60f&&span<=1.21f&&std::abs(p.lowerHeight-p.base)<.001f&&
             std::abs(p.lowerX-(p.start+p.dir*.05f))<.001f&&std::abs(p.upperX-(p.edge+p.dir*.08f))<.001f&&p.rise<=.22f):
            p.kind==3?
            (p.curvePower==0&&span>=.15f&&span<=1.21f&&std::abs(p.lowerHeight-p.base)<.001f&&
             (p.lowerX-p.start)*p.dir>=-.001f&&(p.lowerX-p.start)*p.dir<=.20f&&
             std::abs(p.upperX-(p.edge+p.dir*.08f))<.001f):
            p.kind==2?
            (p.curvePower==0&&span>=.54f&&span<=.86f&&std::abs(p.lowerHeight-p.base)<.001f&&
             std::abs(p.lowerX-(p.start-p.dir*.10f))<.001f&&std::abs(p.upperX-(p.edge+p.dir*.08f))<.001f):
            p.kind==0?
            (p.curvePower==0&&span>=.54f&&span<=1.21f&&std::abs(p.lowerHeight-p.base)<.001f&&
             std::abs(p.lowerX-(p.start+p.dir*.05f))<.001f&&std::abs(p.upperX-(p.edge+p.dir*.08f))<.001f):
            (p.curvePower>=3&&p.curvePower<=10&&span>=.15f&&span<=.65f&&
             (p.start-p.lowerX)*p.dir>=-.001f&&(p.start-p.lowerX)*p.dir<=.60f&&
             std::abs(p.upperX-p.edge)<.001f&&p.lowerHeight>=p.base-.03f&&p.lowerHeight<=p.base+stepLimit+.002f);
        return geometry&&cap.radius>=.10f&&half>=.5f&&std::abs(p.half-half)<.001f&&
            (p.kind==3|| (p.kind==2?p.rise<=-.025f:p.rise>=.025f))&&std::abs(p.rise)<=stepLimit+.002f&&
            p.speedLimit>0.f&&p.speedLimit<=(p.kind==1?.60f:continuousSpeedLimit(span,p.rise,p.kind))+.001f&&
            (pos.x-p.start)*p.dir>=-6.5f&&(pos.x-p.edge)*p.dir<.6f&&
            pos.y-half>=std::min(p.base,p.base+p.rise)-.05f&&pos.y-half<=std::max(p.base,p.base+p.rise)+.12f;
    }
    bool continuousAnchors(const ContinuousStepState& p,b2BodyId pawn,b2Filter filter)const{
        float lowZ=0,highZ=0;Key a{},b{};
        return p.geometry==revision&&continuousFloor(pawn,filter,p.lowerX,p.base,lowZ,a)&&
            continuousFloor(pawn,filter,p.upperX,p.base,highZ,b,p.kind>=2?.96f:.55f)&&a==p.lower&&b==p.upper&&
            std::abs(lowZ-p.lowerHeight)<=.01f&&std::abs(highZ-continuousTargetHeight(p))<=.01f;
    }
    bool acquireContinuous(Intent& in,b2BodyId pawn,const Support& s,const b2Capsule& cap,b2Filter filter)const{
        if(B2_IS_NULL(s.body)||b2Body_GetType(s.body)!=b2_staticBody||s.normal.y<.7f)return false;
        const auto pos=b2Body_GetPosition(pawn),v=b2Body_GetLinearVelocity(pawn);
        const float half=cap.radius+.5f*b2Length(b2Sub(cap.center2,cap.center1));
        const float speed=std::abs(in.relativeSpeedCm)*.01f,dir=in.relativeSpeedCm>0?1.f:-1.f;
        if(cap.radius<.10f||half<.5f||v.x*dir<-.05f||std::abs(v.y)>.25f)return false;
        float base=0;Key k{};
        if(!continuousFloor(pawn,filter,pos.x,pos.y-half,base,k)||std::abs(base-(pos.y-half))>.02f)return false;
        const float horizon=std::min(6.2f,std::max(.90f,std::max(speed,std::abs(v.x))*.62f));
        float top=0,lo=0,hi=0;
        for(float d=.06f;d<=horizon;d+=.03f){
            float z=0;Key key{};
            if(!continuousFloor(pawn,filter,pos.x+dir*d,base,z,key))return false;
            if(z-base>.025f){top=z;hi=d;lo=d-.03f;break;}
        }
        const float rise=top-base,stepLimit=std::min(.40f,half*.48f);
        if(!hi||rise>stepLimit+.002f||hi<.55f)return false;
        for(int i=0;i<8;++i){
            float z=0,m=(hi+lo)*.5f;Key key{};
            if(!continuousFloor(pawn,filter,pos.x+dir*m,base,z,key))return false;
            if(z-base>.025f)hi=m;else lo=m;
        }
        // Preview the next two foot lengths, including successive voxel
        // risers. A tread must admit the complete swept capsule, not just
        // its center. Prefer a single reachable stride over a collision at
        // the next adjacent cell. Retain the single-step candidate last.
        struct Tread{float edge,rise;};
        std::vector<Tread> candidates{{hi,rise}};
        float previous=rise;
        for(float dx=.04f;dx<=.64f;dx+=.02f){
            float z=0;Key key{};
            if(!continuousFloor(pawn,filter,pos.x+dir*(hi+dx),base,z,key))break;
            const float h=z-base;
            if(h<previous-.015f||h>stepLimit+.002f)break;
            if(h>previous+.025f){
                candidates.push_back({hi+dx-.02f,h});previous=h;
            }
        }
        for(auto it=candidates.rbegin();it!=candidates.rend();++it){
            const float climb=it->rise;
            const float shortest=.55f+.75f*climb;
            for(float extra:{0.f,.10f,.20f,.30f,.35f}){
            const float span=std::min(it->edge,shortest+extra);
            ContinuousStepState p{};
            p.phase=1;p.geometry=revision;p.edge=pos.x+dir*it->edge;p.start=p.edge-dir*span;
            p.base=base;p.rise=climb;p.dir=dir;p.half=half;p.lowerHeight=base;
            p.lowerX=p.start+dir*.05f;p.upperX=p.edge+dir*.08f;
            p.speedLimit=std::min(speed,span*std::sqrt(9.81f/(6.f*climb))*.95f);
            float a=0,b=0;
            if(!continuousFloor(pawn,filter,p.lowerX,base,a,p.lower)||
               !continuousFloor(pawn,filter,p.upperX,base,b,p.upper)||
               std::abs(a-base)>.01f||std::abs(b-(base+climb))>.01f||!continuousStateValid(p,cap,pos))continue;
            b2Vec2 last{p.start,base+half+.003f};
            if(!continuousClear(pawn,filter,cap,pos,last))continue;
            bool clear=true;
            for(int i=1;i<=32;++i){
                const float u=float(i)/32.f;
                b2Vec2 next{p.start+(p.edge-p.start)*u,base+half+climb*continuousBlend(u)+.003f};
                if(!continuousClear(pawn,filter,cap,last,next)){clear=false;break;}
                last=next;
            }
            if(clear){
                bool reachable=true;
                for(int i=0;i<=32;++i){
                    const float u=float(i)/32;
                    const b2Vec2 root{p.start+(p.edge-p.start)*u,p.base+p.half+p.rise*continuousHeight(p,u)};
                    if(!continuousReach(root,p.lowerX,p.lowerHeight,p.half)&&!continuousReach(root,p.upperX,p.base+p.rise,p.half)){reachable=false;break;}
                }
                if(reachable){
                    // Slow before a short landing, not after hitting its
                    // next riser. Query only the same actual static field.
                    for(float d=.12f;d<=.55f;d+=.03f){
                        float nextZ=0;Key nextKey{};
                        if(!continuousFloor(pawn,filter,p.edge+dir*d,base+climb,nextZ,nextKey,.96f))break;
                        if(nextZ>base+climb+.025f&&nextZ-base<=stepLimit+.002f){
                            p.speedLimit=std::min(p.speedLimit,.75f);break;
                        }
                    }
                    in.step=p;return true;
                }
            }
            }
        }
        return false;
    }
    // A very narrow protrusion is a step-over, not a landing on an
    // impossible five-centimetre tread. Survey the actual obstacle and
    // both flat footholds, then use an up/down bounded stride.
    bool acquireBump(Intent& in,b2BodyId pawn,const Support& s,const b2Capsule& cap,b2Filter filter)const{
        if(B2_IS_NULL(s.body)||b2Body_GetType(s.body)!=b2_staticBody||s.normal.y<.7f)return false;
        const auto pos=b2Body_GetPosition(pawn),v=b2Body_GetLinearVelocity(pawn);
        const float half=cap.radius+.5f*b2Length(b2Sub(cap.center2,cap.center1));
        const float speed=std::abs(in.relativeSpeedCm)*.01f,dir=in.relativeSpeedCm>0?1.f:-1.f;
        if(cap.radius<.10f||half<.5f||v.x*dir<-.05f||std::abs(v.y)>.25f)return false;
        float base=0;Key k{};
        if(!continuousFloor(pawn,filter,pos.x,pos.y-half,base,k)||std::abs(base-(pos.y-half))>.02f)return false;
        const float horizon=std::min(6.2f,std::max(.90f,std::max(speed,std::abs(v.x))*.62f));
        float first=0,peak=0;
        for(float d=.03f;d<=horizon+.18f;d+=.01f){
            float z=0;Key key{};
            if(!continuousFloor(pawn,filter,pos.x+dir*d,base,z,key))return false;
            const float height=z-base;
            if(height<-.015f||height>.20f)return false;
            if(!first){
                if(height>.025f){first=d;peak=height;}
                else if(d>=horizon)return false;
                continue;
            }
            if(d-first>.18f)return false;
            if(height>.015f){peak=std::max(peak,height);continue;}
            const float mid=(d+first)*.5f;
            for(float span:{.70f,.80f,.90f,1.0f}){
                if(mid-span*.5f<0)continue;
                ContinuousStepState p{};
                p.phase=1;p.kind=4;p.geometry=revision;p.start=pos.x+dir*(mid-span*.5f);
                p.edge=pos.x+dir*(mid+span*.5f);p.base=base;p.rise=peak+.006f;
                p.dir=dir;p.half=half;p.lowerHeight=base;
                p.lowerX=p.start+dir*.05f;p.upperX=p.edge+dir*.08f;
                p.speedLimit=std::min(speed,continuousSpeedLimit(span,p.rise,p.kind));
                float a=0,b=0;
                if(!continuousFloor(pawn,filter,p.lowerX,base,a,p.lower)||
                   !continuousFloor(pawn,filter,p.upperX,base,b,p.upper)||
                   std::abs(a-base)>.01f||std::abs(b-base)>.01f||!continuousStateValid(p,cap,pos))continue;
                b2Vec2 last{p.start,base+half+.003f};
                if(!continuousClear(pawn,filter,cap,pos,last))continue;
                bool clear=true;
                for(int i=1;i<=48;++i){
                    const float u=float(i)/48;
                    const b2Vec2 root{p.start+(p.edge-p.start)*u,p.base+p.half+p.rise*continuousHeight(p,u)+.003f};
                    if(!continuousClear(pawn,filter,cap,last,root)||
                       (!continuousReach(root,p.lowerX,p.lowerHeight,p.half)&&!continuousReach(root,p.upperX,p.base,p.half))){clear=false;break;}
                    last=root;
                }
                if(clear){in.step=p;return true;}
            }
            return false;
        }
        return false;
    }
    // Cross a short, shallow and continuously surveyed depression as one
    // stride, using reachable source and destination contacts. Never bridge
    // an open hole or a drop beyond knee height.
    bool acquireBridge(Intent& in,b2BodyId pawn,const Support& s,const b2Capsule& cap,b2Filter filter)const{
        if(B2_IS_NULL(s.body)||b2Body_GetType(s.body)!=b2_staticBody||s.normal.y<.7f)return false;
        const auto pos=b2Body_GetPosition(pawn),v=b2Body_GetLinearVelocity(pawn);
        const float half=cap.radius+.5f*b2Length(b2Sub(cap.center2,cap.center1));
        const float speed=std::abs(in.relativeSpeedCm)*.01f,dir=in.relativeSpeedCm>0?1.f:-1.f;
        if(cap.radius<.10f||half<.5f||v.x*dir<-.05f||std::abs(v.y)>.25f)return false;
        float base=0;Key k{};
        if(!continuousFloor(pawn,filter,pos.x,pos.y-half,base,k)||std::abs(base-(pos.y-half))>.02f)return false;
        const float horizon=std::min(6.2f,std::max(.90f,std::max(speed,std::abs(v.x))*.62f));
        const float stepLimit=std::min(.40f,half*.48f);
        float first=0,lowest=0;
        for(float d=.03f;d<=horizon+.68f;d+=.015f){
            float z=0;Key key{};
            if(!continuousFloor(pawn,filter,pos.x+dir*d,base,z,key,.96f))return false;
            const float height=z-base;
            if(std::abs(height)>stepLimit+.002f)return false;
            if(!first){
                if(height>.025f)return false;
                if(height<-.025f)first=d;
                else if(d>=horizon)return false;
                continue;
            }
            if(d-first>.68f)return false;
            lowest=std::min(lowest,height);
            if(lowest>-.045f||height<-.015f)continue;
            // Do not assume a one-cell landing is enough; the next point
            // and the full capsule sweep must independently agree.
            const float end=pos.x+dir*d;
            float upper=0;Key upperKey{};
            if(!continuousFloor(pawn,filter,end+dir*.08f,base,upper,upperKey,.96f)||std::abs(upper-z)>.01f)continue;
            const float startDistance=std::max(0.f,first-.20f);
            ContinuousStepState p{};
            p.phase=1;p.kind=3;p.geometry=revision;p.start=pos.x+dir*startDistance;p.edge=end;
            p.base=base;p.rise=height;p.dir=dir;p.half=half;p.lowerHeight=base;
            p.lowerX=p.start+dir*.05f;p.upperX=p.edge+dir*.08f;p.upper=upperKey;
            const float span=std::abs(p.edge-p.start);
            p.speedLimit=std::min(speed,span*std::sqrt(9.81f/(6.f*std::max(.025f,std::abs(height))))*.95f);
            float lower=0;
            if(!continuousFloor(pawn,filter,p.lowerX,base,lower,p.lower)||
               std::abs(lower-base)>.01f||!continuousStateValid(p,cap,pos))continue;
            b2Vec2 last{p.start,base+half+.003f};
            if(!continuousClear(pawn,filter,cap,pos,last))continue;
            bool clear=true;
            for(int i=1;i<=32;++i){
                const float u=float(i)/32.f;
                const b2Vec2 root{p.start+(p.edge-p.start)*u,p.base+p.half+p.rise*continuousHeight(p,u)+.003f};
                if(!continuousClear(pawn,filter,cap,last,root)||
                   (!continuousReach(root,p.lowerX,p.lowerHeight,p.half)&&!continuousReach(root,p.upperX,p.base+p.rise,p.half))){clear=false;break;}
                last=root;
            }
            if(clear){
                for(float ahead=.12f;ahead<=.55f;ahead+=.03f){
                    float nextZ=0;Key nextKey{};
                    if(!continuousFloor(pawn,filter,p.edge+dir*ahead,base+p.rise,nextZ,nextKey,.96f))break;
                    if(nextZ>base+p.rise+.025f&&nextZ-base<=stepLimit+.002f){
                        p.speedLimit=std::min(p.speedLimit,.75f);break;
                    }
                }
                in.step=p;return true;
            }
        }
        return false;
    }
    // Predict a bounded downward step before leaving the loaded upper
    // tread. A real lower foothold and the entire capsule path are required.
    // Deep drops remain ordinary ballistic falls. The motor can brake
    // gravity but never apply a downward force to pull through the edge.
    bool acquireDescent(Intent& in,b2BodyId pawn,const Support& s,const b2Capsule& cap,b2Filter filter)const{
        if(B2_IS_NULL(s.body)||b2Body_GetType(s.body)!=b2_staticBody||s.normal.y<.7f)return false;
        const auto pos=b2Body_GetPosition(pawn),v=b2Body_GetLinearVelocity(pawn);
        const float half=cap.radius+.5f*b2Length(b2Sub(cap.center2,cap.center1));
        const float speed=std::abs(in.relativeSpeedCm)*.01f,dir=in.relativeSpeedCm>0?1.f:-1.f;
        if(cap.radius<.10f||half<.5f||v.x*dir<-.05f||std::abs(v.y)>.25f)return false;
        float base=0;Key k{};
        if(!continuousFloor(pawn,filter,pos.x,pos.y-half,base,k)||std::abs(base-(pos.y-half))>.02f)return false;
        const float horizon=std::min(6.2f,std::max(.90f,std::max(speed,std::abs(v.x))*.62f));
        float low=0,lo=0,hi=0;
        for(float d=.06f;d<=horizon;d+=.03f){
            float z=0;Key key{};
            if(!continuousFloor(pawn,filter,pos.x+dir*d,base,z,key,.96f))return false;
            if(z-base>.025f)return false;
            if(base-z>.025f){low=z;hi=d;lo=d-.03f;break;}
        }
        const float drop=base-low,stepLimit=std::min(.40f,half*.48f);
        if(!hi||drop>stepLimit+.002f||hi<.15f)return false;
        for(int i=0;i<8;++i){
            float z=0,m=(hi+lo)*.5f;Key key{};
            if(!continuousFloor(pawn,filter,pos.x+dir*m,base,z,key,.96f))return false;
            if(base-z>.025f)hi=m;else lo=m;
        }
        const float span=.55f+.75f*drop;
        ContinuousStepState p{};
        p.phase=1;p.kind=2;p.geometry=revision;p.start=pos.x+dir*(hi+.05f);p.edge=p.start+dir*span;
        p.base=base;p.rise=-drop;p.dir=dir;p.half=half;p.lowerHeight=base;
        p.lowerX=p.start-dir*.10f;p.upperX=p.edge+dir*.08f;
        p.speedLimit=std::min(speed,span*std::sqrt(9.81f/(6.f*drop))*.95f);
        float a=0,b=0;
        if(!continuousFloor(pawn,filter,p.lowerX,base,a,p.lower)||
           !continuousFloor(pawn,filter,p.upperX,base,b,p.upper,.96f)||
           std::abs(a-base)>.01f||std::abs(b-low)>.01f||!continuousStateValid(p,cap,pos))return false;
        b2Vec2 last{p.start,base+half+.003f};
        if(!continuousClear(pawn,filter,cap,pos,last))return false;
        for(int i=1;i<=32;++i){
            const float u=float(i)/32.f;
            b2Vec2 next{p.start+(p.edge-p.start)*u,base+half+p.rise*continuousHeight(p,u)+.003f};
            if(!continuousClear(pawn,filter,cap,last,next))return false;last=next;
        }
        in.step=p;return true;
    }
    // Short, loaded landing after a descent: start the swept steep
    // stride before the wall arrests the capsule. Use the same native
    // anchor/reach validation and kind-1 wire representation as recovery.
    bool acquireShortAscent(Intent& in,b2BodyId pawn,const Support& s,const b2Capsule& cap,b2Filter filter)const{
        if(B2_IS_NULL(s.body)||b2Body_GetType(s.body)!=b2_staticBody||s.normal.y<.7f||s.impulse<=0.f)return false;
        const auto pos=b2Body_GetPosition(pawn),v=b2Body_GetLinearVelocity(pawn);
        const float half=cap.radius+.5f*b2Length(b2Sub(cap.center2,cap.center1));
        const float dir=in.relativeSpeedCm>0?1.f:-1.f;
        const float stepLimit=std::min(.40f,half*.48f);
        if(cap.radius<.10f||half<.5f||v.x*dir<-.05f||std::abs(v.y)>.25f)return false;
        float base=0;Key floor{};
        if(!continuousFloor(pawn,filter,pos.x,pos.y-half,base,floor)||floor!=s.key||
           std::abs(base-(pos.y-half))>.02f)return false;
        float rise=0,edge=0;
        for(float d=.02f;d<=.54f;d+=.01f){
            float z=0;Key key{};
            if(!continuousFloor(pawn,filter,pos.x+dir*d,base,z,key))return false;
            if(z<base-.015f)return false;
            if(z>base+.025f){rise=z-base;edge=d;break;}
        }
        if(!edge||rise>stepLimit+.002f||edge<cap.radius*.65f)return false;
        for(float extra:{.035f,.06f,.09f}){
            const float span=edge+extra;
            if(span>.65f)continue;
            ContinuousStepState p{};
            p.phase=1;p.kind=1;p.geometry=revision;p.lower=floor;
            p.start=pos.x;p.edge=pos.x+dir*span;p.base=base;p.rise=rise;
            p.dir=dir;p.half=half;p.lowerX=pos.x;p.upperX=p.edge;
            p.speedLimit=std::min(std::abs(in.relativeSpeedCm)*.01f,.60f);
            float low=0,landingZ=0;
            if(!continuousFloor(pawn,filter,p.lowerX,base,low,p.lower)||
               !continuousFloor(pawn,filter,p.upperX,base,landingZ,p.upper)||
               p.lower!=floor||std::abs(low-base)>.01f||std::abs(landingZ-base-rise)>.01f)continue;
            p.lowerHeight=low;
            for(uint8_t power:{uint8_t(3),uint8_t(4),uint8_t(6),uint8_t(8),uint8_t(10)}){
                p.curvePower=power;
                if(!continuousStateValid(p,cap,pos))continue;
                b2Vec2 last=pos;bool clear=true;
                for(int i=1;i<=32;++i){
                    const float u=float(i)/32;
                    const b2Vec2 next{p.start+(p.edge-p.start)*u,p.base+p.half+p.rise*continuousHeight(p,u)+.003f};
                    if(!continuousClear(pawn,filter,cap,last,next)||
                       (!continuousReach(next,p.lowerX,p.lowerHeight,p.half)&&!continuousReach(next,p.upperX,base+rise,p.half))){clear=false;break;}
                    last=next;
                }
                if(clear){in.step=p;return true;}
            }
        }
        return false;
    }
    // A capsule already resting in a narrow depression has no 55 cm
    // run-up. Admit a separate concave path only from a genuine loaded
    // lower-cap contact, with reachable static footholds on both sides.
    // The trajectory begins at its *current* physical pose.
    bool acquireNotch(Intent& in,b2BodyId pawn,const b2Capsule& cap,b2Filter filter)const{
        const auto pos=b2Body_GetPosition(pawn),v=b2Body_GetLinearVelocity(pawn);
        const float half=cap.radius+.5f*b2Length(b2Sub(cap.center2,cap.center1));
        const float foot=pos.y-half,dir=in.relativeSpeedCm>0?1.f:-1.f;
        const float stepLimit=std::min(.40f,half*.48f);
        if(std::abs(v.x)>.25f||std::abs(v.y)>.15f||cap.radius<.10f||half<.5f)return false;
        // A single loaded corner may appear after traction unbalances the
        // two-manifold support. Require real opposing static contacts and
        // at least one actual load below the lower cap; no midair admission.
        int n=b2Body_GetContactCapacity(pawn);
        std::vector<b2ContactData> contacts(n);
        if(n)contacts.resize(b2Body_GetContactData(pawn,contacts.data(),n));
        bool left=false,right=false,loaded=false,flatLoaded=false,frontRiser=false;
        for(const auto& c:contacts){
            const bool a=B2_ID_EQUALS(b2Shape_GetBody(c.shapeIdA),pawn);
            const auto body=b2Shape_GetBody(a?c.shapeIdB:c.shapeIdA);
            if(b2Body_GetType(body)!=b2_staticBody)continue;
            const auto normal=a?b2Neg(c.manifold.normal):c.manifold.normal;
            if(normal.y<-.01f)continue;
            for(int i=0;i<c.manifold.pointCount;++i){
                const auto& pt=c.manifold.points[i];
                auto q=b2OffsetPos(b2Body_GetWorldCenter(body),a?pt.anchorB:pt.anchorA);
                if(pt.separation>.005f||q.y>pos.y+cap.center1.y+.005f)continue;
                if(normal.y>=.7f&&pt.totalNormalImpulse>0)flatLoaded=true;
                if(normal.x*dir<-.35f)frontRiser=true;
                if(normal.y>=.10f&&std::abs(normal.x)>=.10f){left|=normal.x>0;right|=normal.x<0;loaded|=pt.totalNormalImpulse>0;}
            }
        }
        // A short landing can leave less run-up than the ordinary ascent needs.
        // Admit the same swept recovery only with a real loaded floor and
        // an opposing riser contact, or the original concave contact pair.
        if(!(left&&right&&loaded)&&!(flatLoaded&&frontRiser))return false;
        float back=0;Key source{};const float lowerX=pos.x-dir*(cap.radius+.05f);
        if(!continuousFloor(pawn,filter,lowerX,foot,back,source)||back<foot-.03f||back>foot+stepLimit+.002f)return false;
        for(float d:{cap.radius+.035f,cap.radius+.10f,cap.radius+.18f}){
            float top=0;Key dest{};
            if(!continuousFloor(pawn,filter,pos.x+dir*d,foot,top,dest)||top-foot<.025f||top-foot>stepLimit+.002f||dest==source)continue;
            ContinuousStepState p{};
            p.phase=1;p.kind=1;p.geometry=revision;p.lower=source;p.upper=dest;
            p.start=pos.x;p.edge=pos.x+dir*d;p.base=foot;p.rise=top-foot;p.dir=dir;p.half=half;
            p.lowerX=lowerX;p.upperX=p.edge;p.lowerHeight=back;
            p.speedLimit=std::min(std::abs(in.relativeSpeedCm)*.01f,.60f);
            for(uint8_t power:{uint8_t(4),uint8_t(6),uint8_t(8),uint8_t(10)}){
                p.curvePower=power;
                if(!continuousStateValid(p,cap,pos))continue;
                b2Vec2 last=pos;bool clear=true;
                for(int i=1;i<=32;++i){
                    const float u=float(i)/32;
                    b2Vec2 next{p.start+(p.edge-p.start)*u,p.base+p.half+p.rise*continuousHeight(p,u)+.003f};
                    if(!continuousClear(pawn,filter,cap,last,next)){clear=false;break;}last=next;
                }
                if(clear){in.step=p;return true;}
            }
        }
        return false;
    }
    static bool continuousReach(b2Vec2 root,float x,float ground,float half){
        // Geometric reach screen only (provisional mannequin proportions).
        // Does not assert a real animated stance foot or a contact load.
        const float scale=half/.86f;
        const float vertical=std::max(0.f,root.y+(.045f-.094f-.20f)*scale-ground);
        return std::hypot(root.x-x,vertical)<=.825f*scale;
    }
    // A closely spaced down/up sequence can be shorter than the
    // capsule's ordinary descent plan. Brake on the loaded tread before
    // entering that depression, using only existing motor impulses.
    // Unknown, dynamic and deep terrain cannot supply a speed envelope.
    float continuousTerrainSpeed(const Intent& in,b2BodyId pawn)const{
        const float requested=in.relativeSpeedCm*.01f;
        if(!in.active||in.jumpHeld||in.jumpThisFrame||in.jumpCm>0||std::abs(requested)<=.75f)return requested;
        const auto* r=find(in.pawn);
        if(!r||!b2Shape_IsValid(r->shape)||b2Shape_GetType(r->shape)!=b2_capsuleShape)return requested;
        const auto cap=b2Shape_GetCapsule(r->shape);const auto filter=b2Shape_GetFilter(r->shape);
        const auto pos=b2Body_GetPosition(pawn),v=b2Body_GetLinearVelocity(pawn);
        const float half=cap.radius+.5f*b2Length(b2Sub(cap.center2,cap.center1));
        const float dir=requested>0?1.f:-1.f;
        const float terrainLimit=std::min(.40f,half*.48f);
        const float base=pos.y-half;
        // The short rear survey keeps braking through the depression's
        // near edge. The forward survey covers a sprint's braking distance.
        const float horizon=std::clamp(std::max(.9f,v.x*v.x/17.5f+.70f),.9f,1.35f);
        float previous=0,dropAt=-10.f;bool have=false;
        for(float d=-.35f;d<=horizon;d+=.05f){
            float z=0;Key key{};
            if(!continuousFloor(pawn,filter,pos.x+dir*d,base,z,key,.96f)||
               std::abs(z-base)>terrainLimit+.08f){have=false;dropAt=-10.f;continue;}
            if(have){
                const float change=z-previous;
                if(change<-.025f)dropAt=d;
                else if(change>.025f&&d-dropAt<=.85f&&change<=terrainLimit+.002f&&dropAt>=-.35f)
                    return dir*.75f;
            }
            previous=z;have=true;
        }
        return requested;
    }
    bool continuousTraction(Intent& in,b2BodyId pawn,const Support& s,float h,DriveSample& t)const{
        auto& p=in.step;
        if(!in.active||in.jumpHeld||in.jumpThisFrame||in.jumpCm>0||std::abs(in.relativeSpeedCm)<1.f){p={};return false;}
        const auto* r=find(in.pawn);
        if(!r||!b2Shape_IsValid(r->shape)||b2Shape_GetType(r->shape)!=b2_capsuleShape){p={};return false;}
        const auto cap=b2Shape_GetCapsule(r->shape);const auto filter=b2Shape_GetFilter(r->shape);
        const auto pos=b2Body_GetPosition(pawn),v=b2Body_GetLinearVelocity(pawn);
        if(p.phase&&(!continuousStateValid(p,cap,pos)||p.dir*in.relativeSpeedCm<=0||
           !continuousAnchors(p,pawn,filter))){p={};return false;}
        if(!p.phase&&!acquireBump(in,pawn,s,cap,filter)&&!acquireContinuous(in,pawn,s,cap,filter)&&!acquireBridge(in,pawn,s,cap,filter)&&!acquireDescent(in,pawn,s,cap,filter)&&!acquireShortAscent(in,pawn,s,cap,filter)&&!acquireNotch(in,pawn,cap,filter))return false;
        if(++p.ticks>1200){p={};return false;}
        const float mass=b2Body_GetMass(pawn);
        const float u=std::clamp((pos.x-p.start)*p.dir/std::abs(p.edge-p.start),0.f,1.f);
        if(p.phase==2&&!B2_IS_NULL(s.body)&&s.key==p.upper&&std::abs(pos.y-(continuousTargetHeight(p)+p.half))<.015f){p={};return false;}
        if(p.phase==1&&u>=1.f){p.phase=2;p.stance=1;}
        const float targetSpeed=p.dir*std::min(std::abs(in.relativeSpeedCm)*.01f,p.speedLimit);
        const float axLimit=std::min(in.groundForce/mass,in.mu*9.81f);
        const float ax=std::clamp((targetSpeed-v.x)/h,-axLimit,axLimit);
        float ay=0.f;
        const float signedProgress=(pos.x-p.start)*p.dir;
        const bool onPath=signedProgress>=0.f;
        // The real loaded source was admitted before the edge. A short
        // contact-free approach can still use that same reachable stance.
        const bool stanceActive=onPath||(B2_IS_NULL(s.body)&&signedProgress>=-.12f);
        if(stanceActive){
            const bool lowReach=continuousReach(pos,p.lowerX,p.lowerHeight,p.half);
            const bool highReach=continuousReach(pos,p.upperX,continuousTargetHeight(p),p.half);
            if(!p.stance&&highReach&&(u>=.45f||!lowReach))p.stance=1;
            if((p.stance&&!highReach)||(!p.stance&&!lowReach)){p={};return false;}
            t.stepStance=p.stance?p.upper:p.lower;
            t.stepStancePoint=cm({p.stance?p.upperX:p.lowerX,p.stance?continuousTargetHeight(p):p.lowerHeight});
        }else if(B2_IS_NULL(s.body)){p={};return false;}
        if(p.phase==1&&stanceActive){
            const float desired=p.base+p.half+p.rise*continuousHeight(p,u)+.003f;
            const float vv=p.rise*continuousSlope(p,u)/std::abs(p.edge-p.start)*std::max(0.f,v.x*p.dir);
            const float target=vv+20.f*(desired-pos.y);
            ay=std::clamp((target-v.y)/h+9.81f,0.f,40.f);
        }
        if(p.phase==2&&!continuousReach(pos,p.upperX,continuousTargetHeight(p),p.half)){p={};return false;}
        const b2Vec2 next{pos.x+(v.x+ax*h)*h,pos.y+(v.y+(ay-9.81f)*h)*h};
        if(ay>0&&!continuousClear(pawn,filter,cap,pos,next)){p={};t.stepStance={};t.stepStancePoint={};return false;}
        // Keep real capsule support separate from plan geometry. These
        // samples cannot be mistaken for grounded/floor contact.
        if(B2_IS_NON_NULL(s.body)){t.support=s.key;t.supportLoad=std::min(s.impulse/h,2.f*mass*9.81f);}
        t.budget=mass*axLimit;t.relativeBefore=v.x;t.impulse=mass*ax*h;
        t.stepLiftImpulse=mass*ay*h;t.stepPhase=p.phase;
        b2Body_ApplyLinearImpulseToCenter(pawn,{t.impulse,t.stepLiftImpulse},true);
        t.relativeAfter=b2Body_GetLinearVelocity(pawn).x;
        return true;
    }
