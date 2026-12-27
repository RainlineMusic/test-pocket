#pragma once
#include <algorithm>
#include <cmath>

namespace pocket {
// Control analysis runs on the undelayed input; the audio follows 10 ms later.
// One polarity decision per deep duck. Both channels always share the same sign.
class PhaseMagic {
    struct LP {
        float z=0;
        float step(float x,float k) noexcept {return z+=k*(x-z);}
    };
    struct Low {
        LP dc,l,r;
        float run(float x,float hi,float lo) noexcept {
            return r.step(l.step(x-dc.step(x,lo),hi),hi);
        }
    };
    Low keyLow,bassLow;
    float hi=0,lo=0,avg=0,smooth=0,blend=0;
    float key2=0,bass2=0,cross=0,delta=0,wet=0;
    int mode=0;
    bool invert=false,armed=false;
public:
    void reset(double sr) noexcept {
        *this=PhaseMagic{};
        auto coeff=[sr](double hz){return float(1-std::exp(-6.28318530718*hz/sr));};
        hi=coeff(125);lo=coeff(22);avg=coeff(20);smooth=coeff(40);blend=coeff(160);
    }
    void select(int m) noexcept {
        if(mode==m)return;
        if(!running()){keyLow={};bassLow={};key2=bass2=cross=0;}
        mode=std::clamp(m,0,3);
        armed=false;
    }
    float polarity() const noexcept {return 1-2*wet;}
    bool running()const noexcept{return mode!=0||wet>0||delta!=0;}
    void process(float bass,float key,float& gain,float otherGain,bool enabled) noexcept {
        const float b=bassLow.run(bass,hi,lo),q=keyLow.run(key,hi,lo);
        bass2+=avg*(b*b-bass2);key2+=avg*(q*q-key2);
        cross+=avg*(b*q-cross);
        const float g=gain;
        const bool ok=mode!=0&&enabled&&std::abs(g-otherGain)<.0001f;
        const float norm=std::sqrt(key2+1.e-14f)*std::sqrt(bass2+1.e-14f);
        const float overlap=ok?4*g*(1-g)*std::min(1.f,key2*1.e5f)*std::min(1.f,bass2*1.e5f):0.f;
        // A 180-degree change is only safe while the bass is masked.
        // Re-evaluate the sign at recovery, never at the initial transient.
        if(!ok||mode==2){invert=false;armed=false;}
        else if(g<.10f)armed=true;
        else if(armed&&g>.28f){
            if(g<.45f&&bass2>1.e-6f&&key2>1.e-6f){
                if(cross<-.7f*norm)invert=true;
                if(cross>-.30f*norm)invert=false;
            }
            armed=false;
        }
        // Hold through the dry tail; returning at unity gain causes a click.
        if(bass2<1.e-11f&&key2<1.e-11f)invert=false;
        wet+=blend*((invert?1.f:0.f)-wet);
        if(!invert&&wet<1.e-6f)wet=0;
        if(invert&&wet>.99999f)wet=1;
        const float corr=cross*polarity();
        // For total energy K + g^2 B + 2gC, the error relative to
        // uncorrelated summation is 2gC and the slope is 2(gB + C).
        // Correct in the downhill direction without dividing by a near-zero slope.
        float adjust=0;
        if((mode==2||mode==3)&&overlap>0){
            const float ratio=(g*bass2+corr)/(g*bass2+norm+1.e-12f);
            adjust=overlap*std::clamp(-corr/norm,-1.f,1.f)*std::clamp(ratio*4,-1.f,1.f)*.105f;
        }
        delta+=smooth*(adjust-delta);
        if(adjust==0&&std::abs(delta)<1.e-7f)delta=0;
        gain=g+std::clamp(delta,-.45f*std::min(g,1-g),.45f*std::min(g,1-g));
    }
};
}
