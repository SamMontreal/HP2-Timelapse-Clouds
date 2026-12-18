#pragma once
// Vehicle weather 1.4.32. C++17, metres, seconds, right-handed +X forward, +Z up.
// Inputs are supplied by the caller. No scene loading, file I/O or global counters.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <iterator>
#include <limits>
#include <stdexcept>
#include <utility>
#include <vector>
#if (defined(__x86_64__) || defined(_M_X64)) && !defined(WEATHER_SCALAR)
#include <immintrin.h>
#endif

namespace weather::rain {
using u32=std::uint32_t;
using std::memcpy;
using std::memset;
using Point3=std::array<float,3>;
using Matrix=std::array<float,16>;
inline constexpr Matrix identity{1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
struct Record {
    float pos[3],width,axis[3],alpha,seed,flow[4];
};
struct Impact {
    float pos[3],age,normal[3],key,mist[3],mark[3],velocity[3];
};
struct Boundary {
    u32 slot,car,model;
    float scale,rear,nose,halfWidth,strength,airborne,yaw,peak;
    float basis[12],centre[3],velocity[3],travel[2];
    struct Cell {float z,dx,dy,feed;};
    Cell grid[48][96];
};
struct Cover {
    // Implement as a read-only world-space query. Keep it alive for the duration of a step.
    virtual bool covered(float x,float y,float z) const=0;
    virtual ~Cover()=default;
};
struct Wheel {
    Point3 hub{};              // vehicle space
    float radius=0, width=0;
    bool touching=false, wet=false, soil=false;
    bool oriented=false;
    Matrix axes=identity;      // vehicle-space wheel rotation, optional
    bool measuredContact=false;
    Point3 contact{};          // world space, optional
};
struct Blade {
    bool active=false;
    std::array<Point3,25> edge{};   // inner to outer, in vehicle space
};
struct Input {
    Matrix pose=identity;
    Point3 velocity{};         // world space
    float dt=1.f/60.f;
    float distance=5.f;
    unsigned slot=0;           // [0,15], unique in the volume atlas
    bool primary=true,airborne=false;
    std::array<Wheel,4> wheels{};
    std::array<Blade,2> blades{};
    const Cover* cover=nullptr;
};
struct Vehicle;
struct Neighbour { const Vehicle *shape; Matrix pose; };

struct Vehicle {
    // Per-vehicle ownership keeps all scratch data private when bodies run in parallel.
    struct Statistics {
        int gaps=0,drips=0,falling=0,cleared=0,paths=0,parcels=0;
        float swept=0.f,optical=0.f;
    } stats;
    std::vector<Record> records;
    std::vector<Impact> impacts;
    Boundary boundary{};
    u32 frameNumber=0;
    std::array<Wheel,4> wheels{};
    explicit Vehicle(u32 stableId=1,u32 meshId=1){
        reset(stableId,meshId);
    }
    void addTriangle(Point3 a,Point3 b,Point3 c,bool glass=false){
        if(sampled)throw std::logic_error("create a new vehicle for a different mesh");
        if(facets.size()>=24000)throw std::length_error("maximum of 24000 non-degenerate exterior faces");
        for(const auto &v:{a,b,c})for(float t:v)
            if(!(std::abs(t)<=12.f))throw std::invalid_argument("invalid vehicle-space vertex");
        thisGlass=glass;
        captureFace(a.data(),b.data(),c.data());
    }
    void prepare(){
        if(sampled)return;
        if(facets.empty())throw std::invalid_argument("missing exterior");
        branches.clear();branches.reserve(facets.size()/2+4);
        buildTree(0,int(facets.size()));
#if (defined(__x86_64__) || defined(_M_X64)) && !defined(WEATHER_SCALAR)
        pack32();
#endif
        const auto &b=branches.front();
        const float prevPitch=pitch;
        pitch=std::max({.064f,-b.lo[0]/48.f,b.hi[0]/48.f,-b.lo[1]/18.f,b.hi[1]/18.f});
        for(auto &p:grid){p.x*=pitch/prevPitch;p.y*=pitch/prevPitch;p.z=-100.f;p.dx=p.dy=0.f;}
        for(const auto &f:facets){
            thisGlass=f.glass;
            const float a[]={f.a.x,f.a.y,f.a.z},bb[]={f.b.x,f.b.y,f.b.z},c[]={f.c.x,f.c.y,f.c.z};
            triangle(a,bb,c);
        }
        for(const auto &p:grid)if(p.z>.24f && p.dx*p.dx+p.dy*p.dy<2.25f)surface.push_back(p);
        if(surface.empty())throw std::invalid_argument("missing upward-facing exterior above 0.24 m");
        sampled=true;
        measure();prepareFlow();refresh30();
    }
    void step(const Input& input,const std::vector<Neighbour>& others={});
    bool hasVolume()const{return field28;}
    // The bounds record precedes all art-directed details when a volume is active.
    #include "mesh.inl"
    #include "tyres.inl"
    #include "film.inl"
    #include "air.inl"
    #include "blades.inl"
};
struct BodyRainLod {
    static constexpr float range=160.f;
    float density,veil,fine;
    BodyRainLod(float metres,bool primary){
        const float middle=Vehicle::ramp((metres-12.f)/40.f);
        const float far=Vehicle::ramp((metres-50.f)/55.f);
        // Reduce the sampling cost well before fading the accumulated mist.
        // A car at 50 m still needs a coherent plume, not occasional sparks.
        density=(primary?1.f:.72f-.22f*middle-.19f*far)
                 *(1.f-Vehicle::ramp((metres-117.f)/(range-117.f)));
        veil=(primary?1.f:1.f-.10f*middle-.11f*far)
              *(1.f-Vehicle::ramp((metres-110.f)/(range-110.f)));
        fine=veil*(1.f-Vehicle::ramp((metres-23.f)/49.f));
    }
};

#include "step.inl"
} // namespace weather::rain
