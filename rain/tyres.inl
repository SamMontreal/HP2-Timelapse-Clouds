    // Confined water in the wheel well. The renderer supplies the outer road plume.
    // Each bin holds liner film (fixed to the panel) and airborne water
    // convected in the gap. Angle increases along the rising tread.
    struct Well26 {
        static constexpr int bins=11;
        static constexpr float first=-.315f,step=.208f;
        struct Cell {float liner=0,air=0,gap=0,lip=0;};
        Cell cell[bins]{};
        Vec origin{};
        float sign=0,phase=0,shoulder=0,lastTime=0;
        unsigned faces=0;
        struct Bead { Vec pos{},v{},local{},floor{},up{};float age=0,life=0,size=0;bool dripping=false; };
        Bead spill[22]{};
        // Retained runoff is metered independently of high-speed atomisation.
        float dew31=0;
        bool occupied31=false;
        unsigned sequence31=0,anchorCount31=0;
        Vec anchor31{};
        int anchorFace31=-1;
        float anchorWheel31=-100.f,anchorRadius31=-1.f;
        float credit=0;
        unsigned serial=0;
        void catchWater(float angle,float mass,float atom){
            float q=std::clamp((angle-first)/step,0.f,float(bins-1));
            int i=std::min(int(q),bins-2);
            for(int k=i;k<=i+1;k++){
                const float amount=mass*(k==i?1.f-(q-i):q-i);
                cell[k].liner+=amount*(1.f-atom);
                cell[k].air+=amount*atom;
            }
        }
    };
    struct Footprint31 {
        // Off the rubber these are world positions, only 'last' is car-local.
        // One parcel represents a thin ligament, a bead or entrained mist.
        struct Parcel {
            Vec p,v,last,normal,base;
            float life,age,diameter,energy;
            u32 seed,mode;
        };
        std::vector<Parcel> alive;
        u32 phase=0;
        float carry=0,stamp=-10;
        float roadWater=0,turn=0;
        void clear(){alive.clear();carry=0;stamp=-10;roadWater=0;turn=0;}
    };
    struct TyreState {
        Footprint31 patch;
        float hub[3]{},r=0,inner=10,outer=0,carry=0,omega=0,stored=0,old[9]{};
        bool oriented=false;
        Well26 well{},leading31{};
        float rollSign31=1.f;
        Well26& opening31(float sign){return sign<0.f?leading31:well;}
    };
    TyreState tyres[4]{};
    int rolling=0;
    float wheelIntake=0,drained=0;
    unsigned lipHits=0,wetReturns=0;
    void measureTread(const float *a){
        if(std::abs(a[1])<.20f || std::abs(a[0])<.35f)return;
        auto &t=tyres[(a[0]<0?2:0)+(a[1]<0)];
        t.inner=std::min(t.inner,std::abs(a[1]));t.outer=std::max(t.outer,std::abs(a[1]));
    }
    void runOff(float x,float y,float z,float volume){
        auto &t=tyres[(x<0?2:0)+(y<0)];
        if(t.r>.1f && std::abs(t.hub[0]-x)<1.25f*t.r && std::abs(t.hub[1]-y)<.22f
                 && z>t.hub[2] && z<t.hub[2]+1.85f*t.r){
            t.stored+=.27f*volume;++wetReturns;drained+=.73f*volume;
        }else drained+=volume;
    }
    // Scan in the outer tread plane, then from outside across the lip. Do
    // not extend a tube around the wheel. A compressed or missing opening
    // can have no room for a visible volume even when its liner is wet.
    void scanWell(Well26 &a,Vec hub,float r,float shoulder,float side,float sign){
        if(sign==a.sign && a.faces==facets.size() && std::abs(shoulder-a.shoulder)<.005f
           && (hub-a.origin).len()<.005f)return;
        a.sign=sign;a.origin=hub;a.shoulder=shoulder;a.faces=unsigned(facets.size());
        unsigned noReturn=0;
        for(int j=0;j<Well26::bins;++j){
            auto &c=a.cell[j];c.gap=0.f;c.lip=shoulder;
            const float theta=Well26::first+j*Well26::step;
            Vec out{-sign*std::cos(theta),0.f,std::sin(theta)};
            Vec p,n;bool glass;
            Vec base{hub.x,side*(shoulder-.041f),hub.z};
            const float reach=nose-rear>8.f?.58f:.04f+std::min(.22f,r*.55f);
            if(!firstHit(base+out*(r-.04f),out,reach,p,n,glass)){
                // Wheels on the parcel van extend past the outer lip.
                base.y=side*(shoulder-.105f);
                if(!firstHit(base+out*(r-.04f),out,reach,p,n,glass)){
                    noReturn|=(1u<<j);continue;
                }
            }
            if(glass)continue;
            float gap=(p-base).dot(out)-r;
            if(gap<.009f)continue;
            Vec probe{hub.x,side*(shoulder+.205f),hub.z};
            if(!firstHit(probe+out*(r+gap+.016f),{0,-side,0},.318f,p,n,glass) || glass)continue;
            c.lip=side*p.y;
            // Check again just behind the outer edge on flared arches.
            base.y=side*(c.lip-.016f);
            if(firstHit(base+out*(r-.03f),out,gap+.05f,p,n,glass))
                gap=std::min(gap,(p-base).dot(out)-r);
            if(gap>.009f)c.gap=std::min({gap,.33f*r,.125f});
        }
        // Open low-poly fenders can have painted side panels but no return
        // surface facing the tyre. Two empty radial traces alone do not
        // establish a gap. Search inwards through the silhouette, starting
        // at the tyre, and require a solid lip spanning adjacent azimuths.
        // Never move or overwrite an existing wall, or fill an unbounded void.
        const unsigned upperMask=noReturn&~3u;
        // A solitary miss near the body seam is not an open liner.
        if((upperMask&(upperMask>>1)&(upperMask>>2))!=0u){
            constexpr int count=Well26::bins;
            float freeGap[count]{},edge[count]{};
            const Vec inward{0,-side,0};
            const Vec outside{hub.x,side*(shoulder+.205f),hub.z};
            const float reach=std::min(.288f,.72f*r);
            const unsigned begin=upperMask&(upperMask>>1)&(upperMask>>2);
            const unsigned span=begin|(begin<<1)|(begin<<2);
            for(int j=2;j<count;++j)if(span&(1u<<j)){
                const float ang=Well26::first+j*Well26::step;
                const Vec radial{-sign*std::cos(ang),0.f,std::sin(ang)};
                const Vec atTyre=outside+radial*r;
                auto crossSection=[&](float g,float &lip){
                    Vec hit,n;bool pane;
                    if(!firstHit(atTyre+radial*g,inward,.318f,hit,n,pane))return 0;
                    lip=side*hit.y;
                    if(pane || lip<shoulder-.098f || lip>shoulder+.090f)return -1;
                    return 1;
                };
                float lip=0,lo=.010f,hi=0;
                if(crossSection(lo,lip)!=0)continue;
                for(int step=1;step<=8;++step){
                    const float d=.010f+(reach-.010f)*(step*.125f);
                    int q=crossSection(d,lip);
                    if(q){if(q>0)hi=d;break;}
                    lo=d;
                }
                if(!(hi>lo))continue;
                for(int step=0;step<5;++step){
                    float mid=.5f*(hi+lo),y=lip;
                    int q=crossSection(mid,y);
                    if(q<0){lo=0;break;}
                    if(q){hi=mid;lip=y;}else lo=mid;
                }
                if(lo<.019f)continue;
                // Look for a tucked-in return on the measured shoulder
                // before admitting even a thin line of aerosol.
                Vec hit,n;bool pane;
                const Vec onRim{hub.x,side*(lip-.013f),hub.z};
                if(firstHit(onRim+radial*(r-.022f),radial,lo+.022f,hit,n,pane)){
                    if(pane)continue;
                    lo=std::min(lo,(hit-onRim).dot(radial)-r);
                }
                if(lo>.018f){
                    edge[j]=lip;
                    freeGap[j]=std::min({lo-.006f,.25f*r,.092f});
                }
            }
            for(int j=2;j<count;++j)if(freeGap[j]>0.f){
                auto neighbour=[&](int k){
                    if(k<0||k>=count)return false;
                    float g=freeGap[k];
                    float y=edge[k];
                    return g>0.f&&std::abs(y-edge[j])<.056f;
                };
                if(neighbour(j-1)||neighbour(j+1)){
                    a.cell[j].gap=freeGap[j];
                    a.cell[j].lip=edge[j];
                }
            }
        }
    }
    // Side skins often overhang the wheel plane. Locate a point ON the lower
    // painted lip with clear space underneath, in the rigid body frame.
    // A wheel-based estimate would leave beads hanging in the air on a wide tyre.
    void findLip31(Well26 &a,Vec hub,float r,float side,float sign){
        const unsigned nf=unsigned(facets.size());
        if(a.anchorCount31==nf && std::abs(a.anchorWheel31-hub.x)<.054f &&
            std::abs(a.anchorRadius31-r)<.015f)return;
        a.anchorCount31=nf;a.anchorWheel31=hub.x;a.anchorRadius31=r;
        a.anchorFace31=-1;
        const float shoulder=a.shoulder;
        // On long-wheelbase trucks the painted arch extends beyond the
        // physical wheel, and a high leading sill may sit above the axle.
        const bool deep=nose-rear>7.1f;
        const float far=deep?std::clamp(1.23f*r,.36f,.54f):std::clamp(.57f*r,.149f,.242f);
        const float ceiling=hub.z+((nose-rear>4.82f || halfWidth>1.02f)?.52f:.25f)*r;
        float best=1.e8f;
        auto offer=[&](Vec p,int face){
            const float span=(hub.x-p.x)*sign-r;
            const float y=p.y*side;
            if(span<.017f || span>far || y<std::abs(hub.y)-.025f ||
               y<shoulder-.167f || y>shoulder+.16f ||
               p.z<hub.z-.82f*r || p.z>ceiling)return;
            // Prefer the lowest outside point close to the mouth. The body can
            // extend further out than the tyre, especially at flared rocker panels.
            const float cost=.97f*(p.z-hub.z)+.76f*(shoulder-y)+.63f*span;
            if(cost>=best)return;
            const Vec below=p+Vec{0,side*.0008f,-.0010f};
            Vec hit,n;bool glass;
            if(firstHit(below,{0,0,-1},r+.1f,hit,n,glass) ||
               firstHit(below,{0,side,0},.23f,hit,n,glass))return;
            a.anchor31=p;a.anchorFace31=face;best=cost;
        };
        for(size_t j=0;j<facets.size();j++){
            const auto &f=facets[j];
            if(f.glass)continue;
            const float x0=(hub.x-f.a.x)*sign-r,x1=(hub.x-f.b.x)*sign-r,x2=(hub.x-f.c.x)*sign-r;
            if(std::max({x0,x1,x2})<.017f || std::min({x0,x1,x2})>far ||
               std::max({side*f.a.y,side*f.b.y,side*f.c.y})<shoulder-.167f ||
               std::min({f.a.z,f.b.z,f.c.z})>ceiling)continue;
            auto edge=[&](Vec v,Vec w,float x,float y){
                offer(v,int(j));
                // Long sill triangles may have no vertex at the edge of the well.
                for(float at:{.024f,.050f,.090f,.135f}){
                    if(at>std::min(x,y)&&at<std::max(x,y))
                        offer(v+(w-v)*((at-x)/(y-x)),int(j));
                }
            };
            edge(f.a,f.b,x0,x1);edge(f.b,f.c,x1,x2);edge(f.c,f.a,x2,x0);
        }
    }
    // Finite volume of spray just outside the contact patch. Supply any
    // larger road plume separately, including in the mirror.
    struct Result31 {int births=0,road=0,wall=0,sheet=0,fog=0,bead=0,pickup=0,skipped=0;float far=0;};
    static u32 mix31(u32 x){
        x^=x>>16;x*=0x7feb352du;x^=x>>15;x*=0x846ca68bu;return x^(x>>16);
    }
    template<class Block>
    Result31 contactPatch31(TyreState &t,Vec across,float side,float sign,float velocity,
            float shoulder,float width,Vec pt,float dt,float lod,bool main,bool wet,int w,Block intercepted){
        auto &s=t.patch;
        Result31 tally{};
        const Vec hub{t.hub[0],t.hub[1],t.hub[2]};
        const float r=t.r;
        if(lod<.045f || r<=.1f || r>.80f){s.clear();return tally;}
        if(clock<s.stamp || clock-s.stamp>dt+.007f)s.clear();
        s.stamp=clock;
        if(!(std::abs(across.y)>.70f && std::abs(across.x)<.74f))across={0,1,0};
        if(across.y<0)across=across*(-1.f);
        across.z=0;across=across.norm();
        Vec forward={across.y,-across.x,0};
        const Vec sideDir=across*side;
        const Vec up{0,0,1};
        Vec offset=pt-hub;
        if(!(offset.z<-.74f*r && offset.z>-1.16f*r &&
             std::abs(offset.y)<width && std::abs(offset.x)<.5f*r))
            pt=hub-up*r;
        const float road=std::max(hub.z-r-.018f,std::min(pt.z,hub.z-r+.026f));
        const float edge=std::clamp(shoulder-std::abs(hub.y),.4f*width,.5f*width+.080f);
        // The contact normal, measured at the tyre, accounts for road
        // crossfall in a corner. Reject bad normals on first contact.
        Vec ground=(hub-pt).norm();
        if(!(ground.z>.985f))ground=up;
        const Vec base{pt.x,pt.y,road};
        const Vec normal=dirWorld30(ground).norm();
        const float spin=std::min(t.omega*r,92.f);
        const Vec bodyVelocity{-windBody[0]-windYaw*hub.y,-windBody[1]+windYaw*hub.x,-windBody[2]};
        const float slip=std::clamp(bodyVelocity.dot(across),-15.f,15.f);
        const float pace=std::clamp(.69f*std::abs(velocity)+.31f*spin,0.f,98.f);
        const float slipMagnitude=std::min(17.f,std::abs(slip)+std::abs(spin-pace));
        const float strength=ramp((pace+.38f*slipMagnitude-1.35f)*.121f);
        const float fast=ramp((pace-4.f)/50.f);
        const float wheelSpeed=std::clamp(.61f*spin+.39f*pace,0.f,100.f);
        // Effective groove scale drives only the breakup response. Width and
        // wheel rotation come from the running car; an individual tread map
        // is not available in the port.
        const float groove=std::clamp(.013f*width,.0016f,.0041f);
        const float we=998.f*wheelSpeed*wheelSpeed*groove/.072f;
        const float atom=we/(we+8300.f);
        const float flow=std::max(.38f,std::min(1.6f,width/.258f));
        // Wheel lift shuts off the contact source immediately. The previous
        // spray does not follow the lifted wheel or move up with its shadow.
        if(dt>0){
            s.roadWater+=((wet?strength:0.f)-s.roadWater)*(-std::expm1(-dt*(wet?38.f:14.f)));
        }
        const float activity=wet?std::min(strength,s.roadWater*1.7f):0.f;
        const float load=activity*lod*(main?1.f:.43f);
        const unsigned limit=main?345:124;
        if(load>.002f && s.alive.capacity()<limit)s.alive.reserve(limit);
        const Vec carrier=dirWorld30(bodyVelocity);
        // Integrate in the world frame. Intersect the segment in the moving
        // body frame, then let the existing liner solver handle internal jets.
        auto evolve=[&](Footprint31::Parcel &p,float h){
            if(p.life<=0.f)return false;
            if(h<=0.f)return true;
            p.age+=h;
            if(p.age>=p.life)return false;
            const bool vapour=p.mode==3u || p.mode==4u;
            const float drag=(vapour?9.f:1.42f)+
                  (vapour?.37f:.064f)*std::min(85.f,p.v.len())/(.86f+90.f*p.diameter);
            const float span=-std::expm1(-drag*h)/drag;
            p.p=p.p+p.v*span+Vec{0,0,-4.905f*h*h};
            p.v=p.v*(1.f-drag*span)+Vec{0,0,-9.81f*h};
            if((p.p-p.base).dot(p.normal)<.0001f){++tally.road;return false;}
            Vec here=local30(p.p);
            if(sq30(here-hub)>12.25f || !std::isfinite(here.z))return false;
            Vec delta=here-p.last;
            // A lower skirt, the arch or a neighbouring fender can clip a
            // rising parcel. Keep the water out of seats, doors and glass.
            if((std::max(p.last.z,here.z)>road+.035f ||
                std::min(std::abs(p.last.y),std::abs(here.y))<shoulder+.032f) &&
               sq30(delta)>.0000002f && !branches.empty()){
                Vec hit,n;bool glass;
                if(firstHit(p.last,delta.norm(),delta.len(),hit,n,glass)){
                    ++tally.wall;return false;
                }
            }
            p.last=here;
            return true;
        };
        size_t alive=0;
        for(auto p:s.alive)if(evolve(p,dt))s.alive[alive++]=p;
        s.alive.resize(alive);
        if(load<.002f)s.carry=0;
        // Resolve the liquid squeeze in the outer 2-4 cm with extra
        // particles where one frame can cover multiple footprints.
        const float jetShare=.332f+.051f*fast;
        const float count=dt*load*std::sqrt(flow)*(175.f+(101.f+17.f*atom)*pace+9.5f*slipMagnitude)/(1.f-jetShare);
        const float rotationRate=wheelSpeed/std::max(.15f,r);
        s.turn=std::fmod(s.turn+rotationRate*dt,6.28318531f);
        const float begin=s.carry;s.carry+=count;
        int number=int(s.carry);s.carry-=number;
        for(int i=0;i<number;i++){
            if(s.alive.size()>=limit){++tally.skipped;continue;}
            const u32 key=mix31((++s.phase)*0x9e3779b9u+w*569u+car);
            const u32 second=mix31(key+177305u);
            const float lottery=float(key&0xffffu)*(.0000152587890625f);
            const float stratum=(lottery-jetShare)/(1.f-jetShare);
            const float frac=(1.f-begin+i)/std::max(.000001f,count);
            const float age=dt*std::clamp(1.f-frac,0.f,1.f);
            const float grain=unit(key,16),a=unit(key,21),b=unit(second,2);
            const float outer=unit(second,14);
            // Channels near the outer shoulder feed the view of the contact.
            // The footprint is not a billboard or a disc on the wheel face.
            float theta=.106f+.243f*a;
            float transverse=edge-.14f*width*outer;
            float out=pace*(.028f+.116f*b);
            float vertical=1.f;
            float inherit=1.f;
            float diameter=(.0009f+.00275f*grain*grain)*(1.18f-.32f*atom);
            float length=1.02f+1.22f*unit(second,20);
            unsigned mode=0;
            if(stratum<0.f){
                // Successive parcels from the same groove leave with a
                // common pressure head. On the outside of a sliding tyre
                // the moving footprint pumps a wider, flatter fan.
                mode=5;
                float sampler=unit(second,22);
                const float psi=s.turn-age*rotationRate+1.7f*w;
                float pressure=.5f+.27f*std::sin(psi-2.f)+.12f*std::sin(psi*3.f+.65f)+
                                    .11f*std::sin(psi*7.f+sampler);
                float kick=std::min(1.f,std::max(0.f,-side*slip)*.125f);
                const float fan=b*b;
                theta=.035f+.156f*sampler-.078f*fan;
                transverse=edge-.006f+.010f*outer;
                out=pace*(.066f+.23f*fan+.065f*pressure+.091f*kick)+std::max(0.f,-side*slip)*.32f;
                inherit=.99f-.51f*fan+.061f*(grain-.5f);
                vertical=(.036f+.079f*pressure+.049f*a-.045f*fan)*(1.f-.24f*kick);
                diameter=.0037f+.0061f*grain+.0036f*(1.f-atom);
                length=.262f+.199f*pressure+.286f*outer;
            }else if(stratum<.272f-.045f*atom){
                // Thinning water sheets behind tread grooves, then ligaments.
                mode=0;
                unsigned lane=(second>>25)%5u;
                transverse=edge-width*(.020f+.209f*lane)+(.014f*width)*(a-.5f);
                float phase=lane*4.54f+9.f*w+(clock-age)*(23.f+pace*.8f);
                float pulse=.5f+.5f*std::sin(phase+.47f*std::sin(2.62f*phase));
                theta=.146f+.059f*pulse+.118f*outer;
                vertical=.38f+.24f*grain+.50f*pulse;
                out=pace*((lane?.015f:.053f)+.047f*b+.026f*pulse);
                diameter=(.0012f+grain*.0025f)*(1.23f-.33f*atom);
            }else if(stratum<.432f){
                // Short, coherent side jets escaping the compressed patch.
                mode=1;
                theta=-.16f+.32f*a;
                transverse=edge+.001f;
                out=pace*(.095f+.195f*b)+std::max(0.f,-side*slip)*.37f;
                inherit=.55f+.48f*outer;
                diameter*=.68f;
                length*=.77f;
            }else if(stratum<.556f){
                // Capillary pickup on the rising tread. Impingement on the
                // lip and recirculating water above it are evaluated separately.
                mode=2;theta=.32f+1.14f*a*a;
                transverse=edge-width*.105f*outer;
                out*=.35f+.38f*grain;
                vertical=.65f+.31f*b;length*=.67f;
                diameter*=.74f;
            }else if(stratum<.68f && wet){
                // Lift off at the exposed back quadrant. The fine jet
                // enters the space behind the rolling shoulder, then is
                // clipped by the liner. The water above the lip is held
                // independently in Well26; this is just the free phase.
                mode=4;
                float phase=(clock-age)*(16.f+.41f*wheelSpeed)+w*2.63f;
                theta=.64f+.72f*a+.12f*std::sin(phase);
                transverse=edge-width*(.27f*outer-.017f);
                diameter=.023f+.034f*grain;
                vertical=.115f+.132f*b;
                out=pace*(.052f+.089f*b);
                inherit=.37f+.25f*outer;
                length=.52f+.78f*grain;
            }else{
                mode=3;
                // Breakup is first concentrated in a low wedge. Keep
                // related vesicles close to a rolling core, not scattered
                // all over the rectangle beneath the car.
                const float phase=(clock-age)*(14.f+pace*.29f)+float(w);
                float part=.5f+.5f*std::sin(phase+.36f*std::sin(2.9f*phase));
                theta=.114f+.089f*part+.164f*a;
                transverse=edge-width*(.126f*outer+.040f*part);
                if(second&1)transverse-=.63f*width*b;
                diameter=.034f+.022f*grain;
                out=pace*(.040f+.068f*b+.052f*part);
                inherit=.67f+.25f*outer;vertical=.31f+.46f*a+.23f*part;
                length=1.08f+1.18f*grain;
            }
            const float sn=std::sin(theta),cs=std::cos(theta);
            const Vec back=forward*(-sign);
            const Vec contact31=base+sideDir*(transverse-(base-hub).dot(sideDir));
            const Vec start=contact31+back*(sn*(r+.004f))+
                            ground*(r*(1.f-cs)+.0055f+.0055f*b-(contact31-base).dot(ground));
            float lift=mode==1?(.42f+.114f*pace*grain):sn*wheelSpeed*vertical;
            if(mode==5)lift=.15f+pace*vertical;
            Vec rel=back*(wheelSpeed*cs*inherit)+across*(side*out-.54f*slip)+ground*lift;
            if(mode==4)rel=rel+back*(pace*.078f);
            const float strength31=load*(.70f+.30f*std::min(1.f,flow));
            auto p=Footprint31::Parcel{};
            p.last=start;
            p.p=origin30+dirWorld30(start)-carrier*age;
            p.v=carrier+dirWorld30(rel);
            p.normal=normal;p.base=origin30+dirWorld30(base)-carrier*age;
            p.mode=mode;p.seed=key;p.energy=strength31;
            p.life=std::clamp(length/std::max(6.f,pace),mode==5?.004f:.024f,mode==3?.25f:.17f);
            p.diameter=diameter;
            ++tally.births;
            if(evolve(p,age))s.alive.push_back(p);
        }
        for(auto &p:s.alive){
            const float age=p.age/p.life;
            const float d=std::max(.0f,(base-p.last).dot(forward)*sign);
            const bool fog=p.mode==3 || p.mode==4;
            const float amt=p.energy*(1.f-ramp((age-.29f)/.71f));
            if(amt<.008f)continue;
            const float location[3]={p.p.x,p.p.y,p.p.z};if(intercepted(location)){
                if(dt>0.f)p.life=0.f;
                continue;
            }
            Vec axis=p.v-carrier;
            const float len=axis.len();
            if(len<.012f)continue;
            const float b=unit(p.seed,19);
            const float half=std::min(.059f,len*(.00013f+.00040f*b*b))+.0012f;
            float spread=fog?p.diameter*(.90f+2.32f*age):p.diameter*.64f;
            float along=fog?(.126f+age*.134f):half;
            float alpha=fog?amt*(.013f+.010f*atom+.012f*fast)*ramp(d/.21f):amt*(.14f+.33f*b);
            if(p.mode==4){
                spread*=.91f;along*=.78f;
                alpha=amt*(.031f+.023f*atom)*ramp(age*5.f);
            }else if(p.mode==0){
                // A rib starts wide and nearly attached over a few cm.
                // A neck forms, then thins out into independent beads.
                float web=1.f-ramp((d-.052f)/(.254f-.100f*atom));
                spread*=1.f+web*(1.14f+.68f*b);
                along=std::min(.054f,half*(1.10f+.81f*web)+.029f*web);
                alpha*=.93f-.17f*web;
            }
            if(p.mode==5){
                // A high aspect ratio at emergence decays as a sheet
                // tears into beads. The middle remains porous.
                float section=1.f-ramp(.18f+1.08f*age);
                along=.0038f+.025f*section+.018f*b;
                spread=p.diameter*(.54f+.66f*section);
                alpha=amt*(.125f+.142f*b);
            }
            if(!main && fog)alpha*=1.62f;
            if(alpha<.0015f)continue;
            axis=axis*(along/len);
            Record item{};
            item.pos[0]=p.p.x;item.pos[1]=p.p.y;item.pos[2]=p.p.z;
            item.axis[0]=axis.x;item.axis[1]=axis.y;item.axis[2]=axis.z;
            item.width=spread;item.seed=p.mode==5?336.f:fog?334.f:(p.mode==0?335.f:333.f);
            item.flow[0]=unit(p.seed,5);item.flow[1]=age;item.flow[2]=spread*(fog?.72f:1.f);item.flow[3]=along;
            item.alpha=std::clamp(alpha,.0f,.93f);
            records.push_back(item);
            if(fog)++tally.fog;
            else if(p.mode==0)++tally.sheet;
            else if(p.mode==2)++tally.pickup;
            else ++tally.bead;
            tally.far=std::max(tally.far,d);
        }
        return tally;
    }
    void drawWell(TyreState &t,const float *m,float side,float sign,float speed,
                  float dt,float lod,bool main,bool wet,int wheel){
        auto &a=t.opening31(sign);
        const bool fed31=t.rollSign31==sign;
        const float fast=ramp((speed-2.f)/52.f),r=t.r;
        const float drift=std::min(17.f,.106f*speed/r);
        const float purge=(wet?7.5f:23.f)+.055f*speed;
        const int sub=std::clamp(1+int(dt*std::max(48.f,drift*1.3f/Well26::step)),1,16);
        const float h=dt/sub,move=h*drift/Well26::step;
        const float vent=-std::expm1(-h*purge);
        const float strip=-std::expm1(-h*(wet?.64f*fast:0.f));
        const float drip=-std::expm1(-h*(.94f+.015f*speed));
        // Upwind flux through the gap. Most deposited liquid clings to
        // the underside, then runs back down to the trailing opening.
        float vented=0.f,through[Well26::bins]{},outlet31=0.f;
        for(int s=0;s<sub;s++){
            float inflow=0;
            for(auto &c:a.cell){
                const float outflow=c.air*move,peel=c.liner*strip;
                c.liner-=peel;
                const float mixed=c.air-outflow+inflow+peel;
                if(c.gap>0.f){vented+=mixed*vent;through[&c-a.cell]+=mixed*vent;}
                c.air=mixed*(1.f-vent);
                inflow=outflow;
            }
            float runoff=0;
            for(int j=Well26::bins-1;j>=0;j--){
                auto &c=a.cell[j];
                const float release=c.liner*drip;
                c.liner+=runoff-release;
                runoff=release*.61f;
                drained+=release-runoff;
                if(j<=2)outlet31+=release-runoff;
            }
            drained+=runoff;outlet31+=runoff;
        }
        a.phase+=drift*dt;
        float suspended=0,liner=0;
        for(auto &c:a.cell){suspended+=c.air;liner+=c.liner;}
        int haze=0,sparkles=0,clearances=0;
        for(auto &c:a.cell)clearances+=c.gap>0.f;
        stats.gaps+=clearances;
        const Vec hub{t.hub[0],t.hub[1],t.hub[2]};
        auto emit=[&](Vec p,Vec dir,float width,float height,float alpha,float phase,float cross,bool bead,bool dew=false){
            alpha*=lod;
            if(alpha<.0035f || width<.001f || height<.001f)return;
            Record w{};
            for(int k=0;k<3;k++){
                w.pos[k]=m[12+k]+m[k]*p.x+m[4+k]*p.y+m[8+k]*p.z;
                w.axis[k]=m[k]*dir.x+m[4+k]*dir.y+m[8+k]*dir.z;
            }
            w.width=width;w.alpha=std::min(.65f,alpha);w.seed=dew?337.f:(bead?331.f:330.f);
            w.flow[0]=phase;w.flow[1]=cross;w.flow[2]=height;w.flow[3]=dir.len();
            records.push_back(w);if(bead)++sparkles;else ++haze;
        };
        // Keep adjacent sector phase continuous. Tangent-aligned mist is
        // confined to the open gap and grows only from deposited water.
        const float offset=.613f*wheel+float(car&255u);
        // A small fraction of the vented mass crosses the outer lip as
        // drops. Give these the vehicle's velocity only at release. They
        // leave independently and are killed by an actual body collision.
        const float rate=vented*(main?67.f+47.f*fast:15.f+7.f*fast);
        a.credit=wet&&fed31?std::min(19.f,a.credit+rate):0.f;
        const auto rotate=[&](Vec p){
            return Vec{m[0]*p.x+m[4]*p.y+m[8]*p.z,m[1]*p.x+m[5]*p.y+m[9]*p.z,m[2]*p.x+m[6]*p.y+m[10]*p.z};
        };
        const Vec origin{m[12],m[13],m[14]},carrier=rotate({-windBody[0],-windBody[1],-windBody[2]});
        // Let a small part of the liquid actually draining through the lower
        // edge collect into drops. Use the lowest unobstructed part of the lip.
        if(outlet31>0.f || a.dew31>0.f)
            findLip31(a,hub,r,side,sign);
        const bool open31=a.anchorFace31>=0;
        const float slow31=1.f-ramp((std::abs(windBody[0])-2.f)/10.f);
        const float debit31=open31 ? outlet31*slow31*lod*(main?25.f:6.f) : 0.f;
        if(!open31 || slow31<.002f || (liner<.00004f && outlet31<.000001f))a.dew31=0.f;
        else a.dew31=std::min(3.5f,a.dew31+debit31);
        // A coherent bead grows at the underside and releases from exactly
        // the same position. The phase is independent of vented aerosol.
        auto source31=[&](u32){
            // Seat the meniscus on the measured body. The 1 mm offset is
            // smaller than the radius at detachment, even on small cars.
            return a.anchor31+Vec{0.f,side*.0008f,-.0010f};
        };
        a.occupied31=liner+suspended>.00001f;
        for(auto &drop:a.spill){
            float elapsed=dt;
            if(drop.age+dt>=drop.life)drop.life=0;
            if(drop.life<=0 && dt>0.f && a.credit>=1.f && rate>.001f){
                a.credit-=1.f;
                unsigned key=++a.serial*0x9e3779b9u+(car>>3)+wheel*653u;key^=key>>15;key*=0x846ca68bu;
                int b=0;float left=vented*unit(key,2);
                for(; b<Well26::bins-1 && left>through[b];b++)left-=through[b];
                const auto &c=a.cell[b];
                if(c.gap<=0.f || c.air<.0002f)continue;
                const float th=Well26::first+(b-.45f+.9f*unit(key,13))*Well26::step;
                const float dist=r+c.gap*(.38f+.25f*unit(key,16));
                drop.local={hub.x-sign*std::cos(th)*dist,side*(c.lip+.002f),hub.z+std::sin(th)*dist};
                elapsed=dt*std::min(1.f,a.credit/rate);
                drop.pos=origin+rotate(drop.local)-carrier*elapsed;
                const float roll=speed*(.045f+.13f*unit(key,8));
                const float lift=std::cos(th)*roll-.65f+.91f*unit(key,22);
                drop.v=carrier+rotate({sign*(std::sin(th)*roll-.48f-speed*.048f),
                       side*(.39f+speed*(.013f+.042f*unit(key,1))),lift});
                drop.dripping=false;drop.age=0;drop.life=.041f+.048f*unit(key,13);drop.size=.0011f+.00151f*unit(key,22);
            }
            if(drop.life<=0 && dt>0.f && a.dew31>=1.f && debit31>.000001f && open31){
                a.dew31-=1.f;
                const u32 k=mix31(++a.sequence31*0x9e3779b9u+car+wheel*173u);
                drop.local=source31(k);
                elapsed=dt*std::clamp(a.dew31/debit31,0.f,1.f);
                drop.pos=origin+rotate(drop.local)-carrier*elapsed;
                drop.v=carrier+rotate({-sign*(.023f+.12f*unit(k,12)),side*(.043f+.11f*unit(k,2)),-.23f-.21f*unit(k,21)});
                drop.age=0.f;drop.life=.29f+.047f*unit(k,8);
                drop.size=.00150f+.00083f*unit(k,15);
                drop.dripping=true;
                drop.floor=origin+rotate({hub.x,hub.y,hub.z-r})-carrier*elapsed;
                drop.up=rotate({0.f,0.f,1.f});
                ++stats.drips;
            }
            if(drop.life<=0)continue;
            const bool drip31=drop.dripping;
            const float drag31=drip31?1.24f:6.27f;
            const float travel=-std::expm1(-drag31*elapsed)/drag31;
            drop.pos=drop.pos+drop.v*travel+Vec{0,0,drip31?(-9.81f*(elapsed-travel)/drag31):0.f};
            drop.v=drop.v*(1.f-drag31*travel)+Vec{0,0,-9.81f*(drip31?travel:elapsed)};
            drop.age+=elapsed;
            Vec d=drop.pos-origin;
            auto local=[&](Vec a){return Vec{a.x*m[0]+a.y*m[1]+a.z*m[2],a.x*m[4]+a.y*m[5]+a.z*m[6],a.x*m[8]+a.y*m[9]+a.z*m[10]};};
            Vec p=local(d),path=p-drop.local,pt,n;bool glass;
            // A droplet from under the lip is free in world space. If
            // the wheel rises, keep the release height as a floor estimate.
            const bool ground31=drip31?((drop.pos-drop.floor).dot(drop.up)<=.002f):p.z<hub.z-r+.023f;
            if(drop.age>=drop.life || ground31 || side*p.y>a.shoulder+.245f ||
               path.len()>.63f || (path.len()>.00001f && firstHit(drop.local,path.norm(),path.len(),pt,n,glass))){
                drop.life=0;continue;
            }
            drop.local=p;
            const float f=drop.age/drop.life;
            Vec dir=local(drop.v-carrier);
            a.occupied31=true;
            if(drip31){
                const float amount=1.f-ramp((f-.81f)/.19f);
                const float blur=std::min(.0105f,.0043f*dir.len());
                const Vec axis=dir.len()>.001f?dir.norm():Vec{0,0,-1};
                emit(p,axis*(drop.size+blur),drop.size,drop.size,.69f*amount,offset,f,true,true);
                ++stats.falling;
                continue;
            }
            emit(p,dir*(.034f/std::max(13.f,dir.len())),drop.size,drop.size,
                (.22f+.23f*fast)*ramp(8.f*f)*(1.f-ramp((f-.45f)/.55f)),offset,f,true);
        }
        a.credit=std::min(.99f,a.credit);a.dew31=std::min(.999f,a.dew31);
        if(open31 && a.dew31>.02f && liner>.001f){
            const u32 key=mix31((a.sequence31+1u)*0x9e3779b9u+car+wheel*173u);
            const float size=(.00150f+.00083f*unit(key,15))*std::cbrt(a.dew31);
            const float taper=ramp((a.dew31-.68f)*3.125f);
            const Vec pt=source31(key);
            const float fade=ramp(58.f*liner)*ramp(a.dew31*4.7f)*slow31;
            emit(pt,{0,0,-size*(1.f+1.03f*taper)},size,size,.67f*fade,offset,0,true,true);
        }
        // Reconstruct overlapping arc samples on the measured curve.
        // Subdivide the optical depth as well as the sector length.
        const int subdiv=main?3:1;
        for(int j=0;j<Well26::bins;j++){
            const auto &c=a.cell[j];
            if(c.gap<=0.f)continue;
            for(int k=0;k<subdiv;k++){
                float u=(float(k)+.5f)/subdiv-.5f;
                auto &near=a.cell[std::clamp(j+(u>0?1:-1),0,Well26::bins-1)];
                float f=std::abs(u);
                float air=c.air+((near.gap>0.f?near.air:0.f)-c.air)*f;
                if(air<.00038f)continue;
                if(near.gap<=0.f)f=0;
                const float gap=c.gap+(near.gap-c.gap)*f;
                const float lip=c.lip+(near.lip-c.lip)*f;
                const float th=Well26::first+(j+u)*Well26::step;
                const float sn=std::sin(th),cs=std::cos(th);
                const float shift=(th-a.phase)*r;
                const float swirl=.62f*std::sin(shift*17.f+offset)+
                          .38f*std::cos(shift*39.6f+offset+std::sin(shift*7.1f));
                const float dist=r+gap*(.52f+.069f*swirl);
                const float spread=std::min(.056f,.65f*gap+.009f);
                const float extent=std::min({.096f,.262f*r,.047f+.58f*gap});
                const float width=std::min(spread,.43f*gap+.014f);
                const Vec center{hub.x-sign*cs*dist,side*(lip+(.014f+.32f*swirl)*spread),hub.z+sn*dist};
                const Vec tangent{sign*sn,side*(.067f+.053f*swirl),cs};
                // The underside holds and sheds thicker pockets. Airborne
                // water is densest near the backsplash and breathes around
                // small pressure gradients instead of outlining the wheel.
                const float backing=-std::expm1(-2.5f*(c.liner+near.liner));
                const float load=(-std::expm1(-37.f*air))*(.84f+.26f*backing);
                emit(center,tangent*extent,width,.47f*gap,load*(.138f+.054f*fast)*(.78f+.53f*swirl)*(1.f-.52f*ramp((th-.42f)/.93f))/subdiv,
                     shift,offset+.004f*swirl,false);
            }
        }
        // Short-lived glints follow individual rivulets sliding down a
        // wetted liner or carried toward its edge by the spinning tyre.
        // Never emit an annulus, nor spawn new road spray under shelter.
        const int n=main?83:16;
        const float run=clock*.72f;
        for(int i=0;i<n;i++){
            unsigned id=car+wheel*83u+i*697u;
            id^=id>>16;id*=0x7feb352du;id^=id>>15;id*=0x846ca68bu;id^=id>>16;
            const bool climb=i%4!=0;
            const float jitter=float(id&4095u)/4096.f;
            const float progress=jitter+(climb?(.37f+.23f*unit(id,11))*a.phase:-run*(.6f+.65f*unit(id,10)));
            const float f=progress-std::floor(progress);
            const float u=f*(Well26::bins-1);
            const int b=std::min(int(u),Well26::bins-2);
            const auto &c=a.cell[b],&d=a.cell[b+1];
            if(c.gap<=0.f || d.gap<=0.f)continue;
            const float frac=u-b;
            auto lerp=[&](float x,float y){return x+(y-x)*frac;};
            const float water=climb?lerp(c.air,d.air)*40.f:lerp(c.liner,d.liner)*5.9f;
            float shine=-std::expm1(-water);
            if(shine<.02f)continue;
            const float th=Well26::first+u*Well26::step,sn=std::sin(th),cs=std::cos(th);
            const float size=.00092f+.00156f*unit(id,9);
            const float dist=r+lerp(c.gap,d.gap)*(climb?.21f+.55f*unit(id,15):.88f);
            const float y=lerp(c.lip,d.lip)+.011f-(climb?.025f:.012f)*unit(id,20);
            // A local tangential deflection, independent of the spray in
            // the road pass, keeps water from tracing full concentric arcs.
            const float half=climb?.002f+.009f*fast*unit(id,5):.002f+.005f*unit(id,5);
            const Vec p{hub.x-sign*cs*dist,side*y,hub.z+sn*dist};
            const float turn=(unit(id,19)-.5f)*.73f;
            Vec dir{sign*(sn-turn*cs),side*(.04f+.32f*unit(id,15)),cs+turn*sn};
            const float pulse=ramp(f*7.f)*ramp((1.f-f)*7.f);
            emit(p,dir*(climb?half:-half),size,size,shine*pulse*(.18f+.32f*unit(id,25))*(1.f-.38f*ramp((th-.46f)/.99f)),
                 (th-a.phase)*r,offset,true);
        }
    }
    template<class Blocked,class Intercepted>
    void tyreWater(const float *m,float dt,float lod,bool main,Blocked blocked,float distance31,Intercepted intercepted){
        rolling=0;
        if(lod<.06f)return;
        for(int w=0;w<4;w++){
            const auto &wheelInput=wheels[w];
            const auto *hub=wheelInput.hub.data();
            const auto *matrix=wheelInput.axes.data();
            const bool moving=wheelInput.oriented;
            float r=wheelInput.radius;
            if(!(r>.18f&&r<.75f&&std::abs(hub[0])>.32f&&std::abs(hub[0])<5.7f&&
                 std::abs(hub[1])>.26f&&std::abs(hub[1])<2.f&&std::abs(hub[2])<1.75f))continue;
            auto &t=tyres[(hub[0]<0?2:0)+(hub[1]<0)];
            memcpy(t.hub,hub,12);
            t.r=r;
            float speed=-windBody[0]-windYaw*hub[1],sign=speed<0.f?-1.f:1.f;
            float omega=std::abs(speed)/r;
            if(moving){
                float trace=0;
                for(int i=0;i<9;i++){float b=matrix[i+i/3];trace+=b*t.old[i];t.old[i]=b;}
                if(t.oriented && dt>.00001f && omega*dt<2.72f && trace>=-1.01f && trace<2.999999f){
                    float observed=std::acos(std::clamp(.5f*(trace-1.f),-1.f,1.f))/dt;
                    if(observed<1.8f*omega+6.f)omega=.25f*omega+.75f*observed;
                }
                t.oriented=true;
            }else t.oriented=false;
            t.omega=omega;
            float road[3];
            for(int k=0;k<3;k++)road[k]=m[12+k]+m[k]*hub[0]+m[k+4]*hub[1]+m[k+8]*(hub[2]-r);
            const bool wet=!underRoof && wheelInput.touching && wheelInput.wet && !blocked(road);
            float tangential=std::min(r*omega,95.f);
            const float active=ramp((tangential-1.f)/10.f);
            const float budget=main?1.f:.38f;
            float intake=wet?dt*active*budget*(6.f+.24f*tangential)*(wheelInput.soil?.24f:1.f):0.f;
            t.stored+=intake;wheelIntake+=intake;
            if(wet && intake>0)++rolling;
            float loss=t.stored*(-std::expm1(-dt*(1.3f+active*16.f)));
            // Fine droplets entrained in the rising tread travel with the
            // tyre before any ballistic strike. Subtract this water from
            // the large-jet budget to avoid inventing a second intake.
            const float fines=wet?loss*active*(.045f+.083f*ramp(tangential/55.f)):0.f;
            t.stored-=loss;
            t.carry+=loss*active-fines;
            if(!wet)t.carry=0.f;
            const bool measured=t.outer-t.inner>.08f&&t.outer-t.inner<.58f;
            float width=wheelInput.width;
            if(!(width>=.12f && width<=.66f))width=.8f*r;
            float shoulder=measured?t.outer:std::abs(hub[1])+.5f*width;
            // Long-wheelbase vehicles have deep open arches. Trace farther
            // at the same integration step without enlarging the tires.
            const int travel=std::clamp(int(std::ceil((nose-rear)*.85f)),4,8);
            float side=hub[1]>0?1.f:-1.f;
            if(std::abs(speed)>.24f)t.rollSign31=sign;
            else sign=t.rollSign31;
            auto &well=t.opening31(sign);
            auto &rest31=t.opening31(-sign);
            if(clock-well.lastTime>dt+.005f){
                const float missed=clock-well.lastTime-dt;
                for(auto &c:well.cell){c.air=0.f;c.liner*=std::exp(-missed*1.3f);}
                for(auto &d:well.spill)d.life=0.f;
                well.credit=0;well.dew31=0;
            }
            well.lastTime=clock;
            scanWell(well,{hub[0],hub[1],hub[2]},r,shoulder,side,sign);
            if(fines>0.f){
                well.catchWater(-.151f,fines*.41f,1.f);
                well.catchWater(.102f,fines*.37f,1.f);
                well.catchWater(.27f,fines*.22f,1.f);
            }
            for(int j=0;dt>0.f && t.carry>=.46f && j<6 && active>.04f;++j){
                t.carry-=.46f;++wheelRays;
                u32 key=random();float a=-.23f+.99f*unit(key,0);
                float sn=std::sin(a),cs=std::cos(a);
                Vec start{hub[0]-sign*cs*(r+.002f),side*(shoulder-r*.38f*unit(key,5)),hub[2]+sn*(r+.002f)};
                // Tangential release on the rising tread. Integrate to the
                // first contact in the rotating wheel's local neighbourhood.
                Vec jet{sign*sn*tangential,side*(.08f+.28f*unit(key,10))*tangential,cs*tangential};
                float ux,uy,uz;flowAt(start.x,start.y,ux,uy,uz);
                const Vec air{ux*.46f,uy*.46f,uz*.28f};
                for(int i=0;i<travel;i++){
                    float h=std::min(.013f,.135f/std::max(3.f,tangential));
                    Vec delta=air-jet;
                    jet=jet+delta*(1.f-std::exp(-.24f*delta.len()*h))+Vec{felt[0],felt[1],felt[2]}*h;
                    Vec p,n;bool glass;
                    if(firstHit(start,jet.norm(),jet.len()*h,p,n,glass)){
                        ++wheelHits;
                        // An underside strike drains inside the arch. Only a
                        // hit on an exposed edge can supply a visible drop.
                        Vec axis{0,side,0},tmp,bn;bool glass2;
                        bool exposed=!firstHit(p+axis*.004f,axis,.45f,tmp,bn,glass2);
                        const bool lip=exposed && std::abs(p.y)>shoulder-.12f && p.z>hub[2] && !glass;
                        if(lip){
                            if(n.y*side<0)n=n*(-1.f);
                            ++lipHits;attach(p,n,false,.33f,key,true);
                        }
                        // Credit only strikes close to this wheel. The .33
                        // already allocated to an exposed drop is not reused.
                        const float dx=sign*(hub[0]-p.x),dz=p.z-hub[2];
                        if(!glass && dz>-.53f*r && std::hypot(dx,dz)<(nose-rear>8.f?2.63f:1.62f)*r
                                 && std::abs(p.y-hub[1])<width*.5f+.148f){
                            float impact=std::abs(jet.dot(n));
                            well.catchWater(std::atan2(dz,dx),lip?.13f:.46f,.12f+.57f*ramp((impact-2.f)/30.f));
                        }
                        break;
                    }
                    start=start+jet*h;
                }
            }
            drawWell(t,m,side,sign,tangential,dt,lod,main,wet,w);
            // On the opposite side, no extra intake or virtual tyre spin.
            // Drain only the existing film and finish already airborne drops.
            if(rest31.occupied31){
                if(clock-rest31.lastTime>dt+.005f){
                    const float since=std::max(0.f,clock-rest31.lastTime-dt);
                    for(auto &c:rest31.cell){c.air=0.f;c.liner*=std::exp(-1.3f*since);}
                    for(auto &d:rest31.spill)d.life=0.f;
                    rest31.credit=rest31.dew31=0;
                }
                rest31.lastTime=clock;
                scanWell(rest31,{hub[0],hub[1],hub[2]},r,shoulder,side,-sign);
                drawWell(t,m,side,-sign,0.f,dt,lod,main,wet,w);
            }
            Vec contact31{hub[0],hub[1],hub[2]-r};
            if(wheelInput.measuredContact){
                const auto &point=wheelInput.contact;
                contact31=local30(Vec{point[0],point[1],point[2]});
            }
            Vec across31{0,1,0};
            if(moving)across31={matrix[4],matrix[5],matrix[6]};
            auto stats31=contactPatch31(t,across31,side,sign,speed,shoulder,width,contact31,
                              dt,lod*(1.f-ramp((distance31-9.f)/25.f)),main,wet && !wheelInput.soil,w,intercepted);
            (void)stats31;
        }
    }
