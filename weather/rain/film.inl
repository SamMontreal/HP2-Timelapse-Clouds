    // A free lip releases water. Free drops have a world-space velocity
    // and are reattached only by the first actual triangle they intersect.
    struct Fall30 {Vec p,v,local;float water,age;u32 key;int face;Vec birth;};
    Fall30 falls30[68]{};
    int fallCount30=0;
    Vec origin30{},basis30[3]{},speed30{};
    Vec dirWorld30(Vec d)const{return basis30[0]*d.x+basis30[1]*d.y+basis30[2]*d.z;}
    Vec local30(Vec p)const{
        const Vec d=p-origin30;return {basis30[0].dot(d),basis30[1].dot(d),basis30[2].dot(d)};
    }
    void setBasis30(const float *m,const float *v,bool primary){
        for(int i=0;i<3;i++)basis30[i]={m[4*i],m[4*i+1],m[4*i+2]};
        origin30={m[12],m[13],m[14]};speed30={v[0],v[1],v[2]};
        budget30=primary?filmMax:304;
    }
    void detach30(const Seat30 &s,Vec v,float volume,u32 key,bool primary){
        if(fallCount30>=(primary?68:10) || volume<.15f || s.p.z<.22f){
            runOff(s.p.x,s.p.y,s.p.z,volume);return;
        }
        Vec local=s.p+s.n*.0023f;
        Vec rotation={-windYaw*s.p.y,windYaw*s.p.x,0};
        auto &a=falls30[fallCount30++];
        a={origin30+dirWorld30(local),speed30+dirWorld30(v+rotation+s.n*.034f),local,volume,0,key,s.face,s.p};
        ++shed30;
    }
    template<class Blocked>
    void drawFalls30(const float *m,float dt,float lod,bool primary,Blocked blocked){
        int keep=0;
        for(int i=0;i<fallCount30;i++){
            auto a=falls30[i];bool hit=false;
            // New releases occur at this pose. Do not move them another
            // full timestep before the chassis has advanced as well.
            if(a.age>0.f && dt>0.f){
                const float drag=.84f/std::max(.65f,std::cbrt(a.water));
                const Vec correction=a.local-local30(a.p);
                const int steps=std::clamp(1+int(dt*92.f),1,12);
                const float h=dt/steps;
                Vec prev=a.local;
                for(int j=0;j<steps;++j){
                    Vec v=a.v;
                    a.v=(a.v+Vec{0,0,-9.81f}*h)*std::exp(-drag*h);
                    a.p=a.p+(a.v+v)*(.5f*h);
                    const float t=float(j+1)/steps;
                    a.local=local30(a.p)+correction*(1.f-t);
                    const Vec step=a.local-prev;
                    Vec p,n;bool glass=false;int face=-1;
                    const float length=step.len();
                    if(length>.0001f && firstHit(prev,step*(1.f/length),length+.00004f,p,n,glass,&face)){
                        {
                            Vec relative=step*(1.f/h);
                            float speed=relative.len();
                            Vec exit=relative*std::min(.46f,1.04f/std::max(.001f,speed));
                            if(sq30(p-a.birth)<.000169f || face==a.face)
                                store30({p,n,face},a.water);
                            else collect30({p,n,face},a.water,scramble30(a.key^0x36f79a15u),exit,true);
                            ++deflected30;hit=true;break;
                        }
                    }
                    prev=a.local;
                }
            }
            if(hit)continue;
            a.age+=dt;
            if(a.local.z<.035f || a.age>.44f || std::abs(a.local.x)>3.8f || std::abs(a.local.y)>2.f){
                runOff(a.local.x,a.local.y,a.local.z,a.water);continue;
            }
            Vec slip=a.v-speed30;
            const float speed=slip.len(),width=.0036f*std::min(1.6f,std::cbrt(a.water));
            Vec axis=(speed>.01f?slip.norm():Vec{0,0,-1})*(width+std::min(.023f,.0027f*speed));
            Record v{};
            for(int k=0;k<3;++k){v.pos[k]=a.p.at(k);v.axis[k]=axis.at(k);}
            v.width=width;v.alpha=.47f*lod*(1.f-ramp((a.age-.28f)/.15f));v.seed=326.f;
            if(v.alpha>.004f&&!blocked(v.pos))records.push_back(v);
            falls30[keep++]=a;
        }
        fallCount30=keep;
    }
    // Rebind persistent liquid to a higher-detail panel only when it is
    // present at the old 3D location. A new model never inherits these.
    void refresh30(){
        chart30();returning30=0;
        if(!filmCount && wet30.empty() && pearls30.empty()){trackNext=0;clearRidges30();return;}
        auto valid=[&](Seat30 &x){
            Seat30 found;
            if(!locate30(x.p,x.n,.012f,found))return false;
            x=found;return true;
        };
        int used=0;for(int j=0;j<filmCount;++j){
            auto a=filmDrops[j];if(!valid(a.s))continue;
            a.tail=a.back=a.s;a.lag=a.distance=0;a.v=project30(a.v,a.s.n);
            filmDrops[used++]=a;
        }
        filmCount=used;trackNext=0;fallCount30=0;
        auto old=std::move(wet30);wet30.clear();std::fill_n(filmHeads30,nx*ny,0);
        for(auto &a:old)if(valid(a.s))store30(a.s,water30(a));
        auto prior=std::move(pearls30);
        pearls30.clear();std::fill_n(lanes30,nx*ny,0);
        for(auto &p:prior)if(p.water>0 && valid(p.s)){
            int i=filmIndex(p.s.p.x,p.s.p.y);
            if(i<0)continue;
            p.next=lanes30[i];pearls30.push_back(p);lanes30[i]=int(pearls30.size());
        }
        clearRidges30();
    }
    // Units: local metres, seconds, nominal rain packets. Low-mass remnants
    // are retained on the same triangle as their source. Hashing XY only
    // narrows the candidates; it never chooses the elevation of water.
    struct FilmDrop {
        Seat30 s; Vec v{};
        float mass=0,age=0,release=0,strain=0;
        u32 tag=0,child=0;float tether=0;
        Seat30 tail{},back{};
        float distance=0,lag=0;
        Vec axis{};
        float grace=0,lip=0;
    };
    struct FilmAir { Parcel parcel; u32 tag; };
    struct Patch30 { Seat30 s; float wet=0,stamp=0,touched=0; int link=0; };
    struct Track30 { Seat30 s; Vec half; float stamp,width,fade;u32 key;int type;};
    static constexpr int filmMax=768,patchCap30=14336,trackCap30=3072;
    FilmDrop filmDrops[filmMax]{};
    FilmAir filmAir[12]{};
    std::vector<Track30> tracks;
    int heads30[nx*ny]{},filmHeads30[nx*ny]{};
    std::vector<Patch30> wet30;
    int filmCount=0,filmAirCount=0,filmDrawn=0,nSide=0,budget30=filmMax;
    unsigned trackNext=0,filmMerges=0,filmSplits=0,filmFeeds=0,filmCursor=0,priority30=0;
    float filmTime=0,lastFlight=0,drainClock=0,filmSweep=0,recheck30=0;
    unsigned overflow30=0,shed30=0,walked30=0,daughters30=0,joined30=0,reused30=0,deflected30=0;
    unsigned swept30=0,drips30=0,freed30=0;
    double bankIn30=0,bankOut30=0,bankLost30=0;
    u32 sequence30=0;
    static u32 scramble30(u32 v){
        v^=v>>16;v*=0x7feb352du;v^=v>>15;v*=0x846ca68bu;return v^(v>>16);
    }
    void resetFilm(){
        if(!wet30.empty())std::fill_n(filmHeads30,nx*ny,0);
        wet30.clear();flushPearls30();clearReturn30();
        filmCount=nSide=filmAirCount=filmDrawn=0;filmTime=lastFlight=drainClock=0;trackNext=0;
        filmMerges=filmSplits=filmFeeds=0;filmSweep=0;filmCursor=priority30=sequence30=0;
        recheck30=0;overflow30=shed30=walked30=daughters30=joined30=reused30=deflected30=0;
        swept30=drips30=freed30=0;bankIn30=bankOut30=bankLost30=0;
        clearRidges30();
    }
    int filmIndex(float x,float y)const{
        float a=x/pitch+nx*.5f,b=y/pitch+ny*.5f;
        return (a>=1 && a<nx-1 && b>=1 && b<ny-1)?int(b)*nx+int(a):-1;
    }
    float &water30(Patch30 &c)const{
        if(drainClock>c.stamp){
            if(c.wet>0.f)c.wet*=std::exp(c.stamp-drainClock);
            c.stamp=drainClock;
        }
        return c.wet;
    }
    void prune30(){
        if(filmTime<recheck30)return;
        recheck30=filmTime+.60f;
        if(wet30.empty())return;
        std::fill_n(filmHeads30,nx*ny,0);
        int k=0;
        for(auto &part:wet30){
            float wet=water30(part);
            float age=filmTime-part.touched;
            if(age>.48f && wet<.006f)continue;
            if(age>1.5f && wet<.023f)continue;
            if(wet30.size()>=patchCap30*4/5 && age>1.24f && wet<.132f){
                runOff(part.s.p.x,part.s.p.y,part.s.p.z,wet);continue;
            }
            int j=filmIndex(part.s.p.x,part.s.p.y);
            if(j<0)continue;
            part.link=filmHeads30[j];wet30[k]=part;filmHeads30[j]=++k;
        }
        wet30.resize(k);
    }
    int site30(const Seat30 &s,bool create){
        const int i=filmIndex(s.p.x,s.p.y);
        if(i<0 || s.face<0)return -1;
        int empty=-1;
        for(int j=filmHeads30[i];j;j=wet30[j-1].link){
            auto &c=wet30[j-1];
            if((s.face==c.s.face && std::abs(s.p.z-c.s.p.z)<.055f) || (std::abs(s.p.z-c.s.p.z)<.056f &&
               facets[s.face].glass==facets[c.s.face].glass && connected30(c.s,s,.063f)))return j-1;
            if(c.wet<.0001f && filmTime-c.touched>1.f)empty=j-1;
        }
        if(!create)return -1;
        if(empty>=0){
            auto &c=wet30[empty];c={s,0,drainClock,filmTime,c.link};
            return empty;
        }
        if(wet30.size()>=patchCap30){++overflow30;return -1;}
        wet30.push_back({s,0,drainClock,filmTime,filmHeads30[i]});
        filmHeads30[i]=int(wet30.size());return int(wet30.size())-1;
    }
    void store30(const Seat30 &s,float water,int known=-1){
        if(!(water>0.f))return;
        int i=known>=0 ? known : site30(s,true);
        if(i<0){runOff(s.p.x,s.p.y,s.p.z,water);return;}
        auto &c=wet30[i];float &pool=water30(c);
        if(pool<.002f)c.s=s;
        pool+=water;c.touched=filmTime;
        if(pool>4.4f){runOff(c.s.p.x,c.s.p.y,c.s.p.z,pool-4.4f);pool=4.4f;}
    }
    float filmSurfaceMass()const{
        float total=0;for(int i=0;i<filmCount;i++)total+=filmDrops[i].mass;return total;
    }
    float filmMass()const{
        float total=filmSurfaceMass();
        for(const auto &c:wet30)if(c.wet>0)total+=c.wet*std::exp(c.stamp-drainClock);
        for(const auto &p:pearls30)total+=p.water;
        for(int j=0;j<returning30;j++)total+=scatter30[j].water;
        return total+bank30();
    }
    static FilmDrop bead30(Seat30 s,float mass,u32 id,Vec v={},float time=0){
        FilmDrop b{};b.s=b.tail=b.back=s;b.mass=mass;b.v=project30(v,s.n);b.tag=id;b.age=time;
        return b;
    }
    void collect30(Seat30 s,float volume,u32 key,Vec v={},bool urgent=false){
        if(!(volume>.00001f) || s.face<0 || s.p.z<.032f || filmIndex(s.p.x,s.p.y)<0)return;
        const int patch=site30(s,false);
        if(patch>=0){
            auto &c=wet30[patch];auto &pool=water30(c);
            float take=std::min(1.6f,pool*.38f);
            v=v*(volume/(volume+take));pool-=take;c.touched=filmTime;volume+=take;
        }
        auto b=bead30(s,volume,key,v,urgent?.046f:0.f);
        if(urgent){b.grace=.059f;b.release=.64f;}
        if(filmCount<budget30-(urgent?0:22)){filmDrops[filmCount++]=b;return;}
        // Age out pinned beads locally into the film to keep receiving
        // contacts instead of freezing every empty panel after a few seconds.
        int victim=-1;float score=0.f;
        if(filmCount)for(int k=0;k<14;k++){
            unsigned idx=(priority30++%unsigned(filmCount));
            auto &a=filmDrops[idx];
            const float rank=std::min(6.f,a.age)/(.41f+a.mass+5.f*sq30(a.v));
            if(rank>score && a.grace<=0.f && (urgent || a.age>1.65f)){victim=int(idx);score=rank;}
        }
        if(victim>=0 && (urgent || score>1.25f)){
            auto &a=filmDrops[victim];store30(a.s,a.mass);a=b;
        }else store30(s,volume);
    }
    void attach(Vec p,Vec n,bool glass,float volume,u32 key,bool wheel,int face=-1){
        if(p.z<.032f || volume<.0001f)return;
        Seat30 s{p,n,face};
        if(face<0 && !locate30(p,n,.0024f,s,int(glass)))return;
        if(wheel)++filmFeeds;
        if(n.z<.5f)++sideHits;
        const auto id=scramble30(key^(++sequence30*0x9e3779b9u));
        // The high-inertia core may run off. A small fraction remains in
        // the spreading lamella, including on flat, nearly windless panels.
        if(!wheel)volume=rebound30(s,volume,id);
        const float peripheral=volume*(.070f+.105f*unit(id,7));
        const int count=budget30==filmMax?(wheel?2:6+int(6.f*unit(id,12))):1;
        volume=volume-peripheral+splash30(s,peripheral,id,count,.028f+.048f*unit(id,20));
        collect30(s,volume,id);
    }
    void rewet30(Vec p,float volume){
        Seat30 s;
        if(locate30(p,{0,0,1},.030f,s))store30(s,volume);
        else runOff(p.x,p.y,p.z,volume);
    }
    void dewet30(float h){
        if(wet30.empty())return;
        filmSweep+=h*(float(wet30.size())/.70f);
        int steps=int(filmSweep);filmSweep-=steps;
        for(int j=0;j<steps && filmCount<budget30-54;++j){
            auto &c=wet30[filmCursor++%wet30.size()];
            if(c.wet<.12f || filmTime-c.touched<.25f)continue;
            auto &water=water30(c);
            if(water<.12f)continue;
            float take=std::min(1.72f,.86f*water);
            water-=take;c.touched=filmTime;
            filmDrops[filmCount++]=bead30(c.s,take,scramble30(++sequence30));++reused30;
        }
    }
    // A wet thread is short and conformal. Never draw straight across a
    // grille, a sharp fold, the back of the cabin or a spoiler opening.
    void trace30(const Seat30 &a,const Seat30 &b,float width,float opacity,u32 tag,int type=0){
        if(budget30!=filmMax)return;
        Vec d=b.p-a.p;const float length=d.len();
        if(length<.002f || length>.052f || a.n.dot(b.n)<.935f)return;
        Seat30 mid=a;Vec v{};
        if(!walk30(mid,d*.5f,v) || sq30(mid.p-(a.p+b.p)*.5f)>.00000225f)return;
        if(a.face!=b.face && !connected30(a,b,.054f))return;
        if(tracks.empty())tracks.resize(trackCap30);
        float wave=std::sin(77.f*mid.p.x-42.f*mid.p.y+68.f*mid.p.z+float(tag&31u));
        float variation=1.f+.166f*wave+.087f*std::sin(137.f*mid.p.y-158.f*mid.p.z);
        tracks[trackNext++%trackCap30]={mid,project30(d,mid.n)*.68f,filmTime,width*variation,opacity,tag,type};
    }
    // Both the bead and the neck rest on the actual previous trajectory.
    // Take volume and momentum from the parent. Newborns enter next step.
    bool pinch30(FilmDrop &b,FilmDrop &out,float speedAlong){
        if(speedAlong<.093f || b.mass<1.02f || b.strain<1.f || b.lag<.024f ||
           b.grace>0.f || b.lag>.048f || !connected30(b.s,b.back,.049f))return false;
        const float f=.14f+.146f*unit(b.tag,6);
        float take=b.mass*f;
        float factor=std::max(.19f,1.f-std::max(0.f,2.45f/speedAlong-1.f)*(1.f-f)/f);
        out=bead30(b.back,take,scramble30(++sequence30^b.tag),swing30(b.v,b.s.n,b.back.n)*factor,.062f);
        b.mass-=take;b.v=b.v*(1.f+(1.f-factor)*take/b.mass);
        out.strain=-.8f;b.strain=-.4f;b.grace=.08f;out.grace=.13f;
        out.axis=b.axis=b.v.norm();
        // This neck follows both pieces until their separation is larger
        // than its capillary span. Do not leave a frozen chord in midair.
        b.child=out.tag;b.tether=.095f;
        b.lag=b.distance=0.f;b.back=b.tail=b.s;
        ++filmSplits;++daughters30;return true;
    }
    void join30(FilmDrop &a,const FilmDrop &b,bool primary){
        const float sum=a.mass+b.mass,f=b.mass/sum;
        const Vec chord=b.s.p-a.s.p;
        Seat30 pivot=a.s;Vec v{};
        if(!walk30(pivot,chord*f,v))pivot=(f>.5f?b.s:a.s);
        Vec mean=swing30(a.v,a.s.n,pivot.n)*(1.f-f)+swing30(b.v,b.s.n,pivot.n)*f;
        if(primary && sq30(chord)>.00002f)trace30(a.s,b.s,.0041f,.39f,a.tag,2);
        a.axis=project30(chord,pivot.n).norm();
        a.s=a.back=a.tail=pivot;a.mass=sum;a.v=mean;
        a.age=std::max(a.age,b.age);a.strain+=(b.strain-a.strain)*f;
        a.release=1.f;a.distance=a.lag=0;a.tether=0;
        ++filmMerges;++joined30;
    }

    // Surface-aligned ellipse. Two unused floats carry an octahedral unit
    // normal so the shader knows which way a side window actually faces.
    template<class Blocked>
    void emit30(const float *m,Seat30 s,Vec half,float width,float alpha,float seed,
                float strain,float swell,Blocked blocked){
        if(alpha<.003f || width<.0002f || s.face<0)return;
        Record q{};
        Vec tangent=project30(half,s.n);
        if(tangent.dot(tangent)<1.e-10f)return;
        Vec pos=s.p+s.n*(.0011f+std::min(.00135f,width*.19f));
        for(int k=0;k<3;++k){
            q.pos[k]=m[12+k]+m[k]*pos.x+m[4+k]*pos.y+m[8+k]*pos.z;
            q.axis[k]=m[k]*tangent.x+m[4+k]*tangent.y+m[8+k]*tangent.z;
        }
        if(blocked(q.pos))return;
        auto nx0=[&](int k){return m[k]*s.n.x+m[4+k]*s.n.y+m[8+k]*s.n.z;};
        float a=nx0(0),b=nx0(1),z=nx0(2);
        float den=1.f/std::max(.001f,std::abs(a)+std::abs(b)+std::abs(z));
        a*=den;b*=den;
        q.flow[2]=z<0.f?std::copysign(1.f-std::abs(b),a):a;
        q.flow[3]=z<0.f?std::copysign(1.f-std::abs(a),b):b;
        q.flow[0]=strain;q.flow[1]=swell;q.seed=seed;
        q.width=width;q.alpha=std::min(.99f,alpha);
        records.push_back(q);
    }
    template<class Blocked>
    void flowFilm(const float *m,const float *vel,float speed,float dt,float lod,bool primary,Blocked blocked) {
        const float fast=ramp((speed-5.f)/56.f);
        if(underRoof)filmAirCount=0;
        dryPearls30(dt,fast);
        returnStep30(dt);
        const float touchdown=dt>0.f && airTime<=0.f ?
            ramp((lastFlight-.038f)/.14f)*(.47f+.53f*ramp((-felt[2]-9.81f)/16.f)):0.f;
        if(dt>0.f)lastFlight=airTime;
        const float unloaded=ramp((felt[2]+7.5f)/8.f);
        const float peel=std::max(touchdown,ramp(airTime/.075f)*unloaded*.58f);
        const int steps=std::clamp(int(dt*60.f+.983f),1,6);
        const float h=dt/steps;
        int links[filmMax],occupied[filmMax];
        FilmDrop daughters[24];
        const Vec gravity={felt[0],felt[1],felt[2]};
        for(int step=0;step<steps && h>0.f;++step){
            filmTime+=h;drainClock+=(.067f+.19f*fast)*h;
            prune30();dewet30(h);
            int used=0,born=0;
            for(int j=0;j<filmCount;j++){
                auto b=filmDrops[j];
                if(unsigned(b.s.face)>=facets.size())continue;
                const bool glass=facets[b.s.face].glass;
                const Vec n=b.s.n;
                const int site=site30(b.s,false);
                const float pool=site>=0?water30(wet30[site]):0.f;
                const float wet=sat30(pool*1.5f);
                const float radius=std::cbrt(std::max(.015f,b.mass));
                b.tether=std::max(0.f,b.tether-h);
                b.age+=h;b.release=std::max(0.f,b.release-5.5f*h);b.grace=std::max(0.f,b.grace-h);
                if(b.mass<.026f){store30(b.s,b.mass,site);continue;}
                // Quasi-static contact-angle hysteresis. Tangential gravity
                // and air traction compete with pinning (contact length /
                // volume), weakened by a prewet path and a receding edge.
                const Vec air=wind30(b.s);
                const float flow=std::min(88.f,air.len());
                const float exposure=.22f+.78f*ramp((radius-.37f)/.55f);
                const Vec g=project30(gravity,n);
                const float shear=1.f+.43f*ramp((flow-14.f)/31.f)*ramp((std::abs(n.y)-.44f)/.46f);
                const Vec drive=g+air*(shear*(glass?.0056f:.0047f)*flow*exposure/std::max(.50f,radius));
                const float force=drive.len();
                const float moving=ramp(b.v.len()/.075f);
                const float affinity=unit(b.tag,0);
                const float pin=(glass?.61f:.82f)*(.52f+1.64f*affinity+1.72f*std::pow(affinity,6.f))/(radius*radius);
                const float hold=pin*(1.f-.61f*moving)*(1.f-.54f*wet)*(1.f-.47f*b.release)*(1.f-.23f*unloaded);
                const float excess=std::max(0.f,force-hold);
                const float mobil=(glass?.103f:.084f)*(.27f+.93f*b.mass/(b.mass+1.01f));
                const float speedGoal=std::min(2.18f,excess*mobil*ramp(excess/.34f));
                Vec target=drive*(speedGoal/std::max(.0001f,force));
                if(speedGoal>.0001f){
                    // Bonded surface inhomogeneity. Advancing contact lines
                    // deflect around a fixed centimetre-scale pinning field.
                    // The normal component is zero, and no motion is added
                    // to a resting drop. Paths through a wet groove align.
                    const auto p=b.s.p;
                    const float bound=std::sin(57.f*p.x+33.f*p.y+48.f*p.z)
                                  +.58f*std::sin(142.f*p.y-83.f*p.x-107.f*p.z)
                                  +.73f*std::sin(-17.f*p.x+39.f*p.y+22.f*p.z);
                    const float wobble=(glass?.186f:.249f)*(.73f+.80f*unit(b.tag,5))*(1.f-.70f*wet);
                    target=target+n.cross(target)*(bound*wobble/(1.f+.38f*speedGoal));
                }
                const float response=(speedGoal>.004f?11.5f:19.f)+7.f/(.48f+radius);
                b.v=b.v+(target-b.v)*(-std::expm1(-h*response));
                if(force<hold && sq30(b.v)<.000001f)b.v={};
                float glide=b.v.len();
                const float dist=h*glide;
                // Only actual flow deposits a visible trail. A stationary
                // bead can grow from the film without creating a satellite.
                const float take=std::min(std::max(0.f,4.7f-b.mass),pool*std::min(.67f,dist*6.8f+h*.21f));
                const float lose=b.mass*std::min(.14f,h*.031f+dist*(glass?.58f:.77f));
                if(site>=0)wet30[site].wet-=take;
                if(b.mass+take-lose>5.9f){
                    store30(b.s,b.mass+take-lose-5.9f,site);b.mass=5.9f;
                }else b.mass+=take-lose;
                // The meniscus occasionally leaves isolated contact beads
                // at its flanks. Retain the remainder as a connected film.
                if(primary && b.distance+dist>.017f && dist>.0005f && lose>.0012f &&
                   (scramble30(b.tag^u32(b.age*49.f))&3u)==0u){
                    float edge=.56f*lose;
                    float left=splash30(b.s,edge,scramble30(b.tag+u32(b.age*79.f)),1,.011f);
                    store30(b.s,lose-edge+left);
                }else store30(b.s,lose,site);
                const float dry=(.019f+.00125f*flow)*(.71f+.58f*unit(b.tag,5));
                b.mass=std::max(.0f,b.mass-h*dry*radius*radius);
                if(b.mass<=.00001f)continue;
                // Elongation needs finite travel and a finite volume. At
                // zero forcing there is neither random splitting nor drift.
                const float stress=glide*(.84f+.0045f*flow)*radius+.25f*peel;
                b.strain+=h*(std::max(0.f,stress-.096f)*7.3f+std::max(0.f,-b.strain)*7.f);
                if(stress<.096f && b.strain>0.f)b.strain*=1.f-6.f*h;
                b.strain=std::min(1.45f,b.strain);
                if(dist>.0000001f){
                    const Seat30 start=b.s;
                    if(!walk30(b.s,b.v*h,b.v)){
                        // A lower lip pins a slow meniscus until it grows
                        // or the incident airflow tears it free. A drip is
                        // then integrated independently, not re-launched in
                        // an endless loop on the same exposed seam.
                        b.lip+=h;
                        if(b.mass<.64f && glide<.44f && b.lip<.62f && flow<18.f){
                            b.v={};b.strain=0;b.distance=b.lag=0;b.tail=b.back=b.s;
                        }else{
                            if(b.mass<.39f && glide<.27f && flow<14.f)store30(b.s,b.mass);
                            else detach30(b.s,b.v,b.mass,b.tag,primary);
                            continue;
                        }
                    }
                    if(sq30(b.s.p-start.p)>.00000025f)b.lip=0;
                    ++walked30;
                    if(dist>.00018f)scavenge30(b,start,radius);
                    b.distance+=dist;b.lag+=dist;
                    if(primary && b.distance>.017f+.0075f*unit(b.tag,8)){
                        const float priority=unit(b.tag,11);
                        const float threshold=.13f+(.49f+.17f*ramp(n.z))*priority+.87f*fast*priority;
                        if(b.mass>threshold){
                            const float thickness=ramp((b.mass-.15f)*.55f);
                            const float width=.0029f+.0024f*thickness+.0011f*unit(b.tag,16);
                            float water=.35f+.32f*unit(b.tag,5)+.20f*thickness;
                            trace30(b.tail,b.s,width,water*ramp(glide/.038f),b.tag);
                        }
                        b.distance=0.f;b.tail=b.s;
                    }
                    if(b.lag>.047f){b.back=start;b.lag=dist;}
                    if(born<24 && filmCount+born<budget30 && pinch30(b,daughters[born],glide))++born;
                    if(b.lag>.039f){b.back=start;b.lag=dist;}
                }
                int i=filmIndex(b.s.p.x,b.s.p.y);
                if(i<0 || b.s.p.z<.03f){runOff(b.s.p.x,b.s.p.y,b.s.p.z,b.mass);continue;}
                int match=-1;
                if(b.grace<=0.f)for(int row=-nx;row<=nx && match<0;row+=nx)
                    for(int k=-1;k<=1 && match<0;k++){
                        for(int q=heads30[i+row+k];q;q=links[q-1]){
                            auto &a=filmDrops[q-1];
                            if(a.grace>0.f || sq30(a.s.p-b.s.p)>.000841f)continue;
                            const float reach=std::min(.028f,.0078f*(radius+std::cbrt(a.mass))+.0021f*wet);
                            if(connected30(a.s,b.s,reach)){match=q-1;break;}
                        }
                    }
                if(match>=0){join30(filmDrops[match],b,primary);continue;}
                links[used]=heads30[i];occupied[used]=i;filmDrops[used]=b;heads30[i]=++used;
            }
            for(int j=0;j<used;j++)heads30[occupied[j]]=0;
            for(int j=0;j<born;++j)filmDrops[used++]=daughters[j];
            filmCount=used;
        }
        int keep=0;
        for(int j=0;j<filmAirCount;j++){
            auto &a=filmAir[j];Record w{};
            if(!advance(a.parcel,a.parcel.age+dt,m,vel,speed,w,a.tag) || blocked(w.pos))continue;
            w.alpha*=lod*.41f;
            if(w.alpha>.002f)records.push_back(w);
            filmAir[keep++]=a;
        }
        filmAirCount=keep;
        drawFalls30(m,dt,lod,primary,blocked);
        renderPearls30(m,lod,primary,blocked);
        if(primary)for(unsigned j=0;j<std::min(trackNext,unsigned(trackCap30));++j){
            const auto &p=tracks[j];
            const float life=p.type==1?.119f:(p.type==2?.094f:.69f+.61f*unit(p.key,11));
            // Fade the oldest samples before ring reuse in fast rain.
            float reserve=1.f;
            if(trackNext>unsigned(trackCap30)){
                unsigned pos=(j+trackCap30-trackNext%trackCap30)%trackCap30;
                reserve=ramp(float(pos)*.0028f);
            }
            const float t=std::max(1.f-reserve,(filmTime-p.stamp)/life);
            if(t>=1.f || t<0.f || p.fade<.004f)continue;
            emit30(m,p.s,p.half,p.width*(1.f-.33f*t),p.fade*(1.f-ramp(t))*lod,
                   257.f+float(p.key&63u),float(p.type),t,blocked);
        }
        // Small pinned satellites born from real stored film. Select by
        // the contact itself, never by compacted array order or time.
        if(primary)for(const auto &c:wet30){
            if(c.wet<.076f || filmTime-c.touched<.097f)continue;
            const u32 key=scramble30((u32(c.s.face)+1u)*317u+u32(filmIndex(c.s.p.x,c.s.p.y)));
            if(key&1u)continue;
            const float amount=c.wet*std::exp(c.stamp-drainClock);
            const float fade=ramp((amount-.076f)/.30f)*ramp((filmTime-c.touched-.097f)/.26f);
            if(fade<.01f)continue;
            Vec dir=project30(std::abs(c.s.n.x)>.82f?Vec{0,1,0}:Vec{1,0,0},c.s.n).norm();
            float width=.0024f+.0026f*unit(key,9)*ramp(amount);
            emit30(m,c.s,dir*width,width,.34f*fade*lod,193.f+float(key&63u),0.f,0.f,blocked);
        }
        filmDrawn=nSide=0;
        for(int j=0;j<filmCount;j++){
            auto &b=filmDrops[j];
            if(b.s.n.z<.51f)++nSide;
            if(!primary && (filmDrawn>=80 || (b.tag&3u)))continue;
            const float fade=ramp(b.age/.041f)*ramp((b.mass-.023f)/.086f);
            if(fade<.01f)continue;
            const float drift=b.v.len();
            const bool shed=b.mass>2.22f && drift>.56f && fast>.19f && b.release>.81f;
            const bool jolt=touchdown>.15f && b.mass>1.16f && drift>.15f;
            if(!underRoof && dt>0.f && (shed || jolt) && filmAirCount<(primary?12:3)){
                auto &a=filmAir[filmAirCount++];a={};a.tag=b.tag;
                float normal[3],pos[3];
                for(int k=0;k<3;k++){
                    normal[k]=m[k]*b.s.n.x+m[4+k]*b.s.n.y+m[8+k]*b.s.n.z;
                    pos[k]=m[12+k]+m[k]*b.s.p.x+m[4+k]*b.s.p.y+m[8+k]*b.s.p.z;
                }
                const float take=b.mass*(.19f+.1f*peel);
                b.mass-=take;b.release=.72f;launch(a.parcel,pos,vel,normal,b.tag,speed);
                for(int k=0;k<3;++k)a.parcel.v[k]+=b.v.x*m[k]+b.v.y*m[4+k]+b.v.z*m[8+k]+1.35f*peel*normal[k];
                a.parcel.mass=std::min(1.04f,take)*std::max(fast,peel);
            }
            Vec dir=drift>.007f?b.v.norm():project30(gravity,b.s.n).norm();
            // Damp the transition from the joining axis to the direction
            // of slip, avoiding a visible 90 degree flip in one frame.
            if(b.release>.018f && sq30(b.axis)>.42f){
                Vec chord=project30(b.axis,b.s.n).norm();
                if(chord.dot(dir)<0)chord=chord*(-1.f);
                float f=ramp((b.release-.08f)/.89f);
                dir=(dir*(1.f-f)+chord*f).norm();
            }
            if(sq30(dir)<.01f)dir=project30(std::abs(b.s.n.x)>.9f?Vec{0,1,0}:Vec{1,0,0},b.s.n).norm();
            if(primary && b.tether>0.f){
                for(int k=0;k<filmCount;k++)if(filmDrops[k].tag==b.child){
                    const auto &tip=filmDrops[k].s;
                    const auto delta=b.s.p-tip.p;
                    const float distance=delta.len();
                    if(distance>.002f && distance<.057f && connected30(tip,b.s,.057f)){
                        Seat30 s=tip;Vec v{};
                        if(walk30(s,delta*.5f,v) && sq30(s.p-(b.s.p+tip.p)*.5f)<.00000225f){
                            float span=ramp(b.tether/.093f)*(1.f-ramp((distance-.023f)/.032f));
                            float width=.0016f+.0052f*span;
                            emit30(m,s,delta*.625f,width,lod*(.35f+.42f*span)*ramp(b.tether/.060f),
                                   325.f,span,unit(b.tag,9),blocked);
                        }
                    }
                    break;
                }
            }
            float radius=std::cbrt(b.mass);
            float size=ramp((b.mass-.095f)/2.40f);
            const float stretch=1.f+.78f*ramp(drift/.56f)+.85f*ramp(b.strain)+.56f*ramp(b.release);
            float width=std::clamp(.0077f*radius,.0024f,.014f)/std::pow(stretch,.39f);
            float length=std::min(.026f,width*stretch*(1.f+.43f*(stretch-1.f)));
            // Keep the meniscus physically joined to the last deposited
            // section between samples. Re-evaluate its midpoint on the mesh.
            const Vec d=b.s.p-b.tail.p;
            float guide=.13f+(.49f+.17f*ramp(b.s.n.z)+.87f*fast)*unit(b.tag,11);
            if(primary && b.mass>guide && sq30(d)>.000015f && sq30(d)<.00084f &&
               b.s.n.dot(b.tail.n)>.935f){
                Seat30 mid=b.tail;Vec t{};
                if(walk30(mid,d*.5f,t) && sq30(mid.p-(b.s.p+b.tail.p)*.5f)<.00000225f &&
                   (b.s.face==b.tail.face || connected30(b.s,b.tail,.031f))){
                    float thick=ramp((b.mass-.15f)*.55f);
                    float r=.0029f+.0024f*thick+.0011f*unit(b.tag,16);
                    float a=(.35f+.32f*unit(b.tag,5)+.20f*thick)*ramp(drift/.038f);
                    emit30(m,mid,d*.68f,r,a*lod,257.f+float(b.tag&63u),.0f,.0f,blocked);
                }
            }
            emit30(m,b.s,dir*length,width,lod*fade*(.51f+.19f*size+.087f*unit(b.tag,0)+.09f*b.release),
                   193.f+float(b.tag&63u),ramp(b.strain),ramp(b.release),blocked);
            ++filmDrawn;
        }
        drawRidges30(m,lod,primary,blocked);
    }
    // Small contact-line remnants share water with incident drops and the
    // resolved runs. Their support, wet lifetime and displacement survive
    // camera changes. A bead crossing the same patch scavenges them.
    struct Pearl30 {Seat30 s;float water,stamp,rate;u32 key;int next;};
    std::vector<Pearl30> pearls30;
    int lanes30[nx*ny]{};
    unsigned imbibed30=0,spread30=0,squeegee30=0;
    void flushPearls30(){
        carryFine30=0;mistSequence30=smallHits30=fineSide30=blossomed30=0;
        pearls30.clear();std::fill_n(lanes30,nx*ny,0);
        imbibed30=spread30=squeegee30=0;
    }
    void embed30(Seat30 seat,float water,u32 key){
        int cell=filmIndex(seat.p.x,seat.p.y);
        if(cell<0 || seat.face<0 || water<.00005f)return;
        const float clock=(.064f+.080f*unit(key,13))*(facets[seat.face].glass?.81f:1.f);
        pearls30.push_back({seat,water,filmTime,clock,key,lanes30[cell]});
        lanes30[cell]=int(pearls30.size());++spread30;
    }
    float splash30(Seat30 seat,float water,u32 key,int count,float span){
        if(water<.001f || count<1)return water;
        const size_t cap=budget30==filmMax?20800:380;
        if(pearls30.size()>=cap)return water;
        const auto n=seat.n;
        const Vec axis=project30(std::abs(n.x)>.82f?Vec{0,1,0}:Vec{1,0,0},n).norm();
        const Vec side=n.cross(axis);
        float phase=unit(key,5)*6.2831853f;
        const float packet=water/count;
        float left=water;
        for(int k=0;k<count && pearls30.size()<cap && left>.0004f;++k){
            key=scramble30(key+0x8321u);
            const float a=phase+k*2.3999632f+unit(key,1)*1.65f;
            const float d=span*(.20f+.94f*unit(key,9));
            Seat30 s=seat;Vec v{};
            if(!walk30(s,(axis*std::cos(a)+side*std::sin(a))*d,v) || s.n.dot(n)<.52f ||
               filmIndex(s.p.x,s.p.y)<0 || s.p.z<.030f)continue;
            const float value=unit(key,16);
            const float take=std::min(left,packet*(.185f+2.27f*value*value));
            if(take<.00015f)continue;
            embed30(s,take,key);
            left-=take;
        }
        return left;
    }
    // Remove drops as they evaporate, or return their remaining water to
    // the local film under sustained shear. Never move them to another layer.
    void dryPearls30(float dt,float fast){
        if(dt<=0.f || pearls30.empty())return;
        const float exposure=(underRoof?1.16f:1.f)+fast*.79f;
        int used=0;
        std::fill_n(lanes30,nx*ny,0);
        for(auto &p:pearls30){
            if(p.water<=.00012f)continue;
            const float elapsed=filmTime-p.stamp;
            const float dry=p.rate*exposure;
            p.water*=std::max(0.f,1.f-dt*(dry*.89f+.12f*fast));
            if(elapsed*p.rate>1.f || p.water<.00045f){
                if(p.water>.00016f)store30(p.s,p.water);
                continue;
            }
            const int j=filmIndex(p.s.p.x,p.s.p.y);
            if(j<0)continue;
            p.next=lanes30[j];pearls30[used]=p;lanes30[j]=++used;
        }
        pearls30.resize(used);
    }
    void scavenge30(FilmDrop &b,const Seat30 &before,float radius){
        if(pearls30.empty() || b.mass>4.8f)return;
        int i=filmIndex(b.s.p.x,b.s.p.y);
        if(i<0)return;
        const Vec d=before.p-b.s.p;
        const float inv=1.f/std::max(1.e-12f,sq30(d));
        const float reach=.00215f+.0066f*radius;
        const float band=reach+.0001f;
        const int x=i%nx,y=i/nx;
        auto lo=[&](int k,float a,float b){return std::clamp(int((std::min(a,b)-band)/pitch+k*.5f),0,k-1);};
        auto hi=[&](int k,float a,float b){return std::clamp(int((std::max(a,b)+band)/pitch+k*.5f),0,k-1);};
        const int left=lo(nx,before.p.x,b.s.p.x)<x?-1:0;
        const int right=hi(nx,before.p.x,b.s.p.x)>x?1:0;
        const int row=lo(ny,before.p.y,b.s.p.y)<y?-nx:0;
        const int end=hi(ny,before.p.y,b.s.p.y)>y?nx:0;
        for(int j=row;j<=end;j+=nx)for(int k=left;k<=right;++k){
            for(int t=lanes30[i+j+k];t;t=pearls30[t-1].next){
                auto &p=pearls30[t-1];
                const Vec offset=p.s.p-b.s.p;
                if(p.water<=0 || std::abs(offset.z)>.057f)continue;
                float u=sat30(offset.dot(d)*inv);
                if(sq30(offset-d*u)>reach*reach || b.s.n.dot(p.s.n)<.78f)continue;
                if(b.s.face!=p.s.face && !connected30(b.s,p.s,.061f))continue;
                // Momentum dilution and a small asymmetric capillary pull
                // toward liquid on the advancing contact line. Preserve
                // downhill motion when there is no lateral acceleration.
                float fraction=p.water/(b.mass+p.water);
                Vec off=project30(offset-d*u,b.s.n);
                Vec dir=b.v.norm();
                Vec drift=project30(off,dir)*(fraction*std::min(148.f,4.6f*b.v.len()/reach));
                b.v=b.v*(1.f-fraction)+drift;
                b.mass+=p.water;p.water=0;++imbibed30;
            }
        }
    }
    template<class Blocked>
    void renderPearls30(const float *m,float lod,bool primary,Blocked blocked){
        for(const auto &p:pearls30){
            if(p.water<.00032f || (!primary && (p.key&1)))continue;
            float age=filmTime-p.stamp;
            float appear=ramp(age/.065f)*ramp((p.water-.00029f)*780.f)*(1.f-ramp((age*p.rate-.74f)/.26f));
            if(appear<.007f)continue;
            const bool glass=facets[p.s.face].glass;
            const float width=std::clamp(.0131f*std::cbrt(p.water)*(.83f+.46f*unit(p.key,22)),.0008f,.00485f);
            const float pull=unit(p.key,8);
            Vec axis=project30(Vec{.12f*unit(p.key,0)-.06f,.22f*unit(p.key,5)-.11f,-1.f},p.s.n);
            if(sq30(axis)<1.e-6f)axis=project30({1,0,0},p.s.n);
            float alpha=(glass?.72f:.66f)*(.68f+.53f*unit(p.key,17))*appear;
            emit30(m,p.s,axis.norm()*(width*(1.f+.45f*pull)),width,lod*alpha,323.f,
                   float(p.key&1023u)/1024.f,pull,blocked);
        }
    }
    // A sub-resolution rebound carries a fraction of the incident mass
    // over neighbouring panels. This is separate from the visible mist.
    // The path is integrated in the moving frame, and is absorbed by the
    // first solid face. There is no fixed destination or rear-window mask.
    struct Return30 {Vec p,v;float water,age,drag;u32 key;};
    Return30 scatter30[128]{};
    int returning30=0;
    unsigned bounced30=0,recaught30=0,back30=0;
    void clearReturn30(){returning30=0;bounced30=recaught30=back30=0;}
    float rebound30(Seat30 seat,float water,u32 key){
        if(underRoof || water<.12f || returning30>=(budget30==filmMax?128:15) ||
           (key%7u)>2u || seat.p.z<.28f || seat.n.z<-.15f)return water;
        const float force=ramp((speed30.len()-4.4f)/25.f);
        const float released=water*force*(.127f+.26f*unit(key,5));
        if(released<.016f)return water;
        const Vec through=wind30(seat);
        const float edge=unit(key,10)-.5f;
        const Vec push=project30({edge,4.85f*edge,1.6f*unit(key,16)},seat.n);
        const float kick=(.51f+2.05f*unit(key,11))*(.72f+.28f*force);
        Vec start=seat.p+seat.n*.0019f;
        if(crosses30(seat.p,start))return water;
        scatter30[returning30++]={start,through*(.18f+.22f*unit(key,22))+seat.n*kick+push,
                                   released,0.f,4.f+11.f*unit(key,0),key};
        ++bounced30;
        return water-released;
    }
    void returnStep30(float dt){
        if(dt<=0.f || !returning30)return;
        const Vec g={felt[0],felt[1],felt[2]};
        int dst=0;
        for(int i=0;i<returning30;i++){
            auto a=scatter30[i];
            bool ended=false;
            const int steps=std::clamp(int(dt*96.f+.986f),1,9);
            const float h=dt/steps;
            for(int j=0;j<steps;++j){
                Vec raw={windBody[0]+windYaw*a.p.y,windBody[1]-windYaw*a.p.x,windBody[2]};
                float u,v,w;flowAt(a.p.x,a.p.y,u,v,w);
                const float z=height(a.p.x,a.p.y);
                const float blend=.27f+.52f*ramp((a.p.z-z)/.28f)+.57f*ramp((z-a.p.z)/.12f);
                Vec carrier=Vec{u,v,w}*(1.f-sat30(blend))+raw*sat30(blend);
                // Near the surface the ejected water entrains slower air.
                // Downwash on the lee side draws finer drops back to paint.
                float energy=.25f+.24f*unit(a.key,13);
                Vec target=carrier*energy;
                float t=filmTime+a.p.x*2.43f+a.p.y*1.15f;
                target.y+=.69f*std::sin(7.82f*t+unit(a.key,16)*6.28f);
                const float speed=ramp((-raw.x-4.f)/38.f);
                const float lee=ramp((height(a.p.x+.46f,a.p.y)-a.p.z-.019f)/.167f);
                target.z-=speed*(.37f+lee*2.6f+.62f*unit(a.key,5));
                Vec v0=a.v;
                a.v=a.v+(target-a.v)*(-std::expm1(-a.drag*h))+g*h;
                Vec d=(v0+a.v)*(.5f*h);const float length=d.len();
                Vec pt,n;bool glass;int face;
                if(length>.00007f && firstHit(a.p,d*(1.f/length),length,pt,n,glass,&face)){
                    ++recaught30;
                    if(pt.x<-.7f && pt.z>.46f && n.z>.2f)++back30;
                    if(pt.z>.03f){
                        const auto key=scramble30(a.key^0x245bfa33u);
                        Seat30 s={pt,n,face};
                        const float crown=a.water*.27f;
                        const float left=splash30(s,crown,key,budget30==filmMax?5:1,.044f);
                        const float mass=a.water-crown+left;
                        Vec slip=a.v*std::min(.125f,.33f/std::max(.003f,a.v.len()));
                        if(mass>.087f)collect30(s,mass,key,slip);
                        else store30(s,mass);
                    }
                    ended=true;break;
                }
                a.p=a.p+d;
                a.age+=h;
                if(a.age>.52f || a.p.z<.05f || std::abs(a.p.y)>halfWidth+.26f ||
                   a.p.x<branches[0].lo[0]-.18f || a.p.x>branches[0].hi[0]+.18f){ended=true;break;}
            }
            if(!ended)scatter30[dst++]=a;
        }
        returning30=dst;
    }
    // Secondary fine spray and slanting drizzle have a lower fall speed
    // and more angular spread than the main rain. Trace through the full
    // mesh from outside it. This lets droplets wet the side glass and the
    // shoulder without putting water inside window apertures.
    float carryFine30=0;
    u32 mistSequence30=0;
    unsigned smallHits30=0,fineSide30=0;
    template<class Blocked> void drizzle30(float dt,float density,bool primary,Blocked blocked){
        if(underRoof || density<.001f || branches.empty()){carryFine30=0;return;}
        if(dt<=0.f)return;
        const auto &box=branches[0];
        const float area=(box.hi[0]-box.lo[0])*std::max(.18f,box.hi[2]-.20f);
        const float gust=std::sin(filmTime*1.81f+.51f*std::sin(2.67f*filmTime));
        const float fast=ramp(speed30.len()/42.f);
        const float flux=std::min(610.f,(79.f+28.f*fast)*area);
        carryFine30+=dt*flux*density*(primary?1.f:.18f);
        while(carryFine30>=1.f){
            --carryFine30;
            const u32 key=scramble30((++mistSequence30*29989u)^0x86425d53u);
            const u32 noise=scramble30(key*19u+197u);
            auto f=[](u32 k){return float(k>>8)*(1.f/16777216.f);};
            float side=unit(key,4)>.50f?1.f:-1.f;
            float z=.174f+f(noise)*(box.hi[2]-.098f);
            float x=box.lo[0]+f(key)*(box.hi[0]-box.lo[0]);
            Vec ray={.086f*windBody[0]+3.86f*(unit(noise,8)-.50f),.17f*windBody[1]+.58f*gust-
                     side*(1.47f+1.58f*unit(key,14)),-1.23f-2.32f*unit(noise,1)+.092f*windBody[2]};
            Vec dir=ray.norm();
            Vec target={x,halfWidth*side*(.65f+.25f*unit(key,0)),z};
            Vec pt,n;bool glass;int face;
            if(!firstHit(target-dir*10.f,dir,11.72f,pt,n,glass,&face) || pt.z<.135f || n.z<-.22f)continue;
            Vec world=origin30+dirWorld30(pt);
            float pos[]={world.x,world.y,world.z};
            if(blocked(pos))continue;
            Seat30 s={pt,n,face};
            const float incidence=std::max(.05f,-dir.dot(n));
            const float packet=(.013f+.063f*unit(noise,20))*(.68f+.49f*incidence);
            ++smallHits30;
            const bool sidewall=std::abs(n.y)>.48f;
            if(sidewall)++fineSide30;
            float surface=packet*(.23f+.60f*unit(noise,13));
            // A small population stays pinned between the larger runs.
            if(pearls30.size()<size_t(primary?20800:380)){
                embed30(s,surface*.54f,key);
                float rem=splash30(s,surface*.46f,noise,primary?(sidewall?4:2):1,.035f+.051f*unit(noise,5));
                store30(s,packet-surface+rem);
                if(sidewall)releasePatch30(s,key);
            }else store30(s,packet);
        }
    }

    // Contact-angle pinning keeps small, isolated beads still. Incoming
    // drizzle can bridge neighbouring caps in the same wetted path. Once
    // accumulated water unpins, remove the donors and form a running bead.
    unsigned blossomed30=0;
    void releasePatch30(const Seat30 &seat,u32 key){
        if(budget30!=filmMax || std::abs(seat.n.z)>.88f || (key&1u))return;
        const int cell=filmIndex(seat.p.x,seat.p.y);
        if(cell<0)return;
        const float reach=.018f+.007f*unit(key,8);
        const float pin=.082f+.061f*unit(key,14);
        int sites[24],n=0;
        float mass=0;Vec centre{};
        for(int row=-nx;row<=nx && n<24;row+=nx)for(int k=-1;k<=1 && n<24;++k){
            for(int i=lanes30[cell+row+k];i && n<24;i=pearls30[i-1].next){
                const auto &p=pearls30[i-1];
                if(p.water<.0006f || !connected30(seat,p.s,reach))continue;
                sites[n++]=i-1;mass+=p.water;centre=centre+(p.s.p-seat.p)*p.water;
            }
        }
        if(n<3 || mass<.035f)return;
        const int idx=site30(seat,false);
        float take=0;
        if(idx>=0 && connected30(seat,wet30[idx].s,.021f))
            take=std::min(.68f,water30(wet30[idx])*.73f);
        if(mass+take<pin)return;
        Seat30 pivot=seat;Vec v{};
        if(!walk30(pivot,centre*(1.f/(mass+take)),v))return;
        for(int j=0;j<n;++j)pearls30[sites[j]].water=0;
        if(take>0.f)wet30[idx].wet-=take;
        collect30(pivot,mass+take,scramble30(key+10456u),{},true);
        ++blossomed30;
    }
