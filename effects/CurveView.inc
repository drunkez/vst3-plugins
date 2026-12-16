// Editor member functions. Axes cover the detector and gain cell in dBFS.
static constexpr float left=80, top=106, width=500, height=174;
static float axis(float db) { return clamp((db+72)/96,0.f,1.f); }
static float px(float db) { return left+width*axis(db); }
static float py(float db) { return top+height*(1-axis(db)); }
j::RangedAudioParameter* dragging=nullptr;
float dragStart=0;
bool editingKnee=false;

void finishDrag() {
    if(dragging) dragging->endChangeGesture();
    dragging=nullptr;
}
void mouseUp(const j::MouseEvent&) override { finishDrag(); }
void mouseDown(const j::MouseEvent& e) override {
    if(!compressor) return;
    bool graph=j::Rectangle<int>(74,99,514,189).contains(e.getPosition());
    bool kneeRow=j::Rectangle<int>(603,150,198,38).contains(e.getPosition());
    if(!graph&&!kneeRow) return;
    finishDrag();
    editingKnee=kneeRow||e.mods.isShiftDown();
    dragging=proc.state.getParameter(editingKnee?(model==Fet?j::String("knee"):key(6)):key(model==Fet?6:0));
    dragStart=dragging->convertFrom0to1(dragging->getValue());
    dragging->beginChangeGesture();
    if(!editingKnee) mouseDrag(e);
}
void mouseDrag(const j::MouseEvent& e) override {
    if(!dragging) return;
    auto s=proc.settings();
    float offset=model==Fet&&s[4]==4?6.f:0.f;
    float value=editingKnee?dragStart+.1f*(e.getDistanceFromDragStartX()-e.getDistanceFromDragStartY())
                           :(e.x-left)*96/width-72+offset;
    auto& range=dragging->getNormalisableRange();
    dragging->setValueNotifyingHost(dragging->convertTo0to1(clamp(value,range.start,range.end)));
    repaint();
}
void drawCurve(j::Graphics& g) {
    auto s=proc.settings();
    Curve curve(model,s,proc.knee?proc.knee->load():3.f);
    bool active=curve.enabled && proc.getBypassParameter()->getValue()<.5f;
    const j::Colour muted(0xffa4b7c8),white(0xffedf5fc);
    auto label=[&](j::String t,int x,int y,int w,j::Colour col,int align=j::Justification::centred){
        g.setColour(col); g.setFont(12.f);
        g.drawText(t,x,y,w,18,j::Justification(align));
    };
    g.setColour(j::Colour(0xff19232d));
    g.fillRoundedRectangle(20,88,788,230,8);
    g.setColour(j::Colour(0xff0e151d));
    g.fillRect(left,top,width,height);
    for(int n=-72;n<=24;n+=12) {
        g.setColour(j::Colour(n==0?0xff455668:0xff273542));
        g.drawLine(px(n),top,px(n),top+height);
        g.drawLine(left,py(n),left+width,py(n));
        label(j::String(n),int(px(n))-18,282,36,muted);
        label(j::String(n),42,int(py(n))-9,32,muted,j::Justification::centredRight);
    }
    label("DETECTOR INPUT  /  dBFS",80,298,500,muted);
    g.saveState();
    g.addTransform(j::AffineTransform::rotation(-pi/2,36,193));
    label("OUTPUT  /  dBFS",-48,184,168,muted);
    g.restoreState();
    float t=curve.threshold,k=curve.knee*.5f;
    g.setColour(accent.withAlpha(.14f));
    g.fillRect(px(t-k),top,px(t+k)-px(t-k),height);
    g.setColour(muted.withAlpha(.6f));
    const float dash[]={4,4};
    g.drawDashedLine(j::Line<float>(left,top+height,left+width,top),dash,2);
    g.setColour(accent.withAlpha(.75f));
    g.drawLine(px(t),top,px(t),top+height);
    j::Path path;
    auto output=[&](float v){return py(v-(active?curve.reduction(v):0.f));};
    path.startNewSubPath(left,output(-72));
    for(int i=1;i<=500;++i) {
        float v=i*96.f/width-72;
        path.lineTo(left+i,output(v));
    }
    g.setColour(active?accent:muted); g.strokePath(path,j::PathStrokeType(2.6f));
    g.fillEllipse(px(t)-5,output(t)-5,10,10);
    float input=dB(proc.detector.load()), gr=proc.gr.load();
    if(active && input>-72) {
        float x=px(input), y=py(input-gr);
        g.setColour(white.withAlpha(.22f));g.fillEllipse(x-9,y-9,18,18);
        g.setColour(white);g.fillEllipse(x-4,y-4,8,8);
    }
    auto row=[&](int y,j::String name,j::String value,j::Colour c) {
        label(name,616,y,90,muted,j::Justification::centredLeft);
        label(value,696,y,91,c,j::Justification::centredRight);
    };
    row(112,"THRESHOLD",j::String(t,1)+" dB",accent);
    g.setColour(accent.withAlpha(.10f));g.fillRoundedRectangle(605,151,192,34,5);
    row(159,"KNEE",j::String(curve.knee,1)+" dB",accent);
    row(201,"RATIO",active?j::String(int(curve.ratio))+":1":j::String("OFF"),white);
    row(232,"LIVE GR",j::String(active?gr:0.f,1)+" dB",white);
    label("Drag graph for threshold",603,268,196,muted);
    label("Shift + drag for knee",603,287,196,muted);
}
