#include <juce_audio_processors/juce_audio_processors.h>
#include "DSP.hpp"

namespace aq {
namespace j=juce;
constexpr auto model=Model(AQ_EFFECT);
constexpr bool compressor=model==Fet||model==Bus;
constexpr auto& specs=controls[model];
constexpr unsigned accents[]={0xff50e6cf,0xffffac65,0xff86baff,0xffca9aff};
const j::Colour accent(accents[model]);
using State=j::AudioProcessorValueTreeState;
static j::String key(int n) { return "p"+j::String(n); }

static State::ParameterLayout layout() {
    State::ParameterLayout l;
    for(int i=0;i<12;++i) {
        auto& s=specs[i];
        j::ParameterID id(key(i),1);
        if(s.choices)
            l.add(std::make_unique<j::AudioParameterChoice>(id,s.name,
                  j::StringArray::fromTokens(s.choices,"|",""),int(s.initial)));
        else
            l.add(std::make_unique<j::AudioParameterFloat>(id,s.name,
                  j::NormalisableRange<float>(s.low,s.high,0,s.skew),s.initial,
                  j::AudioParameterFloatAttributes().withLabel(s.unit)));
    }
    l.add(std::make_unique<j::AudioParameterBool>(j::ParameterID{"bypass",1},"Bypass",false));
    if(model==Fet)
        l.add(std::make_unique<j::AudioParameterFloat>(j::ParameterID{"knee",1},"Knee",
              j::NormalisableRange<float>(0,18),3.f,j::AudioParameterFloatAttributes().withLabel("dB")));
    return l;
}

class Processor final:public j::AudioProcessor {
    using Set=j::AudioChannelSet;
    Engine engine{model};
    std::array<std::atomic<float>*,12> raw{};
    float meterFall=0;
public:
    State state{*this,nullptr,j::Identifier("AQState"+j::String(AQ_EFFECT)),layout()};
    std::atomic<float> outPeak{0},gr{0},bpm{120};
    std::atomic<float> detector{0};
    std::atomic<float>* knee=nullptr;
    Settings settings() const {
        Settings s;
        for(int i=0;i<12;++i) s[i]=raw[i]->load();
        return s;
    }
    Processor():AudioProcessor(BusesProperties().withInput("Input",Set::stereo(),true)
                                                .withOutput("Output",Set::stereo(),true)) {
        if(model==Fet) knee=state.getRawParameterValue("knee");
        for(int i=0;i<12;++i) raw[i]=state.getRawParameterValue(key(i));
    }
    bool isBusesLayoutSupported(const BusesLayout& l) const override {
        auto m=l.getMainInputChannelSet();
        return m==l.getMainOutputChannelSet()&&(m==Set::mono()||m==Set::stereo());
    }
    void prepareToPlay(double rate,int) override {
        engine.prepare(float(rate));
        meterFall=float(-1/(.4*rate));
        outPeak=0; gr=0; detector=0;
    }
    void releaseResources() override {}
    void reset() override {
        for(auto& line:engine.lines) std::fill(line.data.begin(),line.data.end(),0.f);
        engine.hp={}; engine.lp={}; engine.damp={}; engine.held={}; engine.slow={};
        engine.envelope={}; engine.duck=0; engine.fresh=true;
    }
    j::AudioProcessorParameter* getBypassParameter()const override { return state.getParameter("bypass"); }
    void processBlock(j::AudioBuffer<float>& b,j::MidiBuffer&) override {
        j::ScopedNoDenormals guard;
        if(!b.getNumChannels()||getBypassParameter()->getValue()>.5f) return;
        auto s=settings();
        float tempo=120;
        if(model==Echo) {
            if(auto* ph=getPlayHead()) if(auto pos=ph->getPosition())
                if(auto t=pos->getBpm()) if(*t>0) tempo=float(*t);
            bpm=tempo;
        }
        engine.set(s,tempo,knee?knee->load():3.f);
        auto* l=b.getWritePointer(0);
        auto* r=b.getNumChannels()>1?b.getWritePointer(1):nullptr;
        float level=0, reduction=0, keyPeak=0;
        for(int n=0;n<b.getNumSamples();++n) {
            auto y=engine.tick({l[n],r?r[n]:l[n]});
            l[n]=y[0];
            if(r) r[n]=y[1];
            else if(model==Echo && s[3]==1) l[n]=.5f*(y[0]+y[1]);
            else if(model==Space) l[n]=.5f*(y[0]+y[1]);
            if(compressor) keyPeak=max(keyPeak,engine.detectorPeak);
            level=max(level,peak(y));
            reduction=max(reduction,engine.reduction);
        }
        float fall=std::exp(meterFall*b.getNumSamples());
        outPeak=max(level,outPeak.load()*fall);
        detector=max(keyPeak,detector.load()*fall*fall);
        gr=max(reduction,gr.load()*fall);
    }
    void getStateInformation(j::MemoryBlock& b) override {
        if(auto xml=state.copyState().createXml()) copyXmlToBinary(*xml,b);
    }
    void setStateInformation(const void* data,int n) override {
        if(auto xml=getXmlFromBinary(data,n))
            if(xml->hasTagName(state.state.getType().toString()))
                state.replaceState(j::ValueTree::fromXml(*xml));
    }
    bool hasEditor() const override {return true;}
    j::AudioProcessorEditor* createEditor() override;
    const j::String getName() const override {return JucePlugin_Name;}
    double getTailLengthSeconds() const override {return model==Echo?120:model==Space?40:0;}
    bool acceptsMidi() const override {return false;}
    bool producesMidi() const override {return false;}
    int getNumPrograms() override {return 1;}
    int getCurrentProgram() override {return 0;}
    void setCurrentProgram(int) override {}
    const j::String getProgramName(int) override {return {};}
    void changeProgramName(int,const j::String&) override {}
};

struct DialStyle:j::LookAndFeel_V4 {
    DialStyle() {
        setColour(j::ComboBox::backgroundColourId,j::Colour(0xff303c48));
        setColour(j::ComboBox::outlineColourId,j::Colour(0xff475563));
        setColour(j::TextButton::buttonOnColourId,accent.darker(.65f));
        setColour(j::TextButton::buttonColourId,j::Colour(0xff303c48));
    }
    void drawRotarySlider(j::Graphics& g,int x,int y,int w,int h,float v,float a,float b,j::Slider&) override {
        float r=.5f*min(w,h)-5, cx=x+w*.5f, cy=y+h*.5f, t=a+(b-a)*v;
        auto arc=[&](float end,j::Colour colour){
            j::Path path; path.addCentredArc(cx,cy,r,r,0,a,end,true);
            g.setColour(colour); g.strokePath(path,j::PathStrokeType(4));
        };
        arc(b,j::Colour(0xff425261)); arc(t,accent);
        g.setGradientFill(j::ColourGradient(j::Colour(0xff414e5a),cx,cy-r,
                                             j::Colour(0xff13191f),cx,cy+r,false));
        g.fillEllipse(cx-r+5,cy-r+5,2*r-10,2*r-10);
        g.setColour(j::Colours::white);
        g.drawLine(cx+std::sin(t)*r*.34f,cy-std::cos(t)*r*.34f,
                   cx+std::sin(t)*(r-8),cy-std::cos(t)*(r-8),3);
    }
};
class Editor final:public j::AudioProcessorEditor,private j::Timer {
    Processor& proc;
    DialStyle style;
    std::array<j::Slider,12> knobs;
    std::array<j::ComboBox,12> menus;
    j::TextButton bypass{"BYPASS"},tap{"TAP"};
    std::array<std::unique_ptr<State::SliderAttachment>,12> sliders;
    std::array<std::unique_ptr<State::ComboBoxAttachment>,12> choices;
    std::unique_ptr<State::ButtonAttachment> bypassLink;
    double lastTap=0;
    void timerCallback() override { repaint(0,0,getWidth(),compressor?326:96); }
    #include "CurveView.inc"
    void set(int i,float v) {
        auto* param=proc.state.getParameter(key(i));
        param->beginChangeGesture();
        param->setValueNotifyingHost(param->convertTo0to1(v));
        param->endChangeGesture();
    }
public:
    explicit Editor(Processor& p):AudioProcessorEditor(p),proc(p) {
        setLookAndFeel(&style);
        setSize(828,compressor?652:422);
        bypass.setClickingTogglesState(true);
        addAndMakeVisible(bypass); bypass.setBounds(718,28,88,34);
        bypassLink=std::make_unique<State::ButtonAttachment>(p.state,"bypass",bypass);
        if(model==Echo) {
            addAndMakeVisible(tap); tap.setBounds(634,28,72,34);
            tap.onClick=[this]{
                double now=j::Time::getMillisecondCounterHiRes(),dt=now-lastTap;
                if(lastTap>0&&dt>=40&&dt<=4000) {set(1,0);set(0,float(dt));}
                lastTap=now;
            };
        }
        for(int i=0;i<12;++i) {
            int x=18+132*(i%6),y=(compressor?330:100)+155*(i/6);
            const auto& s=specs[i];
            if(s.choices) {
                auto& box=menus[i]; box.setName(s.name);
                box.addItemList(j::StringArray::fromTokens(s.choices,"|",""),1);
                addAndMakeVisible(box); box.setBounds(x+8,y+62,116,34);
                choices[i]=std::make_unique<State::ComboBoxAttachment>(p.state,key(i),box);
            } else {
                auto& k=knobs[i]; k.setName(s.name);
                k.setSliderStyle(j::Slider::RotaryHorizontalVerticalDrag);
                k.setTextBoxStyle(j::Slider::TextBoxBelow,false,108,23);
                k.setColour(j::Slider::textBoxOutlineColourId,j::Colours::transparentBlack);
                k.setTextValueSuffix(j::String(" ")+s.unit);
                addAndMakeVisible(k); k.setBounds(x+5,y+26,122,114);
                sliders[i]=std::make_unique<State::SliderAttachment>(p.state,key(i),k);
                k.setNumDecimalPlacesToDisplay(s.high>200?0:2);
                k.setDoubleClickReturnValue(true,s.initial);
            }
        }
        startTimerHz(30);
    }
    ~Editor() override {stopTimer();finishDrag();setLookAndFeel(nullptr);}
    void paint(j::Graphics& g) override {
        g.fillAll(j::Colour(0xff11181f));
        if(compressor) drawCurve(g);
        auto text=[&](j::String s,int x,int y,int w,float size,j::Colour col,int align){
            g.setColour(col);g.setFont(j::Font(j::FontOptions(size,j::Font::bold)));
            g.drawText(s,x,y,w,24,j::Justification(align));
        };
        const char* subtitles[]={"STEREO MODULATED DELAY","FET COMPRESSOR / LIMITER",
                                 "STEREO BUS COMPRESSOR","HYBRID STEREO REVERB"};
        text(JucePlugin_Name,24,17,260,25,accent,j::Justification::centredLeft);
        text(subtitles[model],25,46,260,12,j::Colour(0xffadbbc8),j::Justification::centredLeft);
        auto meter=[&](int y,j::String name,float level,float amount,j::Colour c) {
            text(name,282,y,54,12,c,j::Justification::centredLeft);
            for(int i=0;i<35;++i) {
                g.setColour(i<amount*35?c:j::Colour(0xff34414d));
                g.fillRect(334+i*6,y+7,4,10);
            }
            text(j::String(level,1)+" dB",546,y,76,12,c,j::Justification::centredRight);
        };
        float db=max(-60.f,dB(proc.outPeak.load()));
        meter(18,"OUT",db,1+db/60,db>0?j::Colours::salmon:accent);
        if(model==Echo)
            text("HOST   "+j::String(proc.bpm.load(),1)+" BPM",282,45,300,13,accent,j::Justification::centredLeft);
        else meter(45,model==Space?"DUCK":"GR",-proc.gr.load(),proc.gr.load()/24,j::Colour(0xffffb774));
        for(int i=0;i<12;++i) {
            int x=18+132*(i%6), y=(compressor?330:100)+155*(i/6);
            g.setColour(j::Colour(0xff202a34));g.fillRoundedRectangle(float(x+2),float(y),128,148,7);
            text(j::String(specs[i].name).toUpperCase(),x,y+6,132,13,j::Colour(0xffdce6ee),j::Justification::centred);
        }
    }
};
j::AudioProcessorEditor* Processor::createEditor(){return new Editor(*this);}
}
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter(){return new aq::Processor();}
