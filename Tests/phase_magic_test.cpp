#include "../Source/PocketDSP.h"
#include <iostream>
#include <cstdlib>

static void check(bool valid,const char* why){
    if(!valid){std::cerr<<why<<"\n";std::abort();}
}
int main(){
    for(int sr:{44100,48000,88200,96000,176400,192000}){
        pocket::Engine dsp[4];
        double changed[4]={},dot[4]={},power[4]={};
        for(int m=0;m<4;++m){
            dsp[m].reset(sr,1,10);
            dsp[m].configure(1,2000,20,20000,false,0,20,20000,0,100,true,100,5,false);
            dsp[m].setPhaseMagic(m);
            check(dsp[m].latency()==sr/100,"10 ms latency");
        }
        for(int i=0;i<sr;++i){
            const double t=double(i)/sr;
            const float bass=float(-.65*std::cos(314.15926536*t));
            const float key=t<.1||t>.45?0:float(std::cos(314.15926536*t)*std::exp(-12*(t-.1)));
            pocket::Sample ref;
            for(int m=0;m<4;++m){
                if(i==sr*3/5)dsp[m].setPhaseMagic(0);
                const auto x=dsp[m].process({bass,bass},{key,key});
                if(!m)ref=x;
                check(x.dry==ref.dry&&x.key==ref.key,"dry/key alignment");
                check(std::isfinite(x.out[0])&&x.out[0]==x.out[1]&&x.gain>=0&&x.gain<=1,"finite mono");
                if(t<.09||t>.75)check(x.out==ref.out,"no correction outside event");
                if(t>.18&&t<.22){
                    dot[m]+=double(x.out[0])*x.key[0];
                    power[m]+=double(x.out[0])*x.out[0];
                }
                changed[m]+=std::abs(x.out[0]-ref.out[0]);
            }
        }
        for(int m=1;m<4;m++)check(changed[m]>1,"mode must affect conflicting tones");
        check(dot[0]<0&&dot[2]<0,"dry and recovery alone keep conflicting polarity");
        check(dot[1]>0&&dot[3]>0,"rotation and hybrid actually reverse negative correlation");
        check(std::abs(power[1]/power[0]-1.)<.01,"rotation must not fake alignment by reducing bass");
        for(int test=0;test<4;++test){
            for(int m=0;m<4;++m){
                dsp[m].reset(sr,1,10);
                dsp[m].configure(1,2000,20,20000,false,test==0?1.f:0.f,test==1?140.f:20.f,20000,0,100,true,test==2?0.f:100.f,5,false);
                dsp[m].setPhaseMagic(m);
            }
            for(int i=0;i<sr/5;++i){
                const float v=float(std::cos(314.15926536*i/sr));
                pocket::Sample ref;
                for(int m=0;m<4;++m){
                    const float key=test==3?0.f:v*.75f;
                    auto x=dsp[m].process({-v,-v*.9f},{key,key});
                    if(!m)ref=x;
                    check(x.out==ref.out,"respect asymmetric M/S, band range, zero Mix and absent key");
                }
            }
        }
    }
    std::cout<<"PASS Phase Magic: six rates, 10 ms, mode response, silence and isolation\n";
}
