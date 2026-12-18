    struct Point {float x,y,z,dx,dy;};
    // Water released by one impact. The path is integrated in world space:
    // only parcels touching paint or glass take the body's vertical motion.
    // The rest retain their own velocity through cornering and braking.
    struct Parcel {
        float pos[3],v[3],age,life,mass,drag,spin,phase;
        float local30[3]{}; bool started30=false;
    };
    static float unit(u32 key,int shift){return float((key>>shift)&31u)*(1.f/31.f);}
    static float ramp(float x){x=std::clamp(x,0.f,1.f);return x*x*(3.f-2.f*x);}
    static void launch(Parcel &p,const float *at,const float *v,const float *normal,u32 key,float speed) {
        const float a=unit(key,0),b=unit(key,5),c=unit(key,10);
        const float air=ramp((speed-4.f)/49.f);
        // Dot the outward normal with car velocity minus falling rain.
        // Windward glass collects more spray than the sheltered rear face.
        const float incidence=std::max(0.f,7.f*normal[2]+v[0]*normal[0]+v[1]*normal[1]+v[2]*normal[2]);
        const float impulse=.36f+.58f*c+.048f*std::min(21.f,incidence);
        p.mass=air*(.46f+.89f*b)*(.76f+.018f*std::min(26.f,incidence));
        p.life=.175f+.084f*b;
        p.drag=3.8f+3.6f*a;
        p.spin=(key&32768u?-1.f:1.f)*(14.f+14.f*c);
        p.phase=6.283185f*(.63f*a+.37f*b);
        for(int k=0;k<3;++k){
            p.pos[k]=at[k]+.012f*normal[k];
            p.v[k]=v[k]*(.94f-.12f*a)+normal[k]*impulse;
        }
        p.v[2]+=.16f+.28f*a;
    }
    // A shear layer curls outward over the shoulders. Wind removes the
    // inherited horizontal momentum. Expanding droplets lose vertical lift
    // more slowly near the trailing edge. Integrate drag without overshoot.
    bool advance(Parcel &p,float endAge,const float *m,const float *carV,float speed,
                 Record &mist,u32 key) const {
        if(endAge>=p.life || p.mass<.002f)return false;
        const float remaining=endAge-p.age;
        // Limit travel per substep on steep windscreens and in slow frames.
        const int steps=std::clamp(int(remaining*(55.f+2.4f*speed)+.999f),1,24);
        const float dt=remaining/steps;
        const float lost=-std::expm1(-p.drag*dt),decay=1.f-lost,travel=lost/p.drag;
        const float liftDecay=1.f/(1.f+dt*5.f);
        float local[3]{},flow[3]{};
        Vec from;
        if(p.started30)from={p.local30[0],p.local30[1],p.local30[2]};
        else{
            Vec d={p.pos[0]-m[12]+carV[0]*remaining,p.pos[1]-m[13]+carV[1]*remaining,p.pos[2]-m[14]+carV[2]*remaining};
            from={d.dot({m[0],m[1],m[2]}),d.dot({m[4],m[5],m[6]}),d.dot({m[8],m[9],m[10]})};
        }
        for(int j=0;j<steps;++j){
            const float age=p.age+(j+1)*dt;
            const float lag=std::max(0.f,endAge-age);
            const float roll=p.phase+p.spin*age;
            const float eddy=(.38f+.025f*std::min(65.f,speed))*ramp(age*21.f);
            const float inv=1.f/std::max(.5f,std::sqrt(p.v[0]*p.v[0]+p.v[1]*p.v[1]));
            const float swirl=eddy*std::sin(roll)*inv;
            const float vx=p.v[0],vy=p.v[1];
            p.pos[0]+=vx*travel-vy*swirl*dt;
            p.pos[1]+=vy*travel+vx*swirl*dt;
            p.v[0]*=decay;p.v[1]*=decay;
            // Fine spray settles as the eddy decays. Retain the launch
            // direction on hills instead of pulling it down to a flat plane.
            p.v[2]=(p.v[2]+dt*(5.f*eddy*std::cos(roll)-3.7f))*liftDecay;
            p.pos[2]+=p.v[2]*dt;
            const float dx=p.pos[0]-m[12]+carV[0]*lag,dy=p.pos[1]-m[13]+carV[1]*lag,dz=p.pos[2]-m[14]+carV[2]*lag;
            for(int k=0;k<3;++k)local[k]=dx*m[4*k]+dy*m[4*k+1]+dz*m[4*k+2];
            Vec to={local[0],local[1],local[2]};
            if(crosses30(from,to))return false;
            const float z=nearbyFloor30(local[0],local[1],local[2]);
            const float push=z+.013f+.031f*ramp(age*14.f)-local[2];
            if(z>0.f && push>0.f){
                for(int k=0;k<3;++k)p.pos[k]+=push*m[8+k];
                // Skin deflection does not give each particle enough
                // vertical velocity to jump off a windscreen like a jet.
                if(dt>0.f){
                    const float sideways=(p.v[0]-carV[0])*m[8]+(p.v[1]-carV[1])*m[9];
                    const float impulse=std::min(1.45f,push*.28f/dt);
                    p.v[2]=std::max(p.v[2],carV[2]+(impulse-sideways)/std::max(.5f,m[10]));
                }
            }
            if(z>0.f && push>0.f)to.z+=push;
            if(to.z>local[2]+.004f && crosses30({local[0],local[1],local[2]},to))return false;
            from=to;
        }
        // Check the final world position, including the last correction.
        // At a discontinuous cell edge a tiny change in XY can select a
        // higher neighbouring pane after the earlier push out of the hull.
        for(int retry=0;retry<=2;++retry){
            for(int j=0;j<3;j++){
                local[j]=0.f;
                for(int k=0;k<3;k++)local[j]+=m[4*j+k]*(p.pos[k]-m[12+k]);
            }
            float h=nearbyFloor30(local[0],local[1],local[2]);
            if(h<=0.f || local[2]>=h+.001f)break;
            if(retry==2 || h-local[2]>.12f)return false;
            float correction=h+.006f-local[2];
            for(int k=0;k<3;k++)p.pos[k]+=m[8+k]*correction;
        }
        if(crosses30(from,{local[0],local[1],local[2]}))return false;
        if(p.started30 && crosses30({p.local30[0],p.local30[1],p.local30[2]},{local[0],local[1],local[2]}))return false;
        std::copy_n(local,3,p.local30);p.started30=true;
        p.age=endAge;
        float rel2=0.f;
        for(int k=0;k<3;++k){
            flow[k]=p.v[k]-carV[k];
            rel2+=flow[k]*flow[k];
        }
        if(!(std::abs(local[0])<8.f && std::abs(local[1])<4.f && std::abs(local[2])<4.f))return false;
        const float t=endAge/p.life,rel=std::sqrt(rel2);
        const float size=.72f+.53f*unit(key,10);
        const float roll=p.phase+p.spin*endAge;
        const float edge=std::clamp(std::abs(local[1])/(halfWidth+.01f),0.f,1.f);
        const float outside=std::max({0.f,rear-local[0],local[0]-nose});
        // Break up while stretching, then dilute with increasing area.
        mist.width=(.048f+.216f*t+.025f*edge)*size;
        const float length=mist.width+std::min(.54f,rel*(.009f+.008f*t));
        const float skew=.29f*std::sin(roll);
        for(int k=0;k<3;++k){
            mist.pos[k]=p.pos[k];
            mist.axis[k]=length*(flow[k]/std::max(rel,1.f)+skew*m[4+k]+.16f*std::cos(roll)*m[8+k]);
        }
        mist.alpha=p.mass*(.116f+.042f*edge)*ramp(t*6.f)*(1.f-ramp((t-.23f)/.77f))
            *(1.f-ramp((outside-.35f)/2.6f));
        mist.seed=float(key&63u)+1.f;
        return true;
    }
    struct Hit {
        Parcel mist;
        int support=-1;
        float lastAir[3]{};bool inFlight=false;
        Point point;
        float age;u32 key;
        float start[3],v[3],n[3];
    };
    static constexpr int nx=100,ny=40;
    float pitch=.064f;
    Point grid[nx*ny];
    // A small upper hull in vehicle space. Centre the jittered impact
    // samples on the grid for interpolation. Window and paint share it.
    float skin[nx*ny],rear=0,nose=0,halfWidth=0;
    void measure(){
        rear=3.f;nose=-3.f;halfWidth=0;
        for(int i=0;i<nx*ny;++i){
            const Point &p=grid[i];
            const float x=(i%nx+.5f-nx/2)*pitch,y=(i/nx+.5f-ny/2)*pitch;
            skin[i]=0.f;
            if(p.z<=.24f)continue;
            skin[i]=p.z+std::clamp((x-p.x)*p.dx+(y-p.y)*p.dy,-.024f,.024f);
            if(p.dx*p.dx+p.dy*p.dy>2.25f)continue;
            rear=std::min(x,rear);nose=std::max(x,nose);
            halfWidth=std::max(std::abs(y),halfWidth);
        }
        // Bridge thin seams at the bases of screens and between panels.
        for(int i=nx+1;i<nx*ny-nx-1;++i)if(!skin[i]){
            skin[i]=std::max(std::min(skin[i-1],skin[i+1]),std::min(skin[i-nx],skin[i+nx]));
        }
    }
    float height(float x,float y) const {
        const float u=x/pitch+nx/2-.5f,v=y/pitch+ny/2-.5f;
        if(!(u>=0 && v>=0 && u<nx-1 && v<ny-1))return 0;
        int i=int(u),j=int(v);
        const float *a=skin+j*nx+i;
        const float dx=u-i,dy=v-j;
        float l=a[0],r=a[1],b=a[nx],c=a[nx+1];
        if(l*r*b*c==0.f)return std::max(std::max(l,r),std::max(b,c));
        return (l+(r-l)*dx)*(1.f-dy)+(b+(c-b)*dx)*dy;
    }
    float nearbyFloor30(float x,float y,float z)const{
        float top=height(x,y);
        if(top<=0.f || top<z-.062f || std::abs(top-z)<.015f)return top;
        Vec q,n;bool win;
        if(firstHit({x,y,z+.016f},{0,0,-1},.090f,q,n,win) && n.z>.18f)return q.z;
        return 0.f;
    }
    void outside(const float *m,float *pt) const {
        const float x=pt[0]-m[12],y=pt[1]-m[13],z=pt[2]-m[14];
        const float floor=nearbyFloor30(x*m[0]+y*m[1]+z*m[2],x*m[4]+y*m[5]+z*m[6],x*m[8]+y*m[9]+z*m[10]);
        if(!floor)return;
        const float push=floor+.004f-(x*m[8]+y*m[9]+z*m[10]);
        if(push>0.f)for(int k=0;k<3;k++)pt[k]+=push*m[8+k];
    }
    std::vector<Point> surface;
    std::vector<Hit> hits;
    u32 car=0,model=0,last=0,visible=0,seed=0xa5f29631;
    bool sampled=false,upgraded=false,queueDetail=false;
    float clock=0,carry=0;
    u32 random(){
        seed^=seed<<13;seed^=seed>>17;seed^=seed<<5;
        return seed;
    }
    // Exterior slip velocity at the edge of the boundary layer. Units are m,
    // s, m/s in body axes. A steady linearized potential-flow estimate with
    // empirical separation loss, no viscous wall stress or full 3-D CFD.
    struct FlowPatch {
        float xx,xy,yy;                 // curvature response, dimensionless
        float dx,dy;                    // tangent slopes dh/dx and dh/dy
        float lee[4];                   // horizon toward +X,-X,+Y,-Y
    };
    FlowPatch windGrid[nx*ny]{};
    float windBody[3]{},windLastXY[6]{},windYaw=0.f;
    bool windSampled=false;
    void prepareFlow(){
        windSampled=false;windYaw=0.f;
        std::fill_n(windGrid,nx*ny,FlowPatch{});
        // With a horizontal incident velocity U over z=h, approximate the
        // wall condition by phi_z=U.grad(h) on z=0. The decaying solution
        // to Laplace's equation has phi(k,0)=-i(k.U)h(k)/|k|. Therefore
        // the horizontal disturbance is -Hessian[(1/|k|) h] U.
        // Approximate 1/k = (2/pi) integral_0^inf dt/(k^2+t^2) at three
        // log-spaced scales, replacing each screened 2D inverse by two
        // separable exponential filters. Short/long modes are truncated.
        constexpr int count=nx*ny;
        float shape[count],layer[count],potential[count]{};
        for(int i=0;i<count;i++)shape[i]=std::max(0.f,skin[i]-.20f);
        auto sweep=[](float *p,int n,int stride,float a){
            // Zero continuation of input on both sides. Initialize the
            // backward sweep with the geometric tail of the forward pass.
            const float b=1.f-a;
            float t=0.f;
            for(int i=0;i<n;i++){t=b*p[i*stride]+a*t;p[i*stride]=t;}
            t=t/(1.f+a);
            p[(n-1)*stride]=t;
            for(int i=n-2;i>=0;i--){t=b*p[i*stride]+a*t;p[i*stride]=t;}
        };
        for(const float length:{.06f,.24f,.96f}){
            std::copy_n(shape,count,layer);
            const float a=std::exp(-pitch/length);
            for(int y=0;y<ny;y++)sweep(layer+y*nx,nx,1,a);
            for(int x=0;x<nx;x++)sweep(layer+x,ny,nx,a);
            const float weight=.88254f*length; // (2/pi) ln(4) L
            for(int i=0;i<count;i++)potential[i]+=weight*layer[i];
        }
        // One cell of regularization prevents tiny holes and triangle
        // seams from becoming high-pressure jets.
        for(int y=0;y<ny;y++)for(int x=0;x<nx;x++){
            int i=y*nx+x;
            layer[i]=.5f*potential[i]+.25f*(potential[i-(x>0)]+potential[i+(x+1<nx)]);
        }
        for(int i=nx;i<count-nx;i++)
            potential[i]=.5f*layer[i]+.25f*(layer[i-nx]+layer[i+nx]);
        for(int y=0;y<ny;y++)for(int x=0;x<nx;x++){
            const int i=y*nx+x;
            if(skin[i]<=.24f)continue;
            FlowPatch &s=windGrid[i];
            if(x>0 && x+1<nx && y>0 && y+1<ny){
                const float d2=1.f/(pitch*pitch);
                const float *p=potential+i;
                float a=(p[1]+p[-1]-2.f*p[0])*d2;
                float b=(p[nx+1]-p[nx-1]-p[1-nx]+p[-nx-1])*(.25f*d2);
                float c=(p[nx]+p[-nx]-2.f*p[0])*d2;
                // Small-slope theory ceases to apply at the silhouette.
                // Bound the correction by its matrix norm at blunt edges.
                float k=.79f/std::sqrt(1.f+1.85f*(a*a+2.f*b*b+c*c));
                s.xx=a*k;s.xy=b*k;s.yy=c*k;
            }
            auto slope=[&](int stride,int j,int n,float fallback){
                float diff=0.f,steps=0.f;
                if(j>0 && std::abs(skin[i]-skin[i-stride])<.13f){
                    diff+=skin[i]-skin[i-stride];steps+=1.f;
                }
                if(j+1<n && std::abs(skin[i+stride]-skin[i])<.13f){
                    diff+=skin[i+stride]-skin[i];steps+=1.f;
                }
                return std::clamp(steps>0.f ? diff/(steps*pitch) : fallback,-1.7f,1.7f);
            };
            s.dx=slope(1,x,nx,grid[i].dx);
            s.dy=slope(nx,y,ny,grid[i].dy);
            // Leeward shear is reduced when a higher panel is upstream.
            // Cache the largest rise/run to neighboring panels in four
            // directions. A crest can shade a descending rear window.
            auto horizon=[&](int step,int available){
                float g=0.f;
                for(int j:{2,4,7,11,16,22}){
                    if(j>available)break;
                    g=std::max(g,(skin[i+j*step]-skin[i])/(pitch*j));
                }
                return .68f*ramp((g-.04f)/.60f);
            };
            s.lee[0]=horizon(1,nx-1-x);s.lee[1]=horizon(-1,x);
            s.lee[2]=horizon(nx,ny-1-y);s.lee[3]=horizon(-nx,y);
        }
    }
    void updateFlow(const float *m,const float *vel,float dt){
        for(int j=0;j<3;j++)
            windBody[j]=-(vel[0]*m[4*j]+vel[1]*m[4*j+1]+vel[2]*m[4*j+2]);
        // Local rigid-body velocity at the nose and tail includes yaw.
        // Estimate angular speed over the pose interval and smooth only
        // this noisy derivative, keeping translation and jumps immediate.
        if(windSampled && dt>.0001f && dt<=.125f){
            float turn=0.f;
            for(int k=0;k<3;k++)turn+=m[k]*windLastXY[k+3]-m[4+k]*windLastXY[k];
            const float omega=std::clamp(turn*(.5f/dt),-4.f,4.f);
            windYaw+=(omega-windYaw)*(-std::expm1(-dt*19.f));
        }else if(!windSampled || dt>.125f)windYaw=0.f;
        if(!windSampled || dt>0.f)
            for(int k=0;k<3;k++){windLastXY[k]=m[k];windLastXY[3+k]=m[4+k];}
        windSampled=true;
    }
    void flowAt(float x,float y,float &u,float &v,float &w) const {
        u=windBody[0]+windYaw*y;v=windBody[1]-windYaw*x;w=windBody[2];
        const float fx=x/pitch+nx/2-.5f,fy=y/pitch+ny/2-.5f;
        if(!(fx>=0 && fy>=0 && fx<nx-1 && fy<ny-1))return;
        const int ix=int(fx),iy=int(fy),i=iy*nx+ix;
        const float a=fx-ix,b=fy-iy;
        const int along=u<0?0:1,across=v<0?2:3;
        float s=0.f,dx=0.f,dy=0.f,cx=0.f,cy=0.f,loss=0.f;
        auto add=[&](int k,float q){
            if(skin[k]<=.24f)return;
            const FlowPatch &f=windGrid[k];
            s+=q;dx+=q*f.dx;dy+=q*f.dy;
            cx+=q*(f.xx*u+f.xy*v);cy+=q*(f.xy*u+f.yy*v);
            loss+=q*(std::abs(u)*f.lee[along]+std::abs(v)*f.lee[across]);
        };
        add(i,(1.f-a)*(1.f-b));add(i+1,a*(1.f-b));
        add(i+nx,(1.f-a)*b);add(i+nx+1,a*b);
        if(s<1.e-5f)return;
        const float inv=1.f/s;
        const float shear=1.f-loss*inv/(.1f+std::abs(u)+std::abs(v));
        dx*=inv;dy*=inv;u-=cx*inv;v-=cy*inv;
        // Remove normal velocity using n=(-dx,-dy,1) then attenuate
        // the tangent speed on sheltered panels.
        const float dot=(w-dx*u-dy*v)/(1.f+dx*dx+dy*dy);
        u=(u+dot*dx)*shear;v=(v+dot*dy)*shear;
        w=u*dx+v*dy;
    }
    void flowAt(float x,float y,float &u,float &v) const {
        float w;
        flowAt(x,y,u,v,w);
    }
    // All vectors are in local metres. Split the original decoded paint/window
    // triangles once. Both incident drops and tyre jets use first contact.
    struct Vec {
        float x,y,z;
        float at(int i) const{return i==0?x:i==1?y:z;}
        Vec operator+(Vec a)const{return {x+a.x,y+a.y,z+a.z};}
        Vec operator-(Vec a)const{return {x-a.x,y-a.y,z-a.z};}
        Vec operator*(float f)const{return {x*f,y*f,z*f};}
        float dot(Vec a)const{return x*a.x+y*a.y+z*a.z;}
        Vec cross(Vec b)const{return {y*b.z-z*b.y,z*b.x-x*b.z,x*b.y-y*b.x};}
        float len()const{return std::sqrt(dot(*this));}
        Vec norm()const{return *this*(1.f/std::max(1.e-7f,len()));}
    };
    struct Facet {Vec a,b,c,n;bool glass;};
    struct Branch {float lo[3],hi[3];int start,count,child;};
    std::vector<Facet> facets;
    std::vector<Branch> branches;
    bool pane[nx*ny]{},thisGlass=false,underRoof=false;
    float shelteredTime=0;
    unsigned incoming=0,onGlass=0,sideHits=0,wheelRays=0,wheelHits=0,reattached=0;
    void captureFace(const float *a,const float *b,const float *c){
        Vec A{a[0],a[1],a[2]},B{b[0],b[1],b[2]},C{c[0],c[1],c[2]};
        auto n=(B-A).cross(C-A);
        if(n.dot(n)>1.e-13f && facets.size()<24000)facets.push_back({A,B,C,n.norm(),thisGlass});
    }
    int buildTree(int start,int count){
        Branch node={{16,16,16},{-16,-16,-16},start,count,-1};
        int id=int(branches.size());branches.push_back(node);
        for(int i=start;i<start+count;++i){
            const auto &f=facets[i];
            for(int j=0;j<3;++j){
                node.lo[j]=std::min({node.lo[j],f.a.at(j),f.b.at(j),f.c.at(j)});
                node.hi[j]=std::max({node.hi[j],f.a.at(j),f.b.at(j),f.c.at(j)});
            }
        }
        if(count>8){
            int j=0;
            for(int k=1;k<3;k++)if(node.hi[k]-node.lo[k]>node.hi[j]-node.lo[j])j=k;
            int mid=start+count/2;
            auto centre=[j](const Facet &f){return f.a.at(j)+f.b.at(j)+f.c.at(j);};
            std::nth_element(facets.begin()+start,facets.begin()+mid,facets.begin()+start+count,
                [&](const Facet &a,const Facet &b){return centre(a)<centre(b);});
            buildTree(start,count/2);
            node.child=buildTree(mid,count-count/2);
        }
        branches[id]=node;return id;
    }
