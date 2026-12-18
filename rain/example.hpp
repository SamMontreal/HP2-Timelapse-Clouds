#pragma once
#include "passes.hpp"
#include <memory>

// A procedural test fixture. Every surface below is generated from basic shapes.
namespace weather::example {
using namespace weather::rain;
inline std::unique_ptr<Vehicle> makeVehicle(unsigned id=1){
    auto body=std::make_unique<Vehicle>(id);
    auto quad=[&](Point3 a,Point3 b,Point3 c,Point3 d,bool glass=false){
        body->addTriangle(a,b,c,glass);body->addTriangle(a,c,d,glass);
    };
    auto panel=[&](float a,float b,float z0,float z1,float width,bool glass=false){
        quad({a,-width,z0},{b,-width,z1},{b,width,z1},{a,width,z0},glass);
    };
    panel(-2.f,-1.1f,.77f,.81f,.93f);
    panel(-1.1f,-.55f,.81f,1.28f,.75f,true);
    panel(-.55f,.34f,1.28f,1.30f,.75f);
    panel(.34f,1.04f,1.30f,.80f,.75f,true);
    panel(1.04f,2.f,.80f,.72f,.93f);
    panel(-1.92f,-1.65f,1.08f,1.08f,.85f); // wing above the rear deck
    for(float sign:{-1.f,1.f}){
        float y=.75f*sign;
        quad({-1.1f,y,.81f},{-.55f,y,1.28f},{.34f,y,1.30f},{1.04f,y,.8f},true);
        quad({-1.1f,y,.81f},{1.04f,y,.8f},{1.04f,.93f*sign,.8f},{-1.1f,.93f*sign,.81f});
        for(float x:{-1.31f,1.31f}){
            auto rim=[&](int i,float r,float o){
                const float a=-.53f+i*.13f;
                return Point3{x+r*std::cos(a),sign*o,.33f+r*std::sin(a)};
            };
            for(int i=0;i<32;++i){
                quad(rim(i,.393f,.67f),rim(i+1,.393f,.67f),rim(i+1,.393f,.93f),rim(i,.393f,.93f));
                quad(rim(i,.393f,.93f),rim(i+1,.393f,.93f),rim(i+1,.443f,.93f),rim(i,.443f,.93f));
            }
        }
    }
    body->prepare();
    return body;
}
inline void drive(Input& s,int tick,float speed){
    s.pose[12]+=speed*s.dt;
    s.velocity={speed,0.f,0.f};
    const float phase=.5f-.5f*std::cos(.105f*float(tick));
    for(int j=0;j<2;++j){
        auto &b=s.blades[j];b.active=true;
        const float y=.21f-.67f*j;
        for(int k=0;k<=24;++k){
            float q=k/24.f;
            float t=.025f+(.16f+q*.74f)*std::sin(.08f+1.32f*phase);
            float x=1.04f-.70f*t;
            b.edge[k]={x,y+(.16f+q*.74f)*.54f*std::cos(.08f+1.32f*phase),.80f+.50f*t+.002f};
        }
    }
    for(int j=0;j<4;++j){
        auto &w=s.wheels[j];
        w.hub={j<2?1.31f:-1.31f,j%2?-.81f:.81f,.33f};
        w.radius=.33f;w.width=.22f;
        w.wet=true;w.touching=!s.airborne;
        float a=s.pose[12]/w.radius;
        w.oriented=true;
        w.axes[0]=w.axes[10]=std::cos(a);
        w.axes[2]=-std::sin(a);w.axes[8]=-w.axes[2];
    }
}
} // namespace weather::example
