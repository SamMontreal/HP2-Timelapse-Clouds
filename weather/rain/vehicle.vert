#version 450
layout(push_constant) uniform Weather {
    mat4 clip; // camera-relative world metres to reversed-depth clip space
    vec4 eyeTime;
    vec4 viewport;
    vec4 motion; // camera speed; impact velocities are per-instance
} u;
layout(location=0) in vec4 instancePos;
layout(location=1) in vec4 instanceTangent;
layout(location=2) in vec4 extra;
layout(location=3) out vec2 material;
layout(location=4) flat out vec4 fogOrigin;
layout(location=5) out vec4 fogDir;
layout(location=0) out vec2 uv;
layout(location=1) flat out vec4 lens; // centre pixel, distortion radius, mask frame
layout(location=2) flat out float opacity;
float rand1(uint n) {
    n ^= n>>16; n *= 0x7feb352du; n ^= n>>15; n *= 0x846ca68bu; n ^= n>>16;
    return float(n>>8)/16777216.;
}
const vec2 quad[6]=vec2[6](vec2(0,0),vec2(1,0),vec2(0,1),vec2(0,1),vec2(1,0),vec2(1,1));
void main() {
    fogOrigin=vec4(0);fogDir=vec4(0);material=vec2(0.);uv=quad[gl_VertexIndex%6];
    vec2 corner=2.*uv-1.;
    if(instanceTangent.w<0.){
        float tag=floor(-instanceTangent.w);
        if(tag==322.){
            // The two sides of this strip are independently seated on
            // the windshield. Adjacent cells use the same boundary.
            vec3 lo=floor(extra.xyz/4096.);
            vec3 hi=extra.xyz-lo*4096.;
            vec3 edge=(mix(lo,hi,uv.x)-vec3(2048.))*(1./16384.);
            vec3 v=instancePos.xyz+uv.x*instanceTangent.xyz;
            vec4 rt=u.clip*vec4(v,1.);
            if(rt.w<.58){gl_Position=vec4(-2,-2,0,1);return;}
            vec4 run=u.clip*vec4(edge,0.);
            gl_Position=rt+run*uv.y;
            vec2 stretch=(run.xy-rt.xy*run.w/rt.w)*(.5*u.viewport.zw/rt.w);
            material=vec2(mix(instancePos.w,extra.w,uv.x)-1.,length(edge));
            fogDir=vec4(stretch,0.,0.);
            opacity=fract(-instanceTangent.w);
            lens=vec4(0.,0.,322.,-8.);
            return;
        }
        if(tag>=360.){
            // Draw one bounding rectangle per vehicle. Reconstruct the ray
            // analytically in the body's moving frame; no slice geometry.
            vec3 f=instanceTangent.xyz;
            vec3 u0=vec3(extra.zw,sqrt(max(.0,1.-dot(extra.zw,extra.zw))));
            vec3 l=cross(u0,f);
            mat3 basis=mat3(f,l,u0);
            vec3 ext=vec3(3.6,1.8,.95)*instancePos.w;
            vec2 lo=vec2(2.),hi=vec2(-2.);
            float nearW=1e4,farW=-1e4;
            for(int j=0;j<8;j++){
                vec3 signs=2.*vec3(j&1,(j>>1)&1,j>>2)-1.;
                vec4 h=u.clip*vec4(instancePos.xyz+basis*(signs*ext),1.);
                vec2 projected=h.xy/max(.01,h.w);
                lo=min(lo,projected);hi=max(hi,projected);
                nearW=min(nearW,h.w);farW=max(farW,h.w);
            }
            if(farW<.6){gl_Position=vec4(-2,-2,0,1);return;}
            if(nearW<.1){lo=vec2(-1);hi=vec2(1);}
            vec2 ndc=mix(clamp(lo,-1.,1.),clamp(hi,-1.,1.),uv);
            gl_Position=vec4(ndc,.5,1.);
            mat4 M=transpose(u.clip);
            vec3 eyeRay=cross(M[0].xyz-ndc.x*M[3].xyz,M[1].xyz-ndc.y*M[3].xyz);
            eyeRay/=dot(M[3].xyz,eyeRay);
            fogOrigin=vec4(-transpose(basis)*instancePos.xyz/instancePos.w,instancePos.w);
            fogDir=vec4(transpose(basis)*eyeRay/instancePos.w,dot(M[2].xyz,eyeRay));
            lens=vec4(extra.xy,tag-360.,-9.);
            opacity=u.motion.w>.5?clamp((fract(-instanceTangent.w)-.045)/.845,0.,1.):1.;
            return;
        }
        // Project an elongated 3D kernel. Its short vertical axis gives
        // a shallow veil from behind, its length is visible in corners.
        vec4 p=u.clip*vec4(instancePos.xyz,1.);
        if(p.w<.65){gl_Position=vec4(-2,-2,0,1);return;}
        vec3 along=instanceTangent.xyz;
        float width=instancePos.w;
        float coverage30=1.;
        if(tag==333. || tag==335. || tag==336.){
            width=max(width,1.04*p.w/u.viewport.w);
        }
        if(tag==332.) {
            if(u.motion.w>.5){width*=.77;along*=.84;}
            width=max(width,(u.motion.w>.5?1.20:1.44)*p.w/u.viewport.w);
        }
        vec3 across=normalize(vec3(-along.y,along.x,0.0001))*width;
        if(tag==337.){
            width=max(width,1.26*p.w/u.viewport.w);
            vec3 dir=along/max(length(along),1.e-7);
            vec3 ref=abs(dir.z)>.9?vec3(1.,0.,0.):vec3(0.,0.,1.);
            across=normalize(cross(dir,ref))*width;
            coverage30*=min(1.,instancePos.w/width);
            along=dir*max(length(along),width);
        }
        vec4 x=u.clip*vec4(along,0.),y=u.clip*vec4(across,0.);
        vec4 z=u.clip[2]*(extra.z>0.?extra.z:width*.52);
        if((tag>=193. && tag<321.) || (tag>=322. && tag<=325.)){
            vec3 n=vec3(extra.zw,1.-abs(extra.z)-abs(extra.w));
            if(n.z<0.)n.xy=(1.-abs(n.yx))*mix(vec2(-1.),vec2(1.),greaterThanEqual(n.xy,vec2(0.)));
            n=normalize(n);
            vec3 crossDir=cross(n,along);
            across=crossDir*(width/max(.000001,length(crossDir)));
            y=u.clip*vec4(across,0.);
            float rise=(tag<257. || tag>=323.)?.46:(tag==322.?.32:.14);
            z=u.clip*vec4(n*(width*rise),0.);
            if((tag>=257. && tag<321.) || tag==325.){
                vec2 centre=p.xy/p.w;
                vec2 pixels=.5*u.viewport.zw/p.w;
                vec2 run=(x.xy-centre*x.w)*pixels;
                vec2 side=vec2(-run.y,run.x)/max(.001,length(run));
                vec2 tangent=(y.xy-centre*y.w)*pixels;
                vec2 normal=(z.xy-centre*z.w)*pixels;
                float projected=length(vec2(dot(tangent,side),dot(normal,side)));
                float broadening=min(4.6,sqrt(1.+1.53/max(.0001,projected*projected)));
                y.xy=centre*y.w+(y.xy-centre*y.w)*broadening;
                z.xy=centre*z.w+(z.xy-centre*z.w)*broadening;
                coverage30=min(1.,pow(1./broadening,.84))*smoothstep(.015,.24,projected);
            }
        }
        if(tag==330. || tag==331. || tag==332. || tag==333. || tag==335. || tag==336. || tag==337.){
            // The vertical radius of the wheel gap is normal to the
            // rotating tangent, even where that tangent points straight up.
            vec3 radial=normalize(cross(along,across));
            z=u.clip*vec4(radial*(tag>=332.?width:extra.z),0.);
        }
        vec2 at=p.xy/p.w;
        vec3 a=vec3(x.x-at.x*x.w,y.x-at.x*y.w,z.x-at.x*z.w);
        vec3 b=vec3(x.y-at.y*x.w,y.y-at.y*y.w,z.y-at.y*z.w);
        float xx=sqrt(max(1.e-8,dot(a,a)));
        float yx=dot(a,b)/xx;
        float yy=sqrt(max(1.e-8,dot(b,b)-yx*yx));
        // Fit depth to the tangent plane of the projected 3D kernel.
        // A sloping wisp must not have one flat depth across the window.
        vec3 c=vec3(x.z-p.z/p.w*x.w,y.z-p.z/p.w*y.w,z.z-p.z/p.w*z.w);
        vec3 ex=a/xx,ey=(b-yx*ex)/yy;
        p.z+=dot(c,ex*corner.x+ey*corner.y);
        p.xy+=vec2(xx,yx)*corner.x+vec2(0.,yy)*corner.y;
        gl_Position=p;
        // A parcel has a stable seed across compaction and LOD changes.
        // The integer part is its phase key, the fractional part its mass.
        float packed=-instanceTangent.w;
        float seed=floor(packed);
        // Project the wake direction into the ellipse's own tangent plane.
        // This lets the density field stretch in the actual direction of slip.
        lens=vec4(ex.x,ey.x,seed+width,-8.);
        opacity=fract(packed); opacity*=coverage30;
        if((seed>=193. && seed<321.) || (seed>=322. && seed<=325.))material=extra.xy;
        if(seed>=333. && seed<=336.){
            material=extra.xy;
            if(seed!=334.)opacity*=min(1.,pow(instancePos.w/width,.86));
        }
        if(seed==332.) {
            opacity*=sqrt(min(1.,instancePos.w/width));
            if(u.motion.w>.5)opacity*=.81;
        }
        if(seed==330. || seed==331.){
            vec3 radial=ex*corner.x+ey*corner.y;
            material=extra.xy+vec2(radial.x*extra.w,radial.y*width+radial.z*extra.z*.42);
            float radius=abs(dot(c,cross(ex,ey)))*p.w/max(1.e-8,abs(u.clip[3].z));
            fogOrigin=vec4(radius,0.,0.,0.);
        }
        return;
    }
    if(instanceTangent.w>0.) {
        // Separate world trajectories for the mist, beads and initial mark.
        // The draw's first vertex selects the part, not a screen overlay.
        uint key=uint(instanceTangent.w),part=uint(gl_VertexIndex)/6u;
        float age=instancePos.w,sec=.178*age;
        float size=.76+.48*rand1(key);
        {
            vec3 normal=normalize(instanceTangent.xyz);
            vec3 side=normalize(cross(normal,abs(normal.x)<.94?vec3(1,0,0):vec3(0,1,0)));
            vec3 along=cross(side,normal);
            vec3 contact=instancePos.xyz+.006*normal;
            if(part==0u){
                // Only the first 45 ms carry a film. Stretch it into a
                // broken glint instead of leaving a white ring on the panel.
                float t=age*4.;
                float r=(.012+.027*(1.-exp(-3.*t)))*size;
                gl_Position=u.clip*vec4(contact+r*(corner.x*along+corner.y*side),1.);
                lens=vec4(t,size,rand1(key+17u),-5.);
                opacity=.88*(1.-smoothstep(.12,1.,t));
            }else{
                uint s=key*5u+part;
                float theta=6.2831853*rand1(key+4u)+2.0943951*float(part)+.7*rand1(s);
                vec3 dir=cos(theta)*along+sin(theta)*side;
                vec3 v=normal*(.38+.70*rand1(s+1u))+dir*(.27+.79*rand1(s+7u));
                v.z=max(.56,v.z+.34);
                vec3 at=contact+v*sec-vec3(0,0,4.905)*sec*sec;
                vec4 p=u.clip*vec4(at,1.);
                float radius=clamp(.0033*size*u.viewport.w/max(p.w,.65),.85,3.);
                p.xy+=corner*radius*2./u.viewport.zw*p.w;
                gl_Position=p;
                lens=vec4(age,size,rand1(s+6u),-6.);
                opacity=(.32+.32*size)*(1.-smoothstep(.16,.61+.31*rand1(s+8u),age));
            }
        }
        opacity*=1.-smoothstep(23.,72.,gl_Position.w);
        if(gl_Position.w<.65)gl_Position=vec4(-2,-2,0,1);
        return;
    }
    gl_Position=vec4(-2,-2,0,1);
}
