    unsigned mixCount=0,splitCount=0;
    void mingle(float dt,float speed,bool primary){
        if(!(dt>0.f && speed>4.f))return;
        int heads[64]={},chain[128];
        const int count=std::min<int>(int(hits.size()),128);
        int divisions=0;
        for(int i=0;i<count;i++){
            auto &a=hits[i].mist;
            if(a.age<.001f||a.age>=a.life||a.mass<.004f)continue;
            const float size=.06f+.62f*a.age;
            const u32 cell=(u32(int(std::floor(a.pos[0]*2.8f)))*11u+
                u32(int(std::floor(a.pos[1]*2.8f)))*17u+
                u32(int(std::floor(a.pos[2]*2.8f)))*5u)&63u;
            for(int slot=heads[cell];slot>0;slot=chain[slot-1]){
                auto &b=hits[slot-1].mist;
                if(b.mass<.002f)continue;
                float r2=0,slip=0;
                for(int k=0;k<3;k++){
                    const float d=b.pos[k]-a.pos[k],dv=b.v[k]-a.v[k];r2+=d*d;slip+=dv*dv;
                }
                const float range=size+.06f+.62f*b.age;
                if(r2>range*range)continue;
                const float sum=a.mass+b.mass,f=a.mass/sum;
                const float rate=std::min(.48f,dt*13.f)*(1.f-r2/(range*range));
                for(int k=0;k<3;k++){
                    const float dv=(b.v[k]-a.v[k])*rate;
                    a.v[k]+=dv*(1.f-f);b.v[k]-=dv*f;
                }
                if(slip<52.f && r2<.37f*range*range && sum<2.35f){
                    for(int k=0;k<3;k++){
                        a.pos[k]=f*a.pos[k]+(1.f-f)*b.pos[k];
                        a.v[k]=f*a.v[k]+(1.f-f)*b.v[k];
                    }
                    a.drag=f*a.drag+(1.f-f)*b.drag;
                    a.life=std::max(a.age+.035f,f*a.life+(1.f-f)*b.life);
                    a.mass=sum;b.mass=0.f;mixCount++;
                    break;
                }
            }
            chain[i]=heads[cell];heads[cell]=i+1;
            if(speed>26.f&&a.mass>1.46f&&a.age>.056f&&a.age<a.life-.06f&&divisions<(primary?2:1)){
                // Reuse a consumed slot, never resize the live hit list.
                for(int j=0;j<i;j++){
                    auto &b=hits[j].mist;
                    if(b.mass>.001f||hits[j].age>hits[i].age+.052f)continue;
                    b=a;b.mass=a.mass*.4f;a.mass-=b.mass;
                    b.life=hits[j].age+(a.life-a.age);b.age=hits[j].age;
                    b.spin=-a.spin;b.phase+=2.52f;b.drag*=1.14f;
                    a.v[2]+=.32f;b.v[2]-=.48f;divisions++;splitCount++;break;
                }
            }
        }
    }
    float previousPose[16]{},previousV[3]{},smoothedA[3]{};
    float felt[3]={0,0,-9.81f},airTime=0.f,landing=0.f;
    bool havePose=false;
    void motionStep(const float *m,const float *velocity,float dt,bool inAir){
        float displacement2=0;
        for(int k=0;k<3;++k){
            float d=m[12+k]-previousPose[12+k]-velocity[k]*dt;
            displacement2+=d*d;
        }
        if(havePose && displacement2>16.f)clearWater(); // respawn
        if(!havePose){
            memcpy(previousPose,m,sizeof previousPose);memcpy(previousV,velocity,sizeof previousV);
            havePose=true;
        }
        if(dt<=0.f)return;
        landing=inAir?0.f:(airTime>.06f?ramp((airTime-.06f)/.24f):landing*std::exp(-dt*13.f));
        airTime=inAir?airTime+dt:0.f;
        // Difference in world coordinates includes centripetal acceleration.
        // Filter before rotation so yaw alone does not throw the film sideways.
        const float blend=-std::expm1(-dt*14.f);
        for(int k=0;k<3;++k){
            const float raw=(velocity[k]-previousV[k])/std::max(.003f,dt);
            smoothedA[k]+=blend*(std::clamp(raw,-64.f,64.f)-smoothedA[k]);
            previousV[k]=velocity[k];
        }
        for(int j=0;j<3;++j){
            float force=-9.81f*m[4*j+2];
            for(int k=0;k<3;++k)force-=smoothedA[k]*m[4*j+k];
            felt[j]=std::clamp(force,j==2?-45.f:-26.f,j==2?12.f:26.f);
        }
        if(inAir)felt[2]=std::clamp(felt[2],-1.4f,5.5f);
    }
    // Diffuse spray. No fixed attachment once water has left the surface.
    // Each tracer represents a narrow droplet size band and carries liquid.
    struct Tracer27 {
        Vec p,v;
        float age,lag,life,water,coarse,energy,edges;
        u32 key;
    };
    static constexpr int capacity27=1536;
    Tracer27 cloud[capacity27]{};
    int cloudCount=0;
    float advX=0,advY=0;
    unsigned released27=0,absorbed27=0;
    int friends27=0,solo27=0,wakes27=0;
    float gap27=0;
    static Vec load27(const float *p){return {p[0],p[1],p[2]};}
    static unsigned hash27(unsigned x){
        x^=x>>16;x*=0x7feb352du;x^=x>>15;x*=0x846ca68bu;return x^(x>>16);
    }
    static float rnd27(unsigned x){return float(hash27(x)>>8)*(1.f/16777216.f);}
    // Use a continuous impinging flux on the actual hull for the fine
    // aerosol. The finite mesh-hit samples only modulate that source.
    float pulse28[nx*ny]{},visible28=0.f;
    bool field28=false;
    void tick28(float dt){
        const float k=std::exp(-dt*16.5f);
        for(float &x:pulse28)x*=k;
    }
    void hit28(const Point &p,float fraction){
        const int x=int(p.x/pitch+nx/2),y=int(p.y/pitch+ny/2);
        const float wet=std::min(1.5f,2.85f*fraction);
        for(int j=std::max(y-2,0);j<=std::min(ny-1,y+2);j++)
        for(int i=std::max(x-3,0);i<=std::min(nx-1,x+3);i++){
            float d=.075f*(i-x)*(i-x)+.18f*(y-j)*(y-j);
            if(d<1.f)pulse28[i+j*nx]+=wet*(1.f-d)*(1.f-d);
        }
    }
    void boundary28(Boundary &src,const float *m,unsigned slot,float scale,float xc,float zc,const Cover *cover){
        src.slot=slot;src.car=car;src.model=model;src.scale=scale;
        src.rear=(rear-xc)/scale;src.nose=(nose-xc)/scale;src.halfWidth=halfWidth/scale;
        src.peak=(branches.front().hi[2]-zc)/scale;
        src.strength=visible28;src.airborne=ramp(airTime/.093f);src.yaw=windYaw;
        memcpy(src.basis,m,sizeof(src.basis));
        for(int k=0;k<3;k++){
            src.centre[k]=m[12+k]+xc*m[k]+zc*m[8+k];
            src.velocity[k]=-windBody[k];
        }
        src.travel[0]=advX/scale;src.travel[1]=advY/scale;

        const float inverse=1.f/scale;
        const float cx=-windBody[0]+7.6f*m[2],cy=-windBody[1]+7.6f*m[6],cz=-windBody[2]+7.6f*m[10];
        const float u=std::abs(cx),v=std::abs(cy);
        // Negative feed tags a covered column, including the open air behind
        // the rear bumper at a tunnel portal. Dry solid has zero feed.
        for(int j=0;j<48;++j)for(int i=0;i<96;++i){
            const float x=xc+scale*.075f*(i-47.5f),y=scale*.075f*(j-23.5f);
            const float z=height(x,y);
            auto &c=src.grid[j][i];
            const bool solid=z>.235f;
            c={solid?(z-zc)*inverse:-1.6f,0,0,0};
            if(cover){
                float top=std::max(z,zc)+.045f*scale;
                if(cover->covered(m[12]+m[0]*x+m[4]*y+m[8]*top,
                                  m[13]+m[1]*x+m[5]*y+m[9]*top,
                                  m[14]+m[2]*x+m[6]*y+m[10]*top)){c.feed=-1.f;continue;}
            }
            if(!solid)continue;
            const int a=std::clamp(int(x/pitch+nx/2),0,nx-1),b=std::clamp(int(y/pitch+ny/2),0,ny-1);
            const int idx=a+b*nx;
            const auto &s=windGrid[idx];
            c.dx=std::clamp(s.dx,-1.35f,1.35f);c.dy=std::clamp(s.dy,-1.35f,1.35f);
            float loss=(s.lee[cx>0?0:1]*u+s.lee[cy>0?2:3]*v)/(u+v+.5f);
            const float normal=(cz-(cx-windYaw*y)*c.dx-(cy+windYaw*x)*c.dy)
                              /std::sqrt(1.f+c.dx*c.dx+c.dy*c.dy);
            const float flux=std::max(0.f,normal);
            // Sublinear response keeps steep glass from acting like a jet.
            const float potential=flux/(7.6f+flux);
            c.feed=potential*(.88f+.37f*pulse28[idx]/(.48f+pulse28[idx]))*(1.f-loss);
        }
    }
    void resetSheet(){
        field28=false;visible28=0;std::fill_n(pulse28,nx*ny,0.f);
        cloudCount=0;havePose=false;airTime=landing=advX=advY=0.f;
        for(float &x:smoothedA)x=0.f;
        felt[0]=felt[1]=0.f;felt[2]=-9.81f;
        released27=absorbed27=0;friends27=solo27=wakes27=0;gap27=0;
    }
    void entrain(Hit &hit,const float *m,float density,bool primary,float vn,float impactWater,float conversion){
        auto &drop=hit.mist;
        if(impactWater<.0001f || conversion<=.001f)return;
        const auto &b=hit.point;
        const Vec U=load27(m),V=load27(m+4),W=load27(m+8),carV=load27(hit.v);
        float ux,uy,uz;flowAt(b.x,b.y,ux,uy,uz);
        const float shear=std::hypot(ux,uy);
        const float speed=carV.len(),fast=ramp((speed-4.f)/49.f);
        // Potential from incident energy and local flow separation. Make
        // shallow, grazing contacts much less likely to atomise than a
        // leading edge. The dispersed part is taken out of the same hit.
        const float normal=vn*vn/(vn*vn+125.f);
        const float slope=std::clamp(-b.dx,-.9f,.9f);
        const float pressure=ramp((speed-shear)/std::max(8.f,speed*.63f));
        const float stress=ramp((shear-7.f)/53.f);
        const float potential=(.59f*normal+.24f*stress+.17f*pressure)*ramp((speed-1.5f)/13.f);
        const float activation=ramp((potential-.07f)/.38f);
        if(activation<=0.f)return;
        int count=primary?int(4.f+6.f*fast+3.f*normal):int(1.f+density*3.6f);
        // Wide vehicles intercept far more impacts. Distribute the same
        // available liquid over fewer tracers per impact before the cap.
        const float catchment=(nose-rear)*halfWidth;
        count=std::max(1,int(.5f+count*std::min(1.f,5.7f/std::max(1.f,catchment))));
        const float weight=activation*(.55f+.45f*ramp(vn/11.f));
        const float fraction=weight*(.73f+.16f*stress);
        const float water=impactWater*conversion*fraction;
        if(water<.0002f)return;
        count=std::min(count,capacity27-cloudCount);if(count<=0)return;
        drop.mass*=1.f-fraction;
        const float side=std::clamp(b.y/std::max(.52f,halfWidth),-1.f,1.f);
        const float thin=std::clamp(ux,-97.f,97.f);
        const float slopeV=std::clamp(uz,-5.f,14.f);
        for(int k=0;k<count;k++){
            auto &a=cloud[cloudCount++];a={};
            const u32 key=hash27(hit.key+0x9e3779b9u*(k+1));a.key=key;
            const float f=rnd27(key),g=rnd27(key+1),h=rnd27(key+2);
            // Stratification gives every large impact a mixture of
            // entrained mist and independently travelling larger drops.
            a.coarse=(k+f)/count;
            a.water=water/(count*std::max(.32f,density));
            a.energy=potential;
            a.life=.102f+.121f*fast+.086f*h+.047f*a.coarse;
            a.lag=hit.age;
            const float a0=6.2831853f*g;
            const float slip=.074f+.19f*(1.f-a.coarse)+.04f*h;
            const float splash=(.42f+1.62f*normal)*(.37f+.83f*f);
            a.p=load27(drop.pos);
            a.v=carV+U*(thin*slip+std::cos(a0)*splash)
                 +V*(uy*.19f+1.25f*splash*std::sin(a0)+side*speed*(.015f+.02f*pressure))
                 +W*(.22f+.95f*splash+.09f*slopeV+.67f*std::max(0.f,slope)+.35f*landing);
            ++released27;
        }
    }
    // A local particle-in-cell transfer over the *previous* world positions.
    // Store velocities relative to the car to avoid large canceling moments.
    // Stamped bins prevent wraparound neighbours and stale mass between cars.
    struct Bin27 {unsigned stamp=0;float weight=0.f;Vec momentum{};};
    struct Phase27 {
        static constexpr unsigned slots=32768;
        Bin27 cell[slots]{};
        unsigned epoch=0;
        void start(){if(++epoch==0){for(auto &b:cell)b.stamp=0;epoch=1;}}
        // 64 x 16 x 32 physical bins. Inactive extremes stay ballistic.
        static int bin(Vec p){
            int i=int(std::floor(p.x/.295f))+40;
            int j=int(std::floor(p.y/.285f))+8;
            int k=int(std::floor(p.z/.157f))+2;
            return unsigned(i)<64 && unsigned(j)<16 && unsigned(k)<32 ? i+64*j+1024*k:-1;
        }
        void add(int key,float mass,Vec v){
            if(key<0)return;
            auto &b=cell[key];
            if(b.stamp!=epoch)b={epoch,0,{}};
            b.weight+=mass;b.momentum=b.momentum+v*mass;
        }
        Vec nearby(int key,float mass,Vec v,float &strength,Vec &grad)const{
            strength=0;grad={};
            if(key<0)return v;
            float w=-mass;Vec sum=v*(-mass);
            const int ox=key%64,oy=(key>>6)%16,oz=key>>10;
            auto sample=[&](int index,float f){
                const auto &b=cell[index];
                if(b.stamp!=epoch)return 0.f;
                w+=f*b.weight;sum=sum+b.momentum*f;return b.weight;
            };
            sample(key,1.f);
            grad.x=(ox<63?sample(key+1,.39f):0.f)-(ox?sample(key-1,.39f):0.f);
            grad.y=(oy<15?sample(key+64,.39f):0.f)-(oy?sample(key-64,.39f):0.f);
            grad.z=(oz<31?sample(key+1024,.35f):0.f)-(oz?sample(key-1024,.35f):0.f);
            strength=ramp((w-.024f)/.46f);
            grad=grad*(1.f/(.13f+std::max(.0f,w)));
            return w>.0001f?sum*(1.f/w):v;
        }
    };
    template<class Blocked>
    void flowSheet(const float *m,const float *vel,float speed,float dt,float lod,bool primary,Blocked blocked){
        const Vec X=load27(m),Y=load27(m+4),Z=load27(m+8),P=load27(m+12),C=load27(vel);
        const Vec last=load27(previousPose+12);
        auto local=[&](Vec p){return Vec{p.dot(X),p.dot(Y),p.dot(Z)};};
        auto world=[&](Vec p){return X*p.x+Y*p.y+Z*p.z;};
        const float fast=ramp((speed-3.f)/48.f);
        advX+=dt*windBody[0]*(.28f+.16f*fast);
        advY+=dt*windBody[1]*.47f;
        // Scratch is per execution thread. The epoch resets all bins for each car.
        auto masked=[&](Vec v){float xyz[3]={v.x,v.y,v.z};return blocked(xyz);};
        static thread_local Phase27 field;
        field.start();
        for(int i=0;i<cloudCount;i++){
            auto &a=cloud[i];
            const Vec origin=a.lag>=0.f?P-C*a.lag:last;
            field.add(field.bin(local(a.p-origin)),a.water,a.v-C);
        }
        int used=0,joined=0,isolated=0,wakes=0;
        float peak=0.f;
        for(int i=0;i<cloudCount;i++){
            auto a=cloud[i];
            float elapsed=a.lag>=0?std::min(dt,a.lag):dt;
            const Vec origin=a.lag>=0?P-C*a.lag:last;
            if(dt>0)a.lag=-1;
            if(a.age+elapsed>=a.life)continue;
            Vec r=local(a.p-origin);
            float support;Vec grad;
            Vec carrier=field.nearby(field.bin(r),a.water,a.v-C,support,grad);
            const float fine=1.f-a.coarse*a.coarse;
            // The particle spends more time following the surrounding
            // flow in dense spray. Isolated drops retain their inertia.
            const float mix=support*(.23f+.67f*fine)*(-std::expm1(-elapsed*22.f));
            a.v=a.v+((carrier-(a.v-C))-world(grad)*.57f)*mix;
            const float invTau=3.25f+fine*fine*(13.5f+fast*9.5f);
            const int steps=std::clamp(1+int(elapsed*(64.f+speed*2.4f)),1,24);
            const float h=elapsed/steps;
            const float drag=-std::expm1(-h*invTau);
            bool dead=false;
            float top=nearbyFloor30(r.x,r.y,r.z),gap=r.z-top;
            const float phase=6.2831853f*rnd27(a.key+33);
            const float sideSign=r.y<0?-1.f:1.f;

            for(int s=0;s<steps;s++){
                const float tail=rear-r.x;
                float wake=ramp((tail+.59f)/1.09f);
                float edge=ramp((std::abs(r.y)/std::max(.45f,halfWidth)-.49f)/.53f);
                a.edges=std::max(a.edges,edge);
                const float skin=top>.24f ? 1.f-ramp((gap-.012f)/.24f):0.f;
                const float coupled=skin*(1.f-ramp(airTime/.08f));
                Vec air{}; // zero world wind away from the car
                if(coupled>.002f){
                    float ux,uy,uz;flowAt(r.x,r.y,ux,uy,uz);
                    const float layer=.42f+.29f*ramp((gap-.015f)/.10f);
                    air=(C+X*(ux*layer)+Y*(uy*layer)+Z*std::clamp(uz*layer,-2.8f,4.8f))*coupled;
                }
                // The shoulder flow rolls in opposite directions to either
                // side. The wake entrains air, slowing and lifting the tail.
                const float turn=std::sin((r.x-advX)*2.73f+4.31f*r.y+2.4f*r.z);
                const float crest=std::cos((r.x-advX)*1.97f-5.2f*r.y+2.3f*r.z);
                const float swirlY=std::abs(r.y)-halfWidth*.75f;
                const float swirlZ=r.z-(.68f*(branches.empty()?1.1f:branches.front().hi[2])+.09f*turn);
                const float omega=(.65f+1.3f*fast)*wake*8.8f/(1.f+9.f*(swirlY*swirlY+swirlZ*swirlZ));

                const float tailLoss=1.f-ramp((tail-.63f)/2.4f);
                const float loft=1.f-ramp(airTime/.10f);
                air=air+(X*(.29f*speed*wake*loft)
                    +Y*(sideSign*(.079f*speed*edge*coupled+swirlZ*omega)+1.9f*turn)
                    +Z*((.23f+1.29f*wake+1.1f*crest)-swirlY*omega))*(fast*tailLoss);
                // Linear Stokes-like response over a small substep, with
                // gravity applying to droplets even during a chassis jump.
                Vec old=a.v;
                a.v=a.v+(air-a.v)*drag+Vec{0,0,-9.81f}*h;
                a.p=a.p+(a.v+old)*(.5f*h);
                a.age+=h;
                const float f=float(s+1)/steps;
                const Vec worldP=origin+(P-origin)*f;
                const Vec before=r;
                r=local(a.p-worldP);
                if(crosses30(before,r)){
                    Vec dir=r-before,p,n;bool win;int face;
                    if(!underRoof && lod>.26f && firstHit(before,dir.norm(),dir.len()+.0001f,p,n,win,&face)){
                        store30({p,n,face},a.water*(.14f+.52f*a.coarse));++reattached;
                    }
                    dead=true;++absorbed27;break;
                }
                if(!(std::abs(r.x)<11.f && std::abs(r.y)<4.f && std::abs(r.z)<5.f)){dead=true;break;}
                top=nearbyFloor30(r.x,r.y,r.z);gap=r.z-top;
                if(top>.24f && gap<.009f){
                    if(gap<-.142f){dead=true;break;}
                    if(h>0.f && (gap<-.013f || (a.coarse>.81f && a.age>.025f && gap<.002f))){
                        int cell=filmIndex(r.x,r.y);
                        if(cell>=0 && lod>.26f && !underRoof){
                            float back=a.water*(.13f+.58f*a.coarse);
                            rewet30(r,back);a.water-=back;
                            ++reattached;
                        }
                        a.life=std::max(a.age,a.life-.010f-.009f*a.coarse);
                        if(a.age>=a.life || a.water<.0004f){dead=true;++absorbed27;break;}
                    }
                    const float push=.012f-gap;
                    a.p=a.p+Z*push;r.z+=push;gap=.012f;
                    const float vN=(a.v-C).dot(Z);
                    if(vN<.0f)a.v=a.v+Z*(.15f-vN);
                    if(h>0.f && push>.01f)a.v=a.v+Z*std::min(push/h*.27f,2.75f);
                }
            }
            if(dead || masked(a.p))continue;
            cloud[used++]=a;
            Vec slip=a.v-C;
            const float rel=slip.len();
            const float age=a.age/a.life,tail=rear-r.x;
            const float free=ramp((tail+.4f)/1.2f);
            const float open=ramp(a.age/.026f);
            const float life=open*(1.f-ramp((age-.44f)/.56f))*(1.f-ramp((tail-1.56f)/1.82f));
            const float unpin=top>.24f?ramp((gap-.023f)/.17f):1.f;
            const float mass=lod*a.water*life;
            if(mass<.00004f)continue;
            // Moving optical filaments, sized by inferred dispersion rather
            // than billboard radius. Lifted edges become broad only in air.
            const float stretch=.13f+std::min(.72f,.0125f*rel)+.11f*free;
            const float spread=.053f+.044f*age+.035f*unpin+.015f*support+.065f*free;
            Record w{};
            Vec dir=slip*(1.f/std::max(.5f,rel));
            for(int k=0;k<3;k++){w.pos[k]=a.p.at(k);w.axis[k]=dir.at(k)*stretch;}
            w.width=spread;w.seed=321.f;
            w.flow[0]=free;w.flow[1]=support;
            w.flow[2]=.022f+.041f*unpin+.022f*age+.056f*free;
            w.flow[3]=stretch;
            const float sheen=.90f+.26f*support+.30f*a.edges;
            w.alpha=mass*sheen*(.25f+.75f*fine)*(.82f+.49f*free+.17f*unpin);
            stats.optical+=w.alpha;
            records.push_back(w);
            // Explicit ballistic glints use their own instantaneous tangent.
            // Leave sub-pixel coverage to the shader to avoid shimmering.
            const int grains=primary?3:1;
            for(int n=0;n<grains;n++){
                const unsigned bits=hash27(a.key+297u*n);
                const float size=.00091f+.00134f*a.coarse+.00122f*unit(bits,2);
                float side=(unit(bits,9)-.5f)*spread*.91f;
                float lift=(unit(bits,14)-.5f)*spread*.61f;
                Vec b=a.p+Y*side+Z*lift+dir*((unit(bits,18)-.5f)*.14f*open);
                auto spot=local(b-P);
                if(spot.z<height(spot.x,spot.y)+.004f || masked(b))continue;
                auto bead=w;bead.seed=332.f;bead.width=bead.flow[2]=size;
                const float len=size+std::min(.031f,rel*(.00023f+.00046f*unit(bits,21)));
                for(int k=0;k<3;k++){bead.pos[k]=b.at(k);bead.axis[k]=dir.at(k)*len;}
                bead.alpha=lod*life*(.23f+.45f*a.coarse)*(.24f+.76f*unit(bits,24))
                        *std::min(1.f,std::sqrt(a.water*108.f))*(.84f+.16f*std::sin(a.age*32.f+phase))
                        *(.75f+.43f*a.energy)*(1.f-.57f*free);
                if(bead.alpha>.009f)records.push_back(bead);
            }
            joined+=support>.25f;isolated+=support<=.25f;wakes+=tail>.02f;
            ++stats.parcels;
            if(top>.24f)peak=std::max(peak,gap);
        }
        cloudCount=used;friends27=joined;solo27=isolated;wakes27=wakes;gap27=peak;
        memcpy(previousPose,m,sizeof previousPose);
    }
