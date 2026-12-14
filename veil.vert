#version 450
// Bind each Veil as two vec4s. Negate alpha in the second attribute.
layout(push_constant) uniform Transform {mat4 clip; vec4 viewport;} u;
layout(location=0) in vec4 instancePos;
layout(location=1) in vec4 instanceTangent;
layout(location=0) out vec2 uv;
layout(location=1) flat out float opacity;
const vec2 quad[6]=vec2[6](vec2(0,0),vec2(1,0),vec2(0,1),vec2(0,1),vec2(1,0),vec2(1,1));
void main(){
    uv=quad[gl_VertexIndex%6];
    vec2 corner=2.*uv-1.;
    // Project an elongated 3D kernel. Its short vertical axis gives
    // a shallow veil from behind, its length is visible in corners.
    vec4 p=u.clip*vec4(instancePos.xyz,1.);
    if(p.w<.65){gl_Position=vec4(-2,-2,0,1);return;}
    vec3 along=instanceTangent.xyz;
    float width=instancePos.w;
    vec3 across=normalize(vec3(-along.y,along.x,0.0001))*width;
    vec4 x=u.clip*vec4(along,0.),y=u.clip*vec4(across,0.);
    vec4 z=u.clip[2]*(width*.52);
    vec2 at=p.xy/p.w;
    vec3 a=vec3(x.x-at.x*x.w,y.x-at.x*y.w,z.x-at.x*z.w);
    vec3 b=vec3(x.y-at.y*x.w,y.y-at.y*y.w,z.y-at.y*z.w);
    float xx=sqrt(max(1.e-8,dot(a,a)));
    float yx=dot(a,b)/xx;
    float yy=sqrt(max(1.e-8,dot(b,b)-yx*yx));
    p.xy+=vec2(xx,yx)*corner.x+vec2(0.,yy)*corner.y;
    gl_Position=p;
    opacity=-instanceTangent.w;
}
