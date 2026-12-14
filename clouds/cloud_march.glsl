vec3 cloud_sky(vec3 ray,float qualitySteps) {
    int region = clamp((cloudRegion() & 15)-1,0,9);
    RegionCloud c = cloudProfile(region);
    vec3 rd = normalize(ray), sun = cloudSunDirection(c);
    float mu = clamp(dot(rd,sun),-1.,1.);
    float elevation = clamp(rd.y,0.,1.);
    float facing = max(mu,0.);
    bool day = daylight(region);
    bool towers = cumulus(region);
    vec3 sky = mix(c.horizon,c.zenith,(day ? (1.-exp(-4.*elevation))/.9817 : sqrt(elevation)));
    if (day) sky += vec3(.19,.157,.108)*pow(facing,20.);
    if (rd.y < -.035) return sky;
    float weather = weatherAt(rd,region,c);
    bool dusk=sunset(region);
    float lowSun=1.-smoothstep(.14,.64,sun.y);
    float warm=dusk ? lowSun*smoothstep(-.065,.025,sun.y) : 0.;
    vec3 ember=mix(vec3(.99,.63,.39),vec3(.99,.38,.24),lowSun);
    vec3 gold=mix(vec3(1.,.84,.61),vec3(1.,.73,.38),lowSun);
    if (dusk) {
        float glow=warm*pow(facing,4.)*exp(-3.4*elevation);
        sky=mix(sky,gold,glow*.28);
    }
    float start = shellExit(rd,200.+c.shape.x);
    float end = min(shellExit(rd,200.+c.shape.x+c.shape.y),65.);
    if (end <= start) return sky;
    // Integrate air within clear gaps as well as underneath the deck. Record
    // two opacity crossings to bound the visible air behind the first cloud.
    float airEnd=min(end,shellExit(rd,200.+c.shape.x+.82*c.shape.y));
    float front=airEnd, back=airEnd;
    if (day && rd.y > .10) {
        vec2 sheet = rd.xz / (rd.y+.11);
        vec3 ripples = shapeAt(vec3(sheet.x*.32,.27+cloudTime()*.00021,sheet.y*.10));
        float veil = smoothstep(.46,.84,.62*ripples.z+.38*ripples.x) * smoothstep(.10,.48,rd.y);
        sky = mix(sky,vec3(.79,.84,.89),veil*(.07+.15*pow(facing,5.)));
    }
    if (!towers && weather<=.016) {
        vec3 shaft=qualitySteps>0. ? cloudShafts(rd,sun,c,region,airEnd,front,back,1.) : vec3(0.);
        return sky+shaft*(1.-.45*sky);
    }
    Volume v = cloudVolume(region,c,weather);
    // Integrate extinction at short, evenly spaced world distances. Sharing a
    // lighting evaluation across two samples keeps fine edge coverage affordable.
    float quality = clamp(abs(qualitySteps)/36.,.28,2.7);
    // Keep short steps at grazing angles where the cloud base can reveal layers.
    // At higher elevations sunset lobes need fewer samples to resolve their silhouette.
    float ds = (dusk ? mix(.039, .061, smoothstep(.025,.32,elevation)) : .039) / quality;
    const int samplesPerBlock = 2;
    float blockLength = ds*float(samplesPerBlock);
    float extinction = c.optical.y * (towers ? 1.44 : 1.12);
    float nearSun = pow(facing,9.);
    vec3 sum = vec3(0);
    float trans = 1.;
    int blockCount = int(ceil((end-start)/blockLength));
    for (int block=0; block<blockCount; ++block) {
        float a = start+float(block)*blockLength;
        if (towers) {
            float clearance = towerClearance(rd*a,v);
            int empty = int(floor(clearance/blockLength));
            if (empty > 0) {
                block += empty-1;
                continue;
            }
        }
        float dsBlock = min(blockLength,end-a)/float(samplesPerBlock);
        float transmitted = 1.;
        float depthMean = 0., densityMean = 0.;
        for (int j=0; j<samplesPerBlock; ++j) {
            float t = a+(float(j)+.5)*dsBlock;
            vec3 p = rd*t;
            float d = cloudDensity(p,v,heightAt(p,v),true,region);
            float absorb = 1.-exp(-d*dsBlock*extinction);
            float weight = transmitted*absorb;
            depthMean += weight*(float(j)+.5);
            densityMean += weight*d;
            transmitted *= 1.-absorb;
        }
        float alpha = 1.-transmitted;
        if (alpha < .000035) continue;
        vec3 p = rd*(a+dsBlock*depthMean/alpha);
        float h = heightAt(p,v), d = densityMean/alpha;
        vec3 probe = p + sun * (c.shape.y*.32);
        float blocker = cloudDensity(probe,v,heightAt(probe,v),false,region);
        float local = d;
        if (day && quality >= .66) {
            vec3 nearP = p + sun*(c.shape.y*.10);
            local = cloudDensity(nearP,v,heightAt(nearP,v),true,region);
        }
        float column = (.07*d+.31*local+.60*blocker) * c.shape.y;
        float shadow = exp(-column*extinction);
        float diffuse = clamp(.075+.81*shadow+.39*smoothstep(.10,.79,h),0.,1.);
        float edge = (1.-smoothstep(.10,.97,d))*sqrt(shadow);
        vec3 colour = mix(c.ambient,c.lit,diffuse)+c.lit*edge*(.15+.57*nearSun)*c.optical.z;
        if (region == 1) {
            // Broad skylight filtered by the deck, with a soft blue-grey base.
            float diffuseSky = clamp(.13+.69*shadow+.23*h,.0,1.);
            colour = mix(c.ambient,c.lit,diffuseSky);
        }
        if (dusk) {
            // Only cloud reached by direct sunlight can burn orange. Edge
            // transmission peaks toward the sun; dense cores keep skylight.
            float underside=(1.-smoothstep(.15,.60,h))*shadow;
            float side=shadow*(.62+.38*sqrt(facing));
            vec3 sunlight=mix(ember,gold,clamp(.22+.57*edge+.34*facing,0.,1.));
            vec3 duskColour=mix(c.ambient,sunlight,clamp(.09+.79*side+.30*underside,0.,1.));
            duskColour+=gold*(.19+.47*nearSun)*edge;
            colour=mix(colour,duskColour,warm);
        }
        sum += trans*alpha*min(colour,vec3(1.07));
        float nextTrans=trans*transmitted;
        if (trans>=.90 && nextTrans<.90) front=min(airEnd,a+dsBlock*depthMean/alpha);
        if (trans>=.10 && nextTrans<.10) back=min(airEnd,a+dsBlock*depthMean/alpha);
        trans=nextTrans;
        if (trans < .002) break;
    }

    vec3 result = sum + trans*sky;
    float haze = (1.-exp(-max(start-3.,0.)*c.sun.w))*(towers ? .44 : .64);
    vec3 background=mix(sky,mix(result,sky,haze),smoothstep(-.035,.045,rd.y));
    vec3 shafts=qualitySteps>0. && region!=1 ? cloudShafts(rd,sun,c,region,airEnd,front,back,trans) : vec3(0.);
    return background+shafts*(1.-.45*background);
}