#if (defined(__x86_64__) || defined(_M_X64)) && !defined(WEATHER_SCALAR)
    // Four conservative box tests and up to four independent ray/triangle
    // intersections per group. The accepted hits stay in the old preorder,
    // including the strict first-wins rule for overlapping body panels.
    struct alignas(16) Box4 {
        float low[3][4],high[3][4];int kids[4],valid;
    };
    struct alignas(16) Mesh4 {
        float a[3][4],u[3][4],v[3][4];int base,valid;
    };
    std::vector<Box4> bounds4;
    std::vector<Mesh4> mesh4;
    int tree4(int id) {
        const auto &node=branches[id];
        if(node.child<0){
            int result=-1-int(mesh4.size());
            for(int start=node.start;start<node.start+node.count;start+=4){
                auto &block=mesh4.emplace_back();
                int size=std::min(4,node.start+node.count-start);
                block.base=start;block.valid=(1<<size)-1;
                for(int j=0;j<4;j++){
                    const auto &f=facets[start+std::min(j,size-1)];
                    const Vec u=f.b-f.a,v=f.c-f.a;
                    for(int k=0;k<3;k++){
                        block.a[k][j]=f.a.at(k);
                        block.u[k][j]=u.at(k);
                        block.v[k][j]=v.at(k);
                    }
                }
            }
            return node.count<=4?result:result-65536;
        }
        int pos=int(bounds4.size());bounds4.emplace_back();
        int index[4]{},n=0;
        for(int sub:{id+1,node.child}){
            if(branches[sub].child<0)index[n++]=sub;
            else {index[n++]=sub+1;index[n++]=branches[sub].child;}
        }
        bounds4[pos].valid=(1<<n)-1;
        for(int lane=0;lane<n;lane++){
            const auto &b=branches[index[lane]];
            for(int k=0;k<3;k++){
                bounds4[pos].low[k][lane]=b.lo[k]-.00001f;
                bounds4[pos].high[k][lane]=b.hi[k]+.00001f;
            }
            int child=tree4(index[lane]);bounds4[pos].kids[lane]=child;
        }
        return pos;
    }
    void pack32(){
        bounds4.clear();mesh4.clear();
        if(branches.empty()||branches.front().child<0)return;
        bounds4.reserve(branches.size()/3+8);mesh4.reserve(branches.size()+8);
        tree4(0);
    }
    const Facet *trace32(Vec src,Vec dir,Vec inv,float &limit)const{
        using F=__m128;
        auto bcast=[](float x){return _mm_set1_ps(x);};
        F o[3]={bcast(src.x),bcast(src.y),bcast(src.z)};
        F d[3]={bcast(inv.x),bcast(inv.y),bcast(inv.z)};
        F e[3]={bcast(dir.x),bcast(dir.y),bcast(dir.z)};
        const F zero=_mm_setzero_ps(),one=bcast(1.f);
        const Facet *hit=nullptr;
        int stack[48]={0},top=1;
        while(top){
            int idx=stack[--top];
            if(idx>=0){
                const Box4 &b=bounds4[idx];
                F nearT=zero,farT=bcast(limit);
                for(int j=0;j<3;j++){
                    F lo=_mm_mul_ps(_mm_sub_ps(_mm_load_ps(b.low[j]),o[j]),d[j]),hi=_mm_mul_ps(_mm_sub_ps(_mm_load_ps(b.high[j]),o[j]),d[j]);
                    nearT=_mm_max_ps(nearT,_mm_min_ps(lo,hi));farT=_mm_min_ps(farT,_mm_max_ps(lo,hi));
                }
                int mask=_mm_movemask_ps(_mm_cmple_ps(nearT,farT))&b.valid;
                if(mask&8)stack[top++]=b.kids[3];if(mask&4)stack[top++]=b.kids[2];
                if(mask&2)stack[top++]=b.kids[1];if(mask&1)stack[top++]=b.kids[0];
                continue;
            }
            const Mesh4 *block=mesh4.data()+((-1-idx)&65535);
            for(int count=idx<-65536?2:1;count>0;--count,++block){
                const F hx=_mm_load_ps(block->v[0]),hy=_mm_load_ps(block->v[1]),hz=_mm_load_ps(block->v[2]);
                auto crossLane=[](F a,F b,F c,F d){return _mm_sub_ps(_mm_mul_ps(a,b),_mm_mul_ps(c,d));};
                auto dotLane=[](F x,F y,F z,F a,F b,F c){
                    return _mm_add_ps(_mm_add_ps(_mm_mul_ps(x,a),_mm_mul_ps(y,b)),_mm_mul_ps(z,c));
                };
                const F px=crossLane(e[1],hz,e[2],hy),py=crossLane(e[2],hx,e[0],hz),pz=crossLane(e[0],hy,e[1],hx);
                const F ex=_mm_load_ps(block->u[0]),ey=_mm_load_ps(block->u[1]),ez=_mm_load_ps(block->u[2]);
                F det=dotLane(ex,ey,ez,px,py,pz);
                const F good=_mm_cmpge_ps(_mm_andnot_ps(bcast(-0.f),det),bcast(1.e-9f));
                det=_mm_or_ps(_mm_and_ps(good,det),_mm_andnot_ps(good,one));
                const F ox=_mm_sub_ps(o[0],_mm_load_ps(block->a[0])),oy=_mm_sub_ps(o[1],_mm_load_ps(block->a[1])),oz=_mm_sub_ps(o[2],_mm_load_ps(block->a[2]));
                F a=_mm_div_ps(dotLane(ox,oy,oz,px,py,pz),det);
                int live=block->valid&_mm_movemask_ps(_mm_and_ps(good,_mm_and_ps(_mm_cmpge_ps(a,zero),_mm_cmple_ps(a,one))));
                if(!live)continue;
                const F qx=crossLane(oy,ez,oz,ey),qy=crossLane(oz,ex,ox,ez),qz=crossLane(ox,ey,oy,ex);
                F b=_mm_div_ps(dotLane(e[0],e[1],e[2],qx,qy,qz),det);
                live&=_mm_movemask_ps(_mm_and_ps(_mm_cmpge_ps(b,zero),_mm_cmple_ps(_mm_add_ps(a,b),one)));
                if(!live)continue;
                F t=_mm_div_ps(dotLane(hx,hy,hz,qx,qy,qz),det);
                live&=_mm_movemask_ps(_mm_and_ps(_mm_cmpgt_ps(t,bcast(.0001f)),_mm_cmplt_ps(t,bcast(limit))));
                if(!live)continue;
                alignas(16) float val[4];_mm_store_ps(val,t);
                for(int j=0;j<4;j++)if((live&(1<<j))&&val[j]<limit){limit=val[j];hit=&facets[block->base+j];}
            }
        }
        return hit;
    }
