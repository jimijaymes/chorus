#include "PluginEditor.h"
namespace {
const juce::Colour ink(0xff101b26), panel(0xff192b39), paper(0xfff3eedf),
                   teal(0xff60e4cf), amber(0xffffb379), muted(0xffa6bccc);
const char* ids[]={"rate","depth","drive","dmmFeedback","dmmDelay","dmmShortDelay",
                   "flangeManual","flangeFeedback","studioRate","studioDepth","width","mix","level","varispeed"};
const char* titles[]={"RATE","DEPTH","PREAMP","FEEDBACK","DELAY","DELAY",
                     "MANUAL","RESONANCE","RANDOM RATE","DEPTH","WIDTH","MIX","OUTPUT","VARISPEED"};
}

void ChorusEditor::Style::drawRotarySlider(juce::Graphics& g,int x,int y,int w,int h,
                                          float pos,float start,float end,juce::Slider& slider)
{
    const auto c=juce::Rectangle<int>(x,y,w,h).toFloat().getCentre();
    const float r=juce::jmin(w,h)*.43f, angle=start+pos*(end-start);
    const auto accent=slider.findColour(juce::Slider::rotarySliderFillColourId);
    auto arc=[&](float stop,juce::Colour colour){
        juce::Path p;
        p.addCentredArc(c.x,c.y,r,r,0,start,stop,true);
        g.setColour(colour);
        g.strokePath(p,juce::PathStrokeType(3.f,juce::PathStrokeType::curved,juce::PathStrokeType::rounded));
    };
    arc(end,juce::Colour(0xff395262));
    arc(angle,accent);
    g.setColour(ink); g.fillEllipse(c.x-r+6,c.y-r+6,2*r-12,2*r-12);
    g.setColour(paper);
    g.drawLine({c.getPointOnCircumference(r*.38f,angle),c.getPointOnCircumference(r*.75f,angle)},3.f);
}

