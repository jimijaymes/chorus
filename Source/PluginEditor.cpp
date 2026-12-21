#include "PluginEditor.h"
#include "Rack.h"
namespace {
const juce::Colour ink(rack::well),panel(rack::face),paper(rack::milk),
                   teal(rack::mint),amber(rack::gold);
juce::Font font(float size,bool italic=false)
{
    return juce::Font(juce::FontOptions(size,italic?juce::Font::bold|juce::Font::italic:juce::Font::bold));
}
struct Paint {
    juce::Graphics& g;
    void box(float x,float y,float w,float h,float r,unsigned rgb){
        g.setColour(juce::Colour(rgb));
        if(r>0)g.fillRoundedRectangle(x,y,w,h,r);else g.fillRect(x,y,w,h);
    }
    void fade(float x,float y,float w,float h,float r,unsigned a,unsigned b){
        g.setGradientFill(juce::ColourGradient(juce::Colour(a),x,y,juce::Colour(b),x,y+h,false));
        if(r>0)g.fillRoundedRectangle(x,y,w,h,r);else g.fillRect(x,y,w,h);
    }
    void disc(float x,float y,float r,unsigned rgb){
        g.setColour(juce::Colour(rgb));g.fillEllipse(x-r,y-r,r*2,r*2);
    }
    void line(float x,float y,float x2,float y2,float t,unsigned rgb){
        g.setColour(juce::Colour(rgb));g.drawLine(x,y,x2,y2,t);
    }
    void text(const juce::String& str,int x,int y,int w,int h,float size,unsigned rgb,
              bool centre=false,bool italic=false){
        g.setColour(juce::Colour(rgb));g.setFont(font(size,italic));
        g.drawFittedText(str,x,y,w,h,centre?juce::Justification::centred:juce::Justification::centredLeft,1);
    }
};
const char* ids[]={"rate","depth","drive","dmmFeedback","dmmDelay","dmmShortDelay",
                   "flangeManual","flangeFeedback","studioRate","studioDepth","width","mix","level","varispeed","dmmSeparation"};
const char* titles[]={"RATE","DEPTH","PREAMP","FEEDBACK","DELAY","DELAY",
                     "MANUAL","RESONANCE","RANDOM RATE","DEPTH","WIDTH","MIX","OUTPUT","VARISPEED","SEPARATION"};
}


void ChorusEditor::Style::drawRotarySlider(juce::Graphics& g,int x,int y,int w,int h,
                                          float pos,float start,float end,juce::Slider& slider)
{
    Paint c{g};
    rack::dial(c,x+w*.5f,y+h*.5f,juce::jmin(47.f,juce::jmin(w,h)*.5f-16.f),
               pos,start,end,slider.isEnabled()?slider.findColour(juce::Slider::rotarySliderFillColourId).getARGB():rack::silver);
}
juce::Font ChorusEditor::Style::getComboBoxFont(juce::ComboBox& b)
{
    return font(b.getComponentID()=="program"?23.f:16.f);
}
void ChorusEditor::Style::positionComboBoxText(juce::ComboBox& b,juce::Label& l)
{
    l.setFont(getComboBoxFont(b));
    const int pad=b.getComponentID()=="program"?1:13;
    l.setBounds(pad,0,b.getWidth()-pad-27,b.getHeight());
}
void ChorusEditor::Style::drawComboBox(juce::Graphics& g,int w,int h,bool down,
                                      int,int,int,int,juce::ComboBox& b)
{
    Paint c{g};
    const bool program=b.getComponentID()=="program";
    const auto lit=down||b.isMouseOver(true)||b.hasKeyboardFocus(true);
    if(!program){
        c.box(0,0,w,h,4,lit?rack::mint:rack::dim);
        c.box(1,1,w-2,h-2,3,rack::dark);
        c.fade(2,2,w-4,h-5,2,0xff363946,0xff23232f);
    }
    c.line(w-20,h*.5f-2,w-15,h*.5f+3,2,rack::mint);
    c.line(w-15,h*.5f+3,w-10,h*.5f-2,2,rack::mint);
}
juce::Font ChorusEditor::Style::getTextButtonFont(juce::TextButton&,int){return font(15.f);}
void ChorusEditor::Style::drawButtonBackground(juce::Graphics& g,juce::Button& b,
                                              const juce::Colour&,bool over,bool down)
{
    Paint c{g};
    const int w=b.getWidth(),h=b.getHeight();
    const bool on=b.getToggleState();
    c.box(0,0,w,h,4,rack::dark);
    c.fade(2,down?4:2,w-4,h-6,3,on?0xff91fff0:over?0xff525569:0xff424453,on?0xff40cdb8:0xff242530);
    c.box(5,down?5:3,w-10,1,0,0x55ffffff);
}

