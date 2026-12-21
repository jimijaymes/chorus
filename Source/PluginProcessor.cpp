#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cmath>

namespace {
constexpr double pi=3.14159265358979323846;
float clampf(float x,float lo,float hi) {return juce::jlimit(lo,hi,x);}
float onePole(float x,float& state,float a)
{

    state=a*state+(1.0f-a)*x; return state;
}
float highpass(float x,float& lastIn,float& lastOut,float a)
{

    const float y=a*(lastOut+x-lastIn); lastIn=x; lastOut=y; return y;
}
}
void ChorusProcessor::Stage::Voice::reset(int size)
{
    delay.assign((size_t)size,0.0f);
    bbd.assign(4096,0.0f);
    clearHistory();
}
void ChorusProcessor::Stage::Voice::clearHistory()
{
    // Invalidate old packets without clearing or resizing buffers in processBlock.
    valid=bbdValid=0;
    bbdWrite=0; clockPhase=0.0; digitalPhase=0.0; previousDigital=digitalHeld=0.0f; heldBbd=previousBbd=bbdCharge=bbdInput=0.0f;
    adcPrevious=dither=returnEnv=0.f;
    write=0; phase=jitterPhase=0.0; dc=dcIn=tone=comp=pre=preDcIn=preDc=env=antiAlias=deEmphasis=adcLow=dacLow=feedbackSample=feedbackLow=flPre1=flPre2=flPost1=flPost2=flHpIn=flHpOut=0.0f; rng=0x91e10da5u;
}
float ChorusProcessor::Stage::Voice::read(float delaySamples) const
{
    const int n=(int)delay.size();
    if(n<4 || !std::isfinite(delaySamples)) return 0.0f;
    const float p=(float)write-clampf(delaySamples,1.0f,(float)n-3.0f);
    const int i=(int)std::floor(p); const float frac=p-(float)i;
    const auto at=[&](int index) {if(index<0)index+=n;else if(index>=n)index-=n; return index<valid?delay[(size_t)index]:0.f;};
    // Cubic Hermite interpolation keeps moving-delay pitch modulation smooth.
    const float a=at(i-1),b=at(i),c=at(i+1),d=at(i+2);
    const float c0=b,c1=0.5f*(c-a),c2=a-2.5f*b+2.0f*c-0.5f*d,c3=0.5f*(d-a)+1.5f*(b-c);
    return ((c3*frac+c2)*frac+c1)*frac+c0;
}
void ChorusProcessor::Stage::Voice::push(float x)
{
    if(delay.empty()) return;
    if(valid<(int)delay.size()) ++valid;
    delay[(size_t)write]=std::isfinite(x)?x:0.0f; if(++write==(int)delay.size())write=0;
}
juce::AudioProcessorValueTreeState::ParameterLayout ChorusProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    using F=juce::AudioParameterFloat; using C=juce::AudioParameterChoice;
    auto addStage=[&](const juce::String& prefix,const juce::String& label) {
        l.add(std::make_unique<C>(juce::ParameterID{prefix+"model",1},label+"Model",juce::StringArray{"CE-2 BBD","Deluxe Memory Man BBD","Dimension-style","Tri-Chorus","Midiverb II Chorus","SPX90 Symphonic","SPX990 Symphonic","Juno-60 Chorus","Boss BF-2 Flanger","Deluxe Electric Mistress","EHX Polychorus"},0));
        l.add(std::make_unique<C>(juce::ParameterID{prefix+"monoStereo",1},label+"Mono Chorus Output",juce::StringArray{"Original Mono","Stereo (Opposite LFO)"},0));
        l.add(std::make_unique<C>(juce::ParameterID{prefix+"mode",1},label+"Algorithm Mode",juce::StringArray{"Mode 1","Mode 2","Mode 3","Mode 4"},0));
        l.add(std::make_unique<C>(juce::ParameterID{prefix+"junoMode",1},label+"Juno Chorus",juce::StringArray{"I","II","I+II"},0));
        l.add(std::make_unique<F>(juce::ParameterID{prefix+"dmmDelay",1},label+"DMM Delay Time",juce::NormalisableRange<float>(19.5f,40.f,0.5f),22.f));
        l.add(std::make_unique<F>(juce::ParameterID{prefix+"dmmShortDelay",1},label+"DMM Short Delay Time",juce::NormalisableRange<float>(5.f,35.f,0.5f),10.f));
        l.add(std::make_unique<C>(juce::ParameterID{prefix+"dmmMode",1},label+"DMM Modulation",juce::StringArray{"Chorus","Vibrato"},0));
        l.add(std::make_unique<C>(juce::ParameterID{prefix+"dmmEngine",1},label+"DMM Engine",juce::StringArray{"Short Modulation","Clocked BBD"},0));
        l.add(std::make_unique<F>(juce::ParameterID{prefix+"dmmFeedback",1},label+"DMM Feedback",juce::NormalisableRange<float>(0.f,0.92f,0.01f),0.0f));
        l.add(std::make_unique<C>(juce::ParameterID{prefix+"quality",1},label+"Quality",juce::StringArray{"Normal","High"},0));
        l.add(std::make_unique<F>(juce::ParameterID{prefix+"rate",1},label+"Rate",juce::NormalisableRange<float>(0.05f,6.0f,0.001f,0.4f),0.8f));
        l.add(std::make_unique<F>(juce::ParameterID{prefix+"depth",1},label+"Depth",juce::NormalisableRange<float>(0.0f,1.0f),0.55f));
        l.add(std::make_unique<F>(juce::ParameterID{prefix+"mix",1},label+"Mix",juce::NormalisableRange<float>(0.0f,1.0f),0.5f));
        l.add(std::make_unique<F>(juce::ParameterID{prefix+"width",1},label+"Width",juce::NormalisableRange<float>(0.0f,1.0f),0.8f));
        l.add(std::make_unique<F>(juce::ParameterID{prefix+"tone",1},label+"Tone",juce::NormalisableRange<float>(0.0f,1.0f),0.5f));
        l.add(std::make_unique<F>(juce::ParameterID{prefix+"drive",1},label+"Drive",juce::NormalisableRange<float>(0.0f,1.0f),0.15f));
        l.add(std::make_unique<F>(juce::ParameterID{prefix+"flangeManual",1},label+"Flanger Manual / Tune",juce::NormalisableRange<float>(0.f,1.f),0.5f));
        l.add(std::make_unique<F>(juce::ParameterID{prefix+"flangeFeedback",1},label+"Flanger Resonance / Color",juce::NormalisableRange<float>(-0.9f,0.9f),0.25f));
        l.add(std::make_unique<F>(juce::ParameterID{prefix+"level",1},label+"Level",juce::NormalisableRange<float>(-18.0f,18.0f),0.0f));
        l.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{prefix+"ceDepthMod",1},label+"CE-2 Depth Mod",false));
        l.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{prefix+"bfDepthMod",1},label+"BF-2 Depth Mod",false));
        l.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{prefix+"polySweepFilter",1},label+"Polychorus Sweep Filter",false));
        // A separate bank preserves the 11 original normalized model automation positions.
        l.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{prefix+"studio",1},label+"Studio bank",false));
        l.add(std::make_unique<F>(juce::ParameterID{prefix+"studioRate",1},label+"Random rate (Hz)",juce::NormalisableRange<float>(.05f,2.f,.001f),.25f));
        l.add(std::make_unique<F>(juce::ParameterID{prefix+"studioDepth",1},label+"Random depth (ms)",juce::NormalisableRange<float>(0.f,1.5f,.001f),.35f));
        l.add(std::make_unique<F>(juce::ParameterID{prefix+"varispeed",1},label+"Varispeed (%)",juce::NormalisableRange<float>(0.f,12.f,.01f),0.f));
    };
    addStage("", "");
    addStage("b_", "B ");
    l.add(std::make_unique<C>(juce::ParameterID{"chain",1},"Signal path",juce::StringArray{"Single","Dual"},0));
    l.add(std::make_unique<C>(juce::ParameterID{"link",1},"Modulation Sync",juce::StringArray{"Off","On - Follow A"},0));
    l.add(std::make_unique<F>(juce::ParameterID{"phaseOffset",1},"B phase (degrees)",juce::NormalisableRange<float>(0.f,360.f,1.f),0.f));
    l.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{"swapLfo",1},"B LFO Swap",false));
    // Append both slots after the existing host parameter list.
    for(const auto& prefix:{juce::String(),juce::String("b_")})
        l.add(std::make_unique<F>(juce::ParameterID{prefix+"dmmSeparation",1},
            (prefix.isEmpty()?juce::String():juce::String("B "))+"DMM Stereo Separation (ms per side)",
            juce::NormalisableRange<float>(0.f,4.f,.01f),0.f));
    return l;
}
ChorusProcessor::ChorusProcessor()
: AudioProcessor(BusesProperties().withInput("Input",juce::AudioChannelSet::stereo(),true).withOutput("Output",juce::AudioChannelSet::stereo(),true)),
  parameters(*this,nullptr,"CHORUS",createLayout())
{
    a.bind(parameters,"");
    b.bind(parameters,"b_");
    dual=parameters.getRawParameterValue("chain");
    linked=parameters.getRawParameterValue("link");
    offsetDegrees=parameters.getRawParameterValue("phaseOffset");
    swapLfo=parameters.getRawParameterValue("swapLfo");
    startTimerHz(30);
}
void ChorusProcessor::Stage::bind(juce::AudioProcessorValueTreeState& tree,const juce::String& prefix)
{
    params.model=tree.getRawParameterValue(prefix+"model");
    params.monoStereo=tree.getRawParameterValue(prefix+"monoStereo");
    params.mode=tree.getRawParameterValue(prefix+"mode");
    params.junoMode=tree.getRawParameterValue(prefix+"junoMode");
    params.dmmSeparation=tree.getRawParameterValue(prefix+"dmmSeparation");
    params.dmmDelay=tree.getRawParameterValue(prefix+"dmmDelay");
    params.dmmShortDelay=tree.getRawParameterValue(prefix+"dmmShortDelay");
    params.dmmMode=tree.getRawParameterValue(prefix+"dmmMode");
    params.dmmEngine=tree.getRawParameterValue(prefix+"dmmEngine");
    params.dmmFeedback=tree.getRawParameterValue(prefix+"dmmFeedback");
    params.rate=tree.getRawParameterValue(prefix+"rate");
    params.depth=tree.getRawParameterValue(prefix+"depth");
    params.mix=tree.getRawParameterValue(prefix+"mix");
    params.width=tree.getRawParameterValue(prefix+"width");
    params.drive=tree.getRawParameterValue(prefix+"drive");
    params.flangeManual=tree.getRawParameterValue(prefix+"flangeManual");
    params.flangeFeedback=tree.getRawParameterValue(prefix+"flangeFeedback");
    params.level=tree.getRawParameterValue(prefix+"level");
    params.ceDepthMod=tree.getRawParameterValue(prefix+"ceDepthMod");
    params.bfDepthMod=tree.getRawParameterValue(prefix+"bfDepthMod");
    params.polySweepFilter=tree.getRawParameterValue(prefix+"polySweepFilter");
    params.studio=tree.getRawParameterValue(prefix+"studio");
    params.studioRate=tree.getRawParameterValue(prefix+"studioRate");
    params.studioDepth=tree.getRawParameterValue(prefix+"studioDepth");
    params.varispeed=tree.getRawParameterValue(prefix+"varispeed");
}
int ChorusProcessor::currentLatency() const
{
    const int heads=int(a.params.studio->load()>.5f)+int(dual->load()>.5f && b.params.studio->load()>.5f);
    return heads*centreSamples.load();
}
void ChorusProcessor::timerCallback()
{
    const int latency=currentLatency();
    if(getLatencySamples()!=latency)setLatencySamples(latency);
}
bool ChorusProcessor::isBusesLayoutSupported(const BusesLayout& l) const
{
    return l.getMainOutputChannelSet()==l.getMainInputChannelSet() &&
        (l.getMainOutputChannelSet()==juce::AudioChannelSet::mono() || l.getMainOutputChannelSet()==juce::AudioChannelSet::stereo());
}
void ChorusProcessor::prepareToPlay(double sr,int)
{
    sr=juce::jmax(8000.,sr);
    a.prepare(sr,0x614ec3u);
    b.prepare(sr,0x91ad37u);
    wasDual=false;
    centreSamples=(int)std::round(.006*sr);
    setLatencySamples(currentLatency());
}
void ChorusProcessor::Stage::prepare(double sr,uint32_t seed)
{
    fs=sr;
    randomSeed=seed;
    sweep.period=juce::jmax(1,(int)std::round(fs/200.));
    for(auto& channel:voices) for(auto& voice:channel) voice.reset((int)(fs*0.85)+16);
    for(auto& line:studio) line.reset((int)(fs*0.08)+16);
    transport.travel.resize((size_t)(.016*fs)+8);
    resetHistory();
}
void ChorusProcessor::Stage::resetHistory()
{
    for(auto& line:studio) line.clearHistory();
    sweep.clear();
    studioReady=wasLinked=false;
    previousLine=-1; // The next model selection also invalidates every BBD packet.
}

