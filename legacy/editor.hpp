#include <complex>
#include <vector>
// Opaque Xlib / Cairo bindings for Linux x86-64.
using Ptr=void*;
using Window=unsigned long;
struct Event {
 int type;Window serial;int sent;Ptr display;Window win,root,child,time;
 int x,y,rx,ry;U state,button;long padding[20];
};
extern "C" {
 Ptr XOpenDisplay(ID);
 int XCloseDisplay(Ptr);
 int XDefaultScreen(Ptr);
 Ptr XDefaultVisual(Ptr,int);
 Window XCreateSimpleWindow(Ptr,Window,int,int,U,U,U,Window,Window);
 int XSelectInput(Ptr,Window,long);
 int XMapWindow(Ptr,Window);
 int XDestroyWindow(Ptr,Window);
 int XPending(Ptr);
 int XNextEvent(Ptr,Event*);
 int XFlush(Ptr);
 Ptr cairo_xlib_surface_create(Ptr,Window,Ptr,int,int);
 Ptr cairo_image_surface_create(int,int,int);
 int cairo_surface_write_to_png(Ptr,ID);
 Ptr cairo_create(Ptr);
 void cairo_destroy(Ptr);
 void cairo_surface_destroy(Ptr);
 void cairo_surface_flush(Ptr);
 void cairo_set_source_rgba(Ptr,double,double,double,double);
 void cairo_set_source_surface(Ptr,Ptr,double,double);
 void cairo_paint(Ptr);
 void cairo_select_font_face(Ptr,ID,int,int);
 void cairo_set_font_size(Ptr,double);
 void cairo_text_extents(Ptr,ID,double*);
 void cairo_show_text(Ptr,ID);
 void cairo_new_path(Ptr);
 void cairo_move_to(Ptr,double,double);
 void cairo_line_to(Ptr,double,double);
 void cairo_arc(Ptr,double,double,double,double,double);
 void cairo_rectangle(Ptr,double,double,double,double);
 void cairo_set_line_width(Ptr,double);
 void cairo_stroke(Ptr);
 void cairo_fill(Ptr);
 void cairo_save(Ptr);
 void cairo_clip(Ptr);
 void cairo_restore(Ptr);
}
struct Rect {int l,t,r,b;};
struct Timer:Object {virtual void timer()=0;};
struct Loop:Object {
 virtual int add(Object*,int)=0;
 virtual int remove(Object*)=0;
 virtual int start(Timer*,Mask)=0;
 virtual int stop(Timer*)=0;
};
struct View:Object {
 virtual int platform(ID)=0;
 virtual int attach(Ptr,ID)=0;
 virtual int detach()=0;
 virtual int wheel(float)=0;
 virtual int down(char16_t,short,short)=0;
 virtual int up(char16_t,short,short)=0;
 virtual int size(Rect*)=0;
 virtual int resize(Rect*)=0;
 virtual int focus(unsigned char)=0;
 virtual int frame(Object*)=0;
 virtual int resizable()=0;
 virtual int constrain(Rect*)=0;
};
struct Canvas {
 Ptr buffer=nullptr,cr=nullptr;
 void startFrame(){cr=cairo_create(buffer);}
 void endFrame(){cairo_destroy(cr);cr=nullptr;}
 void clipGraph(){cairo_save(cr);cairo_rectangle(cr,52,77,912,288);cairo_clip(cr);}
 void unclip(){cairo_restore(cr);}
 void pathStart(double x,double y){cairo_move_to(cr,x,y);}
 void pathLine(double x,double y){cairo_line_to(cr,x,y);}
 void arcPath(double x,double y,double r,double a,double b){cairo_arc(cr,x,y,r,a,b);}
 void fillPath(){cairo_fill(cr);}
 void strokePath(double w){cairo_set_line_width(cr,w);cairo_stroke(cr);}
 void color(U c,double a=1){cairo_set_source_rgba(cr,(c>>16)/255.,((c>>8)&255)/255.,(c&255)/255.,a);}
 void box(double x,double y,double w,double h,U c,double a=1){
  color(c,a);cairo_rectangle(cr,x,y,w,h);cairo_fill(cr);
 }
 void line(double x,double y,double u,double v,U c,double thickness=1){
  color(c);cairo_set_line_width(cr,thickness);cairo_move_to(cr,x,y);cairo_line_to(cr,u,v);cairo_stroke(cr);
 }
 void label(double x,double y,ID t,U c=0xe6edf4,double font=12,bool center=true,bool bold=false){
  cairo_select_font_face(cr,"DejaVu Sans",0,bold);cairo_set_font_size(cr,font);
  double ext[6];cairo_text_extents(cr,t,ext);
  color(c);cairo_move_to(cr,x-(center?ext[4]/2:0),y);cairo_show_text(cr,t);cairo_new_path(cr);
 }
};
#include "../panel.hpp"
struct Editor final:View,Timer,Panel {
 atomic<U> refs{1};
 Loop *loop=nullptr;
 Ptr display=nullptr,surface=nullptr;
 Window win=0;
 Editor(Plugin &plugin):Panel(plugin){p.retain();buffer=cairo_image_surface_create(0,W,H);}
 ~Editor(){detach();frame(nullptr);cairo_surface_destroy(buffer);p.drop();}
 int query(ID id,Ptr *o)override{
  *o=nullptr;
  if(unknown==id||Guid(0x5bc32507,0xd06049ea,0xa6151b52,0x2b755b29)==id)*o=static_cast<View*>(this);
  if(Guid(0x10bdd94f,0x41424774,0x821fad8f,0xeca72ca9)==id)*o=static_cast<Timer*>(this);
  if(!*o)return -1;
  retain();return 0;
 }
 U retain()override{return ++refs;}
 U drop()override{U n=--refs;if(!n)delete this;return n;}
 int platform(ID s)override{return !s||strcmp(s,"X11EmbedWindowID")!=0;}
 int attach(Ptr parent,ID s)override{
  if(display||!parent||platform(s)||!loop)return 1;
  display=XOpenDisplay(nullptr);if(!display)return 1;
  win=XCreateSimpleWindow(display,Window(parent),0,0,W,H,0,0,back);
  XSelectInput(display,win,4|8|256|32768);
  surface=cairo_xlib_surface_create(display,win,XDefaultVisual(display,XDefaultScreen(display)),W,H);
  XMapWindow(display,win);XFlush(display);
  if(loop->start(this,33)){closeWindow();return 1;}
  return 0;
 }
 void closeWindow(){
  cairo_surface_destroy(surface);XDestroyWindow(display,win);XCloseDisplay(display);
  display=nullptr;surface=nullptr;
 }
 int detach()override{
  if(display){finish();loop->stop(this);closeWindow();}
  return 0;
 }
 int wheel(float)override{return 1;}
 int down(char16_t,short,short)override{return 1;}
 int up(char16_t,short,short)override{return 1;}
 int size(Rect *r)override{*r={0,0,W,H};return 0;}
 int resize(Rect *r)override{return r->r-r->l!=W||r->b-r->t!=H;}
 int focus(unsigned char)override{return 0;}
 int frame(Object *f)override{
  if(display)detach();
  if(loop)loop->drop();
  loop=nullptr;
  Ptr obj=nullptr;
  if(f&&!f->query(Guid(0x18c35366,0x97764f1a,0x9c5b8385,0x7a871389).data,&obj))loop=static_cast<Loop*>(obj);
  return 0;
 }
 int resizable()override{return 1;}
 int constrain(Rect *r)override{return size(r);}
 void timer()override{
  if(!display)return;
  while(XPending(display)){
   Event e{};XNextEvent(display,&e);
   if(e.type==4)press(e.x,e.y,e.button);
   if(e.type==5&&e.button==1)finish();
   if(e.type==6)move(e.x,e.y);
  }
  draw();
  Ptr dest=cairo_create(surface);
  cairo_set_source_surface(dest,buffer,0,0);cairo_paint(dest);cairo_destroy(dest);
  cairo_surface_flush(surface);XFlush(display);
 }
};
Object *Plugin::view(ID id){return id&&!strcmp(id,"editor")?static_cast<View*>(new Editor(*this)):nullptr;}
