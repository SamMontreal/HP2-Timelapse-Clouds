inline void Vehicle::step(const Input& input,const std::vector<Neighbour>& others){
    if(!sampled)throw std::logic_error("call prepare() before step()");
    if(input.slot>=16 || !(input.dt>=0.f && input.dt<=.1f) || !(input.distance>=0.f))
        throw std::invalid_argument("invalid slot, step or viewing distance");
    for(float x:input.pose)if(!std::isfinite(x))throw std::invalid_argument("invalid vehicle transform");
    if(input.dt==0.f)return;  // keep the completed picture on pause
    const float dt=input.dt;
    for(auto x:input.velocity)if(!std::isfinite(x))throw std::invalid_argument("invalid velocity");
    for(const auto &blade:input.blades)if(blade.active)
        for(const auto &p:blade.edge)for(float x:p)
            if(!(std::abs(x)<=12.f))throw std::invalid_argument("invalid blade edge");
    records.clear();stats={};
    impacts.clear();
    field28=false;
    const bool primary=input.primary;
    constexpr bool filmOn=true,interact=true;
    const auto *m=input.pose.data();
    const float distance2=input.distance*input.distance;
    float vel[]={input.velocity[0],input.velocity[1],input.velocity[2]};
    clock+=dt;
    ++frameNumber;
    wheels=input.wheels;
    // A late suspension sample must not feed rain from the road during a jump.
    if(input.airborne)for(auto &w:wheels)w.touching=false;
    const Cover *roof=input.cover;
    for(unsigned j=0;j<2;j++){
        const auto &blade=input.blades[j];
        auto &edge=edge29[j];
        if(!blade.active)continue;
        edge.synthetic=frameNumber;
        for(int k=0;k<=ribs30;++k){
            const auto &v=blade.edge[k];
            edge.next[k]={v[0],v[1],v[2]};
        }
    }
    if(!(distance2<BodyRainLod::range*BodyRainLod::range && m[10]>.25f)){clearWater();return;}
    float speed2=vel[0]*vel[0]+vel[1]*vel[1]+vel[2]*vel[2];
    if(!(speed2<150.f*150.f)){vel[0]=vel[1]=vel[2]=0.f;speed2=0;}
    const BodyRainLod bodyLod(std::sqrt(distance2),primary);
    const float density=bodyLod.density;
    const Beam rain=rainfall(m,vel);
    const float rate=std::min(primary?2350.f:1100.f,rain.rate*density);
    constexpr float life=.178f;
    const float speed=std::sqrt(speed2);
    // Skip the whole field deep under cover. At either portal, keep
    // the per-particle shelter test, including the short wake.
    const float testHeight=branches.empty()?1.4f:branches.front().hi[2]+.085f;
    auto sheltered=[&](){
        if(!roof || !roof->covered(m[12],m[13],m[14]+testHeight))return false;
        for(float x:{rear-.8f,nose+.8f})for(float y:{-halfWidth,halfWidth})
            if(!roof->covered(m[12]+x*m[0]+y*m[4],m[13]+x*m[1]+y*m[5],m[14]+testHeight))return false;
        return true;
    };
    motionStep(m,vel,dt,input.airborne);setBasis30(m,vel,primary);
    underRoof=sheltered();
    shelteredTime=underRoof?shelteredTime+dt:0.f;
    if(underRoof){hits.clear();cloudCount=0;carry=0.f;std::fill_n(pulse28,nx*ny,0.f);}
    else tick28(dt);
    updateFlow(m,vel,dt);
    const float lod=bodyLod.veil,fineLod=bodyLod.fine;
    auto intercepted=[&](const float *where){
        for(const auto &entry:others){
            if(!entry.shape || entry.shape==this || !entry.shape->sampled || !(entry.pose[10]>.25f))continue;
            const auto &other=*entry.shape;
            const float *n=entry.pose.data();
            const float dx=where[0]-n[12],dy=where[1]-n[13],dz=where[2]-n[14];
            const float y=dx*n[4]+dy*n[5]+dz*n[6];
            if(std::abs(y)>other.halfWidth+pitch)continue;
            const float x=dx*n[0]+dy*n[1]+dz*n[2];
            const float z=dx*n[8]+dy*n[9]+dz*n[10];
            if(z>.15f && other.height(x,y)>z)return true;
        }
        return false;
    };
    auto blocked=[&](const float *p){
        return intercepted(p) || (roof && roof->covered(p[0],p[1],p[2]));
    };

    if(filmOn && fineLod>.001f)tyreWater(m,dt,fineLod,primary,blocked,std::sqrt(distance2),intercepted);
    if(interact)mingle(dt,speed,primary);
    for(auto &h:hits)h.age+=dt;
    if(filmOn && fineLod>.001f)drizzle30(dt,density,primary,blocked);
    if(!underRoof)carry+=dt*rate;
    while(carry>=1.f){
        carry-=1.f;
        Hit h{};
        Vec at,n;bool win=false;int face30=-1;
        auto draw=[](u32 k){return float(k>>8)*(1.f/16777216.f)-.5f;};
        float sx=draw(random()),sy=draw(random());
        if(!firstHit(rain.origin+rain.u*sx+rain.v*sy,rain.dir,16.f,at,n,win,&face30))continue;
        float invZ=1.f/std::max(.25f,n.z);
        h.support=face30;h.point={at.x,at.y,at.z,-n.x*invZ,-n.y*invZ};
        h.age=carry/rate;
        h.key=1u+(random()&65535);
        const auto &p=h.point;
        // Sub-frame timestamp: the car has already moved between the
        // contact and this pose. Save launch data once, in world space.
        float norm2=0;
        for(int k=0;k<3;++k){
            h.v[k]=vel[k];
            h.start[k]=m[12+k]+m[k]*p.x+m[4+k]*p.y+m[8+k]*p.z-vel[k]*h.age;
            h.n[k]=m[8+k]*n.z+m[k]*n.x+m[4+k]*n.y;
            norm2+=h.n[k]*h.n[k];
        }
        if(!(norm2>.05f))continue;
        if(roof && roof->covered(h.start[0],h.start[1],h.start[2]))continue;
        const float inv=1.f/std::sqrt(norm2);
        for(float &n:h.n)n*=inv;
        ++incoming;onGlass+=win;
        // Normal impact Weber number evaluated with an assumed size
        // distribution. Smooth empirical partition, not a splash threshold.
        const float amount=.28f+.94f*unit(h.key,5);
        float vn=std::max(0.f,-n.dot(rain.dir))*std::hypot(vel[0],vel[1],vel[2]+7.6f);
        const float diameter=.0017f*std::cbrt(amount);
        float we=998.f*vn*vn*diameter/.072f;
        float conversion=(.036f+.49f*we/(we+1900.f))*ramp(vn*.55f);
        if(filmOn && fineLod>.001f)attach(at,n,win,amount*(1.f-conversion),h.key,false,face30);
        // Sheltered underside or near-vertical panels receive water on
        // the actual struck face. Do not snap spray through to the roof.
        if(n.z<.33f || at.z<.24f || height(at.x,at.y)>at.z+.067f)continue;
        launch(h.mist,h.start,h.v,h.n,h.key,speed);
        h.mist.mass*=amount*std::min(1.64f,conversion*4.7f);
        if(interact){
            hit28(h.point,amount*conversion);
            entrain(h,m,density,primary,vn,amount,conversion);
        }
        hits.push_back(h);
    }
    if(interact)flowSheet(m,vel,speed,dt,lod,primary,blocked);
    visible28=lod*ramp((speed-1.5f)/24.f);
    field28=interact && !underRoof && !branches.empty() && visible28>.0005f;
    size_t keep=0;
    for(auto &h:hits){
        const float t=h.age;
        if(t>=life && (t>=h.mist.life || h.mist.mass<.002f))continue;
        const Point &p=h.point;
        float panel[3];
        for(int k=0;k<3;++k)panel[k]=m[12+k]+m[k]*p.x+m[4+k]*p.y+m[8+k]*p.z;
        if(roof && roof->covered(panel[0],panel[1],panel[2]))continue;
        Record mist{};
        const bool afloat=advance(h.mist,t,m,vel,speed,mist,h.key);
        if(afloat){
            if(intercepted(mist.pos) || (roof && roof->covered(mist.pos[0],mist.pos[1],mist.pos[2])))continue;
            mist.alpha*=lod;
            if(mist.alpha>.002f)records.push_back(mist);
        }
        if(t>=life){
            if(afloat)hits[keep++]=h;
            continue;
        }
        // Detached droplets inherit part of the launch velocity, then lose
        // momentum. Integrate v0 * gain * exp(-drag*t) in closed form.
        // Fine spray slows down faster. Only the short wet mark stays on
        // the surface. It moves downwind in the panel's tangent plane.
        const float seed=float((h.key>>3)&255u)/255.f;
        const float waterTravel=(.81f+.095f*seed)*(-std::expm1(-2.2f*t)/2.2f);
        const float vn=h.v[0]*h.n[0]+h.v[1]*h.n[1]+h.v[2]*h.n[2];
        Impact r{};
        r.age=t/life;r.key=float(h.key);
        float separation2=0;
        for(int k=0;k<3;++k){
            r.pos[k]=h.start[k]+h.v[k]*waterTravel;
            r.velocity[k]=h.v[k];
            r.normal[k]=h.n[k];
            // The wet mark slides along the local tangent plane while
            // airborne grains shed momentum independently.
            const float gravity=(k==2?1.f:0.f)-h.n[k]*h.n[2];
            r.mark[k]=panel[k]-(h.v[k]-h.n[k]*vn)*(.032f*t)-4.905f*t*t*gravity;
            const float d=panel[k]-r.pos[k];
            separation2+=d*d;
        }
        if(!(separation2<64.f))continue; // reset or camera teleport
        if(t<.25f*life && unsigned(h.support)<facets.size()){
            Vec n=facets[h.support].n;if(n.z<0.f)n=n*(-1.f);
            Seat30 touch{{p.x,p.y,p.z},n,h.support};Vec v{};
            Vec mark=local30({r.mark[0],r.mark[1],r.mark[2]});
            walk30(touch,mark-touch.p,v);
            mark=origin30+dirWorld30(touch.p);
            for(int k=0;k<3;++k)r.mark[k]=mark.at(k);
        }
        const Vec old=h.inFlight?Vec{h.lastAir[0],h.lastAir[1],h.lastAir[2]}:Vec{p.x,p.y,p.z};
        outside(m,r.pos);
        Vec dest=local30({r.pos[0],r.pos[1],r.pos[2]});
        if(crosses30(old,dest))continue;
        for(int k=0;k<3;k++)h.lastAir[k]=dest.at(k);
        h.inFlight=true;
        if(blocked(r.pos))continue;
        hits[keep++]=h;
        if(fineLod>.001f)impacts.push_back(r);
    }
    hits.resize(keep);
    if(filmOn && fineLod>.001f){
        wipeSurface29(m,dt,primary);
        flowFilm(m,vel,speed,dt,fineLod,primary,intercepted);

    }
    else if(filmTime>0.f || filmCount || filmAirCount || nSide){resetFilm();nSide=0;}
    if(field28){
        const float scale=std::max({1.f,(nose-rear)/4.9f,halfWidth/1.16f});
        const float xc=.5f*(rear+nose)-.73f*scale,zc=branches.front().hi[2]-.11f*scale;
        boundary28(boundary,m,input.slot,scale,xc,zc,roof);
        Record bounds{};
        for(int k=0;k<3;k++){
            bounds.pos[k]=m[12+k]+m[k]*xc+zc*m[8+k];
            bounds.axis[k]=m[k];
        }
        bounds.width=scale;
        bounds.seed=360.f+float(input.slot);
        bounds.alpha=.045f+.845f*visible28;
        bounds.flow[0]=advX*.71f-xc;
        bounds.flow[1]=advY*.58f;
        bounds.flow[2]=m[8];bounds.flow[3]=m[9];
        records.insert(records.begin(),bounds);
    }
}