#endif
    bool firstHit(Vec src,Vec dir,float limit,Vec &pt,Vec &normal,bool &isGlass,int *face30=nullptr)const{
        if(branches.empty())return false;
        auto inv=[](float t){return std::abs(t)>1.e-8f?1.f/t:1.e9f;};
        Vec d{inv(dir.x),inv(dir.y),inv(dir.z)};
        int stack[32]={0},top=1;
        const Facet *hit=nullptr;
#if (defined(__x86_64__) || defined(_M_X64)) && !defined(WEATHER_SCALAR)
        if(!bounds4.empty())hit=trace32(src,dir,d,limit);
        else
#endif
        while(top){
            const int ix=stack[--top];const auto &g=branches[ix];
            float nearT=0,farT=limit;
            for(int i=0;i<3;i++){
                float a=(g.lo[i]-.00001f-src.at(i))*d.at(i),b=(g.hi[i]+.00001f-src.at(i))*d.at(i);
                nearT=std::max(nearT,std::min(a,b));farT=std::min(farT,std::max(a,b));
            }
            if(nearT>farT)continue;
            if(g.child>=0){stack[top++]=g.child;stack[top++]=ix+1;continue;}
            for(int i=g.start;i<g.start+g.count;++i){
                const auto &f=facets[i];
                const Vec e=f.b-f.a,h=f.c-f.a,p=dir.cross(h);
                float det=e.dot(p);if(std::abs(det)<1.e-9f)continue;
                Vec offset=src-f.a;
                float a=offset.dot(p)/det;if(a<0 || a>1)continue;
                Vec q=offset.cross(e);
                float b=dir.dot(q)/det;if(b<0 || a+b>1)continue;
                float t=h.dot(q)/det;
                if(t>.0001f && t<limit){limit=t;hit=&f;}
            }
        }
        if(!hit)return false;
        pt=src+dir*limit;normal=hit->n*(hit->n.dot(dir)<0?1.f:-1.f);
        if(face30)*face30=int(hit-facets.data());
        isGlass=hit->glass;return true;
    }
    float glassAt(float x,float y)const{
        const int ix=int(x/pitch+nx/2),iy=int(y/pitch+ny/2);
        return ix>=0&&iy>=0&&ix<nx&&iy<ny&&pane[iy*nx+ix]?1.f:0.f;
    }
    struct Beam { Vec origin,dir,u,v;float rate; };
    Beam rainfall(const float *m,const float *vel)const{
        if(branches.empty())return {};
        auto velAlong=[&](int i){return vel[0]*m[i]+vel[1]*m[i+1]+(vel[2]+7.6f)*m[i+2];};
        Vec relative{-velAlong(0),-velAlong(4),-velAlong(8)};
        const float speed=relative.len();if(speed<.1f)return {};
        Vec dir=relative*(1.f/speed);
        Vec u=(std::abs(dir.y)<.89f?Vec{0,1,0}:Vec{1,0,0}).cross(dir).norm();
        Vec v=dir.cross(u);
        const auto &box=branches.front();
        Vec min{box.lo[0],box.lo[1],box.lo[2]},max{box.hi[0],box.hi[1],box.hi[2]},size=max-min;
        auto width=[&](Vec p){return size.x*std::abs(p.x)+size.y*std::abs(p.y)+size.z*std::abs(p.z);};
        const float w=width(u),h=width(v);
        // Projected rectangle area * relative rain flux. A sample
        // represents a packet of incident drops. Reject rays missing the car.
        return {(min+max)*.5f-dir*(.1f+.5f*width(dir)),dir,u*w,v*h,23.f*w*h*speed/7.6f};
    }
    // A contact carries its actual triangle for its entire lifetime. A height
    // envelope may describe wind shelter but cannot identify an attached bead.
    struct Seat30 {Vec p{},n{};int face=-1;};
    bool crosses30(Vec a,Vec b)const{
        if(branches.empty())return false;
        const auto &box=branches[0];
        for(int k=0;k<3;++k)if(std::min(a.at(k),b.at(k))>box.hi[k] ||
            std::max(a.at(k),b.at(k))<box.lo[k])return false;
        Vec d=b-a;float length=d.len();
        if(length<.00011f)return false;
        Vec p,n;bool gl;
        return firstHit(a,d*(1.f/length),length,p,n,gl);
    }
    struct Chart30 {Vec u,v;};
    std::vector<Chart30> uv30;
    static Vec project30(Vec a,Vec n){return a-n*a.dot(n);}
    static float sq30(Vec a){return a.dot(a);}
    static float sat30(float a){return std::clamp(a,0.f,1.f);}
    static Vec swing30(Vec t,Vec n,Vec to){
        // Parallel transport across a crease instead of deleting momentum.
        const Vec axis=n.cross(to),w=axis.cross(t);
        return project30(t+w+axis.cross(w)*(1.f/std::max(.01f,1.f+n.dot(to))),to);
    }
    // A small, on-demand broad phase for seam walks. Each new bucket holds
    // complete BVH leaves intersecting a 31.25 mm cube + search radius,
    // in precisely the order the tree was built. The original point test
    // still filters every leaf. An overfull bucket uses the original walk.
    struct Bucket32 {
        uint32_t key;
        uint16_t count;
        uint16_t ids[29];
    };
    mutable std::vector<Bucket32> bins32;
    struct Bounds32{Vec lo,hi;};
    std::vector<Bounds32> box32;
    bool within32(int i,Vec p,float r)const{
        const auto &a=box32[i];
        r+=.0001f;
        if(p.x<a.lo.x-r || p.x>a.hi.x+r || p.y<a.lo.y-r || p.y>a.hi.y+r || p.z<a.lo.z-r || p.z>a.hi.z+r){
            // Segment projections are clamped to [0,1]. Keep any interior
            // barycentric projection, including almost-degenerate triangles.
            const Vec t=bary30(i,p);
            return std::min({t.x,t.y,t.z})>=0.f;
        }
        return true;
    }
    void chart30(){
        bins32.clear();bins32.resize(4096);
        box32.resize(facets.size());
        uv30.resize(facets.size());
        for(int i=0;i<int(facets.size());++i){
            const auto &f=facets[i];const Vec e=f.b-f.a,h=f.c-f.a;
            const float scale=1.f/std::max(1.e-9f,f.n.dot(e.cross(h)));
            uv30[i]={h.cross(f.n)*scale,f.n.cross(e)*scale};
            auto &a=box32[i];
            a.lo={std::min({f.a.x,f.b.x,f.c.x}),std::min({f.a.y,f.b.y,f.c.y}),std::min({f.a.z,f.b.z,f.c.z})};
            a.hi={std::max({f.a.x,f.b.x,f.c.x}),std::max({f.a.y,f.b.y,f.c.y}),std::max({f.a.z,f.b.z,f.c.z})};
        }
    }
    Vec bary30(int id,Vec p)const{
        const Vec q=p-facets[id].a;
        const float b=q.dot(uv30[id].u),c=q.dot(uv30[id].v);
        return {1.f-b-c,b,c};
    }
    static Vec edgePoint30(Vec p,Vec a,Vec b){
        const Vec d=b-a;return a+d*sat30((p-a).dot(d)/std::max(1.e-14f,sq30(d)));
    }
    Vec snap30(int i,Vec p)const{
        const auto &f=facets[i];const Vec t=bary30(i,p);
        if(std::min({t.x,t.y,t.z})>=0.f)return p-f.n*((p-f.a).dot(f.n));
        const Vec a=edgePoint30(p,f.a,f.b),b=edgePoint30(p,f.b,f.c),c=edgePoint30(p,f.c,f.a);
        Vec q=sq30(a-p)<sq30(b-p)?a:b;
        return sq30(q-p)<sq30(c-p)?q:c;
    }
    template<class Test>
    void near30(Vec p,float r,Test test)const{
        if(branches.empty())return;
        if(r<=.0012f && !bins32.empty() && std::abs(p.x)<12.f && std::abs(p.y)<12.f && std::abs(p.z)<12.f){
            auto cell=[](float x){return int(std::floor(x*32.f));};
            int x=cell(p.x),y=cell(p.y),z=cell(p.z);
            uint32_t key=uint32_t(x+512)|(uint32_t(y+512)<<10)|(uint32_t(z+512)<<20);
            auto &bucket=bins32[(key*0x9e3779b9u)>>20];
            if(bucket.key!=key){
                int stack[32]={0},top=1;
                constexpr float t=.015625f+.00125f;
                Vec q{(x+.5f)*.03125f,(y+.5f)*.03125f,(z+.5f)*.03125f};
                bucket.key=key;bucket.count=0;
                while(top){
                    const int id=stack[--top];const auto &b=branches[id];
                    if(q.x<b.lo[0]-t || q.x>b.hi[0]+t || q.y<b.lo[1]-t || q.y>b.hi[1]+t ||
                       q.z<b.lo[2]-t || q.z>b.hi[2]+t)continue;
                    if(b.child<0){
                        if(bucket.count==29){++bucket.count;break;}
                        bucket.ids[bucket.count++]=uint16_t(id);
                    }else{stack[top++]=b.child;stack[top++]=id+1;}
                }
            }
            if(bucket.count<=29){
                for(unsigned j=0;j<bucket.count;j++){
                    const auto &b=branches[bucket.ids[j]];
                    if(p.x<b.lo[0]-r || p.x>b.hi[0]+r || p.y<b.lo[1]-r || p.y>b.hi[1]+r ||
                       p.z<b.lo[2]-r || p.z>b.hi[2]+r)continue;
                    for(int i=b.start;i<b.start+b.count;i++)if(within32(i,p,r))test(i);
                }
                return;
            }
        }
        int stack[32]={0},top=1;
        while(top){
            const int id=stack[--top];const auto &b=branches[id];
            if(p.x<b.lo[0]-r || p.x>b.hi[0]+r || p.y<b.lo[1]-r || p.y>b.hi[1]+r ||
               p.z<b.lo[2]-r || p.z>b.hi[2]+r)continue;
            if(b.child<0){for(int i=b.start;i<b.start+b.count;i++)test(i);}
            else {stack[top++]=b.child;stack[top++]=id+1;}
        }
    }
    bool locate30(Vec p,Vec n,float radius,Seat30 &out,int material=-1)const{
        float best=radius*radius;bool any=false;
        near30(p,radius,[&](int i){
            const auto &f=facets[i];
            if(material>=0 && int(f.glass)!=material)return;
            const float cos=f.n.dot(n);
            if(std::abs(cos)<.22f)return;
            Vec a=snap30(i,p);float d=sq30(a-p);
            if(d<best){best=d;out={a,cos>0.f?f.n:f.n*(-1.f),i};any=true;}
        });
        return any;
    }
    // Trace a swept segment in barycentric coordinates. At each boundary
    // test actual edge contact in 3D. This handles split vertices, T joins
    // and unwelded material seams without a top-down search. Beyond a free
    // lip the caller must drain or launch a free particle.
    bool walk30(Seat30 &s,Vec delta,Vec &vel)const{
        if(unsigned(s.face)>=facets.size())return false;
        delta=project30(delta,s.n);
        int previous=-1;
        for(int it=0;it<16;++it){
            Vec goal=s.p+delta,b=bary30(s.face,goal);
            if(std::min({b.x,b.y,b.z})>=-1.e-6f){
                const auto &f=facets[s.face];
                s.p=goal-f.n*((goal-f.a).dot(f.n));return true;
            }
            Vec a=bary30(s.face,s.p);
            float t=1.f;int crossed=0;
            for(int k=0;k<3;k++)if(b.at(k)<-1.e-6f){
                const float start=std::max(0.f,a.at(k));
                const float u=start/(start-b.at(k));if(u<t){t=u;crossed=k;}
            }
            const Vec rim=snap30(s.face,s.p+delta*t);
            Vec remain=delta*(1.f-t);const float dist=remain.len();
            s.p=rim;
            if(dist<.000003f)return true;
            const Vec dir=remain*(1.f/dist);
            Seat30 dest;
            float score=1.e8f;
            constexpr float seam=.00115f;
            // Some cars join the window, outer sill and interior door card
            // on one edge. Keep the water in contact with the open air wedge.
            // The flattest neighbour may actually lead inside the door.
            const auto &base=facets[s.face];
            Vec axis=(crossed==0?base.b-base.c:crossed==1?base.c-base.a:base.a-base.b).norm();
            Vec across=project30(dir,axis).norm();
            if(sq30(across)<.62f)across=s.n.cross(axis).norm();
            near30(rim,seam,[&](int i){
                if(i==s.face || i==previous)return;
                const auto &f=facets[i];
                const Vec foot=snap30(i,rim);
                const float gap2=sq30(foot-rim);
                if(gap2>seam*seam || (foot-rim).dot(dir)<-.00018f)return;
                for(int side=0;side<2;++side){
                    const Vec n=side?f.n*(-1.f):f.n;
                    const float cos=n.dot(s.n);
                    if(cos<-.74f)continue;
                    const Vec d=swing30(dir,s.n,n);
                    Vec heading=swing30(across,s.n,n);
                    float turn=heading.dot(s.n);
                    // A sharp convex return is a drip edge. A concave
                    // lip can collect a meniscus on the exposed face.
                    if(cos<.035f && (turn<0.f || gap2>.00000016f))continue;
                    // At grazing incidence both transported directions
                    // appear to touch the edge to floating-point precision.
                    // Probe across it as well, or we may choose the opposite
                    // normal and send water along the underside of the panel.
                    Vec transversal=foot+heading*.000116f;
                    if(sq30(transversal-snap30(i,transversal))>1.1e-9f && std::abs(axis.dot(f.n))<.006f)continue;
                    Vec probe=foot+d*.00029f;
                    const float miss=sq30(probe-snap30(i,probe));
                    if(miss>1.21e-9f)continue;
                    // For exact neighbours rank the angular order about the
                    // edge. A folded or detached parallel sheet never wins
                    // over a genuine seam. Do not depend on face ordering.
                    const float bend=turn>=0 ? 1.f-cos:cos-1.f;
                    // Treat sub-35-micron vertex quantisation as coincident.
                    // A crossing sliver thinner than half the seam
                    // tolerance must not divert the entire bead when a
                    // real continuing edge is also available.
                    const Vec ahead=foot+heading*(seam*.5f);
                    // Two sheets can cut through one another inside a
                    // headlamp. A near-flat sheet that straddles the rim
                    // is not a weld. Prefer an actual adjoining perimeter,
                    // still allowing a T-joint where no such edge exists.
                    const float edge2=std::min({sq30(foot-edgePoint30(foot,f.a,f.b)),
                           sq30(foot-edgePoint30(foot,f.b,f.c)),sq30(foot-edgePoint30(foot,f.c,f.a))});
                    float sliver=0.f;
                    if(edge2>6.4e-9f){
                        sliver=ramp((sq30(ahead-snap30(i,ahead))-1.0e-8f)/5.0e-8f);
                        const Vec centre=(f.a+f.b+f.c)*(1.f/3.f);
                        if((centre-foot).dot(heading)<-.00035f)sliver+=.038f;
                    }
                    const float cost=std::max(0.f,gap2-1.225e-9f)*1.6e8f+miss*1.6e8f-bend+sliver*2.5f;
                    if(cost<score){score=cost;dest={foot,n,i};}
                }
            });
            if(dest.face<0)return false;
            previous=s.face;
            const float gap=(dest.p-rim).len();
            delta=swing30(dir,s.n,dest.n)*std::max(0.f,dist-gap);
            vel=swing30(vel,s.n,dest.n);
            s=dest;
        }
        return false;
    }
    bool connected30(const Seat30 &a,const Seat30 &b,float reach)const{
        if(sq30(a.p-b.p)>reach*reach || a.n.dot(b.n)<.53f)return false;
        if(a.face==b.face)return true;
        Seat30 tmp=a;Vec v{};
        const Vec chord=b.p-a.p;
        if(!walk30(tmp,chord,v))return false;
        return sq30(tmp.p-b.p)<.000004f && tmp.n.dot(b.n)>.87f;
    }
    Vec wind30(const Seat30 &s)const{
        float a,b,c;flowAt(s.p.x,s.p.y,a,b,c);
        Vec free={windBody[0]+windYaw*s.p.y,windBody[1]-windYaw*s.p.x,windBody[2]};
        // The boundary-layer solution is for the upper silhouette. Inside
        // an open slot retain some through-flow tangent to the *lower* part.
        const float slot=ramp((height(s.p.x,s.p.y)-s.p.z-.035f)/.090f);
        float w=.17f+.64f*std::max(slot,1.f-ramp(s.n.z));
        Vec raw=Vec{a,b,c}*(1.f-w)+free*w;
        return project30(raw,s.n)*(1.f-.18f*slot);
    }
    void triangle(const float *a,const float *b,const float *c) {
        const float ux=b[0]-a[0],uy=b[1]-a[1],uz=b[2]-a[2];
        const float vx=c[0]-a[0],vy=c[1]-a[1],vz=c[2]-a[2];
        const float det=ux*vy-uy*vx;
        if(!(std::abs(det)>1.e-6f))return;
        const float dx=(uz*vy-uy*vz)/det,dy=(ux*vz-uz*vx)/det;
        int x0=std::max(0,int(std::min({a[0],b[0],c[0]})/pitch+nx/2));
        int x1=std::min(nx-1,int(std::max({a[0],b[0],c[0]})/pitch+nx/2));
        int y0=std::max(0,int(std::min({a[1],b[1],c[1]})/pitch+ny/2));
        int y1=std::min(ny-1,int(std::max({a[1],b[1],c[1]})/pitch+ny/2));
        for(int y=y0;y<=y1;++y)for(int x=x0;x<=x1;++x){
            Point &p=grid[y*nx+x];
            float rx=p.x-a[0],ry=p.y-a[1];
            float u=(rx*vy-ry*vx)/det,v=(ry*ux-rx*uy)/det;
            if(u<0 || v<0 || u+v>1.f)continue;
            float z=a[2]+rx*dx+ry*dy;
            if(z>p.z){p.z=z;p.dx=dx;p.dy=dy;pane[y*nx+x]=thisGlass;}
        }
    }
