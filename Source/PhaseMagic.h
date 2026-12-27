#pragma once
#include <algorithm>
#include <array>
#include <cmath>

namespace pocket {
// Control analysis runs on the undelayed input; the audio follows 10 ms later.
// Rotation acts on Mid only. Recovery applies the same gain change to L/R.
class PhaseMagic {
    struct LP {
        float z=0;
        float step(float x,float k) noexcept {return z+=k*(x-z);}
        float ap(float x,float k) noexcept {
            const float p=(x-z)*k;
            const float y=z+p;
            z=y+p;
            return x-2*y;
        }
    };
    struct Bank {
        LP a,b,c;
        std::array<float,4> run(float x,float k,float h) noexcept {
            const float y=a.ap(x,k);
            return {x,y,b.ap(y,k),c.ap(x,h)};
        }
    };
    struct Low {
        LP dc,l,r;
        float run(float x,float hi,float lo) noexcept {
            return r.step(l.step(x-dc.step(x,lo),hi),hi);
        }
    };
    Low keyLow,bassLow;
    Bank detector,audio;
    float hi=0,lo=0,k=0,h=0,avg=0,smooth=0,blend=0;
    float key2=0,bass2=0,prev=1,depth=1,delta=0,wet=0;
    std::array<float,4> cross{},weights{},diff2{},dryDiff{};
    int chosen=0,mode=0;
    bool armed=false;
public:
    void reset(double sr) noexcept {
        *this=PhaseMagic{};
        auto coeff=[sr](double hz){return float(1-std::exp(-6.28318530718*hz/sr));};
        hi=coeff(125);lo=coeff(22);
        k=coeff(52)*.5f;h=coeff(23)*.5f;
        avg=coeff(14);smooth=coeff(40);blend=coeff(55);
    }
    void select(int m) noexcept {
        m=std::clamp(m,0,3);
        if(m!=mode){
            if(!running()){
                keyLow={};bassLow={};detector={};audio={};
                cross={};weights={};diff2={};dryDiff={};key2=bass2=0;
            }
            chosen=0;armed=false;depth=prev=1;mode=m;
        }
    }
    bool running()const noexcept{return mode!=0||wet>0||delta!=0;}
    void process(float bass,float key,float& mid,float& gain,float otherGain,float band) noexcept {
        const float b=bassLow.run(bass,hi,lo),q=keyLow.run(key,hi,lo);
        auto a=detector.run(b,k,h),y=audio.run(mid,k,h);
        bass2+=avg*(b*b-bass2);key2+=avg*(q*q-key2);
        for(int i=0;i<4;i++){
            const float d=a[i]-b;
            cross[i]+=avg*(a[i]*q-cross[i]);
            diff2[i]+=avg*(d*d-diff2[i]);
            dryDiff[i]+=avg*(d*b-dryDiff[i]);
        }
        const float g=gain;
        // Latch the best candidate when a deep duck starts releasing.
        if(g<prev-.000001f&&g<.35f){armed=true;depth=g;}
        depth=std::min(depth,g);
        if(armed&&g>=depth+.035f){
            armed=false;depth=1;chosen=0;
            if((mode==1||mode==3)&&key2>1.e-6f&&bass2>1.e-6f){
                const float norm=std::sqrt(bass2)*std::sqrt(key2);
                if(cross[0]<-.34f*norm){
                    float best=0;
                    for(int i=1;i<4;++i){
                        const float slope=cross[i]-cross[0]+g*dryDiff[i];
                        if(slope>best+.12f*norm){best=slope;chosen=i;}
                    }
                }
            }
        }
        prev=g;
        const bool ok=mode!=0&&band==0.f&&std::abs(g-otherGain)<.0001f;
        const float norm=std::sqrt(key2+1.e-14f)*std::sqrt(bass2+1.e-14f);
        // 4g(1-g) emphasizes the handoff, not the attack peak or dry tail.
        const float overlap=ok?4*g*(1-g)*std::min(1.f,key2*1.e5f)*std::min(1.f,bass2*1.e5f):0.f;
        float target=0;
        if((mode==1||mode==3)&&chosen!=0&&cross[0]<0){
            const float slope=cross[chosen]-cross[0]+g*dryDiff[chosen];
            const float limit=mode==3?.12f:.22f;
            if(slope>0)target=overlap*std::min(limit,-cross[0]/(slope+.5f*g*limit*diff2[chosen]+1.e-12f))
                                    *std::min(1.f,slope/norm*2);
        }
        wet+=blend*(target-wet);
        if(target==0&&wet<1.e-6f)wet=0;
        float change=0, corr=cross[0];
        for(int i=1;i<4;i++){
            weights[i]+=blend*((chosen==i?1.f:0.f)-weights[i]);
            change+=weights[i]*(y[i]-mid);
            corr+=wet*weights[i]*(cross[i]-cross[0]);
        }
        mid+=wet*change;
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