// Project nearby car roofs into each other's air domains. Keep the
// original emitters independent: another roof can deflect and absorb mist
// but must never become a second copy of that car's rain source.
inline unsigned projectNeighbours(std::vector<Boundary> &cars){
    if(cars.size()<2)return 0;
    using Cell=Boundary::Cell;
    struct Block {Cell *dst; float z,dx,dy;};
    static thread_local std::vector<Block> hits;
    hits.clear();
    auto dot=[](const float *a,const float *b){return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];};
    for(auto &s:cars)for(const auto &b:cars){
        if(s.car==b.car)continue;
        float d[3],ofs[3],R[3][3];
        for(int i=0;i<3;i++)d[i]=s.centre[i]-b.centre[i];
        float reach=4.15f*s.scale+3.25f*b.scale;
        if(dot(d,d)>reach*reach)continue;
        for(int i=0;i<3;i++){
            ofs[i]=dot(b.basis+4*i,d)/b.scale;
            for(int j=0;j<3;j++)R[i][j]=dot(b.basis+4*i,s.basis+4*j)*s.scale/b.scale;
        }
        if(R[2][2]<.53f||std::abs(ofs[2])>2.2f)continue;
        auto limits=[&](int a,float bias,int n){
            float mid=.5f*(b.nose+b.rear),ratio=b.scale/s.scale;
            float center=(-dot(d,s.basis+4*a)/s.scale+mid*R[0][a]*ratio*ratio)/.075f+bias;
            float radius=(std::abs(R[0][a])*.5f*(b.nose-b.rear)+std::abs(R[1][a])*b.halfWidth+
                          1.2f*std::abs(R[2][a]))*ratio*ratio/.075f+2.5f;
            return std::array<int,2>{std::max(0,int(center-radius)),std::min(n-1,int(center+radius))};
        };
        const auto xs=limits(0,47.5f,96),ys=limits(1,23.5f,48);
        auto sample=[&](float x,float y)->const Cell*{
            int i=int(x/.075f+48),j=int(y/.075f+24);
            if(i<0||j<0||i>=96||j>=48)return nullptr;
            const auto &cell=b.grid[j][i];
            return cell.z>-1.55f?&cell:nullptr;
        };
        for(int y=ys[0];y<=ys[1];++y)for(int x=xs[0];x<=xs[1];++x){
            auto &cell=s.grid[y][x];
            if(cell.feed<0.f||cell.z>-.001f)continue;
            float q[3];
            for(int i=0;i<3;i++)q[i]=ofs[i]+.075f*(R[i][0]*(x-47.5f)+R[i][1]*(y-23.5f));
            auto target=sample(q[0],q[1]);
            if(!target)continue;
            float z=(target->z-q[2])/R[2][2];
            target=sample(q[0]+z*R[0][2],q[1]+z*R[1][2]);
            if(!target)continue;
            z=(target->z-q[2])/R[2][2];
            if(z<-.95f||z>1.3f||z<=cell.z)continue;
            auto normal=[&](int i){return R[2][i]-target->dx*R[0][i]-target->dy*R[1][i];};
            float nz=std::max(.25f,normal(2));
            hits.push_back({&cell,z,std::clamp(-normal(0)/nz,-1.35f,1.35f),std::clamp(-normal(1)/nz,-1.35f,1.35f)});
        }
    }
    // Apply simultaneously. Chaining from a neighbour's modified grid
    // would create a phantom third obstacle in a crowded starting pack.
    for(auto &hit:hits)if(hit.z>hit.dst->z)*hit.dst={hit.z,hit.dx,hit.dy,0.f};
    return unsigned(hits.size());
}
