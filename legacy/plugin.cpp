#include "../engine.hpp"
#include <cstdint>
#include <xmmintrin.h>
// Linux VST3 binary interface subset. IDs are in network byte order.
using U=uint32_t;
using Mask=uint64_t;
using ID=const char*;
struct Guid {
 char data[16]{};
 constexpr Guid(U a,U b,U c,U d){
  int i=0;
  for(U word:{a,b,c,d})for(int shift=24;shift>=0;shift-=8)data[i++]=char(word>>shift);
 }
 bool operator==(ID p)const{return p&&!memcmp(data,p,16);}
};
constexpr Guid unknown(0,0,0xc0000000,0x46),base(0x22888ddb,0x156e45ae,0x8358b348,0x08190625),
 component(0xe831ff31,0xf2d54301,0x928ebbee,0x25697802),
 processor(0x42043f99,0xb7da453c,0xa569e79d,0x9aaec33d),
 controller(0xdcd7bbe3,0x7742448d,0xa874aacc,0x979c759e),
 cid(0x6341afee,0x74484dc3,0x9dc75f2b,0x5ca7a81c);
struct Object {
 virtual int query(ID,void**)=0;
 virtual U retain()=0;
 virtual U drop()=0;
};
struct Stream:Object {
 virtual int read(void*,int,int*)=0;
 virtual int write(void*,int,int*)=0;
};
struct Bus {int media,dir,channels;char16_t name[128];int type;U flags;};
struct Info {U id;char16_t title[128],brief[128],unit[128];int steps;double initial;int unitId,flags;};
struct Handler:Object {
 virtual int begin(U)=0;
 virtual int edit(U,double)=0;
 virtual int end(U)=0;
};
struct Queue:Object {
 virtual U id()=0;
 virtual int count()=0;
 virtual int point(int,int&,double&)=0;
};
struct Changes:Object {
 virtual int count()=0;
 virtual Queue *get(int)=0;
};
struct Setup {int mode,size,block;double rate;};
struct Audio {int channels;Mask silent;float **data;};
struct Block {int mode,size,n,inputs,outputs;Audio *in,*out;Changes *changes;void *other[4];};
struct Base:Object {
 virtual int init(Object*)=0;
 virtual int terminate()=0;
};
struct Component:Base {
 virtual int controllerId(char*)=0;
 virtual int io(int)=0;
 virtual int buses(int,int)=0;
 virtual int bus(int,int,int,Bus&)=0;
 virtual int routing(void*,void*)=0;
 virtual int activate(int,int,int,unsigned char)=0;
 virtual int active(unsigned char)=0;
 virtual int load(Stream*)=0;
 virtual int save(Stream*)=0;
};
struct Processor:Object {
 virtual int arrange(Mask*,int,Mask*,int)=0;
 virtual int layout(int,int,Mask&)=0;
 virtual int supports(int)=0;
 virtual U latency()=0;
 virtual int setup(Setup&)=0;
 virtual int processing(unsigned char)=0;
 virtual int process(Block&)=0;
 virtual U tail()=0;
};
struct Controller:Base {
 virtual int sync(Stream*)=0;
 virtual int load(Stream*)=0;
 virtual int save(Stream*)=0;
 virtual int count()=0;
 virtual int info(int,Info&)=0;
 virtual int display(U,double,char16_t*)=0;
 virtual int parse(U,char16_t*,double&)=0;
 virtual double plain(U,double)=0;
 virtual double norm(U,double)=0;
 virtual double get(U)=0;
 virtual int set(U,double)=0;
 virtual int bind(Handler*)=0;
 virtual Object *view(ID)=0;
};
void wide(char16_t *d,const char *s){int i=0;while(i<127&&s[i]){d[i]=s[i];i++;}d[i]=0;}
struct Plugin final:Component,Processor,Controller,Engine {
 atomic<U> refs{1};
 Handler *host=nullptr;
 Mask main=3,aux=3;
 bool external=false;
 ~Plugin(){bind(nullptr);}
 int query(ID id,void **o)override{
  *o=nullptr;
  if(unknown==id||base==id||component==id)*o=static_cast<Component*>(this);
  if(processor==id)*o=static_cast<Processor*>(this);
  if(controller==id)*o=static_cast<Controller*>(this);
  if(!*o)return -1;
  retain();return 0;
 }
 U retain()override{return ++refs;}
 U drop()override{U n=--refs;if(!n)delete this;return n;}
 int init(Object*)override{return 0;}
 int terminate()override{return bind(nullptr);}
 int controllerId(char*)override{return 1;}
 int io(int)override{return 0;}
 int buses(int media,int dir)override{return media?0:dir?1:2;}
 int bus(int m,int d,int i,Bus &b)override{
  if(i<0||i>=buses(m,d))return 2;
  b={m,d,(i?aux:main)==3?2:1,{},i,U(!i)};
  wide(b.name,i?"Sidechain":d?"Output":"Input");return 0;
 }
 int routing(void*,void*)override{return 3;}
 int activate(int m,int d,int i,unsigned char on)override{
  if(i<0||i>=buses(m,d))return 2;
  if(i)external=on;
  return 0;
 }
 int active(unsigned char on)override{if(on)reset();return 0;}
 int save(Stream *s)override{
  if(!s)return 2;
  Values v;
  for(int i=0;i<Count;i++)v[i]=get(i);
  U tag=0x31415144;
  int n=0;
  return s->write(&tag,4,&n)||n!=4||s->write(v.data(),sizeof v,&n)||n!=sizeof v;
 }
 int load(Stream *s)override{
  Values v;U tag;int n=0;
  if(!s||s->read(&tag,4,&n)||n!=4||tag!=0x31415144||
     s->read(v.data(),sizeof v,&n)||n!=sizeof v)return 1;
  for(double x:v)if(!isfinite(x)||x<0||x>1)return 1;
  for(int i=0;i<Count;i++)set(i,v[i]);
  return 0;
 }
 int arrange(Mask *in,int ni,Mask *out,int no)override{
  auto ok=[](Mask a){return a==3||a==524288;};
  if((ni!=1&&ni!=2)||no!=1||!ok(*in)||*out!=*in||(ni==2&&!ok(in[1])))return 1;
  main=*in;if(ni==2)aux=in[1];return 0;
 }
 int layout(int d,int i,Mask &a)override{
  if(i<0||i>=buses(0,d))return 2;
  a=i?aux:main;return 0;
 }
 int supports(int s)override{return s!=0;}
 U latency()override{return 0;}
 int setup(Setup &s)override{
  if(s.size||!(s.rate>=8000&&s.rate<=768000))return 1;
  rate=s.rate;reset();return 0;
 }
 int processing(unsigned char)override{return 0;}
 int process(Block &b)override{
  if(b.size)return 1;
  if(auto *changes=b.changes)for(int j=0;j<changes->count();j++){
   auto *q=changes->get(j);double x;int offset;
   if(q&&q->count()&&!q->point(q->count()-1,offset,x))set(q->id(),x);
  }
  if(!b.inputs||!b.outputs||b.n<=0)return 0;
  int ch=b.in->channels;
  if(ch<1||ch>2||b.out->channels!=ch||!b.in->data||!b.out->data)return 1;
  auto *k=external&&b.inputs>1?b.in+1:nullptr;
  U csr=_mm_getcsr();_mm_setcsr(csr|0x8040);
  render(b.in->data,b.out->data,k?k->data:nullptr,ch,k?k->channels:0,b.n);
  _mm_setcsr(csr);b.out->silent=0;return 0;
 }
 U tail()override{return U(rate.load()*2);}
 int sync(Stream *s)override{return load(s);}
 int count()override{return Count;}
 int info(int i,Info &v)override{
  if(i<0||i>=Count)return 2;
  auto s=spec(i);v={};v.id=i;
  char t[80];
  if(i<HP)snprintf(t,sizeof t,"Band %d %s",1+i/Stride,s.name);
  else snprintf(t,sizeof t,"%s",s.name);
  wide(v.title,t);wide(v.brief,t);wide(v.unit,s.unit);
  v.steps=s.steps;v.initial=s.norm(s.initial);v.flags=1|(i==Bypass?65536:0)|(s.steps>1?8:0);
  return 0;
 }
 int display(U i,double v,char16_t *d)override{
  if(i>=Count||!isfinite(v))return 2;
  char t[64];spec(i).format(clamp(v,0.,1.),t);wide(d,t);return 0;
 }
 int parse(U i,char16_t *d,double &v)override{
  if(i>=Count||!d)return 2;
  char t[129]={};
  for(int j=0;j<128&&d[j];j++)t[j]=char(d[j]);
  auto s=spec(i);
  if(s.steps)for(int j=0;j<=s.steps;j++)if(!strcasecmp(t,s.labels[j])){v=s.norm(j);return 0;}
  char *end;double x=strtod(t,&end);
  if(end==t||!isfinite(x))return 1;
  v=s.norm(x);return 0;
 }
 double plain(U i,double v)override{return i<Count?spec(i).plain(v):0;}
 double norm(U i,double v)override{return i<Count?spec(i).norm(v):0;}
 double get(U i)override{return i<Count?params[i].load():0;}
 int set(U i,double v)override{
  if(i>=Count||!isfinite(v))return 2;
  params[i]=clamp(v,0.,1.);return 0;
 }
 int bind(Handler *h)override{
  if(h)h->retain();
  if(host)host->drop();
  host=h;return 0;
 }
 void begin(int id){if(host)host->begin(id);}
 void change(int id,double v){
  set(id,v);if(host)host->edit(id,get(id));
 }
 void end(int id){if(host)host->end(id);}
 Object *view(ID)override;
};
struct Vendor {char name[64],url[256],email[128];int flags;};
struct ClassInfo {char id[16];int limit;char category[32],name[64];};
struct Extended {ClassInfo basic;U flags;char tags[128],vendor[64],version[64],sdk[64];};
struct Factory final:Object {
 int query(ID id,void **o)override{
  *o=nullptr;
  if(unknown==id||Guid(0x7a4d811c,0x52114a1f,0xaed9d2ee,0x0b43bf9f)==id||
    Guid(0x0007b650,0xf24b4c0b,0xa464edb9,0xf00b2abb)==id)*o=this;
  return *o?0:-1;
 }
 U retain()override{return 1;}
 U drop()override{return 1;}
 virtual int vendor(Vendor *v){*v={"Dynamic AQ","","",0};return 0;}
 virtual int count(){return 1;}
 virtual int info(int i,ClassInfo *c){
  if(i||!c)return 2;
  *c={{},0x7fffffff,"Audio Module Class","Dynamic AQ"};
  memcpy(c->id,cid.data,16);return 0;
 }
 virtual int create(ID c,ID id,void **out){
  *out=nullptr;if(!(cid==c))return -1;
  auto *p=new Plugin;int r=p->query(id,out);p->drop();return r;
 }
 virtual int extended(int i,Extended *e){
  if(!e)return 2;
  *e={{},0,"Fx|EQ|Dynamics","Dynamic AQ","1.0.0","VST 3.7"};
  return info(i,&e->basic);
 }
};
extern "C" {
__attribute__((visibility("default"))) Factory *GetPluginFactory(){static Factory f;return &f;}
__attribute__((visibility("default"))) bool ModuleEntry(void*){return true;}
__attribute__((visibility("default"))) bool ModuleExit(){return true;}
}
#include "editor.hpp"
