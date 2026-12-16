#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace aq {
using std::clamp;
using std::max;
using std::min;
using Pair = std::array<float,2>;
using Settings = std::array<float,12>;
enum Model { Echo, Fet, Bus, Space };
constexpr float pi = 3.14159265f;
inline float gain(float db) { return std::exp(db * .11512925465f); }
inline float dB(float v) { return 20 * std::log10(max(v, 1.e-7f)); }
inline float pole(float hz, float sr) { return -std::expm1(-2*pi*hz/sr); }
inline float peak(Pair x) { return max(std::abs(x[0]),std::abs(x[1])); }
inline float follow(float& s,float x,float k) { return s += (x-s)*k; }

struct Control {
    const char *name, *unit;
    float low, high, initial;
    const char *choices = nullptr;
    float skew = 1;
};
constexpr Control controls[4][12] = {
    {
        {"Time","ms",1,4000,375,nullptr,.4f},{"Clock","",0,8,0,"Free|1/16|1/8 T|1/8|1/8 D|1/4 T|1/4|1/4 D|1/2"},
        {"Feedback","%",0,105,38},{"Routing","",0,2,1,"Stereo|Ping Pong|Reverse R"},
        {"Mod Rate","Hz",.05f,10,.4f,nullptr,.4f},{"Depth","ms",0,20,0},
        {"High Pass","Hz",20,3000,80,nullptr,.4f},{"Low Pass","Hz",500,20000,8500,nullptr,.5f},
        {"Color","",0,3,1,"Clean|Tape|Tube|Lo-Fi"},{"Drive","dB",0,18,0},
        {"Mix","%",0,100,30},{"Output","dB",-36,12,0}
    },{
        {"Input","dB",-24,36,0},{"Output","dB",-36,24,0},{"Attack","",1,7,3},{"Release","",1,7,5},
        {"Ratio","",0,4,0,"4:1|8:1|12:1|20:1|All"},{"Circuit","",0,1,0,"Black|Blue"},
        {"Threshold","dB",-48,0,-18},{"Key HP","Hz",0,500,0},{"Drive","dB",0,18,0},
        {"Comp","",0,1,1,"Off|On"},{"Link","%",0,100,100},{"Mix","%",0,100,100}
    },{
        {"Threshold","dB",-48,6,-14},{"Ratio","",0,2,1,"2:1|4:1|10:1"},
        {"Attack","",0,5,4,"0.1 ms|0.3 ms|1 ms|3 ms|10 ms|30 ms"},
        {"Release","",0,4,4,"100 ms|300 ms|600 ms|1.2 s|Auto"},{"Makeup","dB",-12,24,0},
        {"Key HP","Hz",0,500,60},{"Knee","dB",0,18,6},{"Link","%",0,100,100},
        {"Fade Time","s",.1f,60,5,nullptr,.5f},{"Fade","",0,1,0,"In|Out"},
        {"Mix","%",0,100,100},{"Output","dB",-36,12,0}
    },{
        {"Decay","s",.15f,30,2.4f,nullptr,.4f},{"Pre-delay","ms",0,500,20,nullptr,.5f},
        {"Size","%",20,180,100},{"Diffusion","%",0,100,80},{"Early / Tail","%",0,100,70},
        {"Mod Depth","ms",0,2,.25f},{"High Pass","Hz",20,2000,90,nullptr,.4f},
        {"Damping","Hz",500,20000,7500,nullptr,.5f},{"Width","%",0,150,100},
        {"Duck","dB",0,36,0},{"Mix","%",0,100,25},{"Output","dB",-36,12,0}
    }
};
inline Settings defaults(Model model) {
    Settings v{};
    for(int i=0;i<12;++i) v[i]=controls[model][i].initial;
    return v;
}

struct Line {
    std::vector<float> data;
    int pos=0;
    void init(int size) { data.assign(size,0); pos=0; }
    void push(float x) { data[pos]=x; if(++pos==int(data.size())) pos=0; }
    float tap(float delay) const {
        int n=int(data.size());
        delay=clamp(delay,1.f,float(n-2));
        int whole=int(delay), i=pos-whole;
        if(i<0) i+=n;
        return data[i]+(delay-whole)*(data[i?i-1:n-1]-data[i]);
    }
};

