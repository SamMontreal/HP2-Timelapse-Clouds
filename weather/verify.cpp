#ifdef NDEBUG
#undef NDEBUG
#endif
#include "veil.hpp"
#include <cassert>
#include <cstdio>
struct Cover {
    bool inside=false;
    bool covered(float,float,float)const{return inside;}
};
int main(){
    weather::Body b{};
    for(int y=0;y<b.ny;++y)for(int x=0;x<b.nx;++x){
        float u=(x+.5f-b.nx/2)*b.pitch,v=(y+.5f-b.ny/2)*b.pitch;
        if(std::abs(u)<2.f && std::abs(v)<.96f)
            b.grid[y*b.nx+x]={u,v, std::abs(u)<.72f?1.32f:.86f,0,0};
    }
    b.measure();
    float m[16]={1,0,0,0, 0,1,0,0, 0,0,1,0, 2,3,0,1};
    float point[3]={2,3,.10f};
    b.outside(m,point);
    assert(point[2]>1.32f);
    Cover cover{};
    std::vector<weather::Veil> out;
    auto run=[&](float speed,bool player=true,float dt=1.f/60.f,float dist=8.f){
        float v[3]={speed,0,0};
        out.clear();
        b.append(out,&cover,m,v,dt,dist*dist,player,17);
        float sum=0;
        for(const auto &w:out){
            assert(w.pos[2]>.86f && w.alpha>0 && w.alpha<1);
            sum+=w.alpha;
        }
        assert(out.size()<=(player?126u:45u));
        return sum;
    };
    assert(run(0)==0 && run(4)==0);
    float slow=run(20),fast=run(60);
    assert(slow>0 && fast>slow);
    float phase=b.wind;
    run(60,true,0);
    assert(b.wind==phase);
    assert(run(-25)>0 && run(60,false)>0 && run(60,false,.016f,22.f)==0);
    cover.inside=true;
    assert(run(60)==0);
    std::puts("PASS: contact, speed, pause, reverse, LOD, shelter");
}
