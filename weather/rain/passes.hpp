#pragma once
#include "vehicle.hpp"

namespace weather::rain {
struct Instance {
    float pos[4],axis[4],extra[4];
};
struct Camera {
    Matrix clip=identity;
    float eyeTime[4]{};
    float viewport[4]{};
    float motion[4]{0,0,1,1};
};
static_assert(sizeof(Instance)==48 && sizeof(Camera)==112);
struct Work {
    int lo[7][2],tile[2];
};
static_assert(sizeof(Work)==64);
inline bool noiseWindow(const Record& w, Work& push){
    if(!(w.seed>=360.f&&w.seed<376.f) || !(std::abs(w.flow[0])<=32768.f&&std::abs(w.flow[1])<=32768.f))
        return false;
    const int id=int(w.seed)-360;
    const float x=-w.flow[0],y=-w.flow[1];
    auto center=[&](int k,float a,float b,int u,int v){
        push.lo[k][0]=int(std::floor(a))-u/2;
        push.lo[k][1]=int(std::floor(b))-v/2;
    };
    center(0,.72f*x+1.72f*y,5.2f*y,32,64);
    center(1,.96f*x,9.114f*y+.441f,32,64);
    center(2,1.66f*x,18.6f*y+2.26f,64,128);
    center(3,3.48f*x-.93f,43.71f*y+3.015f,128,512);
    center(4,5.34f*x+.5f,68.7f*y+.76f,256,512);
    float ax=.81f*x+.38f*y,ay=.53f*y+.18f*x,az=.86f*y-.13f*x;
    auto shear=[&](int k,float a,float b,float h,int u,int v){
        b-=12.17f*h;
        center(k,a+7.31f*h+.6f*b,b,u,v);
    };
    shear(5,1.53f*ax+.415f,6.5f*ay+.55f,6.1f*az+.32f,64,1024);
    shear(6,17.2f*az+1.265f,4.2f*ax+1.265f,16.1f*ay+1.265f,128,2048);
    push.tile[0]=576*(id&3);push.tile[1]=1024*(id>>2);
    return true;
}

// Build the four ranges once, in stable input order, with no driver dependencies.
// On the CPU, different vehicles may be stepped concurrently before this call.
struct Picture {
    std::vector<Instance> instances;
    std::vector<Boundary> fields;
    std::vector<Work> windows;
    bool cached=true;
    unsigned volumes=0,detail=0,impacts=0,marks=0;
    void pack(const std::vector<const Vehicle*>& cars,Point3 eye){
        instances.clear();fields.clear();windows.clear();
        volumes=detail=impacts=marks=0;cached=true;
        auto store=[&](const Record &w){
            instances.push_back({{w.pos[0]-eye[0],w.pos[1]-eye[1],w.pos[2]-eye[2],w.width},
                {w.axis[0],w.axis[1],w.axis[2],-(w.seed+w.alpha)},
                {w.flow[0],w.flow[1],w.flow[2],w.flow[3]}});
        };
        u32 occupied=0;
        for(auto *v:cars){
            if(!v)throw std::invalid_argument("null vehicle");
            if(!v->hasVolume())continue;
            unsigned s=v->boundary.slot;
            if(s>=16 || (occupied&(1u<<s)))throw std::invalid_argument("duplicate or invalid volume slot");
            if(v->records.empty()||v->records.front().seed!=360.f+float(s))
                throw std::logic_error("missing volume");
            occupied|=1u<<s;
            const auto &w=v->records.front();
            cached=noiseWindow(w,windows.emplace_back())&&cached;
            fields.push_back(v->boundary);
            store(w);++volumes;
        }
        projectNeighbours(fields);
        for(auto *v:cars)for(const auto &w:v->records){
            // Densities are integrated in the volume. Replaying the same
            // parcels as sprites would cause them to contribute twice.
            if(w.seed>=360.f || w.seed==321.f || (w.seed>=1.f&&w.seed<=64.f))continue;
            store(w);++detail;
        }
        for(int phase:{0,1})for(auto *v:cars)for(const auto &r:v->impacts){
            if(phase && !(r.age<.25f))continue;
            const float *p=phase?r.mark:r.pos;
            instances.push_back({{p[0]-eye[0],p[1]-eye[1],p[2]-eye[2],r.age},
                {r.normal[0],r.normal[1],r.normal[2],r.key},{}});
            if(phase)++marks;else ++impacts;
        }
    }
};

struct VolumeClock {
    using Surface=Boundary;
struct Push {
    int id[4];
    float speed[4],hull[4],rotation[3][4],phase[4],detail[4];
};
static_assert(sizeof(Push)==128 && sizeof(Surface::Cell)==16);
struct Previous {
    float basis[12],centre[3],scale,velocity[3],travel[2];
    uint32_t car,model;
};

