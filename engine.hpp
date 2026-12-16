#pragma once
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <cstdlib>
using namespace std;
constexpr double pi=3.141592653589793;
enum {Enabled,Freq,Q,Gain,Range,Threshold,Attack,Release,Shape,Mode,Source,Wide,Stride};
enum {HP=6*Stride,LowCut,HPSlope,LP,HighCut,LPSlope,Mix,Output,Bypass,Solo,Count};
struct Spec {
 const char *name,*unit;
 double lo,hi,initial;
 int steps=0;
 bool logScale=false;
 const char *labels[7]={};
 double plain(double v) const {
  double x=logScale?lo*pow(hi/lo,v):lo+v*(hi-lo);
  return steps?round(x):x;
 }
 double norm(double x) const {
  x=clamp(x,lo,hi);
  return logScale?log(x/lo)/log(hi/lo):(x-lo)/(hi-lo);
 }
 void format(double v,char *s) const {
  double x=plain(v);
  if(steps && labels[int(x)]) snprintf(s,64,"%s",labels[int(x)]);
  else snprintf(s,64,x>=100?"%.0f %s":x<10&&x>0?"%.2f %s":"%.1f %s",x,unit);
 }
};
constexpr Spec makeSpec(int i){
 constexpr double hz[]={60,150,500,1500,4500,10000};
 const Spec band[]={
 {"Active","",0,1,1,1,false,{"Off","On"}},
 {"Frequency","Hz",16,20000,hz[min(i/Stride,5)],0,true},
 {"Q","",.4,60,1,0,true},{"Gain","dB",-18,18,0},{"Range","dB",-18,18,0},
 {"Threshold","dB",-60,0,-24},{"Attack","ms",.5,500,10,0,true},
 {"Release","ms",5,5000,150,0,true},
 {"Shape","",0,2,0,2,false,{"Bell","Low shelf","High shelf"}},
 {"Channel","",0,2,0,2,false,{"Stereo","Mid","Side"}},
 {"Key","",0,1,0,1,false,{"Internal","External"}},
 {"Detector","",0,1,0,1,false,{"Split","Wide"}}};
 const Spec global[]={
 {"High pass","",0,1,0,1,false,{"Off","On"}},{"HP frequency","Hz",16,20000,30,0,true},
 {"HP slope","dB/oct",0,3,1,3,false,{"6","12","18","24"}},
 {"Low pass","",0,1,0,1,false,{"Off","On"}},{"LP frequency","Hz",16,20000,18000,0,true},
 {"LP slope","dB/oct",0,3,1,3,false,{"6","12","18","24"}},
 {"Mix","%",0,100,100},{"Output","dB",-24,18,0},{"Bypass","",0,1,0,1,false,{"Active","Bypass"}},
 {"Listen","",0,6,0,6,false,{"Off","1","2","3","4","5","6"}}};
 return i<HP?band[i%Stride]:global[i-HP];
}
constexpr auto specs=[]{
 array<Spec,Count> result{};
 for(int i=0;i<Count;i++)result[i]=makeSpec(i);
 return result;
}();
constexpr const Spec &spec(int i){return specs[i];}
using Values=array<double,Count>;
inline double amp(double db){return exp(db*.11512925464970229);}
inline double db(double x){return 20*log10(max(x,1e-8));}
struct State {double a=0,b=0;};
// Trapezoidal state variable filter. Mix the low and band outputs with dry.
struct Filter {
 double g,k,h,m0,m1,m2;
 void set(double w,double q,int type,double gain=0){
  double A=amp(gain*.5);
  g=w;k=1/q;m0=1;m1=m2=0;
  switch(type){
   case 0:k/=A;m1=k*(A*A-1);break;
   case 1:g/=sqrt(A);m1=k*(A-1);m2=A*A-1;break;
   case 2:g*=sqrt(A);m0=A*A;m1=k*(A-m0);m2=1-m0;break;
   case 3:m0=0;m1=k;break;
   case 4:m0=0;m2=1;break;
   case 5:m1=-k;m2=-1;break;
  }
  h=1/(1+g*(g+k));
 }
 double tick(State &s,double x)const{
  double b=(s.a+g*(x-s.b))*h,l=s.b+g*b;
  s.a=2*b-s.a;s.b=2*l-s.b;
  return m0*x+m1*b+m2*l;
 }
};
struct Cut {
 State state[2][2]{};
 Filter f[2];
 int order=0;
 bool high=false;
 double a=0,z[2]{};
 void set(double w,int n,bool hp){
  if(order!=n){*this={};order=n;}
  high=hp;a=w/(1+w);
  for(int j=0;j<n/2;j++) f[j].set(w,.5/sin(pi*(2*j+1)/(2*n)),hp?5:4);
 }
 double tick(int c,double x){
  if(order%2){double v=(x-z[c])*a,l=v+z[c];z[c]=l+v;x=high?x-l:l;}
  for(int j=0;j<order/2;j++)x=f[j].tick(state[c][j],x);
  return x;
 }
};
struct Band {
 State audio[2],key[2];
 Filter eq,det;
 double env=0,delta=0,attack=0,release=0,w=0;
 int mode=0;
 void prepare(const double *p,double rate){
  if(mode!=p[Mode]){*this={};mode=p[Mode];}
  w=tan(pi*min(.475,p[Freq]/rate));
  det.set(w,p[Q],3);
  attack=-expm1(-1000/(rate*p[Attack]));
  release=-expm1(-1000/(rate*p[Release]));
 }
 void tick(const double *p,double *x,const double *src,double *listen,bool update){
  double a=src[0],b=src[1];
  if(mode){a=.5*(a+(mode==1?b:-b));b=a;}
  double u=det.tick(key[0],a),v=det.tick(key[1],b);
  if(p[Wide]){u=a;v=b;}
  if(listen){listen[0]=u;listen[1]=mode==2?-v:v;}
  double power=.5*(u*u+v*v);
  env+=(power-env)*(power>env?attack:release);
  if(update){
   double r=p[Range];
   delta=copysign(min(abs(r),max(0.,.5*db(max(env,1e-16))-p[Threshold])),r);
   eq.set(w,p[Q],int(p[Shape]),p[Gain]+delta);
  }
  if(!mode){
   for(int c=0;c<2;c++){double y=eq.tick(audio[c],x[c]);if(p[Enabled])x[c]=y;}
  }else{
   double sign=mode==1?1:-1,m=.5*(x[0]+sign*x[1]);
   double d=eq.tick(audio[0],m)-m;
   if(p[Enabled]){x[0]+=d;x[1]+=sign*d;}
  }
 }
};
struct Engine {
 array<atomic<double>,Count> params;
 array<atomic<float>,6> movement{};
 array<atomic<float>,2048> scope{};
 atomic<unsigned> pos{0};
 atomic<double> rate{44100};
 atomic<float> peak{0};
 Band bands[6]{};
 Cut cuts[2]{};
 Values smooth{};
 bool fresh=true;
 Engine(){for(int i=0;i<Count;i++){auto s=spec(i);params[i]=s.norm(s.initial);}}
 void reset(){for(auto &b:bands)b={};for(auto &c:cuts)c={};fresh=true;}
 Values values()const{
  Values p;
  for(int i=0;i<Count;i++)p[i]=spec(i).plain(params[i]);
  return p;
 }
 void render(const float *const *in,float *const *out,const float *const *key,int channels,int keys,int n){
  auto target=values();
  double sr=rate,fall=exp(-1/(.4*sr)),meter=peak.load();
  unsigned cursor=pos;
  for(int i=0;i<n;i++){
   bool update=i%16==0;
   auto &p=smooth;
   if(update){
    double t=-expm1(-min(16,n-i)/(.005*sr));
    for(int j=0;j<Count;j++)
     p[j]=fresh||spec(j).steps?target[j]:p[j]+t*(target[j]-p[j]);
    fresh=false;
    for(int j=0;j<6;j++)bands[j].prepare(&p[j*Stride],sr);
    for(int j=0;j<2;j++){
     int id=j?LP:HP;
     cuts[j].set(tan(pi*min(.475,p[id+1]/sr)),p[id]?1+int(p[id+2]):0,!j);
    }
   }
   double dry[]={in[0][i],in[channels-1][i]},x[]={dry[0],dry[1]},ext[2]{},solo[2]{};
   if(key&&keys){ext[0]=key[0][i];ext[1]=key[keys-1][i];}
   for(auto &c:cuts)for(int j=0;j<2;j++)x[j]=c.tick(j,x[j]);
   for(int j=0;j<6;j++){
    auto *b=&p[j*Stride];
    bands[j].tick(b,x,b[Source]?ext:dry,p[Solo]==j+1?solo:nullptr,update);
   }
   double level=amp(p[Output]);
   for(int c=0;c<channels;c++){
    double y=p[Solo]?solo[c]:dry[c]+.01*p[Mix]*(x[c]-dry[c]);
    out[c][i]=p[Bypass]?dry[c]:level*y;
   }
   meter=max(meter*fall,double(max(abs(out[0][i]),abs(out[channels-1][i]))));
   scope[cursor++%2048]=.5f*(out[0][i]+out[channels-1][i]);
  }
  pos=cursor;peak=meter;
  for(int j=0;j<6;j++)movement[j]=bands[j].delta;
 }
};
