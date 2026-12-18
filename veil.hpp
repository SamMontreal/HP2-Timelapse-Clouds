#pragma once
#include <algorithm>
#include <cmath>
#include <vector>

namespace weather {
struct Veil { float pos[3],width,axis[3],alpha; };
struct Body {
    // Supply the highest exposed exterior point in each cell, in metres.
    // Positive X faces forward. Positive Z is up. Slopes are dz/dx, dz/dy.
    struct Point { float x,y,z,dx,dy; };
    static constexpr int nx=100, ny=40;
    static constexpr float pitch=.064f;
    Point grid[nx*ny]{};
    // A small upper hull in vehicle space. Centre the jittered impact
    // samples on the grid for interpolation. Window and paint share it.
    float skin[nx*ny],rear=0,nose=0,halfWidth=0;
    float wind=0;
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
    void outside(const float *m,float *pt) const {
        const float x=pt[0]-m[12],y=pt[1]-m[13],z=pt[2]-m[14];
        const float floor=height(x*m[0]+y*m[1]+z*m[2],x*m[4]+y*m[5]+z*m[6]);
        if(!floor)return;
        const float push=floor+.004f-(x*m[8]+y*m[9]+z*m[10]);
        if(push>0.f)for(int k=0;k<3;k++)pt[k]+=push*m[8+k];
    }

    // m is a rigid column-major body-to-world matrix. A cover object
    // supplies bool covered(float x,float y,float z) in world coordinates.
    template<class Cover>
    void append(std::vector<Veil>& out,const Cover* roof,const float* m,
                const float* vel,float dt,float distance2,bool primary,unsigned model) {
        const float speed2=vel[0]*vel[0]+vel[1]*vel[1]+vel[2]*vel[2];
        if(!(speed2<22500 && dt>=0 && distance2>=0 && distance2<576 && m[10]>.25f))return;
        dt=std::min(dt,.1f);
        // Fine spray entrained over the bonnet, roof, shoulders and trailing
        // edge. Advance by distance, never time * current speed (braking).
        const float speed=std::sqrt(speed2);
        const float forward=m[0]*vel[0]+m[1]*vel[1]+m[2]*vel[2];
        const float side=m[4]*vel[0]+m[5]*vel[1]+m[6]*vel[2];
        const float s=std::clamp((speed-5.f)/49.f,0.f,1.f);
        const float air=s*s*(3.f-2.f*s);
        // Skip the whole field deep under cover. At either portal, keep
        // the per-particle shelter test, including the short wake.
        auto sheltered=[&](){
            if(!roof || !roof->covered(m[12],m[13],m[14]+1.4f))return false;
            for(float x:{rear-.8f,nose+.8f})for(float y:{-halfWidth,halfWidth})
                if(!roof->covered(m[12]+x*m[0]+y*m[4],m[13]+x*m[1]+y*m[5],m[14]+1.4f))return false;
            return true;
        };
        if(air>.0001f && halfWidth>.25f && nose-rear>1.f && !sheltered()){
            wind+=dt*std::min(speed,87.f)*.15f;
            const float dir=forward<0.f?-1.f:1.f;
            const float span=nose-rear,leeward=.16f+.49f*air;
            const float reach=span+leeward,front=dir>0?nose:rear;
            const int lanes=primary?9:5,steps=primary?14:9;
            const float slip=std::clamp(side/speed,-.9f,.9f);
            const float lod=primary?1.f:std::clamp((21.f-std::sqrt(distance2))/10.f,0.f,1.f);
            for(int lane=0;lane<lanes && lod>0;++lane){
                const float cross=(2.f*lane+1.f-lanes)/lanes;
                const float phase=wind*(.89f+.023f*((7*lane)%11))/reach+.618034f*lane;
                const float y=cross*halfWidth;
                const float a=std::abs(cross);
                for(int i=0;i<steps;i++){
                    float v=phase+i*(1.f/steps);
                    const float d=(v-std::floor(v))*reach;
                    const float back=std::max(0.f,d-span+.115f);
                    float x=front-dir*d;
                    const float q=std::clamp(x,rear+.115f,nose-.115f);
                    const float wing=y*(.988f+.044f*d/reach);
                    // Look just upstream as well, smoothing the detachment over
                    // the rear window and the drop from the roof to the boot.
                    float z=height(q,wing);
                    if(z<=0.f)continue;
                    const float lead=height(q+dir*.22f,wing),crest=height(q+dir*.50f,wing);
                    const float trail=height(q-dir*.20f,wing);
                    const float slope=lead && trail?std::clamp((lead-trail)*dir/.42f,-.38f,.38f):0.f;
                    z=std::max(z,std::max(lead-.045f,crest-.108f));
                    const unsigned noise=unsigned((i*157+lane*79+i*lane*33+model/32)%251);
                    const float wiggle=float(noise)/250.f-.5f;
                    const float yy=wing+wiggle*.063f-slip*(.14f+back);
                    z+=.022f+air*(.043f+.06f*wiggle)+back*.074f;
                    Veil cloud{};
                    const float edge=std::min(1.f,std::min(d,reach-d)*2.25f);
                    cloud.width=(.219f+wiggle*.052f)*(primary?1.f:1.48f);
                    cloud.alpha=air*lod*edge*(.051f+.038f*a+.028f*wiggle)*(.75f+.52f*d/reach);
                    if(cloud.alpha<.0019f)continue;
                    for(int k=0;k<3;k++){
                        cloud.pos[k]=m[12+k]+m[k]*x+m[4+k]*yy+m[8+k]*z;
                        cloud.axis[k]=(m[k]+m[4+k]*slip*dir*.52f+m[8+k]*slope)*
                            (.37f+.27f*air+.20f*wiggle)*(primary?1.f:1.42f);
                    }
                    if(roof && roof->covered(cloud.pos[0],cloud.pos[1],cloud.pos[2]))continue;
                    out.push_back(cloud);
                }
            }
        }
    }
};
} // namespace weather
