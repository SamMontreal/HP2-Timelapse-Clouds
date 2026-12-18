#pragma once

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>

// Isolated impacts from two CC0 field recordings by Nox_Sound.
// Metal https://freesound.org/people/Nox_Sound/sounds/535869/
// Glass https://freesound.org/people/Nox_Sound/sounds/535868/
// Parked only: filtered runoff from a CC0 field recording by giddster.
// https://freesound.org/people/giddster/sounds/719062/
// All resources are 48 kHz stereo s16. Rolling cars use impacts only.
namespace rain {
using s16 = std::int16_t;
constexpr unsigned AUDIO_RATE = 48000;

struct RainSound {
    std::atomic<unsigned> control{0};
    static constexpr unsigned samples=1536, count=128, mask=2047;
    static_assert(AUDIO_RATE==48000 && samples<=mask+1);
    const s16 *taps=nullptr;
    unsigned seed=0x489c60f3u,lastState=0,idle=0,cursor=0,tail=0;
    float buffer[mask+1][2]{},wait[2]{.20f,.37f};
    float level=0;
    static constexpr unsigned runoffFrames=16*AUDIO_RATE;
    const s16 *runoff=nullptr;
    unsigned runoffAt=0,stillFrames=0;
    float runoffGain=0;
    // Both immutable sample buffers must outlive this instance.
    RainSound(const s16* impacts, const s16* drainage, int volume = 100)
        : taps(volume > 0 ? impacts : nullptr),
          level(std::clamp(volume,0,180)/100.f), runoff(drainage) {}

    // Called once per simulation update. Both speeds are in m/s.
    void update(unsigned frame,bool roofOpen,bool glassOpen,float approach,float travel) {
        const unsigned flags=(roofOpen?1u:0u)|(glassOpen?2u:0u);
        const unsigned speed=approach>0?unsigned(std::min(85.f,approach)*4.f+.5f):0u;
        // Travel, independent of the angle of incidence on the windscreen.
        const unsigned motion=travel>=0.f?unsigned(std::min(1.26f,travel)*50.f+.5f):63u;
        control.store((frame<<17)|(motion<<11)|(speed<<2)|flags,std::memory_order_relaxed);
    }

    float random() {
        seed^=seed<<13;seed^=seed>>17;seed^=seed<<5;
        return float((seed>>9)+1)*(1.f/8388609.f);
    }
    void strike(unsigned surface,float scale) {
        const unsigned clip=surface*count+unsigned(random()*count);
        const s16 *s=taps+clip*samples*2;
        // Most drops are small. Keep occasional clearer taps spread across
        // the stereo image, without moving the perceived engine position.
        const float r=random(),g=scale*(.49f+.75f*r*r),pan=.46f*(random()-.5f);
        const float l=g*(1.f-pan),right=g*(1.f+pan);
        for(unsigned i=0;i<samples;++i){
            float *dst=buffer[(cursor+i)&mask];
            dst[0]+=s[2*i]*l;dst[1]+=s[2*i+1]*right;
        }
        tail=samples;
    }
    void mix(s16 *out,int frames) {
        if(!taps)return;
        unsigned state=control.load(std::memory_order_relaxed);
        if(state==lastState)idle=std::min(idle+unsigned(frames),AUDIO_RATE);
        else{lastState=state;idle=0;}
        if(idle>AUDIO_RATE/4)state=0;
        // Stop confirmation avoids re-triggering under braking or when
        // reversing. Let the last drips die quickly on pull-away or cover.
        const unsigned motion=(state>>11)&63u; // 0.02 m/s steps
        const bool parked=runoff && (state&3u)==3u && motion<7u;
        stillFrames=parked?std::min(stillFrames+unsigned(frames),AUDIO_RATE):0u;
        const bool settled=stillFrames>=AUDIO_RATE/4;
        if(!(state&3u) && !tail && runoffGain==0.f)return;
        // Projected rain flux on an inclined pane, normalized to a
        // stationary car: 1 + u*tan(theta)/v. Effective tilt 30 degrees
        // from horizontal, nominal drop speed 5 m/s, no ambient wind.
        // Rates represent groups of audible drops, not literal drop counts.
        const float approach=.25f*float((state>>2)&511u);
        const float ratio=std::min(9.5f,1.f+approach*(.57735027f/5.f));
        const float metal=(state&1u)?28.f/AUDIO_RATE:0.f;
        const float glass=(state&2u)?(13.f/AUDIO_RATE)*ratio:0.f;
        // Hold individual impacts back. More impacts, not a louder loop.
        const float metalGain=level*.168f,glassGain=level*.119f;
        const float runoffLevel=level*.115f;
        for(int i=0;i<frames;++i,out+=2) {
            if((wait[0]-=metal)<=0.f){
                strike(0,metalGain);wait[0]+=.08f-.92f*std::log(random());
            }
            if((wait[1]-=glass)<=0.f){
                strike(1,glassGain);wait[1]+=.08f-.92f*std::log(random());
            }
            const s16 *water=nullptr;
            if(settled || runoffGain>0.f){
                runoffGain=settled?std::min(1.f,runoffGain+1.f/(.65f*AUDIO_RATE)):
                                   std::max(0.f,runoffGain-1.f/(.030f*AUDIO_RATE));
                if(runoffGain>0.f){
                    water=runoff+runoffAt*2;
                    if(++runoffAt==runoffFrames)runoffAt=0;
                }
            }
            if(!tail && !water)continue;
            // Short releases finish naturally, including at a tunnel mouth.
            for(int ch=0;ch<2;++ch){
                float y=buffer[cursor][ch];
                if(water)y+=water[ch]*(runoffLevel*runoffGain);
                buffer[cursor][ch]=0;
                const int x=out[ch];
                const float room=y>=0.f?32767.f-x:32768.f+x;
                if(room<12288.f)y*=room/12288.f;
                out[ch]=s16(std::clamp(x+int(y),-32768,32767));
            }
            cursor=(cursor+1)&mask;
            if(tail)--tail;
        }
    }
};

} // namespace rain
