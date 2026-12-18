#include "example.hpp"
#include <cstdio>
#include <thread>

namespace {
using namespace weather::example;
struct Tunnel final : Cover {
    bool covered(float,float,float)const override{return true;}
};
void check(bool yes,const char* text){
    if(!yes)throw std::logic_error(text);
}
void fleet(){
    auto a=makeVehicle(127);
    auto b=makeVehicle(245);
    auto c=makeVehicle(127);
    auto d=makeVehicle(245);
    Input s,t;t.slot=1;t.primary=false;t.pose[13]=2.16f;
    std::vector<Neighbour> ns(1),nt(1);
    Picture pic;
    VolumeClock clock;
    auto same=[](const Vehicle& x,const Vehicle& y){
        check(x.impacts.size()==y.impacts.size() && x.records.size()==y.records.size(),"parallel count");
        if(!x.impacts.empty())check(std::memcmp(x.impacts.data(),y.impacts.data(),x.impacts.size()*sizeof(Impact))==0,"parallel impact");
        if(!x.records.empty())check(std::memcmp(x.records.data(),y.records.data(),x.records.size()*sizeof(Record))==0,"parallel detail");
        if(x.hasVolume())check(std::memcmp(&x.boundary,&y.boundary,sizeof(Boundary))==0,"parallel volume");
    };
    // One independent job per vehicle. Only immutable mesh properties and
    // poses are read from neighbours. Never step a single vehicle twice at once.
    for(int i=0;i<48;++i){
        drive(s,i,43.f);drive(t,i,43.f);
        ns[0]={b.get(),t.pose};nt[0]={a.get(),s.pose};
        a->step(s,ns);b->step(t,nt);
        ns[0].shape=d.get();nt[0].shape=c.get();
        std::thread worker([&]{d->step(t,nt);});
        c->step(s,ns);worker.join();
        same(*a,*c);same(*b,*d);
        pic.pack({c.get(),d.get()},{s.pose[12]-6.f,0.f,2.f});
        clock.plan(pic,s.dt*float(i+1));
        check(pic.volumes==2 && clock.commands.size()==28,"two-volume plan");
        check(clock.commands[0].data.id[0]==0 && clock.commands[1].data.id[0]==1,"volume order");
        if(i)check(clock.commands[0].data.id[1]==1,"velocity history");
    }
    bool rejected=false;
    try{pic.pack({a.get(),a.get()},{0,0,0});}catch(const std::invalid_argument&){rejected=true;}
    check(rejected,"duplicate atlas slot");
    auto rec=a->records.front();
    Work window{};rec.flow[0]=1.e8f;
    check(!noiseWindow(rec,window),"large offset fallback");
    std::puts("Parallel vehicle replay and ordered volume dispatch passed.");
}
void run(){
    auto p=makeVehicle();
    Vehicle::Vec at{},normal{};bool glass=false;
    check(p->firstHit({-1.78f,.1f,1.7f},{0,0,-1},2.f,at,normal,glass) &&
          std::abs(at.z-1.08f)<.001f && !glass,"wing top");
    check(p->firstHit({-1.78f,.1f,.99f},{0,0,-1},2.f,at,normal,glass) &&
          at.z<.82f && at.z>.76f && !glass,"deck beneath wing");
    check(p->firstHit({.69f,.15f,2.f},{0,0,-1},2.f,at,normal,glass)&&glass,"glass contact");
    Input s;
    Picture image;
    VolumeClock timeline;
    double peakStorage=0,peakRetained=0,peakAir=0,peakLiner=0;
    unsigned totalClearance=0,volumeFrames=0,maxInstances=0,moving=0;
    for(int i=0;i<420;++i){
        float speed=i<144?0.f:std::min(83.3333f,.63f*(i-144));
        s.airborne=i>=298 && i<318;
        drive(s,i,speed);
        if(s.airborne)s.wheels[0].touching=true; // stale contact from the previous road sample
        const float intake=p->wheelIntake;
        p->step(s);
        if(s.airborne)check(p->wheelIntake==intake,"airborne tyre intake");
        if(i==143)check(p->filmMass()>0.f && p->onGlass>0,"stationary rain");
        peakStorage=std::max(peakStorage,double(p->bank30()));
        peakRetained=std::max(peakRetained,double(p->film31()));
        for(auto &tyre:p->tyres)for(auto &c:tyre.well.cell){
            peakAir=std::max(peakAir,double(c.air));
            peakLiner=std::max(peakLiner,double(c.liner));
        }
        totalClearance+=p->stats.gaps;
        moving+=p->edge29[0].steps>0;
        image.pack({p.get()},{s.pose[12]-5.f,0.f,2.f});
        timeline.plan(image,p->clock);
        maxInstances=std::max(maxInstances,unsigned(image.instances.size()));
        check(image.instances.size()==image.volumes+image.detail+image.impacts+image.marks,"draw ranges");
        for(const auto &item:image.instances){
            for(const auto &v:{item.pos,item.axis,item.extra})
                for(int k=0;k<4;++k)check(std::isfinite(v[k]),"nonfinite instance");
        }
        if(p->hasVolume()){
            ++volumeFrames;
            check(image.volumes==1 && image.cached && image.windows.size()==1,"volume order");
            check(timeline.commands.size()==14 && timeline.commands.back().job==4,"fluid jobs");
            auto n=timeline.index;
            timeline.plan(image,p->clock);
            check(timeline.commands.empty() && timeline.index==n,"paused volume");
        }
    }
    std::printf("hits %u glass %u joins %u swept %u moved %u bank %.5f retained %.5f released %.5f\n",
        p->incoming,p->onGlass,p->filmMerges,p->swept30,moving,peakStorage,peakRetained,p->released31);
    std::printf("tyre intake %.4f gaps %u liner %.6f suspended %.6f volume frames %u peak draws %u\n",
        p->wheelIntake,totalClearance,peakLiner,peakAir,volumeFrames,maxInstances);
    check(p->incoming>0 && p->onGlass>0 && p->filmMerges>0 && volumeFrames>100,"rain and film");
    check(peakStorage>0 && peakRetained>0 && moving>100 && p->released31>0,"blade reversal");
    check(p->wheelIntake>0 && totalClearance>0 && peakLiner>0 && peakAir>0,"wheel reservoir");
    const float before=p->filmMass(),intake=p->wheelIntake;
    const unsigned entered=p->incoming;
    Tunnel tunnel;
    s.cover=&tunnel;
    float first=0;
    for(int i=420;i<660;++i){
        drive(s,i,65.f);
        p->step(s);
        if(i==420)first=p->filmMass();
        check(p->underRoof && p->incoming==entered && p->wheelIntake==intake,"shelter");
        check(!p->hasVolume() && p->impacts.empty(),"tunnel");
    }
    std::printf("surface water before %.5f, at entry %.5f, after 4 s %.5f\n",before,first,p->filmMass());
    check(first>0 && p->filmMass()<first,"gradual drying");
    s.cover=nullptr;
    for(int i=660;i<680;++i){drive(s,i,35.f);p->step(s);}
    check(p->incoming>entered&&p->hasVolume(),"tunnel exit");
    float t=p->clock;s.dt=0;p->step(s);
    check(p->clock==t,"zero dt");
}
}
int main(){
    try{run();fleet();return 0;}
    catch(const std::exception& e){std::fprintf(stderr,"Check failed: %s\n",e.what());return 1;}
}