ChorusEditor::ChorusEditor(ChorusProcessor& p):AudioProcessorEditor(&p),processor(p)
{
    style.setColour(juce::ComboBox::backgroundColourId,ink);
    style.setColour(juce::ComboBox::outlineColourId,juce::Colour(0xff435869));
    style.setColour(juce::ComboBox::textColourId,paper);
    style.setColour(juce::ComboBox::arrowColourId,teal);
    setLookAndFeel(&style);
    setOpaque(true);
    style.setColour(juce::PopupMenu::backgroundColourId,ink);
    style.setColour(juce::PopupMenu::textColourId,paper);
    style.setColour(juce::PopupMenu::highlightedBackgroundColourId,teal);
    style.setColour(juce::PopupMenu::highlightedTextColourId,ink);
    model.setComponentID("program");
    model.setColour(juce::ComboBox::textColourId,teal);
    for(auto* button:{&prevModel,&nextModel}){
        addAndMakeVisible(*button);
        button->setColour(juce::TextButton::textColourOffId,paper);
    }
    prevModel.setTooltip("Previous model");
    nextModel.setTooltip("Next model");
    prevModel.onClick=[this]{browse(-1);};
    nextModel.onClick=[this]{browse(1);};
    addAndMakeVisible(path);
    path.addItem("Single",1);
    path.addItem("Dual",2);
    path.onChange=[this]{
        if(path.getSelectedId())set("chain",path.getSelectedId()-1);
        timerCallback();
    };
    addChildComponent(sync);
    sync.addItem("Off",1);
    sync.addItem("On  -  Follow A",2);
    sync.onChange=[this]{
        if(sync.getSelectedId())set("link",sync.getSelectedId()-1);
        timerCallback();
    };
    for(auto* button:{&editA,&editB}){
        addChildComponent(*button);
        button->setColour(juce::TextButton::buttonColourId,panel);
        button->setColour(juce::TextButton::buttonOnColourId,teal);
        button->setColour(juce::TextButton::textColourOnId,ink);
        button->setColour(juce::TextButton::textColourOffId,paper);
    }
    editA.onClick=[this]{selectStage(false);};
    editB.onClick=[this]{selectStage(true);};
    addChildComponent(swapLfo);
    swapLfo.addItem("Off",1);
    swapLfo.addItem("Invert B",2);
    swapLfo.onChange=[this]{
        if(swapLfo.getSelectedId())set("swapLfo",swapLfo.getSelectedId()-1);
    };
    addChildComponent(offset);
    offset.setSliderStyle(juce::Slider::LinearHorizontal);
    offset.setTextBoxStyle(juce::Slider::TextBoxRight,false,62,25);
    offset.setColour(juce::Slider::trackColourId,teal);
    offset.setColour(juce::Slider::thumbColourId,amber);
    offsetLink=std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(p.parameters,"phaseOffset",offset);
    offset.setColour(juce::Slider::textBoxTextColourId,teal);
    offset.setTextValueSuffix(" deg");
    addAndMakeVisible(model);
    model.addSectionHeading("STUDIO");
    model.addItem("Varispeed Ensemble",12);
    model.addSectionHeading("CHORUS");
    modelNames=processor.parameters.getParameter("model")->getAllValueStrings();
    for(int i=0;i<modelNames.size();++i){
        if(i==8) model.addSectionHeading("FLANGER");
        model.addItem(modelNames[i],i+1);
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
        k.setTextBoxStyle(juce::Slider::TextBoxBelow,false,98,25);
        k.setColour(juce::Slider::textBoxOutlineColourId,juce::Colours::transparentBlack);
        k.setName(titles[i]);
        k.setColour(juce::Slider::textBoxBackgroundColourId,ink);
        k.setColour(juce::Slider::textBoxTextColourId,(i==11||i==12)?amber:teal);
        k.setColour(juce::Slider::rotarySliderFillColourId,(i==11||i==12)?amber:teal);
    }
    bindKnobs();
    timerCallback();
    setSize(1056,536);
    startTimerHz(24);
}
void ChorusEditor::browse(int delta)
{
    model.setSelectedId((active+delta+12)%12+1,juce::sendNotificationSync);
}
juce::String ChorusEditor::stageId(const juce::String& id) const
{
    if(id=="chain"||id=="link"||id=="swapLfo")return id;
    return second?juce::String("b_")+id:id;
}
void ChorusEditor::selectStage(bool useB)
{
    if(second==useB)return;
    second=useB;
    active=-1;
    bindKnobs();
    timerCallback();
}
void ChorusEditor::bindKnobs()
{
    for(size_t i=0;i<std::size(ids);++i){
        auto& k=knobs[i];
        links[i].reset();
        links[i]=std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(processor.parameters,stageId(ids[i]),k);
        const bool percent=i==1||i==2||i==3||i==6||i==10||i==11;
        const juce::String unit=percent?" %":i==12?" dB":i==4||i==5||i==9||i==14?" ms":i==8?" Hz":i==13?" %":"";
        k.textFromValueFunction=[unit,percent](double v){
            return juce::String(percent?v*100.:v,percent?1:unit==" Hz"||unit==" ms"?3:2)+unit;
        };
        k.valueFromTextFunction=[percent](const juce::String& t){return t.getDoubleValue()/(percent?100.:1.);};
        if(i==14)k.setTooltip("DMM stereo separation per side. Left earlier, right later. Mono stays centred.");
        k.updateText();
    }
}
ChorusEditor::~ChorusEditor(){stopTimer();setLookAndFeel(nullptr);}
int ChorusEditor::value(const juce::String& id) const
{
    return juce::roundToInt(processor.parameters.getRawParameterValue(stageId(id))->load());
}
void ChorusEditor::set(const juce::String& id,int v)
{
    auto* p=processor.parameters.getParameter(stageId(id));
    if(value(id)==v)return;
    p->beginChangeGesture();
    p->setValueNotifyingHost(p->convertTo0to1((float)v));
    p->endChangeGesture();
}
void ChorusEditor::timerCallback()
{
    const bool wasDual=dual, wasSynced=synced, wasAvailable=canSync;
    dual=value("chain")!=0;
    if(!dual&&second){selectStage(false);return;}
    auto raw=[this](const juce::String& id){return juce::roundToInt(processor.parameters.getRawParameterValue(id)->load());};
    canSync=dual&&!raw("studio")&&!raw("b_studio");
    synced=canSync&&value("link")!=0;
    path.setSelectedId(dual?2:1,juce::dontSendNotification);
    sync.setSelectedId(value("link")+1,juce::dontSendNotification);
    if(swapLfo.isVisible()!=(dual&&!raw("b_studio")))repaint();
    swapLfo.setVisible(dual&&!raw("b_studio"));
    swapLfo.setSelectedId(value("swapLfo")+1,juce::dontSendNotification);
    sync.setVisible(canSync);
    offset.setVisible(synced);
    editA.setVisible(true);
    editB.setVisible(dual);
    editA.setToggleState(!second,juce::dontSendNotification);
    editB.setToggleState(second,juce::dontSendNotification);
    {
        auto name=[&](const juce::String& prefix){
            const int id=raw(prefix+"studio")?12:raw(prefix+"model")+1;
            if(id==2)return juce::String("Deluxe Memory Man");
            return id==12?juce::String("Varispeed Ensemble"):modelNames[id-1];
        };
        editA.setButtonText("A   "+name(""));
        editB.setButtonText("B   "+name("b_"));
    }
    if(dual!=wasDual||synced!=wasSynced||canSync!=wasAvailable)active=-1;
    int m=value("studio")?11:value("model"), mode=value("mode"),engine=value("dmmEngine");
    if(m!=active||mode!=lastMode||engine!=lastEngine){
        active=m;lastMode=mode;lastEngine=engine;
        model.setSelectedId(m+1,juce::dontSendNotification);
        rebuild();
    }
    std::array<uint32_t,256> incoming{};
    const int size=processor.readSweep(second,incoming);
    if(size!=historyCount||incoming!=history){
        history=incoming;
        historyCount=size;
        repaint(744,213,264,82);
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

    knobs[0].setEnabled(!second||!synced);
    names[0]=second&&synced?"RATE FROM A":"RATE";
    names[6]=m==9?"RANGE":"MANUAL";
    for(auto& k:knobs)k.setVisible(false);
    auto show=[this](int i){knobs[i].setVisible(true);};
    if(m==11){show(13);show(8);show(9);}
    else{
        if(!fixed&&m!=2&&m!=7)show(0);
        if(!fixed&&m!=2&&m!=7&&!digital&&m!=9)show(1);
        if(m==1){show(2);show(3);show(lastEngine?4:5);show(14);}
        if(flange){show(6);show(7);}
    }
    if(m==2||digital||m==11)show(10);
    show(11);show(12);
    resized();repaint();
}
void ChorusEditor::resized()
{
    model.setBounds(443,41,283,37);
    prevModel.setBounds(735,33,36,40);
    nextModel.setBounds(775,33,36,40);
    path.setBounds(848,43,154,39);
    editA.setBounds(52,145,184,40);
    editB.setBounds(265,145,184,40);
    sync.setBounds(489,145,151,40);
    swapLfo.setBounds(874,145,128,40);
    offset.setBounds(651,145,210,40);
    for(int i=0;i<count;++i)options[i].setBounds(52+i*226,246,211,38);
    int n=0;
    for(auto& k:knobs)if(k.isVisible())++n;
    const int step=juce::jmin(174,952/juce::jmax(1,n));
    int x=(getWidth()-step*n)/2;
    constexpr int order[]={0,1,2,3,4,5,14,6,7,13,8,9,10,11,12};
    for(int i:order)if(knobs[i].isVisible()){knobs[i].setBounds(x,334,step,140);x+=step;}
}

void ChorusEditor::paint(juce::Graphics& g)
{
    Paint c{g};
    rack::plate(c,active+1,second,dual,synced);
    auto inactive=[&](int x,int w,const char* name){
        c.box(x,146,w,37,3,rack::well);
        c.text(name,x,146,w,37,14,rack::silver,true);
    };
    if(!dual)inactive(265,184,"OFF");
    if(!canSync)inactive(489,151,dual?"RANDOM":"-");
    if(!synced)inactive(654,207,dual&&canSync?"INDEPENDENT":"-");
    if(!swapLfo.isVisible())inactive(874,128,"-");
    for(int i=0;i<count;++i)c.text(captions[i],53+i*226,218,211,21,13,rack::silver);
    if(active==11||active==3){
        c.text(active==11?"VARISPEED   /   6 ms CENTRE":"TRI-CHORUS   /   THREE VOICES",
               53,221,620,28,17,rack::mint);
        c.text(active==11?"Random motion around a fixed centre tap":"Three offset sweeps across the stereo field",
               53,249,620,30,16,rack::milk);
    }
    c.box(745,214,261,80,5,rack::well);
    c.text("TAP 1",754,217,49,20,12,rack::silver);
    if(historyCount>0){
        const auto latest=history[(size_t)historyCount-1];
        c.text("L  "+juce::String((latest&65535u)*.001,2)+" ms",806,217,94,20,13,rack::mint);
        c.text("R  "+juce::String((latest>>16)*.001,2)+" ms",904,217,96,20,13,rack::gold);
    }
    rack::sweep(c,history.data(),historyCount);
    if(historyCount==0)c.text("WAITING FOR AUDIO",749,241,252,40,13,rack::silver,true);
    if(g.getClipBounds().getBottom()<=301)return;
    for(size_t i=0;i<knobs.size();++i)if(knobs[i].isVisible())
        c.text(names[i],knobs[i].getX(),309,knobs[i].getWidth(),25,14,
               (i==11||i==12)?rack::gold:rack::milk,true);
    c.text(dual?"DUAL    /    A  >  B":"SINGLE    /    A",113,496,210,26,13,rack::milk);
    if(active==1)c.text("SEPARATION    /    ms PER SIDE",355,496,345,26,13,rack::silver,true);
    else if(synced)c.text("MODULATION SYNC    /    B FOLLOWS A",328,496,400,26,13,rack::mint,true);
    c.text("v0.4.0",816,496,72,26,13,rack::silver,true);
}
