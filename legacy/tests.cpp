#include "plugin.cpp"
#include <cassert>
struct Memory:Stream{
 char bytes[2048]{};
 int pos=0;
 int query(ID,void**)override{return -1;}
 U retain()override{return 1;}
 U drop()override{return 1;}
 int write(void *d,int n,int *done)override{memcpy(bytes+pos,d,n);pos+=n;*done=n;return 0;}
 int read(void *d,int n,int *done)override{memcpy(d,bytes+pos,n);pos+=n;*done=n;return 0;}
};
int main(){
 Ptr obj=nullptr;
 assert(!GetPluginFactory()->create(cid.data,component.data,&obj));
 auto *comp=static_cast<Component*>(obj);
 assert(!comp->query(controller.data,&obj));
 auto *ctrl=static_cast<Controller*>(obj);
 assert(!comp->query(processor.data,&obj));
 auto *proc=static_cast<Processor*>(obj);
 Setup setup{0,0,256,48000};assert(!proc->setup(setup));
 auto set=[&](int i,double x){assert(!ctrl->set(i,ctrl->norm(i,x)));};
 for(int i=0;i<Count;i++){
  Info info;assert(!ctrl->info(i,info));assert(info.initial==ctrl->get(i));
  char16_t t[128];double v;
  assert(!ctrl->display(i,info.initial,t));assert(!ctrl->parse(i,t,v));
 }
 float l[256],r[256],k[256],a[256],b[256];
 float *in[]={l,r},*out[]={a,b},*key[]={k,k};
 Audio ins[]={{2,0,in},{2,0,key}},outs[]={{2,0,out}};
 Block block{0,0,256,2,1,ins,outs,nullptr,{}};
 comp->activate(0,0,1,1);
 auto measure=[&](double freq,double side=0,double polarity=1){
  comp->active(1);
  double input=0,output=0;
  for(int j=0;j<100;j++){
   for(int i=0;i<256;i++){
    double x=sin(2*pi*freq*(256*j+i)/48000);
    l[i]=.25*x;r[i]=polarity*l[i];k[i]=side*x;
   }
   assert(!proc->process(block));
   for(int i=0;i<256;i++){
    assert(isfinite(a[i])&&isfinite(b[i]));
    if(j>70){input+=l[i]*l[i];output+=a[i]*a[i];}
   }
  }
  return .5*db(output/input);
 };
 assert(abs(measure(1000))<.001);
 set(Freq,1000);set(Gain,6);assert(abs(measure(1000)-6)<.01);
 set(Mode,2);assert(abs(measure(1000))<.001);assert(abs(measure(1000,0,-1)-6)<.01);
 set(Mode,0);set(Gain,0);set(Range,-10);set(Threshold,-35);
 assert(abs(measure(1000)+10)<.02);
 set(Source,1);assert(abs(measure(1000))<.001);assert(abs(measure(1000,1)+10)<.02);
 set(Range,8);assert(abs(measure(1000,1)-8)<.02);
 set(HP,1);set(LowCut,500);set(HPSlope,3);assert(measure(100)<-50);
 set(Bypass,1);assert(abs(measure(100))<.001);
 Memory mem;assert(!comp->save(&mem));set(Bypass,0);mem.pos=0;assert(!comp->load(&mem));assert(ctrl->get(Bypass)==1);
 auto *plugin=static_cast<Plugin*>(comp);
 for(int i=0;i<Count;i++)set(i,spec(i).initial);
 auto *editor=static_cast<Editor*>(static_cast<View*>(ctrl->view("editor")));
 editor->draw();editor->press(round(editor->fx(500)),221,1);editor->move(508,181);editor->finish();
 assert(ctrl->get(Stride*2+Freq)==.5&&abs(plugin->values()[2*Stride+Gain]-5)<.001);
 editor->press(360,510,3);assert(ctrl->get(2*Stride+Gain)==.5);
 set(2*Stride+Freq,500);set(Gain,4);set(Stride+Gain,-2);set(2*Stride+Gain,3);
 set(2*Stride+Range,-7);set(2*Stride+Threshold,-20);set(3*Stride+Gain,-3);
 set(4*Stride+Gain,2);set(5*Stride+Shape,2);set(5*Stride+Gain,3);
 set(HP,1);measure(500);editor->spectrum.fill(0);
 editor->draw();assert(!cairo_surface_write_to_png(editor->buffer,"preview.png"));
 editor->drop();ctrl->drop();proc->drop();comp->drop();
 puts("All checks passed");
}