void ChorusProcessor::Stage::Transport::reset(double gap,uint32_t initialSeed)
{
    seed=initialSeed;
    velocity=rateScale=phase=1.;
    target=start=0.;
    oldest=0;
    intervals=write=(int)std::ceil(gap);
    distance=intervals;
    std::fill_n(travel.begin(),intervals,1.);
}

double ChorusProcessor::Stage::Transport::step(double gap,double command,double depth,double increment,double inertia)
{
    // Smooth, irregular changes to motor speed, with no periodic return to zero.
    if(phase>=1.)
    {
        phase-=1.;
        start=target;
        seed=seed*1664525u+1013904223u;
        target=double(seed)/4294967295.;
        seed=seed*1664525u+1013904223u;
        rateScale=.75+.5*(double(seed)/4294967295.);
    }
    const double random=start+(target-start)*phase*phase*(3.-2.*phase);
    phase+=increment*rateScale;
    const double speed=command/(1.+depth*random);
    velocity+=inertia*(speed-velocity);

    // The tape between the two heads has a fixed physical length. Sum the
    // distance travelled in successive sample intervals and interpolate the
    // oldest interval to find when the playback head's sample was recorded.
    const double lag=intervals-(distance-gap)/travel[(size_t)oldest];
    travel[(size_t)write]=velocity;
    write=(write+1)%(int)travel.size();
    ++intervals;
    distance+=velocity;
    while(distance-travel[(size_t)oldest]>=gap)
    {
        distance-=travel[(size_t)oldest];
        oldest=(oldest+1)%(int)travel.size();
        --intervals;
    }
    return lag;
}

