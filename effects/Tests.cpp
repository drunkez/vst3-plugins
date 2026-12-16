#include "DSP.hpp"
#include <iostream>
#include <cstdlib>
using namespace aq;
void check(bool valid,const char* message) {
    if(!valid) { std::cerr<<message<<'\n'; std::exit(1); }
}
int main() {
    for(auto m:{Fet,Bus}) {
        auto v=defaults(m);
        v[m==Fet?6:0]=-18;
        for(float knee:{0.f,3.f,18.f}) {
            if(m==Bus) v[6]=knee;
            Curve c(m,v,knee);
            check(c.reduction(-18-knee/2)==0,"lower knee");
            check(std::abs(c.reduction(-18)-knee*.75f/8)<.0001f,"knee centre");
            check(std::abs(c.reduction(-6)-9)<.0001f,"4:1 slope");
            Engine e(m); e.prepare(48000);
            if(m==Bus) v[5]=0;
            e.set(v,120,knee);
            for(int i=0;i<48000;++i) e.tick({gain(-18),gain(-18)});
            check(std::abs(e.reduction-c.reduction(-18))<.002f,"meter and curve agree");
        }
    }
    auto f=defaults(Fet); f[4]=4;
    Curve all(Fet,f);
    check(all.threshold==-24 && all.knee==12 && all.ratio==16,"all mode");
    f[9]=0;
    check(Curve(Fet,f).reduction(0)==0,"off");
    for(int sr:{44100,48000,96000}) {
        Engine e(Echo); e.prepare(sr);
        auto p=defaults(Echo);
        p[1]=3;p[2]=60;p[8]=0;p[10]=100;
        e.set(p,120);
        float first=0,second=0;
        for(int i=0;i<sr;++i) {
            float x=i?0:1;
            auto y=e.tick({x,x});
            if(i<sr/4-1) check(peak(y)<.00001f,"premature echo");
            if(i>=sr/4 && i<sr/4+10) first=max(first,y[0]);
            if(i>=sr/2 && i<sr/2+10) second=max(second,y[1]);
        }
        check(first>.1f&&second>.02f&&second<first,"tempo or ping pong error");
        for(auto m:{Fet,Bus}) {
            Engine c(m); c.prepare(sr);
            auto settings=defaults(m);
            if(m==Bus) settings[5]=0;
            c.set(settings);
            Pair y{};
            for(int i=0;i<sr;++i)y=c.tick({1,.1f});
            check(c.reduction>8 && y[0]<.5f && y[1]<.05f,"linked compression");
            for(int i=0;i<sr*4;++i)c.tick({0,0});
            check(c.reduction<1,"release");
            if(m==Bus) {
                settings[8]=.1f;settings[9]=1;c.prepare(sr);c.set(settings);
                for(int i=0;i<sr;++i)y=c.tick({.1f,.1f});
                check(peak(y)==0,"bus fade");
            }
        }
        Engine reverb(Space);reverb.prepare(sr);
        auto s=defaults(Space);s[10]=100;reverb.set(s);
        double energy=0,late=0,stereo=0;
        for(int i=0;i<sr*4;++i) {
            auto y=reverb.tick({i?0.f:1.f,0});
            if(i<sr/100)check(peak(y)==0,"pre-delay");
            if(i>sr/10&&i<sr)energy+=peak(y)*peak(y);
            if(i>3*sr)late+=peak(y)*peak(y);
            stereo+=std::abs(y[0]-y[1]);
        }
        check(energy>.00001 && stereo>.1 && late<energy*.001,"reverb tail");
        for(auto m:{Echo,Fet,Bus,Space}) {
            Engine fx(m);fx.prepare(sr);
            for(int i=0;i<sr;++i) {
                if(i%512==0) {
                    Settings v;
                    for(int j=0;j<12;++j) v[j]=(i/512)%2?controls[m][j].high:controls[m][j].low;
                    fx.set(v);
                }
                auto y=fx.tick({std::sin(.07f*i),std::cos(.01f*i)});
                check(std::isfinite(y[0])&&std::isfinite(y[1])&&peak(y)<100,"parameter extremes");
            }
        }
        std::cout<<sr<<" Hz passed\n";
    }
}
