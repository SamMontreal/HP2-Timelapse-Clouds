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
#include "sky_panorama.glsl"
#include "cloud_volume.glsl"
layout(set=1,binding=0) uniform sampler2D sunColumns;
#define CACHED_SOLAR_COLUMNS
#include "cloud_sunlight.glsl"
#include "cloud_march.glsl"
layout(location=0) out vec4 outColour;
void main() {
    outColour = vec4(cloud_sky(panoramaRay(gl_FragCoord.xy*cfg.invSize,cfg.focus),cfg.steps),1.);
}
