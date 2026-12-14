#version 450
layout(set=0,binding=0) uniform sampler2D depth;
layout(location=0) in vec2 uv;
layout(location=1) flat in float opacity;
layout(location=0) out vec4 colour;
void main(){
    vec2 q=2.*uv-1.;
    float w=max(0.,1.-dot(q,q));
    float a=opacity*w*w*w;
    if(a<.001 || gl_FragCoord.z<texelFetch(depth,ivec2(gl_FragCoord.xy),0).r)discard;
    colour=vec4(vec3(.71,.79,.84)*a,a);
}
