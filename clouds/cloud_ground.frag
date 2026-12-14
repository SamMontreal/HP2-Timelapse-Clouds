#version 450
#extension GL_GOOGLE_include_directive : require
layout(push_constant) uniform Push {
    mat4 to;
    vec4 rect, colour, view;
    int key;
    float texel, low, reserved;
} u;
layout(set=0,binding=0) uniform sampler2D depth;
layout(set=1,binding=0) uniform sampler2D weatherMap;
layout(location=0) out vec4 outLight;
int cloudRegion() { return u.key; }
float cloudTime() { return 0.; }
// Only the region, projection and sun-direction helpers are used here.
#include "cloud_volume.glsl"
#define BUILD_SOLAR_COLUMNS
#include "cloud_sunlight.glsl"

float transmission(vec2 q) { return textureLod(weatherMap, lightMapUV(q), 0.).r; }

void main() {
    ivec2 pixel=ivec2(gl_FragCoord.xy);
    float z=texelFetch(depth,pixel,0).r;
    if (z<=0.) discard;
    vec2 ndc=2.*(gl_FragCoord.xy-u.view.xy)/u.view.zw-1.;
    vec4 clip=vec4(ndc,z,1.), h=u.to*clip;
    if (abs(h.w)<1.e-12) discard;
    vec3 ground=h.xyz/h.w;
    float metres=length(ground);
    if (!(metres>.10 && metres<12000.)) discard;
    int region=clamp((u.key&15)-1,0,9);
    vec3 sun=cloudSunDirection(regions[region]);
    float day=surfaceDaylight(sun.y);
    if (day<.001) discard;
    vec3 ray=ground.xzy/metres, side=sunSide(sun);
    vec2 column=vec2(dot(ray,side),dot(ray,cross(side,sun)));
    // Includes bridge decks, alpha-tested scenery and other opaque depth
    // writers which need not use the track's diffuse material pipeline.
    vec3 n=cross(dFdx(ground.xzy),dFdy(ground.xzy));
    float n2=dot(n,n);
    n=n2>1.e-16 ? n*inversesqrt(n2) : vec3(0.,1.,0.);
    if (dot(n,ray)>0.) n=-n;
    // Only the cloud transmission attenuates sunlight. Nearby depth from a car or guardrail
    // cannot cast a second, camera-dependent shadow onto the road.
    // The distant terrain is painted on a coarse mesh. Its triangle normals and
    // artificial depth would stamp polygon edges into the moving cloud shadow.
    // Blend to a common sky exposure sampled along the view ray at a fixed range.
    float backdrop=smoothstep(250.,600.,metres);
    float sampleKm=mix(metres*.001,.50,backdrop);
    float lit=transmission(column*sampleKm);
    float incident=mix(max(0.,dot(n,sun)),max(sun.y,0.),backdrop);
    vec3 factor=sqrt(surfaceIrradiance(incident*lit,day)/surfaceIrradiance(incident,day));
    float weight=mix(1.,.45,backdrop)*(1.-smoothstep(7000.,12000.,metres));
    outLight=vec4(.5*mix(vec3(1.),factor,weight),1.);
}
