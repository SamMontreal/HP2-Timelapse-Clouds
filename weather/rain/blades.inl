    struct Edge29 {
        u32 sample=0,synthetic=0;
        Vec a{},b{},beforeA{},beforeB{};
        int steps=0;
        Vec prevCurve[25]{},curve[25]{},next[25]{};
    } edge29[2]{};
    static constexpr int ribs30=24;
    struct Ridge30 {
        Seat30 old[ribs30+1]{},now[ribs30+1]{};
        Vec push[ribs30]{},heading{};
        float wet[ribs30]{},speed[ribs30]{},carry[ribs30]{};
        struct Lobe {u32 key;float u,depth,dv,age,life;};
        static constexpr int nDrops=352;
        Lobe caps[nDrops]{};
        float line[ribs30]{},expand[ribs30]{},flow[ribs30]{};
        unsigned cycle=0;
        float since=0;
        bool ready=false,active=false;
        float left=0,travel=0;
    } rim30[2];
    void clearRidges30(){
        reset31();for(auto &r:rim30)r={};
        for(auto &e:edge29){e.sample=0;e.steps=0;}
        fallCount30=0;
    }
    float bank30()const{
        float t=0;for(auto &r:rim30)for(int i=0;i<ribs30;++i)t+=r.wet[i]+r.carry[i];return t+film31();
    }
    Seat30 glass30(Vec p)const{
        Vec q,n;bool glass;int face;
        if(firstHit(p+Vec{0,0,.056f},{0,0,-1},.182f,q,n,glass,&face) && glass && n.z>.24f)
            return {q,n,face};
        Seat30 s;
        if(!locate30(p,{0,0,1},.080f,s,1) || s.n.z<.27f || std::abs(s.p.y-p.y)>.05f)return {};
        return s;
    }
    Vec rubber30(const Edge29 &e,float t)const{
        if(e.synthetic!=frameNumber)return e.a+(e.b-e.a)*t;
        float u=sat30(t)*24.f;int i=std::min(23,int(u));
        return e.curve[i]+(e.curve[i+1]-e.curve[i])*(u-i);
    }
    void leave30(const Seat30 &seat,Vec d,Vec slip,float amount,u32 id,bool primary){
        if(amount<=0.f)return;
        if(seat.face<0){bankLost30+=amount;return;}
        Seat30 out=seat;Vec v=slip;
        const bool reached=walk30(out,d,v);
        if(!reached){
            if(amount>.095f)detach30(out,v,amount,id,primary);
            else runOff(out.p.x,out.p.y,out.p.z,amount);
            ++freed30;
        }else if(amount>.072f){
            collect30(out,amount,id,v,true);
            ++drips30;
        }else store30(out,amount);
        bankOut30+=amount;
    }
    static bool usable30(const Seat30 &a,const Seat30 &b){
        return a.face>=0 && b.face>=0 && a.n.dot(b.n)>.75f && sq30(a.p-b.p)<.0036f;
    }
    void drainRib30(Ridge30 &r,int i,float fraction,Vec dir,bool primary){
        float &water=r.wet[i];
        water+=r.carry[i];r.carry[i]=0;
        if(water<=0.f)return;
        const float mass=water*sat30(fraction);water-=mass;
        const auto &a=r.old[i].face>=0?r.old[i]:(r.old[i+1].face>=0?r.old[i+1]:r.now[i]);
        Vec nudge=dir*(.012f+.013f*sat30(mass));
        leave30(a,nudge,dir*(.075f+.15f*sat30(r.speed[i]*.42f)),mass,scramble30(++sequence30),primary);
    }
    // Water left on glass and the much smaller amount that follows the blade
    // back are independent. All masses below remain in the wiper balance.
    struct Strand31 {
        Ridge30 arc{};
        struct Cell {
            float initial=0,threshold=0,tau=0,delay=0,relief=0,offset=0;
            float dose=0;u32 key=0;
        } c[ribs30];
        Vec velocity[ribs30+1]{};
        float age=0;
        unsigned uid=0;
        unsigned source=0;
    };
    // Two reversal edges per blade are enough even with a slow draining film.
    Strand31 rest31[4]{};
    unsigned serial31=0,branches31=0,returns31=0;
    double left31=0,released31=0,recovered31=0;
    void reset31(){
        for(auto &q:rest31)q.arc.ready=false;
        serial31=branches31=returns31=0;left31=released31=recovered31=0;
    }
    static float retained31(const Strand31 &q){
        if(!q.arc.ready)return 0.f;
        float sum=0;
        for(int i=0;i<ribs30;i++)sum+=q.arc.wet[i]+q.c[i].dose;
        return sum;
    }
    float film31()const{
        float sum=0.f;for(auto &q:rest31)sum+=retained31(q);
        return sum;
    }
    Vec stress31(const Seat30 &s)const{
        const Vec wind=project30(wind30(s),s.n);
        const Vec gravity=project30({felt[0],felt[1],felt[2]},s.n);
        return gravity*.041f+wind*std::min(.022f,.00048f*wind.len());
    }
    Seat30 centre31(const Ridge30 &b,int i,float along)const{
        Seat30 s=b.now[i];Vec v{};
        const auto &t=b.now[i+1];
        if(!usable30(s,t))return s.face>=0?s:t;
        if(!walk30(s,(t.p-s.p)*along,v) || !facets[s.face].glass)return b.now[i];
        return s;
    }
    // The intermediate volume is visible from the first neck to the last
    // released bead. Both render and release sample the same surface point,
    // so there is no unrepresented time while a ligament gathers its dose.
    struct Neck31 {Seat30 base{},tip{};Vec velocity{};};
    Neck31 neck31(const Strand31 &q,int i)const{
        auto &cell=q.c[i];auto &a=q.arc;
        const auto key=cell.key;
        auto base=centre31(a,i,.13f+.74f*unit(key,3));
        if(base.face<0)return {};
        const Vec axis=(a.now[i+1].p-a.now[i].p).norm();
        Vec push=project30(a.push[i],base.n);
        Vec shear=stress31(base);
        float f=sat30(cell.dose/std::max(.018f,std::min(cell.initial,cell.threshold)));
        float stretch=ramp(f);
        Vec v=shear*(.48f+.51f*unit(key,12))+axis*(.17f*(unit(key,19)-.5f));
        v=v*(1.f/std::max(1.f,v.len()/1.25f));
        float distance=cell.offset*(.24f+.55f*unit(key,5));
        Vec delta=push*(.00125f+distance*(1.f-.45f*stretch))+
                  v*(.006f+.043f*stretch)+(q.velocity[i]+q.velocity[i+1])*(.079f*stretch);
        Vec aim=v;
        Seat30 end{};
        for(int attempt=0;attempt<5;++attempt){
            end=base;aim=v;
            if(walk30(end,delta,aim) && facets[end.face].glass && end.n.dot(base.n)>.94f)break;
            end=base;delta=delta*.43f;
        }
        return {base,end,project30(aim,end.n)};
    }
    template<class Blocked>
    void drawNeck31(const float* m,const Strand31 &q,float lod,Blocked blocked){
        for(int i=0;i<ribs30;i++){
            auto &c=q.c[i];if(c.dose<.004f)continue;
            auto n=neck31(q,i);if(n.tip.face<0)continue;
            const Vec d=n.tip.p-n.base.p;
            const float len=d.len();
            const float f=sat30(c.dose/std::max(.018f,std::min(c.initial,c.threshold)));
            float alpha=lod*ramp(c.dose/.039f);
            const float radius=.0077f*std::cbrt(c.dose);
            Vec axis=len>.001f?d.norm():q.arc.push[i];
            if(len>radius*.85f && len<.06f && q.arc.wet[i]>.004f){
                Seat30 mid=n.base;Vec v{};
                if(walk30(mid,d*.50f,v) && facets[mid.face].glass && sq30(mid.p-(n.base.p+n.tip.p)*.5f)<.00000225f){
                    float width=radius*(.84f-.49f*ramp(f));
                    float visibility=alpha*(.43f+.22f*sat30(q.arc.wet[i]*4.6f));
                    emit30(m,mid,d*.673f,width,visibility,257.f+float(c.key&63u),.0f,.0f,blocked);
                }
            }
            const float pull=.31f+.41f*ramp(f);
            emit30(m,n.tip,axis*(radius*(1.f+pull)),radius*(1.f-.29f*pull),alpha*(.56f+.14f*f),
                       193.f+float(c.key&63u),pull,.57f,blocked);
        }
    }
    void dribble31(Strand31 &q,int i,bool primary){
        auto &c=q.c[i];
        const float amount=c.dose;
        if(!(amount>0.f))return;
        auto n=neck31(q,i);
        u32 key=c.key;c.dose=0.f;
        c.key=scramble30(c.key+0xb75619e7u);
        if(n.tip.face<0){bankLost30+=amount;return;}
        if(primary && amount>.053f && sq30(n.tip.p-n.base.p)<.0025f)
            trace30(n.base,n.tip,.00174f+.0023f*sat30(amount),.46f+.18f*sat30(amount),key);
        if(amount>.033f){
            const u32 id=scramble30(++sequence30);
            collect30(n.tip,amount,id,n.velocity,true);++drips30;
        }else store30(n.tip,amount);
        ++branches31;released31+=amount;bankOut30+=amount;
    }
    void finish31(Strand31 &q,bool primary){
        if(!q.arc.ready)return;
        for(int i=0;i<ribs30;i++){
            q.c[i].dose+=q.arc.wet[i];q.arc.wet[i]=0;
            dribble31(q,i,primary);
        }
        q.arc.ready=false;
    }
    void reverse30(Ridge30 &r,bool primary){
        float mass=0;
        for(int i=0;i<ribs30;i++)mass+=r.wet[i]+r.carry[i];
        if(mass<.00002f)return;
        const unsigned side=unsigned(&r-rim30);
        auto *slot=&rest31[2*side];
        if(slot->arc.ready && (!slot[1].arc.ready || slot[1].age>slot->age))++slot;
        auto &q=*slot;
        finish31(q,primary);
        auto &a=q.arc;
        a=r;q.age=0;q.uid=++serial31;q.source=side;
        for(int k=0;k<=ribs30;k++){
            a.now[k]=r.old[k];q.velocity[k]={};
        }
        // Work in the geometry of the last outgoing sample, before the
        // carrier reverses. Keep the exact previous cap profile and normals.
        for(int i=0;i<ribs30;i++){
            auto &c=q.c[i];c={};c.key=scramble30(q.uid*647u+i*19001u);
            a.wet[i]=0;a.carry[i]=0;
            if(!usable30(a.now[i],a.now[i+1]) || sq30(r.push[i])<.24f){
                drainRib30(r,i,1.f,r.push[i],primary);
                a.line[i]=0;continue;
            }
            const float captured=r.wet[i]*(.81f+.13f*unit(c.key,7));
            a.wet[i]=c.initial=captured+r.carry[i];
            r.wet[i]-=captured;r.carry[i]=0;left31+=a.wet[i];
            c.relief=r.line[i];
            const float position=(i+.5f)/ribs30;
            c.offset=.004f+(.016f+position*(.025f+.045f*position))*.57f*c.relief;
            // Correlated islands pin for different lengths of time. Wind is
            // integrated every frame so a stationary car can pull away mid-hold.
            const float island=unit(scramble30((q.uid+7)*527u+(i+1)/3),9);
            c.delay=.275f+.316f*island+.102f*unit(c.key,2)-.105f*sat30(c.initial-.29f);
            c.tau=.30f+.26f*unit(c.key,17);
            c.threshold=.204f+.325f*unit(c.key,11);
        }
        a.ready=true;a.since=std::max(.125f,a.since);
    }
    void stay31(float dt,bool primary){
        if(!(dt>0 && dt<=.15f))return;
        for(auto &q:rest31){
            auto &r=q.arc;if(!r.ready)continue;
            q.age+=dt;
            float amount=0;
            // Gravity drives a flux along the wet edge. A small capillary
            // pressure difference pulls the thinner links into rounder bulges.
            float flux[ribs30]{};
            for(int i=0;i+1<ribs30;i++){
                if(!usable30(r.now[i],r.now[i+1]) || !usable30(r.now[i+1],r.now[i+2]))continue;
                if(q.c[i].delay<-.018f || q.c[i+1].delay<-.018f)continue;
                const float l=r.wet[i],h=r.wet[i+1];
                if(l+h<.0005f)continue;
                Vec delta=(r.now[i+2].p-r.now[i].p)*.5f;
                float length=std::max(.009f,delta.len());
                const float pull=.018f*(h-l)/(.25f+l+h);
                const float drift=.234f*stress31(r.now[i+1]).dot(delta)*(1.f/length)+pull;
                float f=(drift<0.f?h:l)*std::clamp(dt*drift/length,-.28f,.28f);
                flux[i]-=f;flux[i+1]+=f;
            }
            for(int i=0;i<ribs30;i++){
                r.wet[i]+=flux[i];q.c[i].initial+=flux[i];
            }

            for(int i=0;i<ribs30;i++){
                auto &cell=q.c[i];float &m=r.wet[i];
                if(m+cell.dose<.0000002f){r.line[i]=0;continue;}
                const auto &s=r.now[i];
                if(!usable30(s,r.now[i+1])){
                    cell.dose+=m;m=0;r.line[i]=0;
                    dribble31(q,i,primary);continue;
                }
                // Re-wiping a deposit transfers it back to the rubber exactly
                // once. Do not count it as new rainfall or duplicate it.
                if(q.age>.092f){
                    auto mid=centre31(r,i,.5f);int bin=0;
                    const int w=capture30(mid,.0073f,bin);
                    if(w>=0 && (unsigned(w)!=q.source || q.age>.27f)){
                        rim30[w].wet[bin]+=m+cell.dose;
                        recovered31+=m+cell.dose;++returns31;
                        m=cell.dose=0;r.line[i]=0;continue;
                    }
                }
                Vec force=stress31(s);
                const float shear=std::min(2.1f,force.len());
                const float unpin=1.f+1.42f*shear+.32f*sat30(cell.initial-1.f);
                const float old=cell.delay;
                cell.delay-=dt*unpin;
                const float progress=ramp(std::max(0.f,-cell.delay)/cell.tau);
                if(old>0){
                    float aim=1.f-std::exp(-3.10f*std::max(0.f,m));
                    cell.relief+=(aim-cell.relief)*(-std::expm1(-dt*6.f));
                    auto along=(r.now[i+1].p-r.now[i].p).norm();
                    Vec across=project30(force,along);
                    r.push[i]=(r.push[i]+across*(dt*1.12f)).norm();
                }
                const float target=cell.initial*(1.f-progress);
                const float payment=std::max(0.f,m-target);
                cell.dose+=payment;m-=payment;
                const float full=sat30(m/std::max(.000001f,cell.initial));
                const float smooth=std::sqrt(full);
                r.line[i]=cell.relief*smooth;
                // Several small releases over the real trajectory of a
                // shrinking arc. Residual microdrops remain where they landed.
                if(cell.dose>=cell.threshold || m<.000002f){
                    if(m<.000002f){cell.dose+=m;m=0;}
                    dribble31(q,i,primary);
                }
                amount+=m+cell.dose;
            }
            if(amount<.00002f || q.age>1.44f){finish31(q,primary);continue;}
            for(int i=0;i<=ribs30;i++){
                const int a=std::max(i-1,0),b=std::min(i,ribs30-1);
                auto &s=r.now[i];if(s.face<0)continue;
                const float relax=.5f*(q.c[a].delay+q.c[b].delay);
                Vec slip=stress31(s);
                const float mobility=(.035f+.060f*sat30(r.wet[a]+r.wet[b]))*(.72f+.65f*unit(q.c[a].key,16))+.204f*ramp((.133f-relax)/.41f);
                Vec impulse=(r.push[a]+r.push[b])*(.064f*std::exp(-q.age*24.f));
                auto &v=q.velocity[i];
                v=v+(slip*mobility+impulse-v)*(-std::expm1(-dt*13.f));
                const Vec shift=v*(dt/std::max(1.f,v.len()/.171f));
                Seat30 t=s;Vec dir=v;
                if(walk30(t,shift,dir) && facets[t.face].glass && t.n.dot(s.n)>.94f){
                    s=t;v=project30(dir,s.n);
                }else v={};
            }
            if(primary)for(auto &p:r.caps)if(p.key && p.u>=0 && p.u<ribs30){
                int i=int(p.u);
                Vec span=(r.now[i+1].p-r.now[i].p);
                const float mix=ramp(-q.c[i].delay/.26f);
                p.u+=dt*(.12f+.88f*mix)*span.dot(q.velocity[i])/
                          std::max(.00015f,sq30(span));
                p.depth=std::clamp(p.depth+p.dv*dt,.008f,1.35f);
                p.dv*=std::exp(-dt*13.f);
            }
        }
    }
    void moveBank30(int j,float dt,bool primary){
        auto &e=edge29[j];auto &r=rim30[j];
        r.active=false;std::fill_n(r.flow,ribs30,0.f);
        const bool known=e.sample==frameNumber;
        const bool gap=!known || !r.ready || r.left>.10f;
        if(!known){
            if(r.ready){
                for(int i=0;i<ribs30;i++)drainRib30(r,i,1.f,r.push[i],primary);
                r.ready=false;
            }
            return;
        }
        const float motion=std::max((e.a-e.beforeA).len(),(e.b-e.beforeB).len());
        const bool reset=gap || motion>=.58f;
        if(!reset && !e.steps && motion<.0008f){
            for(int i=0;i<ribs30;i++)drainRib30(r,i,-std::expm1(-dt*3.7f),r.push[i],primary);
            return;
        }
        for(int k=0;k<=ribs30;k++){
            r.old[k]=r.now[k];
            r.now[k]=glass30(rubber30(e,float(k)/ribs30));
        }
        r.left=0.f;r.ready=true;r.travel=motion;
        Vec heading=(e.b-e.beforeB).norm();
        bool reverse=!reset && e.steps && r.heading.dot(heading)<-.42f;
        if(reverse)reverse30(r,primary);
        if(reset || reverse){
            r.since=0;++r.cycle;
            for(auto &p:r.caps)p.key=0;
            std::fill_n(r.line,ribs30,0.f);std::fill_n(r.expand,ribs30,0.f);
        }
        if(e.steps && motion>.0015f)r.heading=heading;
        if(reset){
            for(int i=0;i<ribs30;i++){
                drainRib30(r,i,1.f,r.push[i],primary);
                r.speed[i]=0.f;r.push[i]={};
            }
            return;
        }
        r.active=e.steps>0;
        float transfer[ribs30]{};
        for(int i=0;i<ribs30;i++){
            const auto &a=r.now[i],&b=r.now[i+1],&c=r.old[i],&d=r.old[i+1];
            if(!usable30(a,b) || !usable30(c,d)){
                drainRib30(r,i,1.f,r.push[i],primary);r.speed[i]=0;r.push[i]={};continue;
            }

            Vec tangent=(b.p-a.p).norm();
            Vec step=project30(project30((a.p+b.p-c.p-d.p)*.5f,a.n),tangent);
            r.speed[i]=std::min(9.f,step.len()/dt);
            if(step.len()>.00005f)r.push[i]=step.norm();
            const Vec g={felt[0],felt[1],felt[2]};
            const float slide=std::clamp(.022f*g.dot(tangent)+.0036f*wind30(a).dot(tangent)+
                  (.02f+.053f*r.speed[i])*sat30(float(i+1)/ribs30),-.38f,.67f);
            r.flow[i]=slide/std::max(.008f,(a.p-b.p).len());
            float wet=r.wet[i];
            if(wet<.00001f)continue;
            const float run=wet*std::min(.46f,dt*std::abs(slide)/std::max(.008f,(a.p-b.p).len()));
            int next=i+(slide<0.f?-1:1);
            if(next>=0 && next<ribs30 && usable30(r.now[next],r.now[next+1])){
                transfer[i]-=run;transfer[next]+=run;
            }
        }
        for(int i=0;i<ribs30;i++)r.wet[i]+=transfer[i];
    }
    // Test the swept quadrilateral in full 3D. A sloped windshield has
    // two nearly coincident XY projections near its foot, so a plan-view
    // box alone would collect water from paint or other window panels.
    int capture30(const Seat30 &s,float radius,int &bin)const{
        if(s.face<0 || !facets[s.face].glass)return -1;
        int found=-1;float nearest=radius*radius;
        for(int j=0;j<2;j++){
            const auto &r=rim30[j];const auto &e=edge29[j];
            if(!r.active)continue;
            if(s.p.x<std::min({e.a.x,e.b.x,e.beforeA.x,e.beforeB.x})-.12f ||
               s.p.x>std::max({e.a.x,e.b.x,e.beforeA.x,e.beforeB.x})+.12f ||
               s.p.y<std::min({e.a.y,e.b.y,e.beforeA.y,e.beforeB.y})-.12f ||
               s.p.y>std::max({e.a.y,e.b.y,e.beforeA.y,e.beforeB.y})+.12f)continue;
            for(int i=0;i<ribs30;i++){
                const auto &a=r.old[i],&b=r.old[i+1],&c=r.now[i],&d=r.now[i+1];
                if(!usable30(a,b) || !usable30(c,d) || s.n.dot(c.n)<.78f)continue;
                if(sq30(s.p-c.p)>(r.travel+.075f)*(r.travel+.075f))continue;
                // Project twice onto the ruled surface, clamping to both
                // endpoints. This also captures a drop grazing the tip.
                const Vec axis=b.p-a.p,span=c.p-a.p,turn=d.p-c.p-axis;
                Vec normal=axis.cross(span);
                float denom=sq30(normal);
                float u=denom>1.e-13f?sat30((s.p-a.p).cross(span).dot(normal)/denom):.5f;
                Vec line=span+turn*u;
                float v=sat30((s.p-a.p-axis*u).dot(line)/std::max(1.e-12f,sq30(line)));
                Vec width=axis+turn*v;
                u=sat30((s.p-a.p-span*v).dot(width)/std::max(1.e-12f,sq30(width)));
                line=span+turn*u;
                v=sat30((s.p-a.p-axis*u).dot(line)/std::max(1.e-12f,sq30(line)));
                float loss=sq30(a.p+axis*u+line*v-s.p);
                if(loss<nearest){nearest=loss;found=j;bin=i;}
            }
        }
        return found;
    }
    void transport30(Ridge30 &r,float dt,bool primary){
        if(!r.ready)return;
        // Local spreading is conservative and bounded. Deeper banks move
        // faster. Keep a scalloped leading edge and individual rivulets.
        float spread[ribs30]{};
        for(int i=1;i<ribs30;i++){
            if(!usable30(r.now[i-1],r.now[i]) || !usable30(r.now[i],r.now[i+1]))continue;
            float t=(r.wet[i-1]-r.wet[i])*std::min(.29f,dt*6.2f);
            spread[i-1]-=t;spread[i]+=t;
        }
        for(int i=0;i<ribs30;i++){
            auto &mass=r.wet[i];mass+=spread[i];if(mass<=0.f)continue;
            const auto &a=r.now[i],&b=r.now[i+1];
            if(!usable30(a,b)){drainRib30(r,i,1.f,r.push[i],primary);continue;}
            Vec axis=(b.p-a.p).norm();
            const bool tip=i+1==ribs30 || r.now[i+2].face<0;
            const bool root=i==0 || r.now[i-1].face<0;
            const float capacity=.47f+.35f*unit(unsigned(i)*241217u,7);
            float out=std::max(0.f,mass-capacity)*(-std::expm1(-dt*14.f));
            out+=std::min(mass,capacity)*(-std::expm1(-dt*(tip?7.4f:(root?4.2f:.44f))));
            out=std::min(mass,out);mass-=out;
            r.carry[i]+=out;
            const float threshold=(tip||root?.16f:.32f)+.20f*unit(scramble30(101u+unsigned(i)),6);
            if(r.carry[i]>threshold || (mass<.014f && r.carry[i]>.00001f)){
                Vec v=tip?axis:(root?axis*(-1.f):r.push[i]);
                const float amount=r.carry[i];r.carry[i]=0;
                Seat30 base=tip?b:a;Vec rate{};
                if(!tip && !root){
                    const float u=unit(scramble30(++sequence30),13);
                    walk30(base,(b.p-a.p)*u,rate);
                }
                leave30(base,v*(.014f+.022f*sat30(amount*1.48f)),
                        v*(.17f+.34f*sat30(r.speed[i]*.5f)),amount,scramble30(++sequence30),primary);
            }
        }
    }
    void wipeSurface29(const float *,float dt,bool primary){
        // Ignore missing or discontinuous poses. A camera cut never wipes an artificial chord.
        if(!(dt>0.f && dt<=.15f))return;
        bool moving=false;
        for(auto &e:edge29){
            e.steps=0;
            const auto old=e.sample;
            if(frameNumber!=old+1)rim30[&e-edge29].left=1.f;
            e.beforeA=e.a;e.beforeB=e.b;
            if(e.synthetic==frameNumber){
                for(int j=0;j<=ribs30;++j){e.prevCurve[j]=e.curve[j];e.curve[j]=e.next[j];}
                e.a=e.curve[0];e.b=e.curve[ribs30];
            }else continue;
            e.sample=frameNumber;
            const float travel=std::max((e.a-e.beforeA).len(),(e.b-e.beforeB).len());
            if(frameNumber!=old+1 || !(travel>.0008f && travel<.58f))continue;
            e.steps=std::min(32,1+int(travel/.016f));moving=true;
        }
        for(int j=0;j<2;++j)moveBank30(j,dt,primary);
        int wiped=0,cleared=0,paths=0,bin=0;float pushed=0;
        auto catch30=[&](int j,int k,float amount){
            if(!(amount>0))return;
            rim30[j].wet[k]+=amount;bankIn30+=amount;pushed+=amount;
        };
        if(moving){
            int dst=0;
            for(int i=0;i<filmCount;i++){
                auto &b=filmDrops[i];
                int j=b.grace>.001f?-1:capture30(b.s,.0086f+.0055f*std::cbrt(b.mass),bin);
                if(j>=0){catch30(j,bin,b.mass);++wiped;}
                else filmDrops[dst++]=b;
            }
            filmCount=dst;
            for(auto &p:pearls30){
                if(p.water<=0.f || !facets[p.s.face].glass)continue;
                const int j=capture30(p.s,.0077f,bin);
                if(j>=0){
                    catch30(j,bin,p.water);p.water=0.f;++squeegee30;
                }
            }
            for(auto &p:wet30){
                if(p.wet<.0001f)continue;
                const int j=capture30(p.s,.014f,bin);if(j<0)continue;
                float &pool=water30(p);
                catch30(j,bin,pool*.88f);pool*=.12f;p.touched=filmTime;++cleared;
            }
            for(unsigned n=0;n<std::min(trackNext,unsigned(trackCap30));n++){
                auto &p=tracks[n];if(p.fade<.002f || filmTime-p.stamp>1.31f)continue;
                const int j=capture30(p.s,.020f,bin);if(j>=0){p.fade=0.f;++paths;}
            }
        }
        stay31(dt,primary);
        swept30+=wiped;
        stats.cleared=cleared;stats.paths=paths;stats.swept=pushed;
        for(auto &r:rim30){transport30(r,dt,primary);stir30(r,dt,primary);}
    }
    // Lagrangian samples of the *existing* bank, without adding mass.
    // They move along the blade with the same flux as the 24 reservoirs.
    // A separate radial degree of freedom gives the contact line inertia.
    void stir30(Ridge30 &r,float dt,bool primary){
        if(!primary || !r.ready || dt<=0)return;
        r.since+=dt;
        const float h=std::min(.04f,dt);
        for(int i=0;i<ribs30;++i){
            const float pressure=1.f-std::exp(-3.35f*(r.wet[i]+r.carry[i]*.77f));
            const float goal=pressure*(.59f+.52f*ramp(r.speed[i]*.29f));
            r.expand[i]+=h*std::clamp(246.f*(goal-r.line[i])-22.f*r.expand[i],-220.f,220.f);
            r.line[i]=std::clamp(r.line[i]+r.expand[i]*h,0.f,1.17f);
        }
        for(int m=0;m<r.nDrops;++m){
            auto &p=r.caps[m];
            if(!p.key || p.u<0 || p.u>=ribs30 || p.age>p.life){
                u32 key=scramble30((m+1)*317u+r.cycle*19937u+p.key+1979u)|1u;
                // Replenish markers across the wetted line. Never wrap a
                // tracer past the outer tip and visibly back to the hub.
                float u=(m+.11f+.78f*unit(key,14))*ribs30/r.nDrops;
                if(p.key)u+=.93f*(unit(key,1)-.5f);
                u=u>=ribs30?u-ribs30:(u<0.f?u+ribs30:u);
                const float age=p.key?0.f:.092f+.164f*unit(key,6);
                const float b=unit(key,16);
                p={key,u,b*b,0,age,.28f+.66f*unit(key,8)};
            }
            int k=std::clamp(int(p.u),0,ribs30-1);
            const float travel=std::min(28.f,std::max(-28.f,r.flow[k]));
            const float bias=unit(p.key,16);
            p.u+=dt*(travel*(.41f+.52f*unit(p.key,0))+.65f*std::sin(p.age*12.f+p.key%71));
            p.age+=dt;
            float phase=std::sin(filmTime*8.3f-p.u*.89f+unit(p.key,9)*4.1f);
            float goal=(.1f+.99f*bias*bias+.15f*phase);
            p.dv+=h*(122.f*(goal-p.depth)-13.f*p.dv);
            p.depth=std::clamp(p.depth+h*p.dv,.006f,1.39f);
        }
    }
    // A moving contact line on the glass. The reservoirs own all the mass.
    // Their advected samples corrugate the front, so translating the wiper
    // through a new area cannot stamp the same shape at every angle.
    static constexpr int columns30=5, nodes30=ribs30*columns30+1;
    struct River30 {
        float reach[nodes30]{},sum[nodes30]{},count[nodes30]{},bulge[nodes30]{};
        struct Edge {Vec foot,tip;float side=0;int face=-1;};
        Edge edge[nodes30]{};
    };
    static float fadeCap30(const Ridge30::Lobe &p){
        return ramp((p.age+.009f)/.084f)*ramp((p.life-p.age)/.124f);
    }
    static float spanCap30(float t,float pressure,float growth){
        return (.016f+t*(.025f+.045f*t))*pressure*(.65f+.47f*growth);
    }
    static float sampleCap30(const River30 &h,float u){
        const float q=sat30(u/ribs30)*(nodes30-1);
        const int i=std::min(nodes30-2,int(q));
        return h.reach[i]+(h.reach[i+1]-h.reach[i])*(q-i);
    }
    template<class Blocked>
    void sheet30(const float *m,const Ridge30 &r,River30 &h,float lod,bool primary,Blocked blocked){
        const float growth=primary?ramp(r.since/.126f):1.f;
        if(growth<.003f || lod<.004f)return;
        const int stride=primary?1:columns30;
        if(primary)for(const auto &p:r.caps){
            if(!p.key || p.u<0 || p.u>=ribs30)continue;
            const float x=p.u*columns30;
            const float age=fadeCap30(p);
            const float bias=unit(p.key,12);
            const float depth=sat30(p.depth*.84f);
            const int j=int(x);
            for(int k=std::max(0,j-3);k<=std::min(nodes30-1,j+4);k++){
                float f=1.f-(k-x)*(k-x)*(.094f-.035f*bias);
                if(f<=0.f)continue;
                f=f*f*age*(.19f+.81f*bias);
                h.count[k]+=f;
                h.sum[k]+=depth*f;
                h.bulge[k]+=depth*depth*depth*f;
            }
        }
        auto pos=[&](Vec v){
            return Vec{m[12]+m[0]*v.x+m[4]*v.y+m[8]*v.z,
                       m[13]+m[1]*v.x+m[5]*v.y+m[9]*v.z,
                       m[14]+m[2]*v.x+m[6]*v.y+m[10]*v.z};
        };
        auto delta=[&](Vec v){
            return Vec{m[0]*v.x+m[4]*v.y+m[8]*v.z,
                       m[1]*v.x+m[5]*v.y+m[9]*v.z,
                       m[2]*v.x+m[6]*v.y+m[10]*v.z};
        };
        // A pair of signed 12-bit spans fits losslessly into the integer
        // precision of one float. Deltas are in 1/16384 metre units.
        auto both=[](float a,float b){
            auto pack=[](float x){return std::clamp(int(std::round(x*16384.f))+2048,0,4095);};
            return float(pack(a)*4096+pack(b));
        };
        for(int k=0;k<nodes30;k+=stride){
            const float t=float(k)/(nodes30-1);
            const int i=std::min(ribs30-1,k/columns30);
            const float frac=t*ribs30-i;
            const int adj=std::clamp(i+(frac>.5f?1:-1),0,ribs30-1);
            const float w=std::abs(frac-.5f);
            const auto &a=r.now[i],&b=r.now[i+1];
            if(!usable30(a,b) || sq30(r.push[i])<.28f)continue;
            auto pressure=[&](int j){
                const float vol=r.wet[j]+.77f*r.carry[j];
                const float now=1.f-std::exp(-3.35f*vol);
                return primary?std::min(now*1.66f,r.line[j]*.77f+now*.23f):now*.73f;
            };
            const float level=(1.f-w)*pressure(i)+w*pressure(adj);
            if(level<.016f)continue;
            Vec push=(r.push[i]*(1.f-w)+r.push[adj]*w).norm();
            const float span=spanCap30(t,level,growth);
            // Pinned roots and coalescing fingers. Near the ends the edge
            // rounds off before separate water is released from the cap.
            const float mean=(h.sum[k]+.65f)/(h.count[k]+1.7f);
            const float lobes=1.f-std::exp(-h.bulge[k]*1.03f);
            const float taper=.31f+.69f*ramp(std::min(t,1.f-t)*27.f);
            float reach=taper*span*(.16f+.58f*mean+.38f*lobes)+.0049f*sat30(9.f*level);
            if(k==0 || k==nodes30-1)reach*=.64f;
            Seat30 foot=a;Vec v{};
            if(frac>.999f)foot=b;
            else if(frac>.0001f && !walk30(foot,(b.p-a.p)*frac,v))continue;
            if(!facets[foot.face].glass)continue;
            Seat30 end{};
            for(int trial=0;trial<4;trial++){
                end=foot;
                if(walk30(end,push*reach,v) && facets[end.face].glass && end.n.dot(foot.n)>.94f)break;
                reach*=.57f;end={};
            }
            if(end.face<0 || reach<.001f)continue;
            if(sq30(end.p-foot.p)>.014f)continue;
            h.reach[k]=reach;
            auto &edge=h.edge[k];edge.face=foot.face;
            edge.foot=foot.p+foot.n*.00145f;
            edge.tip=end.p+end.n*.00165f;
            edge.side=level;
            if(k<stride)continue;
            const auto &prev=h.edge[k-stride];
            if(prev.face<0 || sq30(prev.foot-edge.foot)>(primary?.00058f:.0036f) ||
               sq30(prev.tip-edge.tip)>.0049f)continue;
            if((prev.tip-prev.foot).dot(edge.tip-edge.foot)<0.f)continue;
            Record q{};
            Vec x=pos(prev.foot),d=delta(edge.foot-prev.foot);
            q.pos[0]=x.x;q.pos[1]=x.y;q.pos[2]=x.z;
            if(blocked(q.pos))continue;
            q.axis[0]=d.x;q.axis[1]=d.y;q.axis[2]=d.z;
            const Vec rise=delta(prev.tip-prev.foot),next=delta(edge.tip-edge.foot);
            q.flow[0]=both(rise.x,next.x);q.flow[1]=both(rise.y,next.y);q.flow[2]=both(rise.z,next.z);
            q.width=float(k-stride)/columns30+1.f;
            q.flow[3]=float(k)/columns30+1.f;
            q.seed=322.f;q.alpha=std::clamp(lod*growth,.001f,.98f);
            records.push_back(q);
        }
    }

    template<class Blocked>
    void drawCrest30(const float *m,const Ridge30 &r,const River30 &surface,float lod,Blocked blocked){
        const float growth=ramp(r.since/.126f);
        if(growth<=.001f)return;
        for(auto &p:r.caps){
            if(p.u<0 || p.u>=ribs30 || p.key==0)continue;
            int i=int(p.u);
            const auto &a=r.now[i],&b=r.now[i+1];
            if(!usable30(a,b) || sq30(r.push[i])<.28f)continue;
            const float u=p.u-i;
            const int adj=std::clamp(i+(u>.5f?1:-1),0,ribs30-1);
            const float weight=std::abs(u-.5f);
            const float level=r.line[i]+(r.line[adj]-r.line[i])*weight;
            if(level<.027f)continue;
            const float tip=p.u/ribs30;
            const float fullness=sat30(level);
            const float span=spanCap30(tip,level,growth);
            const float fade=fadeCap30(p);
            const float opacity=lod*fade*growth*ramp((level-.018f)/.32f)*(.68f+.31f*tip);
            if(opacity<.008f)continue;
            Vec direction=r.push[i]*(1.f-weight)+r.push[adj]*weight;
            const float reach=.0043f+span*p.depth;
            const float excess=reach-sampleCap30(surface,p.u);
            const float free=ramp((excess+.005f)/.013f);
            const float edge=1.f-ramp(std::abs(excess)/.0086f);
            const float visible=opacity*(.066f+.76f*free+.64f*edge);
            if(visible<.063f)continue;
            Vec v{};
            Seat30 cap=a;
            if(!walk30(cap,(b.p-a.p)*u+direction*reach,v) || !facets[cap.face].glass ||
               cap.n.dot(a.n)<.86f)continue;
            const float bias=unit(p.key,12);
            const float size=(.0022f+.0049f*bias*bias)*(.96f+.41f*edge)*(.60f+.49f*fullness)*(.81f+.47f*tip);
            Vec tangent=(b.p-a.p).norm();
            Vec dir=(tangent*(unit(p.key,0)-.37f)+direction).norm();
            const float lobe=1.05f+.48f*unit(p.key,7)+.16f*std::min(.99f,std::abs(p.dv));
            emit30(m,cap,dir*(size*lobe),size,visible*(.60f+.28f*unit(p.key,19)),324.f,
                   float(p.key&1023u)/1024.f,fullness,blocked);
        }
    }
    template<class Blocked>
    void drawRidges30(const float *m,float lod,bool primary,Blocked blocked){
        for(const auto &q:rest31)if(q.arc.ready){
            River30 patch{};
            const float opacity=lod*(1.f-.19f*ramp(q.age/.55f));
            sheet30(m,q.arc,patch,opacity,primary,blocked);
            if(primary){drawCrest30(m,q.arc,patch,opacity,blocked);drawNeck31(m,q,lod,blocked);}
        }
        for(auto &r:rim30){
            if(!r.ready)continue;
            River30 surface{};
            sheet30(m,r,surface,lod,primary,blocked);
            if(primary)drawCrest30(m,r,surface,lod,blocked);
        }
    }
    void clearWater(){
        resetSheet();underRoof=false;shelteredTime=0.f;windSampled=false;windYaw=0.f;
        nSide=0;wheelIntake=drained=0;
        for(auto &w:tyres){w.carry=w.omega=w.stored=0;w.oriented=false;w.well={};w.leading31={};w.rollSign31=1.f;w.patch.clear();}
        hits.clear();carry=0;resetFilm();mixCount=splitCount=0;
    }
    void reset(u32 player,u32 vehicle) {
        for(auto &w:edge29)w={};
        car=player;model=vehicle;visible=0;carry=0;sampled=false;
        surface.clear();clearWater();pitch=.064f;upgraded=queueDetail=false;
        facets.clear();branches.clear();std::fill_n(pane,nx*ny,false);
        for(auto &w:tyres)w=TyreState{};
        incoming=onGlass=sideHits=wheelRays=wheelHits=reattached=lipHits=wetReturns=0;
        for(int y=0;y<ny;++y)for(int x=0;x<nx;++x){
            float jx=.05f+.9f*float(random()&65535)/65536.f;
            float jy=.05f+.9f*float(random()&65535)/65536.f;
            grid[y*nx+x]={(x+jx-nx/2)*pitch,(y+jy-ny/2)*pitch,-100.f,0,0};
        }
    }