    Previous last[16]{},seen[16]{};
    float time=0.f,displayTime=-1.f;
    u32 committedMask=0,mask=0,committedIndex=0,index=0;
    struct Dispatch {
        int job;
        unsigned output,x,y,z;
        Push data;
        bool barrierAfter;
    };
    std::vector<Dispatch> commands;
    // The newest complete state and the most recently displayed, possibly
    // fractional prediction are kept separate to avoid repeated diffusion.
static float dp(const float *a,const float *b){return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];}
static Previous pose(const Surface &s){
    Previous a{};
    a.scale=s.scale;a.car=s.car;a.model=s.model;
    memcpy(a.basis,s.basis,sizeof a.basis);memcpy(a.centre,s.centre,sizeof a.centre);
    memcpy(a.velocity,s.velocity,sizeof a.velocity);memcpy(a.travel,s.travel,sizeof a.travel);
    return a;
}
Push parameters(const Surface &s,float dt,float fraction,bool commit){
    Push p{};
    auto &prev=last[s.slot];
    auto next=seen[s.slot];
    bool valid=(committedMask&(1u<<s.slot))&&s.car==prev.car&&s.model==prev.model&&
               std::abs(s.scale-prev.scale)<.005f&&dt>0.f&&dt<.112f;
    if(valid && fraction<.99999f){
        auto blend=[fraction](float old,float target){return old+(target-old)*fraction;};
        for(int j=0;j<3;++j){
            next.centre[j]=blend(prev.centre[j],next.centre[j]);
            next.velocity[j]=blend(prev.velocity[j],next.velocity[j]);
        }
        for(int j=0;j<2;++j)next.travel[j]=blend(prev.travel[j],next.travel[j]);
        // Orthonormalize the interpolated axes before using a transpose
        // for the inverse transform. Never blend across a reset.
        for(int j=0;j<3;++j){
            float *axis=next.basis+4*j;
            auto before=prev.basis+4*j;
            if(dp(before,axis)<.71f){valid=false;break;}
            for(int i=0;i<3;++i)axis[i]=blend(before[i],axis[i]);
            for(int k=0;k<j;k++){
                float *other=next.basis+4*k;
                const float proj=dp(axis,other);
                for(int i=0;i<3;++i)axis[i]-=proj*other[i];
            }
            float inv=1.f/std::sqrt(std::max(.001f,dp(axis,axis)));
            for(int i=0;i<3;++i)axis[i]*=inv;
        }
    }
    float delta[3];
    for(int k=0;k<3;k++)delta[k]=(next.centre[k]-prev.centre[k])/s.scale;
    for(int i=0;i<3;++i){
        p.speed[i]=next.velocity[i];
        for(int j=0;j<3;++j)p.rotation[i][j]=dp(prev.basis+4*i,next.basis+4*j);
        p.rotation[i][3]=dp(prev.basis+4*i,delta);
        valid=valid&&p.rotation[i][i]>.71f;
    }
    // Scene pose and race clock can be delivered one simulation interval
    // apart after a long frame. Only reject a real discontinuity. Preserve
    // the transverse and vertical residual for cornering and takeoff.
    if(valid){
        float avg[3],drift[3];
        for(int i=0;i<3;i++){
            avg[i]=.5f*(dp(p.rotation[i],next.velocity)+prev.velocity[i])/s.scale;
            drift[i]=p.rotation[i][3]-avg[i]*dt;
        }
        const float v2=dp(avg,avg),phaseError=dp(avg,drift)/std::max(1.f,v2);
        if(v2>64.f){
            valid=std::abs(phaseError)<.058f;
            for(int i=0;i<3;i++){
                drift[i]-=avg[i]*phaseError;
                p.rotation[i][3]-=avg[i]*phaseError;
            }
        }
        valid=valid&&dp(drift,drift)<1.8f*1.8f;
    }
    if(!valid){
        next=seen[s.slot];memcpy(p.speed,next.velocity,sizeof next.velocity);
        for(int j=0;j<3;++j){std::fill_n(p.rotation[j],4,0.f);p.rotation[j][j]=1.f;}
    }
    p.speed[3]=valid?dt:1.f/60.f;
    p.hull[0]=s.scale;p.hull[1]=s.rear;p.hull[2]=s.halfWidth;p.hull[3]=s.nose;
    p.phase[0]=next.travel[0];p.phase[1]=next.travel[1];
    p.phase[2]=s.strength;p.phase[3]=s.airborne;
    // Estimate the trailing roof edge and C-pillar span from five lateral
    // samples of the actual hull. A wing or a side mirror alone is not a roof.
    const int first=std::clamp(int(48.f+s.rear/.075f)+2,1,52);
    int crest=first;
    float top=-2.f,deck=-2.f;
    for(int i=first;i<70;++i){
        float a[5];
        for(int j=-2;j<=2;++j)a[j+2]=s.grid[24+2*j][i].z;
        std::sort(a,a+5);
        if(i<first+5)deck=std::max(deck,a[2]);
        if(a[2]>top+.055f){top=a[2];crest=i;}
    }
    float width=.0f;
    for(int j=6;j<42;++j)if(s.grid[j][crest].z>top-.115f)width+=.0375f;
    p.detail[0]=s.yaw;
    p.detail[1]=std::clamp(deck,-.57f,.11f);
    p.detail[2]=std::clamp(.075f*(crest-47.5f),s.rear+.25f,1.63f);
    p.detail[3]=std::clamp(width,.42f*s.halfWidth,.93f*s.halfWidth);
    p.id[0]=int(s.slot);p.id[1]=valid;
    const float travel=p.speed[3]*std::sqrt(dp(p.speed,p.speed))/s.scale;
    p.id[2]=std::clamp(int(1.8f+travel/.34f),2,9);
    if(commit)prev=next;
    return p;
}
    void plan(const Picture& picture,float now){
        if(!std::isfinite(now) || now<0.f)throw std::invalid_argument("invalid simulation time");
        commands.clear();
        u32 bits=0;
        for(const auto &s:picture.fields){
            if(s.slot>=16 || (bits&(1u<<s.slot)) || !(s.scale>0.f))
                throw std::invalid_argument("invalid volume");
            bits|=1u<<s.slot;
        }
        if(!bits){mask=committedMask=0;displayTime=-1.f;return;}
        if(mask==bits && now==displayTime){
            bool unchanged=true;
            for(const auto &s:picture.fields){
                const auto &prev=seen[s.slot];
                float drift[3];
                for(int i=0;i<3;++i)drift[i]=s.centre[i]-prev.centre[i];
                const float limit=.15f+.025f*std::sqrt(dp(s.velocity,s.velocity));
                unchanged&=s.car==prev.car && s.model==prev.model && std::abs(s.scale-prev.scale)<.00001f &&
                           dp(drift,drift)<limit*limit && dp(prev.basis,s.basis)>.98f;
            }
            if(unchanged)return;
        }
        for(const auto &s:picture.fields)seen[s.slot]=pose(s);
        constexpr float tick=1.f/60.f;
        if(!mask||now<=displayTime||now-time>.111f){time=now-tick;committedMask=0;}
        committedMask&=bits;
        Push pushes[16]{};
        for(int count=0;count<8;++count){
            const float left=now-time;
            const bool final=left<=tick+.0019f;
            const float step=final?left:tick;
            const bool commit=!final||left>=tick-.0017f;
            for(const auto &s:picture.fields)
                pushes[s.slot]=parameters(s,step,final?1.f:step/left,commit);
            index=committedIndex^1u;
            auto pass=[&](int job,int parity){
                const unsigned d=job==4?2:1;
                for(const auto &s:picture.fields){
                    auto p=pushes[s.slot];p.id[3]=parity;
                    commands.push_back({job,index,6*d,6*d,5*d,p,false});
                }
                commands.back().barrierAfter=true;
            };
            pass(0,0);pass(5,0);pass(6,0);pass(1,0);
            for(int i=0;i<8;++i)pass(2,i%2);
            pass(3,0);pass(4,0);
            if(commit){time=final?now:time+step;committedIndex=index;committedMask=bits;}
            if(final)break;
        }
        mask=bits;displayTime=now;
    }
};
} // namespace weather::rain
