struct RegionCloud { vec4 shape; vec4 optical; vec4 motion; vec4 sun; vec3 zenith; vec3 horizon; vec3 lit; vec3 ambient; };
const RegionCloud regions[10] = RegionCloud[10](
RegionCloud(vec4(1.600000,1.350000,0.650000,1.000000),vec4(0.620000,1.900000,0.650000,0.650000),vec4(0.002000,0.000600,19.170000,1.000000),vec4(-0.9370426,0.3123475,0.1561738,0.0280000),vec3(0.274510,0.345098,0.376471),vec3(0.760784,0.811765,0.772549),vec3(0.933333,0.882353,0.729412),vec3(0.383765,0.418431,0.405176)),
RegionCloud(vec4(0.800000,2.400000,0.300000,1.350000),vec4(0.450000,2.400000,0.160000,0.500000),vec4(0.000700,0.001500,38.340000,1.000000),vec4(-0.9370426,0.3123475,0.1561738,0.0550000),vec3(0.345098,0.364706,0.364706),vec3(0.427451,0.439216,0.439216),vec3(0.737255,0.741176,0.721569),vec3(0.240000,0.280000,0.310000)),
RegionCloud(vec4(2.100000,0.850000,0.800000,1.000000),vec4(0.680000,1.350000,0.800000,0.680000),vec4(-0.001400,0.001000,57.510000,1.000000),vec4(0.6845975,0.3708236,0.6275477,0.0250000),vec3(0.380392,0.384314,0.494118),vec3(0.925490,0.831373,0.674510),vec3(0.984314,0.913725,0.752941),vec3(0.463804,0.450824,0.486824)),
RegionCloud(vec4(1.100000,2.600000,0.400000,1.200000),vec4(0.520000,2.250000,0.600000,0.670000),vec4(0.000800,-0.001000,76.680000,1.000000),vec4(0.7158600,0.2386200,0.6562050,0.0400000),vec3(0.188235,0.258824,0.380392),vec3(0.156863,0.176471,0.207843),vec3(0.858824,0.854902,0.815686),vec3(0.311294,0.356314,0.426706)),
RegionCloud(vec4(0.6200000,1.0500000,0.8600000,1.1000000),vec4(0.600000,1.800000,0.780000,0.700000),vec4(0.001600,0.000500,95.850000,1.000000),vec4(-0.9113706,0.4115867,0.0000000,0.0230000),vec3(0.168627,0.231373,0.356863),vec3(0.533333,0.588235,0.623529),vec3(0.847059,0.819608,0.768627),vec3(0.295961,0.330706,0.401059)),
RegionCloud(vec4(0.6200000,1.0500000,0.8600000,1.1000000),vec4(0.630000,1.500000,1.000000,0.740000),vec4(0.001000,-0.000800,115.020000,1.800000),vec4(-0.9682773,0.2498780,0.0000000,0.0350000),vec3(0.360784,0.313725,0.396078),vec3(0.698039,0.482353,0.364706),vec3(0.835294,0.600000,0.505882),vec3(0.418275,0.335922,0.368745)),
RegionCloud(vec4(3.800000,0.450000,1.150000,0.850000),vec4(0.760000,0.780000,0.850000,0.660000),vec4(0.001800,0.001200,134.190000,3.500000),vec4(-0.9070254,0.3909592,-0.1563837,0.0180000),vec3(0.270588,0.356863,0.415686),vec3(0.901961,0.835294,0.760784),vec3(0.733333,0.713725,0.682353),vec3(0.368824,0.410392,0.433333)),
RegionCloud(vec4(2.800000,0.950000,0.520000,1.150000),vec4(0.580000,1.800000,1.100000,0.760000),vec4(-0.001000,0.000500,153.360000,1.800000),vec4(-0.9549347,0.2469659,-0.1646439,0.0400000),vec3(0.262745,0.176471,0.274510),vec3(0.878431,0.627451,0.443137),vec3(0.913725,0.737255,0.603922),vec3(0.230000,0.190000,0.290000)),
RegionCloud(vec4(1.200000,2.800000,0.420000,0.950000),vec4(0.640000,1.600000,0.800000,0.720000),vec4(0.000700,0.001300,172.530000,1.000000),vec4(-0.7264028,0.4994019,0.4721618,0.0220000),vec3(0.203922,0.290196,0.305882),vec3(0.356863,0.439216,0.400000),vec3(0.419608,0.474510,0.443137),vec3(0.224863,0.293020,0.296314)),
RegionCloud(vec4(2.000000,1.150000,0.800000,1.050000),vec4(0.690000,1.350000,1.000000,0.750000),vec4(0.001100,-0.000700,191.700000,1.000000),vec4(-0.8282710,0.1553008,0.5383761,0.0280000),vec3(0.129412,0.243137,0.458824),vec3(0.654902,0.549020,0.352941),vec3(0.764706,0.658824,0.552941),vec3(0.252353,0.302980,0.419882))
);
// All lengths are km, time is real seconds. XZ corresponds to the track's horizontal XY.

