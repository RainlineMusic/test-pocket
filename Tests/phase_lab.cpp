#include "../Source/PocketDSP.h"
#include <cstdio>
#include <random>
#include <cstdlib>
int main(int argc,char**argv){
 const int sr=48000;
 const bool stress=argc>2;
 std::mt19937 rng(argc>1?std::atoi(argv[1]):42);
 auto randf=[&](){return double(rng())/rng.max();};
 for(int n=0;n<480;n++){
  int kind=n%6;
  double fk=36+randf()*28,fb=kind==0?fk:(kind==1?fk+randf()*10-5:30+randf()*62);
  if(stress){
   fk=28+(fk-36)*55/28;
   fb=kind==0?fk:(kind==1?fk+fb-(36+(fk-28)*28/55):24+(fb-30)*95/62);
  }
  double velocity=stress?.24+.76*randf():1,st=stress?.025+.06*randf():0;
  double phase=randf()*6.283185307,decay=.04+.10*randf(),volume=.35+.55*randf();
  pocket::Engine e[4];
  for(int m=0;m<4;m++){
   e[m].reset(sr,1,10);
   e[m].configure(1,2000,20,20000,false,0,20,20000,0,100,true,100,5,false);
   e[m].setPhaseMagic(m);
  }
  for(int i=-4800;i<14400;i++){
   double t=double(i)/sr;
   double kick=6.283185307*(fk*t+(kind>=2?(stress?2.1:1.45)*(1-exp(-t/.012)):0.));
   float q=t<0?0:float(velocity*cos(kick)*exp(-t/decay)+(stress&&t>st?.85*sin((t-st)*310)*exp(-(t-st)*18):0));
   double phi=phase+6.283185307*(fb*t+(kind==4?std::max(0.,t-.045)*21.:0));
   float b=float(volume*sin(phi));
   if(kind==3)b=float(volume*tanh(3*sin(phi)));
   if(kind==5)b=float(volume*(.55*sin(phi)+.45*sin(phi*1.03+.7)));
   float row[7]={};
   for(int m=0;m<4;m++){
    auto x=e[m].process({b,b},{q,q});
    row[0]=x.key[0];row[1]=x.dry[0];if(m==0)row[2]=x.gain;
    row[3+m]=x.out[0];
   }
   if(i>=480&&i<12480)fwrite(row,4,7,stdout);
  }
 }
}
