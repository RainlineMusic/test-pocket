#include "../Source/PocketDSP.h"
#include <cstdlib>
#include <iostream>
#include <limits>
#include <new>

static size_t allocations=0;
void* operator new(size_t n){++allocations;if(auto* p=std::malloc(n?n:1))return p;throw std::bad_alloc();}
void operator delete(void* p) noexcept {std::free(p);}
void operator delete(void* p,size_t) noexcept {std::free(p);}
static void check(bool ok,const char* message){if(!ok){std::cerr<<"FAIL "<<message<<'\n';std::abort();}}
static void configure(pocket::Engine& e,bool enabled,float attack=0.f){e.configure(1.f,2000.f,20,20000,false,0,20,20000,0,100,false,100,attack,false,enabled);}
static float hit(int n,double sr){
    const double t=double(n)/sr;
    if(t<0. || t>=.16)return 0.f;
    const double rise=std::min(1.,t/.002);
    return float(rise*std::exp(-t*22.)*std::cos(6.283185307179586*55.*t));
}
int main(){
 for(double sr:{44100.,48000.,88200.,96000.,176400.,192000.}){
  for(float latency:{1.f,5.f,10.f,25.f}){
   pocket::Engine loud,quiet,plain;for(auto* e:{&loud,&quiet,&plain})e->reset(sr,1,latency);
   configure(loud,true,std::min(5.f,latency));configure(quiet,true,std::min(5.f,latency));configure(plain,false,std::min(5.f,latency));
   const int period=int(sr*.4),length=period*7;
   float largestDifference=0.f,plainDifference=0.f; int worst=0;
   for(int n=0;n<length;++n){
    const float k=hit(n%period,sr),level=n<period*4?.25f:.125f;
    const auto a=loud.process({.4f,-.2f},{k,-k});
    const auto b=quiet.process({.4f,-.2f},{k*level,-k*level});
    const auto c=plain.process({.4f,-.2f},{k*level,-k*level});
    check(std::isfinite(b.gain)&&b.gain>=0&&b.gain<=1,"normalised reduction is finite and bounded");
    check(std::abs(b.out[0]-.4f*b.gain)<1e-5f || n<quiet.latency(),"gain history represents actual output");
    check(std::abs(b.key[0]-a.key[0]*level)<1e-6f || (n>=period*4&&n<period*4+quiet.latency()),"monitor/KEY retain the original sidechain level");
    if((n>=period*2&&n<period*4)||n>=period*6){if(std::abs(a.gain-b.gain)>largestDifference)worst=n;largestDifference=std::max(largestDifference,std::abs(a.gain-b.gain));}
    if(n>=period*6)plainDifference=std::max(plainDifference,std::abs(a.gain-c.gain));
   }
   if(largestDifference>.001f)std::cerr<<"rate="<<sr<<" latency="<<latency<<" difference="<<largestDifference<<" at="<<double(worst%period)/sr<<'\n';
   check(largestDifference<.001f,"repeated hits converge to the same ducking after -12/-18 dB sidechain scaling");
   check(plainDifference>.5f,"the regression catches level dependence when normalization is off");
   check(quiet.latency()==pocket::Engine::latencyForRate(sr,latency),"normalization adds no latency");
  }
  pocket::SidechainNormalizer n;n.reset(sr);n.setEnabled(true);
  for(int i=0;i<int(sr*.1);++i){n.observe(.25f,i==0);n.process(.25f);}
  const float before=n.scale(.1f);
  for(int i=0;i<int(sr*2);++i){n.observe(0,false);n.process(0);}
  check(std::abs(n.scale(.1f)-before)<.0001f,"silence does not raise reference gain");
  n.reset(sr);n.setEnabled(true);
  for(int i=0;i<int(sr*.2);++i){n.observe(.00001f,i%1000==0);const float v=n.process(.00001f);check(v<=.000011f&&(i<int(sr*.006)||v==0.f),"very quiet noise cannot train or drive normalized ducking");}
  n.reset(sr);n.setEnabled(true);
  for(int i=0;i<int(sr*.2);++i){n.observe(.001f,i==0);n.process(.001f);}
  check(n.scale(.001f)<.064f,"boost is limited to 36 dB");
 }
 pocket::Engine realtime;realtime.reset(192000,1,25);configure(realtime,true,5);
 const size_t before=allocations;
 for(int n=0;n<200000;++n){if(n%257==0)configure(realtime,(n/257)%2!=0,5);const float key=n%3?std::numeric_limits<float>::quiet_NaN():.5f;const auto s=realtime.process({.2f,-.1f},{key,key});check(std::isfinite(s.out[0]),"mode changes and invalid inputs are safe");}
 check(allocations==before,"normalization and toggling allocate no memory");
 configure(realtime,false,5);for(int n=0;n<192000;++n)realtime.process({.2f,-.1f},{0,0});
 check(realtime.process({.2f,-.1f},{0,0}).gain==1,"disabled normalization returns to dry after silence");
 std::cout<<"PASS sidechain normalization: six rates, four latencies, repeatability, level changes, monitor, silence, gain cap and realtime allocation\n";
}