vec3 cloudSunDirection(RegionCloud c) {
    if((cloudRegion() & (1<<30))==0) return normalize(c.sun.xyz);
    float az=float((cloudRegion()>>4)&8191)*(6.283185307/8191.)-3.141592654;
    float el=float((cloudRegion()>>17)&8191)*(3.141592654/8191.)-1.570796327;
    return vec3(cos(el)*cos(az),sin(el),cos(el)*sin(az));
}

vec2 cloudWind(int region, RegionCloud c) {
    if(region==4 || region==5) return vec2(0,.009)*6.6;
    return normalize(c.motion.xy)*(.004+3.0*length(c.motion.xy))*6.6;
}
float shellExit(vec3 ray,float radius) {
    float b=200.0*ray.y;
    return -b+sqrt(max(0.0,b*b+radius*radius-40000.0));
}

float sampleWeather(vec3 anchor, int region) {
    vec3 n=normalize(anchor);
    vec2 uv=vec2(fract(atan(n.z,n.x)/6.2831853),
                 (float(region)*64.0+.5+asin(clamp(n.y,0.0,1.0))*40.10705)/1024.0);
    return textureLod(weatherMap,uv,0.).r;
}
float weatherAt(vec3 ray,int region,RegionCloud c) {
    vec3 anchor=ray*shellExit(ray,200.0+c.shape.x+.45*c.shape.y);
    vec2 travel=cloudWind(region,c)*180.0;
    float phase=fract(cloudTime()/180.0+.5);
    vec3 a=anchor, b=anchor;
    a.xz-=travel*(phase-.5);
    b.xz-=travel*(fract(phase+.5)-.5);
    float w=.5-.5*cos(phase*6.2831853);
    float authored=mix(sampleWeather(b,region),sampleWeather(a,region),w);
    if (region==1) return .34+.62*authored; // Continuous forest overcast with thinner openings.
    if (region==7) return .10+.81*authored; // Alpine dusk: a mid-level bank.
    return authored;
}

