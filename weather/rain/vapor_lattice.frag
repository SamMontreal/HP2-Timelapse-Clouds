#version 450
layout(set=0,binding=0) uniform sampler2D depth;
layout(push_constant) uniform Weather { mat4 toCameraOrigin; vec4 eyeTime,viewport,motion; } u;
layout(location=0) in vec2 uv;
layout(location=1) flat in vec4 lens;
layout(location=2) flat in float opacity;
layout(location=3) in vec2 material;
layout(location=4) flat in vec4 fogOrigin;
layout(location=5) in vec4 fogDir;
layout(set=2,binding=0) uniform sampler3D bodyWater;
layout(location=0) out vec4 colour;
// Smooth, material-space density variation. Both octaves travel with
// the advected parcel. Growth shears the small eddies within it.
layout(set=3,binding=0) uniform sampler2D lattice32;
float sampled32(vec2 p,int k) {
    ivec2 i=ivec2(floor(p));
    int slot=int(lens.z);
    ivec2 base=ivec2(slot&3,slot>>2)*ivec2(576,1024);
    vec2 v=fract(p);
    v=v*v*(3.-2.*v);
    ivec2 pos;
    if(k>=5)i.x+=int(float(i.y)*.6);
    if(k==6)pos=ivec2((i.x&127)+((i.y&1024)>>3),i.y&1023);
    if(k==5)pos=ivec2(256,0)+(i&ivec2(63,1023));
    if(k==4)pos=ivec2(320,0)+(i&ivec2(255,511));
    if(k==3)pos=ivec2(320,512)+(i&ivec2(127,511));
    if(k==2)pos=ivec2(448,512)+(i&ivec2(63,127));
    if(k==1)pos=ivec2(544,512)+(i&ivec2(31,63));
    if(k==0)pos=ivec2(512,512)+(i&ivec2(31,63));
    vec4 h=texelFetch(lattice32,base+pos,0);
    h=fract(h);
    return mix(mix(h.x,h.y,v.x),mix(h.z,h.w,v.x),v.y);
}
// A flow-aligned sheet on paint becomes a three-dimensional turbulent
// volume downstream. Rotate between octaves to avoid projected rain bands.
float eddy28(vec3 p,int octave){
    float z=floor(p.z);
    vec2 q=p.xy+vec2(7.31,-12.17)*z;
    float k=fract(p.z);
    return mix(sampled32(q,octave),sampled32(q+vec2(7.31,-12.17),octave),k*k*(3.-2.*k));
}
void main() {
    {
        // Clip the volume at the opaque depth, including the glass prepass.
        // Parameter t is homogeneous clip w, increasing away from the eye.
        vec3 O=fogOrigin.xyz,D=fogDir.xyz;
        const vec3 span=vec3(3.6,1.8,.95);
        vec3 inv=1./mix(vec3(.000001),D,greaterThan(abs(D),vec3(.000001)));
        vec3 a=(-span-O)*inv,b=(span-O)*inv;
        vec3 enter=min(a,b),leave=max(a,b);
        float t0=max(max(enter.x,enter.y),max(.63,enter.z));
        float t1=min(min(leave.x,leave.y),leave.z);
        float opaque=texelFetch(depth,ivec2(gl_FragCoord.xy),0).r;
        float zbase=u.toCameraOrigin[3].z;
        float visible=zbase/max(1.e-9,opaque-fogDir.w);
        if(opaque>0. && zbase>0.)t1=min(t1,visible-.003);
        if(t1<=t0)discard;
        int tile=int(lens.z);
        vec3 bias=vec3(tile&1,(tile>>1)&1,tile>>2)*vec3(.5,.5,.25);
        float len=(t1-t0)*length(D);
        int n=int(clamp(ceil(len*(tile==0?10.5:6.5)),4.,tile==0?54.:32.));
        float ds=len/float(n);
        vec3 stepD=D*((t1-t0)/float(n));
        // Fixed interleaving, independent of frame number and particle IDs.
        float jitter=fract(52.982*fract(dot(gl_FragCoord.xy,vec2(.06711056,.00583715))));
        vec3 p=O+t0*D+stepD*(.28+.44*jitter);
        vec3 norm=vec3(.25,.25,.125)/span;
        vec3 off=bias+vec3(.25,.25,.125);
        {
            // Reconstruct the optical column of the advected field. Hide
            // sub-voxel stair steps without anchoring texture to the view.
            float dsAim=max(.001,abs(D.z)/length(D));
            n=int(clamp(ceil(len*(11.5+20.*dsAim)),5.,tile==0?72.:43.));
            ds=len/float(n);
            stepD=D*((t1-t0)/float(n));
            p=O+t0*D+stepD*(.36+.28*jitter);
            float depthMass=0.,light=0.;
            for(int k=0;k<n;k++,p+=stepD){
                // Stay inside this vehicle's tile even when the ray enters
                // within half a texel of an unused neighbouring tile.
                const vec3 inner=span-vec3(.038,.038,.024);
                vec4 state=textureLod(bodyWater,off+clamp(p,-inner,inner)*norm,0.);
                if(state.r<.00023)continue;
                float wake=1.-smoothstep(-2.68,-1.1,p.x);
                // The shear texture modulates already transported density.
                // Quiet paint has no procedural haze or seeded patches.
                vec3 warp=state.gba/max(.0013,state.r);
                vec3 a=vec3(p.xy-lens.xy,p.z)+warp*vec3(.94,.74,.68);
                float shear=sampled32(vec2(.72*a.x-1.8*a.z+1.72*a.y,5.2*a.y+4.3*a.z),0);
                float across=18.6*a.y+13.3*a.z+1.8*shear;
                float wisps=sampled32(vec2(.96*a.x-6.4*a.z,across*.49-3.7*a.z),1);
                float fil=sampled32(vec2(1.66*a.x-13.1*a.z,across+2.72*wisps),2);
                float edge=sampled32(vec2(3.48*a.x+19.6*a.z-1.86*fil,2.35*across+1.8*shear),3);
                float grain=sampled32(vec2(5.34*a.x+31.4*a.z+edge,68.7*a.y-19.1*a.z+1.52*fil),4);
                float bands=smoothstep(.24,.78,.42*fil+.29*edge+.29*wisps);
                // Dense ribbons and optically thin gaps carry the same shear.
                float ribbon=smoothstep(.22,.74,.21*shear+.45*wisps+.34*fil);
                float broken=mix(1.16,.91,wake)*(.114+1.93*bands*bands+.61*grain*grain)*(.54+.98*ribbon);
                if(wake>.01){
                    vec3 f=vec3(.81*a.x+.38*a.y-.22*a.z,.72*a.z+.53*a.y+.18*a.x,
                                .86*a.y-.65*a.z-.13*a.x);
                    float curl=eddy28(f*vec3(1.53,6.5,6.1)+vec3(.83*wisps,1.1*shear,.64*fil),5);
                    float fine=eddy28(f.zxy*vec3(17.2,4.2,16.1)+2.53*curl,6);
                    float mixWind=smoothstep(.24,.75,.31*curl+.37*fine+.19*edge+.13*grain);
                    float separated=.13+1.88*mixWind*mixWind+.3*fine;
                    broken=mix(broken,separated,.93*wake);
                    bands=mix(bands,mixWind,.83*wake);
                }
                float amount=state.r*broken;
                depthMass+=amount;
                // Short path to the overcast sky. Filter the grazing edge
                // with neighbouring density, not distance to the camera.
                vec3 towardsSky=clamp(p+vec3(.023,-.029,.097),-span+.040,span-.040);
                float above=textureLod(bodyWater,off+towardsSky*norm,0.).r;
                light+=amount*(.30*bands+.24*edge+.13*wisps+.33*exp2(-4.5*above));
            }
            if(depthMass<.00045)discard;
            float tau=depthMass*ds*opacity*2.48;
            float alpha=.202*(1.-exp(-tau/.202))*smoothstep(.83,2.42,t1);
            if(alpha<.0009)discard;
            vec3 tint=mix(vec3(.35,.40,.45),vec3(.755,.813,.854),light/depthMass);
            colour=vec4(tint*alpha,alpha);return;
        }
    }
}