ChorusEditor::ChorusEditor(ChorusProcessor& p):AudioProcessorEditor(&p),processor(p)
{
    style.setColour(juce::ComboBox::backgroundColourId,ink);
    style.setColour(juce::ComboBox::outlineColourId,juce::Colour(0xff435869));
    style.setColour(juce::ComboBox::textColourId,paper);
    style.setColour(juce::ComboBox::arrowColourId,teal);
    setLookAndFeel(&style);
    addAndMakeVisible(model);
    model.addSectionHeading("STUDIO");
    model.addItem("Varispeed Ensemble",12);
    model.addSectionHeading("CHORUS");
    auto labels=processor.parameters.getParameter("model")->getAllValueStrings();
    for(int i=0;i<labels.size();++i){
        if(i==8) model.addSectionHeading("FLANGER");
        model.addItem(labels[i],i+1);
    }
    model.onChange=[this]{
        int id=model.getSelectedId();
        if(id<=0)return;
        if(id!=12)set("model",id-1);
        set("studio",id==12);
        timerCallback();
    };
    for(size_t i=0;i<options.size();++i){
        addChildComponent(options[i]);
        options[i].onChange=[this,i]{
            int id=options[i].getSelectedId();
            if(id>0)set(optionIds[i],id-1);
            timerCallback();
        };
    }
    for(size_t i=0;i<std::size(ids);++i){
        auto& k=knobs[i];
        names[i]=titles[i];
        addChildComponent(k);
        k.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        k.setTextBoxStyle(juce::Slider::TextBoxBelow,false,88,22);
        k.setColour(juce::Slider::textBoxOutlineColourId,juce::Colours::transparentBlack);
        k.setColour(juce::Slider::textBoxTextColourId,paper);
        k.setColour(juce::Slider::rotarySliderFillColourId,(i==11||i==12)?amber:teal);
        links[i]=std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(p.parameters,ids[i],k);
        const bool percent=i==1||i==2||i==3||i==6||i==10||i==11;
        const juce::String unit=percent?" %":i==12?" dB":i==4||i==5||i==9?" ms":i==8?" Hz":i==13?" %":"";
        k.textFromValueFunction=[unit,percent](double v){
            return juce::String(percent?v*100.:v,percent?1:unit==" Hz"||unit==" ms"?3:2)+unit;
        };
        k.valueFromTextFunction=[percent](const juce::String& t){return t.getDoubleValue()/(percent?100.:1.);};
        k.updateText();
    }
    timerCallback();
    setSize(896,408);
    startTimerHz(24);
}
ChorusEditor::~ChorusEditor(){stopTimer();setLookAndFeel(nullptr);}
int ChorusEditor::value(const juce::String& id) const
{
    return juce::roundToInt(processor.parameters.getRawParameterValue(id)->load());
}
void ChorusEditor::set(const juce::String& id,int v)
{
    auto* p=processor.parameters.getParameter(id);
    if(value(id)==v)return;
    p->beginChangeGesture();
    p->setValueNotifyingHost(p->convertTo0to1((float)v));
    p->endChangeGesture();
}
void ChorusEditor::timerCallback()
{
    int m=value("studio")?11:value("model"), mode=value("mode"),engine=value("dmmEngine");
    if(m!=active||mode!=lastMode||engine!=lastEngine){
        active=m;lastMode=mode;lastEngine=engine;
        model.setSelectedId(m+1,juce::dontSendNotification);
        rebuild();
    }
    for(int i=0;i<count;++i){
        auto& box=options[i];
        int v=value(optionIds[i]);
        // Legacy duplicate positions recall the same DSP as the first or last bank.
        if(v>=box.getNumItems())v=active==8||active==9?0:box.getNumItems()-1;
        box.setSelectedId(v+1,juce::dontSendNotification);
    }
}
void ChorusEditor::rebuild()
{
    count=0;
    for(auto& box:options)box.setVisible(false);
    auto choice=[this](const char* title,const char* id,juce::StringArray list){
        auto& box=options[count];
        captions[count]=title; optionIds[count++]=id;
        box.clear(juce::dontSendNotification);
        box.addItemList(list,1); box.setVisible(true);
    };
    const int m=active;
    const bool flange=m>=8&&m<=10, digital=m>=4&&m<=6;
    const bool fixed=(m==9&&lastMode==1)||(m==10&&(lastMode==0||lastMode==3));
    if(m==1){
        choice("LINE","dmmEngine",{"Short BBD","Full BBD"});
        choice("MODULATION","dmmMode",{"Chorus","Vibrato"});
    }
    if(m==2)choice("PATTERN","mode",{"I","II","III","IV"});
    if(digital)choice("BANK","mode",{"Short","Medium","Long"});
    if(m==7)choice("CHORUS","junoMode",{"I","II","I + II"});
    if(m==8)choice("DELAY RANGE","mode",{"Stock","Extended"});
    if(m==9)choice("OPERATION","mode",{"Flange","Filter Matrix"});
    if(m==10)choice("OPERATION","mode",{"Filter Matrix","Flange","Chorus","Double Track"});
    if(m==0||m==8)choice("DEPTH RANGE",m==0?"ceDepthMod":"bfDepthMod",{"Stock","Extended"});
    if(m==10&&!fixed)choice("SWEEP","polySweepFilter",{"Triangle","Sine"});
    if(m<=1||(flange&&!(fixed&&m==9)))choice("WET ROUTING","monoStereo",m==10?juce::StringArray{"In phase","Invert right"}:juce::StringArray{"Linked","Opposite LFO"});

    names[6]=m==9?"RANGE":"MANUAL";
    for(auto& k:knobs)k.setVisible(false);
    auto show=[this](int i){knobs[i].setVisible(true);};
    if(m==11){show(13);show(8);show(9);}
    else{
        if(!fixed&&m!=2&&m!=7)show(0);
        if(!fixed&&m!=2&&m!=7&&!digital&&m!=9)show(1);
        if(m==1){show(2);show(3);show(lastEngine?4:5);}
        if(flange){show(6);show(7);}
    }
    if(m==2||digital||m==11)show(10);
    show(11);show(12);
    resized();repaint();
}
void ChorusEditor::resized()
{
    model.setBounds(554,27,312,40);
    for(int i=0;i<count;++i)options[i].setBounds(38+i*208,130,196,32);
    int n=0;
    for(auto& k:knobs)if(k.isVisible())++n;
    const int step=juce::jmin(150,840/juce::jmax(1,n));
    int x=(getWidth()-step*n)/2;
    constexpr int order[]={0,1,2,3,4,5,6,7,13,8,9,10,11,12};
    for(int i:order)if(knobs[i].isVisible()){knobs[i].setBounds(x,219,step,119);x+=step;}
}
void ChorusEditor::paint(juce::Graphics& g)
{
    g.fillAll(ink);
    auto label=[&](juce::String t,juce::Colour c,float size,int x,int y,int w,int h,bool centre=false){
        g.setColour(c);g.setFont(juce::Font(juce::FontOptions(size,juce::Font::bold)));
        g.drawText(t,x,y,w,h,centre?juce::Justification::centred:juce::Justification::centredLeft);
    };
    label("JIMIJAYMES    /    MODULATION",teal,12,30,14,465,19);
    label("Analog Chorus Collection",paper,29,29,34,500,38);
    g.setColour(panel);g.fillRoundedRectangle(20,91,856,88,11);
    for(int i=0;i<count;++i)label(captions[i],muted,12,39+i*208,101,198,26);
    if(active==11){
        label("VARISPEED    /    6 ms CENTRE",teal,15,42,104,810,29);
        label("One random sweep moves left earlier and right later by the same amount.",paper,15,42,134,810,28);
    }else if(count==0){
        label("TRI-CHORUS    /    THREE VOICES",teal,15,42,102,770,30);
        label("Three offset sweeps spread across the stereo field.",paper,15,42,133,810,30);
    }
    for(size_t i=0;i<knobs.size();++i)if(knobs[i].isVisible())
        label(names[i],(i==11||i==12)?amber:muted,12,knobs[i].getX(),194,knobs[i].getWidth(),24,true);
    g.setColour(panel);g.fillRect(30,357,836,2);
    label(active==11?"STUDIO    /    VARISPEED":active>=8?"PEDAL    /    FLANGER":active>=4&&active<=6?"RACK    /    DIGITAL":"ANALOG    /    BBD",teal,12,31,366,500,32);
    label("0.2.4",muted,13,816,366,55,32);
}
