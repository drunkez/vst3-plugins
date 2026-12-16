#pragma once
#include <complex>
#include <vector>

// Shared panel layout, gestures and response plots. Each backend supplies
// Canvas drawing primitives and Plugin parameter gestures.
constexpr int W=1000,H=630;
constexpr U ink=0xe6edf4,muted=0x9caabb,back=0x141920,panel=0x1e252e,grid=0x303a46,
 teal=0x61e5cf,colors[]={0xf88a77,0xfab858,0xc0df68,teal,0x71afff,0xcb97ff};
struct Hit {int x,y,w,h,id;};
enum {Select=100,Analyze=110,Node=120};
struct Panel:Canvas {
 Plugin &p;
 explicit Panel(Plugin &plugin):p(plugin){}
 int selected=2,drag=-1,origin=0;
 double start=0;
 bool analyzer=true;
 vector<Hit> hits;
 array<double,2048> spectrum{};
 void one(int id,double v){p.begin(id);p.change(id,v);p.end(id);}
 void finish(){
  if(drag>=Node){p.end(selected*Stride+Freq);p.end(selected*Stride+Gain);}
  else if(drag>=0)p.end(drag);
  drag=-1;
 }
 void move(int x,int y){
  if(drag>=Node){
   p.change(selected*Stride+Freq,(x-52.)/912);
   p.change(selected*Stride+Gain,(221.-y)/288+.5);
  }else if(drag>=0)p.change(drag,start+(origin-y)/180.);
 }
 void press(int x,int y,int button){
  finish();
  for(auto it=hits.rbegin();it!=hits.rend();it++){
   auto h=*it;
   if(x<h.x||x>=h.x+h.w||y<h.y||y>=h.y+h.h)continue;
   int id=h.id;
   if(id==Analyze){analyzer=!analyzer;return;}
   if(id>=Node){
    selected=id-Node;
    int b=selected*Stride;
    if(button==1){drag=id;p.begin(b+Freq);p.begin(b+Gain);}
    if(button==3)one(b+Enabled,1-p.get(b+Enabled));
    if(button==4||button==5)one(b+Q,p.get(b+Q)+(button==4?.025:-.025));
    return;
   }
   if(id>=Select){selected=id-Select;return;}
   auto s=spec(id);
   if(button==3)one(id,s.norm(s.initial));
   else if(id==Solo)one(id,s.norm(p.values()[Solo]==selected+1?0:selected+1));
   else if(s.steps)one(id,s.norm((int(s.plain(p.get(id)))+(button==5?s.steps:1))%(s.steps+1)));
   else if(button==4||button==5)one(id,p.get(id)+(button==4?.01:-.01));
   else if(button==1){drag=id;start=p.get(id);origin=y;p.begin(id);}
   return;
  }
 }
 void button(int x,int y,int w,int id,ID t,U c=muted,bool on=false){
  hits.push_back({x,y,w,30,id});
  box(x,y,w,30,on?c:grid);
  label(x+w*.5,y+20,t,on?back:c,12,true,true);
 }
 void field(int x,int y,int w,int id,ID prefix=""){
  char v[64],t[96];spec(id).format(p.get(id),v);snprintf(t,96,"%s%s",prefix,v);
  button(x,y,w,id,t,ink);
 }
 double fx(double f){return 52+912*spec(Freq).norm(f);}
 void fft(){
  using C=complex<double>;
  constexpr int N=2048;
  array<C,N> z;
  unsigned pos=p.pos;
  for(int i=0,j=0;i<N;i++){
   z[j]=double(p.scope[(pos+i)%N])*(.5-.5*cos(2*pi*i/N));
   int k=N/2;while(k&&(j&k)){j^=k;k/=2;}j|=k;
  }
  for(int n=2;n<=N;n*=2){
   C step=polar(1.,-2*pi/n);
   for(int i=0;i<N;i+=n){
    C w=1;
    for(int j=0;j<n/2;j++){
     C a=z[i+j],b=w*z[i+j+n/2];z[i+j]=a+b;z[i+j+n/2]=a-b;w*=step;
    }
   }
  }
  pathStart(52,365);
  for(int i=1;i<N/2;i++){
   spectrum[i]=max(abs(z[i])/512,spectrum[i]*.87);
   pathLine(fx(i*p.rate.load()/N),365-clamp(84+db(spectrum[i]),0.,84.)*3.2);
  }
  pathLine(964,365);color(0x6799ba,.28);fillPath();
 }
 void graph(const Values &v){
  double sr=p.rate;
  box(0,60,W,342,0x0d1219);
  clipGraph();
  if(analyzer)fft();
  for(int f:{20,30,40,50,60,70,80,90,100,200,300,400,500,600,700,800,900,1000,2000,3000,4000,5000,6000,7000,8000,9000,10000,20000})
   line(fx(f),77,fx(f),365,f==100||f==1000||f==10000?grid:0x1b232d);
  for(int i=-3;i<=3;i++)line(52,221+i*48,964,221+i*48,i?grid:0x495767);
  // Evaluate the bilinear filter transfer functions in the warped frequency domain.
  double total[457]{};
  auto warp=[sr](double f){return tan(pi*min(.475,f/sr));};
  for(int j=0;j<6;j++){
   auto *b=&v[j*Stride];if(!b[Enabled])continue;
   Filter f;f.set(warp(b[Freq]),b[Q],b[Shape],b[Gain]+p.movement[j]);
   for(int i=0;i<=456;i++){
    double r=warp(spec(Freq).plain(i/456.))/f.g;
    complex<double> s(0,r);
    double d=db(abs(f.m0+(f.m1*s+f.m2)/(s*s+f.k*s+1.)));
    total[i]+=d;
    if(i)pathLine(52+2*i,221-8*d);else pathStart(52,221-8*d);
   }
   color(colors[j],j==selected?.9:.48);strokePath(1.5);
  }
  for(int i=0;i<=456;i++){
   double w=warp(spec(Freq).plain(i/456.));
   for(int id:{HP,LP})if(v[id]){
    double ratio=warp(v[id+1])/w;
    total[i]-=10*log10(1+pow(id==HP?ratio:1/ratio,2*(1+v[id+2])));
   }
   if(i)pathLine(52+2*i,221-8*total[i]);else pathStart(52,221-8*total[i]);
  }
  color(ink);strokePath(2.2);unclip();
  for(int i=-3;i<=3;i++){
   char t[12];snprintf(t,12,"%d",6*i);label(26,225-48*i,t,muted,11);
  }
  for(int f:{20,50,100,200,500,1000,2000,5000,10000,20000}){
   char t[12];snprintf(t,12,f>=1000?"%dk":"%d",f>=1000?f/1000:f);label(fx(f),390,t,muted,11);
  }
  for(int n=1;n<=6;n++){
   int j=(selected+n)%6;
   auto *b=&v[j*Stride];int x=round(fx(b[Freq])),y=round(221-8*b[Gain]);
   U c=b[Enabled]?colors[j]:muted;
   if(j==selected){
    int limit=clamp(int(y-8*b[Range]),77,365);
    line(x,y,x,limit,c,3);line(x-6,limit,x+6,limit,c,2);
    color(c,.22);arcPath(x,y,20,0,2*pi);fillPath();
   }
   color(c);arcPath(x,y,12,0,2*pi);fillPath();
   char num[]={char('1'+j),0};label(x,y+4,num,back,12,true,true);
   hits.push_back({x-14,y-14,28,28,Node+j});
  }
 }
 void draw(){
  hits.clear();startFrame();
  auto v=p.values();U c=colors[selected];int b=selected*Stride;
  box(0,0,W,H,back);
  for(int j=0;j<5;j++){int h=6+int(21*abs(sin(j*.94)));box(22+j*5,30-h/2,3,h,teal);}
  label(58,37,"Dynamic AQ",ink,20,false,true);
  label(225,35,"6-BAND DYNAMIC EQ",muted,11,false,true);
  button(417,15,68,Analyze,"RTA",teal,analyzer);
  field(495,15,116,Mix,"Mix  ");field(621,15,132,Output,"Out  ");
  double peakDb=db(p.peak.load());
  for(int j=0;j<22;j++)box(769+5*j,23,3,14,peakDb>2*j-42?(j>=21?colors[0]:teal):grid);
  button(895,15,85,Bypass,"Bypass",colors[0],v[Bypass]);
  graph(v);
  for(int j=0;j<6;j++){
   char t[]={'0',char('1'+j),0};
   button(20+49*j,416,44,Select+j,t,colors[j],j==selected);
  }
  button(330,416,68,b+Enabled,v[b]?"On":"Off",c,v[b]);
  field(406,416,117,b+Shape);field(531,416,98,b+Mode);
  label(662,436,"KEY",muted,11,true,true);
  field(691,416,102,b+Source);field(801,416,84,b+Wide);
  char listen[16]="Listen";
  if(v[Solo])snprintf(listen,16,"Listen %d",int(v[Solo]));
  button(893,416,87,Solo,listen,colors[1],v[Solo]);
  box(0,459,W,115,panel);
  ID names[]={"FREQUENCY","Q","GAIN","RANGE","THRESHOLD","ATTACK","RELEASE"};
  for(int j=0;j<7;j++){
   int id=b+1+j,x=80+140*j,y=517;
   hits.push_back({x-66,461,132,110,id});
   label(x,479,names[j],muted,11,true,true);
   double a=.7*pi,z=2.3*pi,ang=a+(z-a)*p.get(id);
   auto arc=[&](double l,double r,U col){
    color(col);arcPath(x,y,24,l,r);strokePath(4);
   };
   arc(a,z,0x414e5c);double zero=id==b+Gain||id==b+Range?1.5*pi:a;
   arc(min(zero,ang),max(zero,ang),c);
   line(x+12*cos(ang),y+12*sin(ang),x+19*cos(ang),y+19*sin(ang),ink,2.5);
   char t[64];spec(id).format(p.get(id),t);label(x,561,t,ink,13,true,true);
  }
  for(int j=0;j<2;j++){
   int x=20+j*267,id=j?LP:HP;
   button(x,587,48,id,j?"LP":"HP",teal,v[id]);field(x+54,587,100,id+1);field(x+160,587,42,id+2);
   label(x+225,607,"dB/oct",muted,11);
  }
  char t[64];snprintf(t,64,"Band %d    %+.1f dB",selected+1,v[b]?p.movement[selected].load():0.);
  label(660,607,t,c,13,true,true);
  box(757,598,223,8,grid);double len=6*(v[b]?p.movement[selected].load():0.);
  box(868,598,len,8,c);line(868,595,868,609,ink);
  endFrame();
 }
};