// A 40^3 tileable volume occupies spare GBA channels of the weather texture.
// Two bilinear reads interpolate adjacent slices. The 42-pixel tiles have wrap borders.
vec2 sliceUV(float slice, vec2 voxel) {
    return (vec2(mod(slice, 3.0), floor(slice / 3.0)) * 42.0 + 1.5 + voxel) / vec2(128.0, 1024.0);
}
vec3 shapeAt(vec3 pos) {
    vec3 voxel = fract(pos) * 40.0;
    float slice = floor(voxel.z);
    vec3 a = textureLod(weatherMap, sliceUV(slice, voxel.xy), 0.0).gba;
    vec3 b = textureLod(weatherMap, sliceUV(mod(slice + 1.0, 40.0), voxel.xy), 0.0).gba;
    return mix(a, b, fract(voxel.z));
}
bool daylight(int region) { return region == 0 || region == 4 || region == 8; }
bool cumulus(int region) { return daylight(region) || region == 5 || region == 9; }
bool sunset(int region) { return region == 5 || region == 7 || region == 9; }
RegionCloud cloudProfile(int region) {
    RegionCloud c = regions[region];
    if (daylight(region)) {
        c.shape.y *= 1.88;
        c.zenith = vec3(.054, .165, .315);
        c.horizon = vec3(.67, .80, .89);
        c.lit = vec3(1.0, .979, .927);
        c.ambient = vec3(.29, .356, .465);
    }
    if (region == 1) {
        c.shape.xy = vec2(.51,1.02);
        c.motion.w = 1.36;
        c.optical.y = 1.85;
        c.optical.z = .10;
        c.zenith = vec3(.88,.89,.91);
        c.horizon = vec3(.65,.69,.73);
        c.lit = vec3(.82,.84,.87);
        c.ambient = vec3(.29,.35,.41);
    }
    if (region == 6) {
        c.lit = vec3(.88,.87,.85);
        c.motion.w = 2.8;
    }
    if (region==7) { c.shape.y*=1.17; c.motion.w=2.25; c.ambient=vec3(.24,.20,.31); }
    if (region==9) { c.shape.x*=.67; c.shape.y*=1.61; c.ambient=vec3(.26,.32,.42); }
    if (region == 5) {
        // Mediterranean sunset: leave the track's sky gradient intact and
        // separate the sunlit lobes from their cooler, shaded undersides.
        c.shape.y *= 1.68;
        c.optical.y = 1.82;
        c.lit = vec3(.99, .77, .61);
        c.ambient = vec3(.30, .265, .33);
    }
    return c;
}
struct Volume {
    vec3 seed;
    vec3 frequency;
    vec3 roll;
    float evolution;
    float base;
    float invDepth;
    float cover;
};
Volume cloudVolume(int region, RegionCloud c, float weather) {
    float scale = .13 + .082 * c.shape.z;
    vec2 drift = cloudWind(region, c) * cloudTime();
    Volume v;
    v.frequency = scale * vec3(1.0 / c.motion.w, 1.24, 1.0);
    if (region==1) v.frequency *= vec3(2.35,1.26,2.05);
    v.seed = vec3(c.motion.z*.173, c.motion.z*.067, c.motion.z*.119)
           - vec3(drift.x, 0, drift.y) * v.frequency;
    v.roll = vec3(.12,-.08,.04) + cloudTime()*vec3(-.0013,-.0053,.0017);
    v.evolution = cloudTime();
    if (region == 6) {
        // Shear the upper edge across the lower body. Erosion flows on a
        // separate heading, so individual edges can form and dissolve.
        v.evolution *= 2.55;
        v.roll += cloudTime() * vec3(.0039,-.0061,-.0047);
    }
    v.base = 200.0 + c.shape.x;
    v.invDepth = 1.0 / c.shape.y;
    // Daytime coverage guides the density threshold. A floor lets the 3D field
    // break through the dark parts of the authored panorama without a hard cut.
    v.cover = cumulus(region) ? .23 + .57 * clamp(weather*c.shape.w,0.,1.)
                               : clamp(weather*c.shape.w,0.,1.);
    return v;
}
float heightAt(vec3 p, Volume v) {
    return (length(p + vec3(0,200,0)) - v.base) * v.invDepth;
}
// The atlas wraps horizontally and the tile has a guard row on each side.
vec2 towerUV(vec2 uv) {
    return (vec2(.5,768.5)+fract(uv)*128.)/vec2(128.,1024.);
}
float towerClearance(vec3 p, Volume v) {
    vec2 uv = (p.xz + v.seed.xz/v.frequency.xz)*.069;
    float texels = textureLod(weatherMap,towerUV(uv),0.).r*255.;
    // Both bilinear footprints and the largest horizontal density warp.
    return max(0.,(texels-2.)/128.-.013)/.069;
}
float towerDensity(vec3 p, Volume v, float h, bool detail) {
    // Approximately 15 km per tile. The two wind coordinates have the same
    // units as the view samples, keeping weather, silhouettes and sunlight in step.
    vec3 q = p*v.frequency + v.seed;
    vec2 uv = vec2(q.x/v.frequency.x,q.z/v.frequency.z)*.069;
    vec3 broad = shapeAt(q*.64 + vec3(.00043,-.0024,.00057)*v.evolution);
    uv += .026*(broad.xy-.5);
    vec3 tower = textureLod(weatherMap,towerUV(uv),0.).gba;
    float top = tower.x*(.81+.29*v.cover)+.13*(broad.y-.5);
    float bottom = tower.y + .095*(broad.x-.5) + .06*(broad.z-.5);
    if (tower.z < .025 || h < bottom-.21 || h > top+.23) return 0.;
    vec3 fine = detail ? shapeAt(q*2.47+v.roll) : broad;
    float cells = .47*broad.y+.35*fine.y+.18*fine.z;
    float edge = .23*(broad.y-.47)+.19*(fine.y-.46)+.085*(fine.z-.48);
    float boundary = min((h-bottom)*1.45,top-h) + edge;
    float fill = smoothstep(-.045,.095,boundary) * smoothstep(.025,.30,tower.z);
    return fill*(.31+1.18*smoothstep(.14,.87,cells));
}

