#version 450
layout(set=0,binding=0) uniform sampler2D depth;
layout(set=0,binding=2) uniform sampler2D scene;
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
float noise2(vec2 p){
    vec2 i=floor(p),v=fract(p);
    v=v*v*(3.-2.*v);
    vec4 h=fract(dot(i,vec2(.1031,.11369))+vec4(0.,.1031,.11369,.21679));
    h*=h+19.19;
    h=fract(h*(h+1.7));
    return mix(mix(h.x,h.y,v.x),mix(h.z,h.w,v.x),v.y);
}
// A flow-aligned sheet on paint becomes a three-dimensional turbulent
// volume downstream. Rotate between octaves to avoid projected rain bands.
float eddy28(vec3 p){
    float z=floor(p.z);
    vec2 q=p.xy+vec2(7.31,-12.17)*z;
    float k=fract(p.z);
    return mix(noise2(q),noise2(q+vec2(7.31,-12.17)),k*k*(3.-2.*k));
}
void main() {
    if(lens.w==-9.){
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
        if(u.motion.w>.5){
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
                float shear=noise2(vec2(.72*a.x-1.8*a.z+1.72*a.y,5.2*a.y+4.3*a.z));
                float across=18.6*a.y+13.3*a.z+1.8*shear;
                float wisps=noise2(vec2(.96*a.x-6.4*a.z,across*.49-3.7*a.z));
                float fil=noise2(vec2(1.66*a.x-13.1*a.z,across+2.72*wisps));
                float edge=noise2(vec2(3.48*a.x+19.6*a.z-1.86*fil,2.35*across+1.8*shear));
                float grain=noise2(vec2(5.34*a.x+31.4*a.z+edge,68.7*a.y-19.1*a.z+1.52*fil));
                float bands=smoothstep(.24,.78,.42*fil+.29*edge+.29*wisps);
                // Dense ribbons and optically thin gaps carry the same shear.
                float ribbon=smoothstep(.22,.74,.21*shear+.45*wisps+.34*fil);
                float broken=mix(1.16,.91,wake)*(.114+1.93*bands*bands+.61*grain*grain)*(.54+.98*ribbon);
                if(wake>.01){
                    vec3 f=vec3(.81*a.x+.38*a.y-.22*a.z,.72*a.z+.53*a.y+.18*a.x,
                                .86*a.y-.65*a.z-.13*a.x);
                    float curl=eddy28(f*vec3(1.53,6.5,6.1)+vec3(.83*wisps,1.1*shear,.64*fil));
                    float fine=eddy28(f.zxy*vec3(17.2,4.2,16.1)+2.53*curl);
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
        float optical=0., lightMass=0.;
        // The same evolving curl deforms all overlapping packets. The thin
        // layer above the paint keeps its own density gradients and shear.
        for(int k=0;k<n;k++,p+=stepD){
            float r=textureLod(bodyWater,off+p*norm,0.).r;
            if(r<.011)continue;
            // Wind-aligned filaments. Flow travels fastest near the roof.
            // The wake breaks down to shorter eddies as it leaves the deck.
            float wake=1.-smoothstep(-3.12,-1.05,p.x);
            vec3 local=vec3(p.xy-lens.xy,p.z);
            float curl=noise2(vec2(1.22*local.x+2.3*p.z,5.65*local.y+4.6*p.z));
            vec2 crossFlow=local.yz+vec2(.049,-.033)*(curl-.5)*(1.+wake);
            float thread=noise2(vec2(local.x*1.72-9.9*crossFlow.y,crossFlow.x*27.2+9.6*crossFlow.y+2.15*curl));
            float eddy=noise2(vec2(28.7*crossFlow.y+3.29*local.x+2.2*thread,crossFlow.x*51.1+1.62*curl));
            float wisp=smoothstep(.18,.87,.48*thread+.52*eddy);
            float grain=noise2(vec2(54.1*crossFlow.y-3.95*local.x+thread,97.6*crossFlow.x+2.23*eddy));
            float textureWeight=.22+1.98*wisp*wisp+.41*curl+1.63*grain*grain;
            float bulk=r*r*textureWeight;
            optical+=bulk;lightMass+=bulk*(.30*eddy+.16*curl+.24*wisp+.30*grain);
        }
        if(optical<.0008)discard;
        float tau=optical*ds*fogOrigin.w*1.84;
        float alpha=.31*(1.-exp(-tau/.31))*smoothstep(1.15,3.25,t1);
        vec3 tint=mix(vec3(.51,.60,.66),vec3(.78,.85,.91),lightMass/optical);
        colour=vec4(tint*alpha,alpha);
        return;
    }
    if(lens.w<0.) {
        if(lens.w==-8.){
            if(floor(lens.z)==322.){
                float opaque=texelFetch(depth,ivec2(gl_FragCoord.xy),0).r;
                if(gl_FragCoord.z<opaque)discard;
                float width=material.y;
                float area=smoothstep(.001,.012,width);
                float x=material.x;
                float v=uv.y;
                float tip=clamp(x*(1./24.),0.,1.);
                float travel=x-u.eyeTime.w*(.7+2.6*tip);
                // Capillary corrugations are defined along the moving sweep,
                // never per quad. The outer edge and the rubber are separate.
                float h=noise2(vec2(travel*2.90+v*1.03,v*4.1+u.eyeTime.w*1.4));
                float j=noise2(vec2(travel*7.31-v*.85,v*6.4+2.*h));
                float z=v+.067*(h-.49)+.047*(j-.45);
                float wet=clamp(.25+.60*h+.31*j,0.,1.);
                float px=max(.012,fwidth(z));
                float lip=exp(-pow(abs((z-.867)/(.054+.41*px)),2.));
                float hollow=exp(-pow(abs((z-.64)/(.121+.39*px)),2.));
                float inner=exp(-pow(abs((z-.16-.18*h)/(.065+.30*px)),2.));
                float lift=exp(-pow(abs((z-.38-.10*h)/(.052+.29*px)),2.));
                vec2 dir=fogDir.xy/max(.23,length(fogDir.xy));
                vec2 normal=vec2(dFdx(z),dFdy(z));
                normal=normal/max(.0001,length(normal));
                vec2 crossT=vec2(-dir.y,dir.x);
                float facing=dot(vec2(.37,.91),normal);
                float bright=(.30+.66*smoothstep(-.52,.89,facing))*lip
                            +(.48-.37*facing)*inner+.17*lift;
                float shade=clamp(.22+.54*hollow+.26*lip+.23*inner-.25*lift,.0,.97);
                vec3 bg=vec3(.165,.20,.23);
                if(u.motion.z>.5){
                    vec2 offset=(normal*(.40-.94*z+.75*hollow)+dir*(.33-j*.51)+crossT*(j-h)*.53)
                                 *clamp(width*413.,2.3,12.);
                    vec2 coord=clamp(gl_FragCoord.xy+offset,u.viewport.xy+.5,u.viewport.xy+u.viewport.zw-.5);
                    bg=textureLod(scene,coord/vec2(textureSize(scene,0)),0.).rgb;
                }
                float gleam=clamp((.09+.80*bright)*(.41+.64*wet)+.081*h*h,.0,.91);
                vec3 water=mix(bg*(1.-shade),vec3(.78,.89,.98),gleam);
                float wetEdge=1.-smoothstep(.943-.38*px,1.,z);
                float a=opacity*wetEdge*area*(.53+.30*wet+.17*lip);
                colour=vec4(water*a,a);
                return;
            }

            vec2 q=2.*uv-1.;
            float w=1.-dot(q,q);
            vec2 filmAxis=lens.xy/max(.001,length(lens.xy));
            float step30=dot(q,vec2(-filmAxis.y,filmAxis.x));
            float filter30=dFdx(step30)*dFdx(step30)+dFdy(step30)*dFdy(step30);
            if(w<=0.)discard;
            float opaque=texelFetch(depth,ivec2(gl_FragCoord.xy),0).r;
            if(gl_FragCoord.z<opaque && floor(lens.z)!=330.)discard;
            // The major axis follows projected slip. Foreshortened trails
            // smoothly lose directional bias in a straight chase view.
            float stretch=length(lens.xy);
            vec2 axis=lens.xy/max(.001,stretch);
            vec2 flow=vec2(dot(q,axis),dot(q,vec2(-axis.y,axis.x)));
            float age=fract(lens.z),seed=floor(lens.z);
            if(seed==334.){
                // A short-lived cloud of atomized water follows its own
                // world trajectory. Noise coordinates travel with this parcel.
                float dz=max(.000000001,abs(u.toCameraOrigin[3].z)*gl_FragCoord.w*gl_FragCoord.w);
                float gap=(gl_FragCoord.z-opaque)/dz;
                float coverage=smoothstep(0.,max(.0006,.73*age*sqrt(w)),gap);
                if(coverage<.002)discard;
                vec2 source=vec2(39.12,67.19)*material.x;
                vec2 a=source+flow*vec2(3.6,2.4)+vec2(-.89,.29)*material.y;
                float primary=noise2(a);
                float detail=noise2(a*3.33+vec2(.48,-.52)*primary);
                float veil=smoothstep(.06,.98,.63*primary+.37*detail);
                float froth=noise2(7.4*a+vec2(detail,-primary)+1.5*material.y);
                float alpha=opacity*w*sqrt(w)*coverage*(.31+.73*veil+.46*froth);
                colour=vec4(vec3(.59,.65,.69)*alpha,alpha);return;
            }
            if(seed==336.){
                vec2 stripe=flow*vec2(2.3,4.7);
                vec2 uv31=vec2(55.3,31.7)*material.x+stripe+vec2(-1.63,.31)*material.y;
                float rip=noise2(uv31);
                float ridge=noise2(uv31*1.86+vec2(.72,.37)*rip);
                float edge=flow.y+.205*(ridge-.5);
                float crest=.62*rip+.38*ridge;
                float shimmer=smoothstep(.42,.94,crest);
                float broken=1.-smoothstep(.86-.41*material.y,1.,abs(edge));
                float strings=.35+.61*smoothstep(.19,.63,rip+.14*flow.x);
                float alpha=opacity*w*broken*(.24+strings*.49+.72*shimmer);
                colour=vec4(mix(vec3(.47,.54,.59),vec3(.79,.86,.91),shimmer)*alpha,alpha);return;
            }
            if(seed==333. || seed==335.){
                float longAxis=flow.x;
                float tail=smoothstep(-.96,.36,longAxis);
                float cone=.54+.39*tail;
                float neck=seed==335.?.32*sin(8.1*longAxis+material.x*19.+material.y*3.5):0.;
                float edge=abs(flow.y)*(1.+neck)/cone;
                float shine=exp(-17.*(longAxis-.44)*(longAxis-.44)-5.*edge*edge);
                float v=opacity*(.51+.49*tail)*(1.-smoothstep(.16,.96,edge))*sqrt(w);
                if(seed==335.){
                    float grazing=sin(flow.x*13.+material.x*71.+flow.y*1.3);
                    v*=.64+.30*grazing+.14*shine;
                }
                vec3 tint=mix(vec3(.58,.65,.70),vec3(.97,.99,1.),.24*material.x+.61*shine);
                colour=vec4(tint*v,v);return;
            }

            if(seed==330.){
                float slope=max(1.e-9,abs(u.toCameraOrigin[3].z)*gl_FragCoord.w*gl_FragCoord.w);
                float gap=(gl_FragCoord.z-opaque)/slope;
                float radius=max(.0008,fogOrigin.x)*sqrt(w);
                float visible=smoothstep(-radius,radius,gap-.001);
                if(visible<=0.)discard;
                float curl=noise2(material*vec2(13.,38.));
                float fine=noise2(material*vec2(39.,92.)+vec2(.5,2.2)*curl);
                float grain=noise2(material*vec2(81.,231.)+1.2*fine);
                float wet=.20+.44*curl+.55*fine+.59*grain+.39*smoothstep(.49,.84,.5*fine+.5*grain);
                float a=.34*(1.-exp(-opacity*w*visible*wet/.34));
                colour=vec4(mix(vec3(.34,.41,.45),vec3(.72,.81,.87),fine)*a,a);return;
            }
            if(seed==337.){
                // A sky-facing glint, a thin return at the edge, and a
                // translucent core. Blur is supplied by the free-flight axis.
                float d=dot(q,q);
                float rim=exp(-19.*(d-.55)*(d-.55));
                vec2 lamp=(q+vec2(.20,.31))*vec2(2.8,2.25);
                float spec=exp(-dot(lamp,lamp));
                float fill=.17+.31*rim+.74*spec+.09*w;
                float alpha=opacity*(1.-smoothstep(.69,1.,d));
                colour=vec4(mix(vec3(.55,.69,.77),vec3(.97,.99,1.),spec)*(alpha*fill),alpha);
                return;
            }
            if(seed==331. || seed==332.){
                float a=opacity*w*(.58+.4*smoothstep(-.35,.79,flow.x));
                colour=vec4(vec3(.82,.92,.99)*a,a);return;
            }
            if(seed==326.){
                float a=opacity*w*(.55+.39*smoothstep(-.72,.92,flow.x));
                colour=vec4(vec3(.77,.86,.93)*a,a);return;
            }
            if((seed>=257. && seed<321.) || seed==325.){
                // Refracting rivulet, with opposed bright and dark banks.
                // Every segment overlaps its successor as far as the joint.
                vec2 st=flow;
                float wave=(.152*sin(3.42*st.x+seed)+.047*sin(8.1*st.x+seed*2.1))*(1.-abs(st.x));
                float resolved=1.-smoothstep(.026,.50,filter30);
                float y=st.y+wave*(.22+.78*resolved);
                float d=abs(y)*mix(1.00,1.41,material.y);
                if(seed==325.){
                    float waist=mix(.27,.74,material.x)+.55*abs(st.x);
                    y/=waist;d=abs(y);
                }
                float ends=1.-smoothstep(.57,.99,abs(st.x));
                float a=opacity*ends*(1.-smoothstep(.43,.90,d));
                vec2 side=vec2(-axis.y,axis.x);
                float slope=dot(side,vec2(.43,.88));
                float kernel=1.+4.6*filter30;
                float glint=(exp(-29.*(y-.36)*(y-.36)/kernel)*(.52+.39*slope)
                            +exp(-26.*(y+.36)*(y+.36)/kernel)*(.52-.39*slope))/sqrt(kernel);
                vec3 under=vec3(.24,.27,.30);
                if(u.motion.z>.5){
                    vec2 px=clamp(gl_FragCoord.xy-side*y*4.1,u.viewport.xy+.5,u.viewport.xy+u.viewport.zw-.5);
                    under=textureLod(scene,px/vec2(textureSize(scene,0)),0.).rgb;
                }
                float shade=mix(.59,.87-.65*smoothstep(.06,.45,abs(y)),resolved);
                vec3 water=mix(under*shade,vec3(.83,.91,.99),.045+.71*glint);
                colour=vec4(water*a,a);return;
            }
            if(seed>=193.){
                bool micro=seed==323.;
                bool lobe=seed==324.;
                bool small=micro||lobe;
                float phase=small?material.x:fract(seed*.6391);
                vec2 st=mix(q,flow,smoothstep(.03,.31,stretch));
                float pull=small?0.:material.x*stretch;
                float swell=small?0.:material.y;
                // Asymmetric contact angle and a narrow neck directly
                // behind a stretching or coalescing drop.
                float neck=1.-.19*max(0.,-st.x)*stretch-.57*pull*exp(-23.*(st.x+.33)*(st.x+.33));
                st.y=(st.y+.061*sin(5.*st.x+phase*6.28)*stretch)/max(.32,neck);
                st.x+=.033*sin(5.2*st.y+phase*9.71);
                vec2 head=(st-vec2(.16*pull,0.))*vec2(1.+.16*pull,1.);
                vec2 tail=(st+vec2(.59,.044*sin(seed)))*vec2(2.72,1.76);
                float d=dot(head,head);
                float f=dot(tail,tail)+1.37*(1.-clamp(pull+.97*swell,0.,1.));
                float bridge=max(0.,.24-abs(d-f));d=min(d,f)-bridge*bridge*.96;
                float size=clamp(fwidth(q.x)+fwidth(q.y),.03,2.);
                float aa=clamp(.42*size,.065,.39);
                d*=1.07;
                if(d>=1.)discard;
                // A sharp contour on a near bead becomes an integrated
                // reflection on a sub-pixel one, never a flashing white pixel.
                vec2 light=normalize(vec2(-.15+.51*phase,.96));
                float facing=dot(q,light);
                float rim=smoothstep(.33-aa*.42,.66,d)*(1.-smoothstep(.79,1.,d));
                float dark=max(.0,rim*(.83-.49*facing))+.12*smoothstep(.04,.71,facing);
                vec2 h=q-light*(-.41+.14*phase)-vec2(.13*phase-.09,0.);
                float spec=exp(-dot(h,h*vec2(16.,26.))/(.83+1.53*size));
                float arc=exp(-abs(d-.59)*10./(1.+.91*size))*smoothstep(.01,.69,facing);
                float inv=1.-smoothstep(.38,1.37,size);
                float gleam=clamp((.57+.55*phase)*spec+.83*arc,.0,1.);
                vec3 tint=vec3(.83,.914,.99);
                vec3 back=vec3(.19,.22,.26);
                if(u.motion.z>.5){
                    vec2 offset=q*(1.54-d)*clamp(age*(lobe?830.:640.),1.,7.);
                    vec2 px=clamp(gl_FragCoord.xy-offset,u.viewport.xy+.5,u.viewport.xy+u.viewport.zw-.5);
                    back=textureLod(scene,px/vec2(textureSize(scene,0)),0.).rgb;
                }
                float luma=dot(back,vec3(.23,.66,.11));
                vec3 body=back*(1.-clamp(.77*dark,0.,.92));
                vec3 colourCap=mix(body,tint,gleam*(.99-.56*luma));
                vec3 tiny=mix(back*.49,tint,(.15+.27*phase)*(1.-.79*luma));
                float a=opacity*(1.-smoothstep(.92-aa,1.,d))*(1.02+.53*gleam+.22*rim);
                a*=mix(.66,1.,inv);
                a=clamp(a,.0,.94);
                colour=vec4(mix(tiny,colourCap,inv)*a,a);return;
            }
            if(seed>=129.){
                float a=opacity*w*w*(.68+.31*smoothstep(-.5,.7,flow.x));
                colour=vec4(vec3(.78,.87,.93)*a,a);return;
            }
            vec2 start=15.*fract(seed*vec2(.3473,.6177));
            vec2 coords=mix(q,flow,smoothstep(.0,.18,stretch));
            vec2 coarse=start+coords*vec2(1.45,2.2);
            float swirl=noise2(coarse-vec2(3.*age,0.));
            vec2 fine=start+coords*vec2(2.6,6.2)+vec2(-6.*age,1.8*swirl);
            float density=smoothstep(.13,.87,.54*swirl+.46*noise2(fine));
            float edge=1.-.65*smoothstep(.21,.92,abs(flow.y+.28*(swirl-.5)));
            float a=opacity*w*(.54+.46*w)*(.19+1.54*density)*edge;
            if(seed>=65.){
                float grains=noise2(fine*2.14+6.*swirl);
                a*=.53+.75*grains;
            }
            if(a<.001)discard;
            colour=vec4(vec3(.70,.78,.83)*a,a);
            return;
        }
        if(gl_FragCoord.z<texelFetch(depth,ivec2(gl_FragCoord.xy),0).r) discard;
        if(lens.w<=-5.){
            vec2 q=2.*uv-1.;
            float r=length(q),a;
            vec3 tint=vec3(.87,.94,1.);
            if(lens.w==-5.){
                float t=lens.x;
                // Split the rim into glints as the film spreads and collapses.
                float edge=noise2(6.*q+15.*lens.z);
                float d=r-(.18+.32*smoothstep(0.,.70,t))*(.72+.53*edge);
                float rim=1.-smoothstep(.015,.13,abs(d));
                float flash=smoothstep(.40,.77,edge);
                float spark=(1.-smoothstep(.025,.35,r))*(1.-smoothstep(.03,.41,t));
                a=opacity*(rim*(.014+.46*flash)+.64*spark);
            }else{
                a=opacity*(.65+.30*lens.z)*(1.-smoothstep(.12,1.,r));
            }
            a=clamp(a,0.,1.);
            colour=vec4(tint*a,a);
            return;
        }
    }
    discard;
}