void ChorusProcessor::Stage::renderStudio(juce::AudioBuffer<float>& buffer,int channels,int begin,int end,float width,float mix,float gain)
{
    const double gap=.006*fs;
    const double inertia=1.-std::exp(-1./(.072*fs));
    const std::array<double,6> target{params.studioRate->load(),
        params.studioDepth->load(),width,mix,gain,
        params.varispeed->load()*.01};
    if(!studioReady)
    {
        sweep.clear();
        studioControls=target;
        transport.reset(gap,randomSeed);
        studioReady=true;
    }
    const double smoothing=1.-std::exp(-1./(.025*fs));
    for(int i=begin;i<end;++i)
    {
        for(size_t j=0;j<target.size();++j)
            studioControls[j]+=smoothing*(target[j]-studioControls[j]);
        const auto [rate,depth,spread,amount,level,speed]=studioControls;
        // One unipolar displacement in samples, mirrored around a fixed head.
        // Speed and envelope are both shared. Neither side can cross the centre.
        const double lag=transport.step(gap,1.-speed,depth/6.,rate/fs,inertia);
        const double excursion=juce::jlimit(0.,gap*.5,lag-gap);
        const double left=gap-excursion, right=gap+excursion;
        if(sweep.due()){
            const float delta=channels==1?0.f:(float)(spread*excursion*1000./fs);
            sweep.push(6.f-delta,6.f+delta);
        }
        for(int ch=0;ch<channels;++ch)
        {
            auto& line=studio[(size_t)ch];
            const float dry=buffer.getSample(ch,i);
            const float side=channels==1?0.f:(float)(ch==0?spread:-spread);
            const float wet=(.5f+.5f*side)*line.read((float)left)+(.5f-.5f*side)*line.read((float)right);
            const float reference=line.read((float)gap);
            line.push(dry);
            buffer.setSample(ch,i,(float)(level*((1.-amount)*reference+amount*wet)));
        }
    }
}
void ChorusProcessor::processBlock(juce::AudioBuffer<float>& buffer,juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    if(buffer.getNumChannels()==0 || a.voices[0][0].delay.empty())return;
    const bool both=dual->load()>.5f;
    if(both&&!wasDual)b.resetHistory();
    wasDual=both;
    const bool studioA=a.params.studio->load()>.5f, studioB=b.params.studio->load()>.5f;
    const bool sync=both && !studioA && !studioB && linked->load()>.5f;
    const bool swap=swapLfo->load()>.5f;
    const double offset=offsetDegrees->load()/360.;
    // Fixed scratch storage also handles offline blocks larger than prepareToPlay's hint.
    const int stride=sync?(int)clockFrames.size():buffer.getNumSamples();
    for(int start=0;start<buffer.getNumSamples();start+=stride){
        const int end=juce::jmin(start+stride,buffer.getNumSamples());
        auto* clock=sync?clockFrames.data():nullptr;
        a.process(buffer,start,end,studioA,clock,nullptr,0.,false);
        if(both)b.process(buffer,start,end,studioB,nullptr,clock,offset,swap);
    }
    for(int ch=2;ch<buffer.getNumChannels();++ch)buffer.clear(ch,0,buffer.getNumSamples());
}
void ChorusProcessor::Stage::process(juce::AudioBuffer<float>& buffer,int begin,int end,bool studioSelected,
                                     PhaseFrame* send,const PhaseFrame* receive,double offset,bool invert)
{
    const int channels=juce::jmin(buffer.getNumChannels(),2);
    if(channels<=0 || voices[0][0].delay.empty()) return;
    const int model=juce::jlimit(0,10,(int)*params.model);
    const float targetRate=params.rate->load();
    const float targetDepth=*params.depth;
    const float targetMix=*params.mix;
    const float targetWidth=*params.width;

    const float targetDrive=params.drive->load(); // DMM preamp gain only.
    const float targetGain=juce::Decibels::decibelsToGain(params.level->load());

    if(studioSelected)
    {
        previousLine=-1;
        wasLinked=false;
        return renderStudio(buffer,channels,begin,end,targetWidth,targetMix,targetGain);
    }
    studioReady=false;
    // Keep the short studio history current when switching banks.
    for(int ch=0;ch<channels;++ch)
        for(int i=begin;i<end;++i) studio[(size_t)ch].push(buffer.getSample(ch,i));
    const int mode=juce::jlimit(0,3,(int)*params.mode);
    const bool stereoMonoChorus=params.monoStereo->load()>.5f;
    const bool flanger=model>=8;
    const bool ceMod=*params.ceDepthMod>.5f, bfMod=*params.bfDepthMod>.5f, polyFilter=*params.polySweepFilter>.5f;
    const int voicesUsed=(model==7||flanger)?1:(model==3?3:(model>=5?6:(model==2?2:(model==4?2:1))));
    const int junoMode=juce::jlimit(0,2,(int)params.junoMode->load());
    const float targetDmmDelay=params.dmmDelay->load();
    const float targetDmmShortDelay=params.dmmShortDelay->load();
    const bool dmmVibrato=params.dmmMode->load()>.5f;
    const bool dmmShort=params.dmmEngine->load()<0.5f;
    const int lineId=model==1&&dmmShort?11:model==10&&mode>=2?12:model;
    const bool changed=previousLine!=lineId;
    if(changed)
    {
        for(auto& channel:voices) for(auto& voice:channel) voice.clearHistory();
        sweep.clear();
        previousLine=lineId;
    }
    const float targetDmmFeedback=params.dmmFeedback->load();
    const float targetFlangeManual=params.flangeManual->load();
    const float targetFlangeFeedback=params.flangeFeedback->load();
    const float baseMs[]={512000.f/131000.f,260.0f,8.0f,11.0f,18.0f,21.0f,19.0f,7.5f};
    const float sweepMs[]={0.85f,2.2f,0.65f,3.5f,3.0f,4.0f,3.2f,1.1f};
    const float rates[]={0.55f,1.0f,0.45f,0.72f,0.48f,0.31f,0.34f,1.0f};
    const float bandwidth[]={6500.0f,4300.0f,6700.0f,8000.0f,5300.0f,10500.0f,14500.0f,7000.f};
    // Preserve exact endpoints and carry ramps across host block boundaries.
    const std::array<float,12> targets{targetRate,targetDepth,targetMix,targetWidth,targetDrive,targetGain,targetDmmDelay,targetDmmShortDelay,targetDmmFeedback,targetFlangeManual,targetFlangeFeedback,params.dmmSeparation->load()};
    if(receive && (!wasLinked || changed))phaseShift=offset;
    wasLinked=receive!=nullptr;
    const int ramp=(int)std::ceil(.010*fs);
    const float sign=invert?-1.f:1.f;
    if(changed)polarity=sign;
    for(size_t i=0;i<targets.size();++i)
    {
        if(changed){
            controls[i]=destination[i]=targets[i];
            remaining[i]=0;
        }else if(targets[i]!=destination[i]){
            destination[i]=targets[i];
            slope[i]=(targets[i]-controls[i])/ramp;
            remaining[i]=ramp;
        }
    }
    // All cutoffs are constant for the selected model in this block.
    const auto pole=[this](float hz){return std::exp(-2.f*(float)pi*hz/(float)fs);};
    const bool midiverb=model==4;
    const bool spx=model==5||model==6;
    const float prePole=pole(model==0?1050.f:model==1?760.f:model==7?1400.f:1200.f);
    const float dcPrePole=pole(18.f), envPole=pole(model==1?38.f:52.f);
    const float antiAliasPole=pole(model==1?5300.f:model==7?7000.f:8500.f);
    const float adcPole=pole(midiverb?6500.f:model==5?12000.f:18000.f);
    const float preFlangePole=pole(model==8?12000.f:model==9?6500.f:7500.f);
    const float hpFlangePole=pole(20.f), mistressPole=pole(1500.f);
    const float feedbackPole=pole(model==1?3600.f:model==8?8500.f:model==9?5000.f:5200.f);
    const float dePole=pole(model==1?4300.f:6200.f);
    const float dcPole=pole(model==1?28.f:55.f);
    const float dacPole=pole(midiverb?5700.f:model==5?11500.f:17000.f);
    const float tonePole=pole(flanger?(model==8?5500.f:6500.f):bandwidth[model]);
    const float dcDigitalPole=pole(midiverb?95.f:24.f);
    const float postPole=pole(model==8?9000.f:model==9?5200.f:6200.f);
    float triPole[3]{};
    if(model==3)for(int vIndex=0;vIndex<3;++vIndex)
        triPole[vIndex]=pole(bandwidth[3]*(.91f+.09f*vIndex));
    for(int sample=begin;sample<end;++sample)
    {
        for(size_t i=0;i<controls.size();++i)
            if(remaining[i]>0) controls[i]=--remaining[i]==0?destination[i]:controls[i]+slope[i];
        // Invert only the modulation, including asymmetric waveform components.
        // Ramp once per sample so every voice and both channels move together.
        if(polarity!=sign)polarity+=clampf(sign-polarity,-2.f/ramp,2.f/ramp);
        if(receive){
            // Smooth automation along the shortest arc, including 359 -> 0 degrees.
            phaseShift+=std::remainder(offset-phaseShift,1.)/juce::jmax(1.,.005*fs);
        }
        const bool capture=sweep.due();
        const auto& [rate,depth,mix,width,drive,gain,dmmDelay,dmmShortDelay,dmmFeedback,flangeManual,flangeFeedback,dmmSeparation]=controls;
        for(int ch=0;ch<channels;++ch)
        {
            const float dry=buffer.getSample(ch,sample);
            // SPX taps have identical ADC, dither seed and input history per channel.
            float spxInput=0.f, wet=0.f;
            for(int v=0;v<voicesUsed;++v)
            {
                auto& s=voices[(size_t)ch][(size_t)v];
                // Tap before the model's own stereo and voice offsets. Matching
                // ensembles follow corresponding LFO phases. Other pairs follow A's first voice.
                const size_t index=(size_t)(sample-begin);
                if(send && ch==0){
                    send[index].model=model;
                    send[index].phase[(size_t)v]=s.phase;
                    send[index].jitter[(size_t)v]=s.jitterPhase;
                }
                if(receive){
                    const auto& frame=receive[index];
                    const size_t source=frame.model==model?(size_t)v:0;
                    s.phase=frame.phase[source]+phaseShift;
                    s.phase-=std::floor(s.phase);
                    s.jitterPhase=frame.jitter[source]+phaseShift;
                    s.jitterPhase-=std::floor(s.jitterPhase);
                }
                const double phaseOffset=(model==3||model>=5||model==2)?(double)v/(double)voicesUsed:(model==4&&v==1?0.5:0.0);
                // Linked modulation uses the same LFO on both channels;
                // optional stereo puts the right channel 180 degrees out of phase.
                const double stereoOffset=(model<=1||(flanger&&model!=10))
                    ? ((stereoMonoChorus && ch==1)?0.5:0.0)
                    : (model==7?(junoMode==2?0.0:(ch==1?0.5:0.0)):((ch==1)?width*(model==2?0.5:0.25):0.0));
                // Separate phase accumulators per voice/channel allow independent architecture and stable stereo offsets.
                const double phase=s.phase+phaseOffset+((model==3||model==10)?0.0:stereoOffset);
                const float sine=polarity*(float)std::sin(2.0*pi*phase);
                const float triangle=polarity*(float)(1.-4.*std::abs(phase-.25-std::floor(phase+.25)));
                // DMM switch changes LFO timing, not the oscillator waveform.
                const float lfo=(model==0||model==1||model==7)?triangle:(model==2?(0.75f*sine+0.25f*triangle):sine);
                const float jitter=(model>=4&&model<=6)?polarity*0.035f*std::sin((float)((s.jitterPhase+phaseOffset+stereoOffset)*2.0*pi)):0.0f;
                // Dimension modes select fixed modulation patterns, not a user sweep.
                const float dimensionDepth[]={0.32f,0.48f,0.62f,0.76f};
                const float modeDepth[]={0.55f,0.78f,1.0f,1.0f};
                const float effectiveDepth=model==2?dimensionDepth[mode]:(model>=4&&model<=6?modeDepth[juce::jmin(mode,2)]:depth);

                // The three digital mode banks select different tap arrangements.
                const float digitalModeDelay=model==4?(mode==0?0.0f:(mode==1?4.f:9.f))
                    :(model==5?(mode==0?0.f:(mode==1?3.f:6.f))
                    :(model==6?(mode==0?1.f:(mode==1?4.5f:7.5f)):0.f));
                // Full mode retains 4096 effective BBD positions; short mode
                // uses 1024 clocked positions and the same triangle-driven
                // oscillator character, rather than a moving read pointer.
                // Offset the centre before applying the native DMM modulation.
                const float dmmCentre=dmmShort?dmmShortDelay:dmmDelay;
                const float shift=model==1 && channels==2 ? (ch==0?-dmmSeparation:dmmSeparation) : 0.f;
                const float dmmBase=dmmCentre+shift;
                const float dmmSweep=2.2f*depth; // Provisional maximum excursion; not measured from hardware. // LFO controls clock frequency; short mode uses a reduced-stage BBD.
                const float spx990Lfo=model==6?(0.82f*sine+0.18f*polarity*static_cast<float>(std::sin(4.0*pi*phase))):lfo;
                const float junoRate=junoMode==0?0.513f:(junoMode==1?0.863f:9.75f);
                const float junoSweep=junoMode==2?0.2f:1.845f; // measured half-range
                // Range sets the sweep ceiling on the Mistress, or its parked delay in Matrix.
                const float mistressDelay=.9f+6.9f*flangeManual*(mode==1?1.f:(triangle+1.f)*.5f);
                const bool parked=mode==0||mode==3;
                const float polyBase=mode<=1?1.f+12.f*flangeManual:12.f+48.f*flangeManual;
                const float polySpan=juce::jmin(polyBase-.6f,mode==2?12.f:6.f);
                const float polyDelay=polyBase+(parked?0.f:depth*polySpan*(polyFilter?sine:triangle));
                const float flangerDelay=model==9?mistressDelay:polyDelay;
                // Spread symphonic taps in time as well as phase. The two banks
                // use different voice groupings, with zero mean delay offset.
                constexpr float earlyTaps[]={-2.f,-1.2f,-.4f,.4f,1.2f,2.f};
                constexpr float lateTaps[]={-3.4f,.6f,2.8f,-2.8f,-.6f,3.4f};
                const float tapOffset=model==5?earlyTaps[v]:model==6?lateTaps[v]:0.f;
                const float dMs=flanger?flangerDelay:(model==1?(dmmShort?dmmBase/(1.f+juce::jlimit(-0.32f,0.32f,(dmmSweep/juce::jmax(6.f,dmmBase))*lfo)):dmmBase+dmmSweep*lfo)
                    :(model==7?(junoMode==2?3.5f:3.505f)+junoSweep*lfo
                    :model==3?(9.f+3.f*v+depth*3.5f*(v==0?triangle:(v==1?.65f*sine+.35f*triangle:.35f*sine+.65f*triangle))):baseMs[model]+tapOffset+digitalModeDelay+effectiveDepth*sweepMs[model]*(spx990Lfo+jitter)));
                // MidiVerb II: independent lower-rate delay memory; its precise clock
                // remains unverified, so 23.4 kHz is an explicit approximation.
                constexpr double midiVerbProcessingHz=23437.5; // DASP-16 internal tick rate, documented by independent emulation research.
                const float delaySamples=(float)((model==4?midiVerbProcessingHz:fs)*0.001)*juce::jmax(1.0f,dMs);
                if(capture&&v==0&&(midiverb||spx))sweep.record(ch,channels,dMs);
                float input=dry;
                // Independent analogue front-ends: CE-2 BBD, DMM preamp/BBD,
                // and Dimension BBD. These are informed approximations, not SPICE.
                if(model<=3||model==7)
                {
                    const float preLow=onePole(input,s.pre,prePole);
                    const float emphasized=input+(model==1?.22f:.38f)*(input-preLow);
                    if(model==1) {
                        // Deluxe Memory Man preamp: soft asymmetric 9V-era
                        // analogue gain and AC-coupled signal path.
                        const float preGain=1.2f+3.2f*drive;
                        input=std::tanh(preGain*emphasized+.075f)-std::tanh(.075f);
                        input=highpass(input,s.preDcIn,s.preDc,dcPrePole);
                    } else input=model==0?emphasized:std::tanh(emphasized*1.08f);
                    // Compress before the BBD. Expansion uses the return envelope.
                    const float envelope=onePole(std::abs(input),s.env,envPole);
                    const float compGain=1.f/std::sqrt(1.f+4.f*envelope);
                    if(model!=0) input*=compGain;
                    // Clock-limited anti-aliasing before BBD.
                    input=onePole(input,s.antiAlias,antiAliasPole);
                }
                else if(spx&&v>0)input=spxInput;
                else if(model>=4&&model<=6)
                {
                    // Model-specific converter input: separate analogue
                    // anti-alias filters, quantisation, and reconstruction.
                    
                    input=onePole(input,s.adcLow,adcPole);
                    input=std::tanh(input*(midiverb?1.12f:1.035f));
                    const float steps=midiverb?8192.f:(model==5?16384.f:32768.f);
                    // Deterministic triangular dither avoids low-level
                    // quantisation dead zones without a shared random engine.
                    s.rng=s.rng*1664525u+1013904223u;
                    const float d1=(float)((s.rng>>8)&65535u)/65535.f;
                    s.rng=s.rng*1664525u+1013904223u;
                    const float d2=(float)((s.rng>>8)&65535u)/65535.f;
                    if(midiverb) s.dither=(d1-d2)/steps;
                    else spxInput=input=std::round(input*steps+d1-d2)/steps;
                }

                // DMM feedback is injected at the BBD input, through its own
                // filtered, bounded analogue loop. Other models remain feed-forward.
                if(model==1 && dmmFeedback>0.f)
                {
                    // Preserve the preamp transfer at zero regeneration.
                    const float loop=input+dmmFeedback*s.feedbackSample;
                    input=loop+dmmFeedback*(std::tanh(loop)-loop);
                }
                if(flanger)
                {
                    input=onePole(input,s.flPre1,preFlangePole);
                    input=onePole(input,s.flPre2,preFlangePole);
                    input=highpass(input,s.flHpIn,s.flHpOut,hpFlangePole);
                    // Resonance/Color acts in the feedback loop, before the delay.
                    // Prevent runaway with bounded feedback while preserving polarity.
                    // BF-2 and Polychorus expose bipolar regeneration. Mistress
                    // Color runs from no feedback to positive feedback.
                    const float regen=model==9?.95f*(flangeFeedback+.9f)/1.8f:flangeFeedback;
                    if(model==9)
                    {
                        // Emphasise the incoming guitar only. Recirculating
                        // the treble boost on each repeat can drive loop gain above one.
                        const float low=onePole(input,s.pre,mistressPole);
                        input=low+1.7f*(input-low);
                    }
                    const float loop=input+regen*s.feedbackSample;
                    input=model==8?juce::jlimit(-1.5f,1.5f,loop):std::tanh(loop);
                }
                float delayed=0.f;
                if(model<=3||model==7||flanger)
                {
                    // Clocked BBD transfer: full DMM 4096 effective positions,
                    // short DMM 1024 effective positions (modified architecture).
                    // Both use a modulated clock, not an interpolated read tap.
                    const int cells=model==8?512:(model==9?512:(model==10?(mode<=1?128:2048):(model==1?(dmmShort?1024:4096):(model==7?128:512)))); // BF-2 512, SAD1024 interleaved 512; Polychorus provisional 1024
                    // Linear output reconstruction already contributes one clock period.
                    const int packets=cells-1;
                    double clockHz;
                    if(model==8)
                    {
                        // Keep the triangle inside the clock range without flat
                        // peaks at the extremes of Manual. Extended doubles delay.
                        const double excursion=(bfMod?.5:.25)*depth;
                        const double control=excursion+(1.-2.*excursion)*flangeManual+excursion*triangle;
                        clockHz=40000.*std::pow(12.8,control)/(mode==1?2.:1.);
                    }
                    else if(model==0)
                        clockHz=131000.+(ceMod?56000.:28000.)*depth*triangle;
                    else
                    {
                        // The original ceiling floors the short line at 4.27 ms.
                        // Preserve its relative headroom only on the advanced DMM side.
                        double ceiling=flanger?650000.:240000.;
                        if(shift<0.f)ceiling*=dmmCentre/dmmBase;
                        clockHz=juce::jlimit(flanger?2500.:3000.,ceiling,
                                              cells*1000./juce::jmax(.5f,dMs));
                    }
                    if(capture&&v==0)sweep.record(ch,channels,(float)(cells*1000./clockHz));
                    s.clockPhase+=clockHz/fs;
                    // At extreme host rates, process every elapsed clock tick
                    // to avoid losing bucket transfers.
                    const int ticks=(int)s.clockPhase;
                    s.clockPhase-=ticks;
                    for(int tick=0;tick<ticks;++tick)
                    {
                        // A shorter BBD can be selected without resetting the audio thread.
                        if(s.bbdWrite>=packets) s.bbdWrite=0;
                        const float stored=s.bbdValid<packets?0.f:s.bbd[(size_t)s.bbdWrite];
                        if(s.bbdValid<packets)++s.bbdValid;
                        // Bounded charge transfer, with a small per-stage loss.
                        // Clock-edge sampling, finite charge-transfer efficiency and
                        // a small amount of signal-dependent transfer error.
                        const float previous=s.bbdInput;
                        const float efficiency=flanger?0.9992f:(model==1?(dmmShort?0.9988f:0.9997f):(model==7?0.9993f:0.9995f));
                        const float fraction=juce::jlimit(0.f,1.f,1.f-(float)((ticks-1-tick+s.clockPhase)*fs/clockHz));
                        const float sampled=s.bbdCharge+(input-s.bbdCharge)*fraction;
                        // Residual charge follows the adjacent input packet, not
                        // the output from one entire delay-line traversal ago.
                        const float transferred=efficiency*sampled+(1.f-efficiency)*previous;
                        s.bbdInput=sampled;
                        s.bbd[(size_t)s.bbdWrite]=juce::jlimit(-1.5f,1.5f,transferred);
                        if(++s.bbdWrite==packets)s.bbdWrite=0;
                        s.previousBbd=s.heldBbd;
                        s.heldBbd=stored;
                    }
                    // Output reconstruction operates on held charge packets.
                    s.bbdCharge=input;
                    delayed=s.previousBbd+(s.heldBbd-s.previousBbd)*(float)s.clockPhase;
                }
                else if(model==4)
                {
                    // Original independent sample-rate implementation: sample/quantise
                    // into a fixed-rate delay memory, not the host-rate delay buffer.
                    // Multiple ticks are handled at low host sample rates.
                    s.digitalPhase+=midiVerbProcessingHz/fs;
                    const int ticks=(int)s.digitalPhase;
                    s.digitalPhase-=ticks;
                    for(int tick=0;tick<ticks;++tick)
                    {
                        const float t=1.f-(float)((ticks-1-tick+s.digitalPhase)*fs/midiVerbProcessingHz);
                        const float edge=s.adcPrevious+t*(input-s.adcPrevious);
                        s.previousDigital=s.digitalHeld;
                        s.digitalHeld=s.read(delaySamples-1.f);
                        s.push(std::round((edge+s.dither)*8192.f)/8192.f);
                    }
                    s.adcPrevious=input;
                    delayed=s.previousDigital+(s.digitalHeld-s.previousDigital)*(float)s.digitalPhase;
                }
                else
                {
                    // All six SPX reads precede the one write. Each tap retains
                    // its own modulation and reconstruction filters.
                    auto& line=voices[(size_t)ch][0];
                    delayed=line.read(delaySamples);
                    if(v==voicesUsed-1)line.push(spxInput);
                }
                if(model==1) s.feedbackSample=onePole(delayed,s.feedbackLow,feedbackPole);
                if(flanger)
                {
                    s.feedbackSample=onePole(delayed,s.feedbackLow,feedbackPole);
                }
                if(model<=3||model==7)
                {
                    delayed=onePole(delayed,s.tone,model==3?triPole[v]:tonePole);
                    // Matched envelope expansion and de-emphasis; the
                    // nonlinear BBD output is intentionally subtle.
                    // Track the returning packet, so a new pick attack cannot
                    // change the gain of audio already travelling through the BBD.
                    const float rectified=onePole(std::abs(delayed),s.returnEnv,envPole);
                    const float expansion=std::sqrt(1.f+4.f*rectified);
                    if(model!=0) delayed=std::tanh(delayed*expansion*1.08f);
                    delayed=onePole(delayed,s.deEmphasis,dePole);
                    delayed=highpass(delayed,s.dcIn,s.dc,dcPole);
                }
                else if(model>=4&&model<=6)
                {
                    delayed=onePole(delayed,s.dacLow,dacPole);
                    delayed=onePole(delayed,s.tone,tonePole);
                    delayed=highpass(delayed,s.dcIn,s.dc,dcDigitalPole);
                }
                else
                {
                    delayed=onePole(delayed,s.tone,tonePole);
                    if(flanger)
                    {
                        delayed=onePole(delayed,s.flPost1,postPole);
                        delayed=onePole(delayed,s.flPost2,postPole);
                    }
                    if(model==9) {const float low=onePole(delayed,s.deEmphasis,mistressPole);delayed=low+(delayed-low)/1.7f;}
                }
                // Different digital architectures: Midiverb uses two complementary
                // moving taps; SPX90 and SPX990 use multiple decorrelated
                // taps with different weighting and modulation distributions.
                // Equal weighting cancels Dimension stereo when the two LFOs swap sides.
                const float weight=model==2?(channels==1?.5f:(v==0?.75f:.25f)):model==3?(v==1?.34f:
                    .33f+(channels==1?0.f:((v==0)==(ch==0)?.23f:-.23f))):flanger?1.f:(model==4?(v==0?.58f:.42f)
                    :(model==5?(v%2==0?1.12f:.88f)/6.f
                    :(model==6?(v%3==0?1.18f:.91f)/6.f:1.f/(float)voicesUsed)));
                wet+=delayed*weight;

                const double modeRate=model>=4?(mode==0?0.78:(mode==1?1.0:1.25)):1.0;
                // Original DMM switch changes oscillator timing; Rate provides a
                // user-adjustable trim around the chorus/vibrato ranges.
                const double dmmLfoHz=(dmmVibrato?2.0:0.35)
                    *juce::jmap((double)juce::jlimit(0.05f,6.f,rate),0.05,6.0,0.5,2.0);
                const double ce2Rate=juce::jmap((double)juce::jlimit(0.05f,6.f,rate),0.05,6.0,0.3,3.5);
                const double dimensionRate=mode<2?0.25:0.5; // SDD-320 service notes: 4 s / 2 s modulation periods.
                // Yamaha manual rate limits: SPX90 0.1-20 Hz, SPX990 0.05-40 Hz.
                const double yamahaRate=model==5
                    ? juce::jmap((double)juce::jlimit(0.05f,6.f,rate),0.05,6.0,0.1,20.0)
                    : juce::jmap((double)juce::jlimit(0.05f,6.f,rate),0.05,6.0,0.05,40.0);
                const double flangerRate=model==8?0.0625*std::pow(160.0,juce::jlimit(0.0,1.0,((double)rate-0.05)/5.95))
                    :(model==9?juce::jmap((double)rate,0.05,6.0,0.05,12.0)
                    :juce::jmap((double)rate,0.05,6.0,0.1,10.0));
                constexpr double ratios[]={.79,1.07,.94,1.21,.88,1.11};
                const double nativeStep=(model==3?rate*(v==0?.72:v==1?.91:1.13):flanger?flangerRate:(model==0?ce2Rate:(model==1?dmmLfoHz:(model==2?dimensionRate:(model==7?junoRate:(model==5||model==6?yamahaRate*(model==6?ratios[v]:1.):(double)(rate*rates[model]*modeRate)))))))/fs;
                if(send && ch==0)send[index].increment[(size_t)v]=nativeStep;
                const double step=receive?receive[index].increment[receive[index].model==model?(size_t)v:0]:nativeStep;
                if(send || (model>=4 && model<=6))
                {
                    // Fractional jitter frequency needs its own continuous phase.
                    s.jitterPhase+=7.13*step;
                    s.jitterPhase-=std::floor(s.jitterPhase);
                }
                s.phase+=step;
                s.phase-=std::floor(s.phase);
            }

            const float wetGain=model==8||model==9?1.f:flanger?0.75f:(model>=5&&model<=6)?0.85f:(model==2?0.72f:1.0f);
            // Chorus retains dry/wet
            // mixing. A DMM's chorus/vibrato switch selects LFO character,
            // rather than necessarily selecting a 100%-wet vibrato output.
            // Always blend with the un-delayed input; no dry-path latency compensation.
            const float dryAmount=1.f-mix;
            buffer.setSample(ch,sample,gain*(dryAmount*dry+mix*wet*wetGain*(model==10&&stereoMonoChorus&&ch==1?-1.f:1.f)));
        }
    }
}
juce::AudioProcessorEditor* ChorusProcessor::createEditor(){return new ChorusEditor(*this);}
void ChorusProcessor::getStateInformation(juce::MemoryBlock& data)
{
    if(auto xml=parameters.copyState().createXml()) copyXmlToBinary(*xml,data);
}
void ChorusProcessor::setStateInformation(const void* data,int size)
{
    if(auto xml=getXmlFromBinary(data,size)){
        auto state=juce::ValueTree::fromXml(*xml);
        if(!state.hasType(parameters.state.getType()))return;
        // Restore missing controls at their defaults even after editing a newer preset.
        if(!state.getChildWithProperty("id","dmmSeparation").isValid()
           || !state.getChildWithProperty("id","b_dmmSeparation").isValid()){
            for(auto param:parameters.copyState()){
                const auto id=param.getProperty("id").toString();
                if(!state.getChildWithProperty("id",id).isValid()){
                    auto* p=parameters.getParameter(id);
                    auto child=param.createCopy();
                    child.setProperty("value",p->convertFrom0to1(p->getDefaultValue()),nullptr);
                    state.appendChild(child,nullptr);
                }
            }
        }
        parameters.replaceState(state);
    }
}
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter(){return new ChorusProcessor();}