float cloudDensity(vec3 p, Volume v, float h, bool detail, int region) {
    if (h <= 0. || h >= 1.) return 0.;
    if (cumulus(region)) return towerDensity(p,v,h,detail);
    vec3 q = p*v.frequency + v.seed;
    // Outside the cumulus regions, differential flow lifts broad masses while
    // their finer erosion follows another velocity. The base remains steadier.
    vec3 field = shapeAt(q + vec3(.00061,-.0024,.00082)*v.evolution
                           + h*vec3(.085,0.,-.053));
    if (region == 1) {
        // A low rolling base under a broad sheet. The thin parts transmit the
        // higher, pale overcast. Both shadow and sky use the same cloud body.
        float mass = .62*field.x+.38*field.y;
        float floorH = .29-.48*(mass-.43)-.16*(v.cover-.5)+.10*(field.z-.5);
        float roofH = .58+.32*mass+.10*v.cover;
        float relief = field.z-.5;
        if (h<floorH-.13 || h>roofH+.10) return 0.;
        if (detail) relief = shapeAt(q*2.18+v.roll).y-.5;
        float layer = smoothstep(floorH-.09,floorH+.11,h+.14*relief)
                    * (1.-smoothstep(roofH-.14,roofH+.06,h));
        float thickness = smoothstep(.46,.87,mass+.22*(v.cover-.5)+.15*relief);
        return layer*(.025+1.60*thickness);
    }
    // Broad masses fix the cloud silhouette, rounded cells raise individual towers.
    float core = .63*field.x + .37*field.y;
    float roof = clamp(.12 + .82*core + .26*field.y + .18*v.cover, .12, 1.);
    float vertical = smoothstep(.0,.085,h) * (1.0-smoothstep(roof*.70, roof,h));
    float body = core + .37*v.cover - .49;
    if (vertical <= 0.0 || body < -.09) return 0.;
    if (detail) {
        vec3 fine = shapeAt(q*2.63 + v.roll);
        body += .14*(fine.y-.46) + .095*(fine.z-.48);
    } else {
        body += .035*(field.z-.5);
    }
    float density = smoothstep(-.035,.19,body) * vertical;
    if (region == 6) {
        // Concentrate the original thin layer into defined wisps. Keep its
        // clear gaps and use the same continuous density for sky and shadows.
        density = .69 * smoothstep(.035,.170,body) * vertical;
    }
    if (region==7) density*=.90+.22*field.y;
    return density * (1.22 + .46*field.y) * smoothstep(.016,.18,v.cover);
}
