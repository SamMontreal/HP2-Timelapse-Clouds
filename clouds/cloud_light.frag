#version 450
#extension GL_GOOGLE_include_directive : require
layout(set=0,binding=0) uniform sampler2D weatherMap;
layout(push_constant) uniform SkyParams {
    vec2 invSize;
    int region;
    float seconds;
    float steps;
    float focus;
} cfg;
int cloudRegion() { return cfg.region; }
float cloudTime() { return cfg.seconds; }
#include "cloud_volume.glsl"
#define BUILD_SOLAR_COLUMNS
#include "cloud_sunlight.glsl"
layout(location=0) out vec4 outColumn;
void main() {
    int region=clamp((cloudRegion()&15)-1,0,9);
    RegionCloud c=cloudProfile(region);
    vec3 sun=cloudSunDirection(c);
    float t=sun.y>.015 ? solarColumn(lightMapWorld(gl_FragCoord.xy*cfg.invSize),sun,c,region) : 1.;
    outColumn=vec4(t,t,t,1.);
}