// Detector level to steady-state gain reduction, in dB.
struct Curve {
    float threshold, knee, ratio;
    bool enabled;
    Curve(Model m,const Settings& v,float fetKnee=3.f) {
        const bool fet=m==Fet, all=fet&&v[4]==4;
        constexpr float ratios[]={4,8,12,20,16}, busRatios[]={2,4,10};
        ratio=fet?ratios[int(v[4])]:busRatios[int(v[1])];
        threshold=fet?v[6]-(all?6:0):v[0];
        knee=fet?fetKnee+(all?9:0):v[6];
        enabled=!fet||v[9]!=0;
    }
    float reduction(float input) const {
        if(!enabled) return 0;
        float over=input-threshold;
        float gr=max(0.f,over);
        if(knee>0 && std::abs(over)<knee*.5f)
            gr=(over+knee*.5f)*(over+knee*.5f)/(2*knee);
        return gr*(1-1/ratio);
    }
};
struct Engine {
    float fetKnee=3, targetKnee=3, detectorPeak=0;
    Model model;
    float sr=44100, phase=0, reduction=0, fade=1, duck=0;
    Pair hp{},lp{},envelope{},slow{},held{};
    std::array<Line,10> lines;
    std::array<float,8> damp{},feedback{};
    Settings p{},target{};
    float tempo=120, smooth=0, attack=0, release=0, high=0, low=0;
    int counter=0;
    bool fresh=true;
    explicit Engine(Model m) : model(m) {}
    void prepare(float rate) {
        *this=Engine(model);
        sr=rate;
        smooth=-std::expm1(-1/(.016f*sr));
        if(model==Echo||model==Space)
            for(int i=0;i<2;++i) lines[i].init(int(sr*(model==Echo?4.03f:.7f))+8);
        if(model==Space) for(int i=2;i<10;++i) lines[i].init(int(sr*.15f)+8);
    }
    void set(Settings values,float bpm=120,float knee=3) {
        targetKnee=knee;
        if(fresh) fetKnee=knee;
        target=values;
        tempo=clamp(bpm,10.f,500.f);
        if(model==Echo && values[1]>0) {
            constexpr float beats[]={0,.25f,1.f/3,.5f,.75f,2.f/3,1,1.5f,2};
            target[0]=min(4000.f,60000*beats[int(values[1])]/tempo);
        }
        if(fresh) { p=target; fresh=false; }
        for(int i=0;i<12;++i) if(controls[model][i].choices) p[i]=target[i];
        update();
    }
    static constexpr float lengths[]={.0297f,.0331f,.0373f,.0411f,.0437f,.0533f,.0599f,.0677f};
    void update() {
        auto time=[&](float seconds){return -std::expm1(-1/(sr*seconds));};
        if(model==Echo||model==Space) {
            high=pole(p[6],sr); low=pole(p[7],sr);
            if(model==Space) for(int i=0;i<8;++i)
                feedback[i]=gain(-60*lengths[i]*p[2]*.01f/p[0]);
        } else {
            high=pole(model==Fet?p[7]:p[5],sr);
            if(model==Fet) {
                attack=time(.0008f*std::pow(.025f,(p[2]-1)/6));
                release=time(1.1f*std::pow(.05f/1.1f,(p[3]-1)/6));
            } else {
                constexpr float a[]={.0001f,.0003f,.001f,.003f,.01f,.03f};
                constexpr float r[]={.1f,.3f,.6f,1.2f,.075f};
                attack=time(a[int(p[2])]); release=time(r[int(p[3])]);
            }
        }
    }
    Pair echo(Pair x) {
        Pair y{};
        phase+=p[4]/sr;
        if(phase>=1) phase-=1;
        float mod=p[5]*std::sin(2*pi*phase);
        for(int c=0;c<2;++c) {
            float v=lines[c].tap(max(1.f,p[0]+(c?-mod:mod))*sr*.001f);
            v-=follow(hp[c],v,high);
            v=follow(lp[c],v,low)*gain(p[9]);
            if(p[8]==3) {
                if(counter%4==0) held[c]=std::round(v*256)/256;
                v=held[c];
            }
            float drive=p[8]==1?1.4f:p[8]==2?2.5f:1;
            y[c]=p[8]==0?clamp(v,-2.f,2.f):std::tanh(drive*v)/drive;
        }
        for(int c=0;c<2;++c) {
            bool ping=p[3]==1;
            float input=ping?(c?0.f:.5f*(x[0]+x[1])):x[c];
            lines[c].push(input+p[2]*.01f*y[ping?1-c:c]);
        }
        if(p[3]==2) y[1]=-y[1];
        return y;
    }
    Pair compress(Pair x) {
        const bool fet=model==Fet, all=fet&&p[4]==4;
        if(fet) follow(fetKnee,targetKnee,smooth);
        Curve curve(model,p,fetKnee);
        float link=p[fet?10:7]*.01f;
        Pair detector{};
        for(int c=0;c<2;++c) {
            if(fet) x[c]*=gain(p[0]);
            detector[c]=std::abs(x[c]-(high>0?follow(hp[c],x[c],high):0));
        }
        reduction=0;
        detectorPeak=peak(detector);
        for(int c=0;c<2;++c) {
            float gr=curve.reduction(dB(detector[c]+link*(detectorPeak-detector[c])));
            float level=follow(envelope[c],gr,gr>envelope[c]?attack:release);
            if(!fet && p[3]==4)
                level=max(level,follow(slow[c],.85f*gr,(gr>slow[c]?5.f:1.f)/sr));
            reduction=max(reduction,level);
            x[c]*=gain((fet?p[1]:p[4])-level);
            if(fet) {
                float k=(p[5]?.85f:.38f)*gain(p[8])*(all?1.8f:1);
                float bias=p[5]?.12f:0;
                x[c]=(std::tanh(k*x[c]+bias)-std::tanh(bias))/k;
            }
        }
        return x;
    }
    Pair space(Pair x) {
        Pair early{},send{},y{};
        float pre=p[1]*.001f*sr, size=p[2]*.01f*sr;
        for(int c=0;c<2;++c) {
            auto& line=lines[c];
            float v=x[c]-follow(hp[c],x[c],high);
            send[c]=pre<1?v:line.tap(pre);
            early[c]=.6f*line.tap(pre+size*(c?.009f:.007f))
                     -.4f*line.tap(pre+size*(c?.017f:.021f))
                     +.3f*line.tap(pre+size*(c?.038f:.033f));
            line.push(v);
        }
        // Orthogonal feedback network. Rotate pairs before a Householder reflection.
        std::array<float,8> a{};
        phase+=.33f/sr;
        if(phase>=1) phase-=1;
        float sum=0, angle=p[3]*.00785f, cs=std::cos(angle), sn=std::sin(angle);
        for(int i=0;i<8;i+=2) {
            Pair b{};
            for(int j=i;j<i+2;++j) {
                float delay=lengths[j]*size+p[5]*sr*.001f*std::sin(2*pi*phase+j*2.4f);
                float v=follow(damp[j],lines[j+2].tap(delay),low);
                y[j%2]+=(j&2?-.5f:.5f)*v;
                b[j%2]=v*feedback[j];
            }
            a[i]=cs*b[0]-sn*b[1]; a[i+1]=sn*b[0]+cs*b[1];
            sum+=a[i]+a[i+1];
        }
        for(int i=0;i<8;++i)
            lines[i+2].push(a[i]-.25f*sum+(i&4?-.5f:.5f)*send[i%2]);
        float balance=p[4]*.01f;
        for(int c=0;c<2;++c) y[c]=early[c]*(1-balance)+balance*y[c];
        float mid=.5f*(y[0]+y[1]);
        float activity=min(1.f,4*peak(x));
        reduction=p[9]*follow(duck,activity,(activity>duck?200.f:4.f)/sr);
        for(auto& v:y) v=(mid+(v-mid)*p[8]*.01f)*gain(-reduction);
        return y;
    }
    Pair tick(Pair x) {
        for(int i=0;i<12;++i) follow(p[i],target[i],smooth);
        counter=(counter+1)&31;
        if(!counter) update();
        Pair wet=model==Echo?echo(x):model==Space?space(x):compress(x);
        float mix=p[model==Fet?11:10]*.01f;
        float out=model==Fet?1:gain(p[11]);
        if(model==Bus) out*=fade=clamp(fade+(p[9]?-1.f:1.f)/(sr*p[8]),0.f,1.f);
        for(int c=0;c<2;++c) wet[c]=out*(x[c]+mix*(wet[c]-x[c]));
        return wet;
    }
};
}
