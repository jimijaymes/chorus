#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cmath>

namespace {
constexpr double pi=3.14159265358979323846;
float clampf(float x,float lo,float hi) {return juce::jlimit(lo,hi,x);}
float onePole(float x,float& state,float hz,double sr)
{
    const float a=std::exp(-2.0f*(float)pi*hz/(float)sr);
    state=a*state+(1.0f-a)*x; return state;
}
float highpass(float x,float& lastIn,float& lastOut,float hz,double sr)
{
    const float a=std::exp(-2.0f*(float)pi*hz/(float)sr);
    const float y=a*(lastOut+x-lastIn); lastIn=x; lastOut=y; return y;
}
}
void ChorusProcessor::Voice::reset(int size)
{
    delay.assign((size_t)size,0.0f);
    bbd.assign(4096,0.0f);
    clearHistory();
}
void ChorusProcessor::Voice::clearHistory()
{
    // Invalidate old packets without clearing or resizing buffers in processBlock.
    valid=bbdValid=0;
    bbdWrite=0; clockPhase=0.0; digitalPhase=0.0; digitalHeld=0.0f; heldBbd=previousBbd=bbdCharge=bbdInput=0.0f;
    adcPrevious=dither=returnEnv=0.f;
    write=0; phase=jitterPhase=0.0; dc=dcIn=tone=comp=pre=preDcIn=preDc=env=antiAlias=deEmphasis=adcLow=dacLow=feedbackSample=feedbackLow=flPre1=flPre2=flPost1=flPost2=flHpIn=flHpOut=0.0f; rng=0x91e10da5u;
}
float ChorusProcessor::Voice::read(float delaySamples) const
{
    const int n=(int)delay.size();
    if(n<4 || !std::isfinite(delaySamples)) return 0.0f;
    const float p=(float)write-clampf(delaySamples,1.0f,(float)n-3.0f);
    const int i=(int)std::floor(p); const float frac=p-(float)i;
    const auto at=[&](int index) {index%=n; if(index<0) index+=n; return index<valid?delay[(size_t)index]:0.f;};
    // Cubic Hermite interpolation keeps moving-delay pitch modulation smooth.
    const float a=at(i-1),b=at(i),c=at(i+1),d=at(i+2);
    const float c0=b,c1=0.5f*(c-a),c2=a-2.5f*b+2.0f*c-0.5f*d,c3=0.5f*(d-a)+1.5f*(b-c);
    return ((c3*frac+c2)*frac+c1)*frac+c0;
}
void ChorusProcessor::Voice::push(float x)
{
    if(delay.empty()) return;
    if(valid<(int)delay.size()) ++valid;
    delay[(size_t)write]=std::isfinite(x)?x:0.0f; write=(write+1)%(int)delay.size();
}
juce::AudioProcessorValueTreeState::ParameterLayout ChorusProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    using F=juce::AudioParameterFloat; using C=juce::AudioParameterChoice;
    l.add(std::make_unique<C>(juce::ParameterID{"model",1},"Model",juce::StringArray{"CE-2 BBD","Deluxe Memory Man BBD","Dimension-style","Tri-Chorus","Midiverb II Chorus","SPX90 Symphonic","SPX990 Symphonic","Juno-60 Chorus","Boss BF-2 Flanger","Deluxe Electric Mistress","EHX Polychorus"},0));
    l.add(std::make_unique<C>(juce::ParameterID{"monoStereo",1},"Mono Chorus Output",juce::StringArray{"Original Mono","Stereo (Opposite LFO)"},0));
    l.add(std::make_unique<C>(juce::ParameterID{"mode",1},"Algorithm Mode",juce::StringArray{"Mode 1","Mode 2","Mode 3","Mode 4"},0));
    l.add(std::make_unique<C>(juce::ParameterID{"junoMode",1},"Juno Chorus",juce::StringArray{"I","II","I+II"},0));
    l.add(std::make_unique<F>(juce::ParameterID{"dmmDelay",1},"DMM Delay Time",juce::NormalisableRange<float>(19.5f,40.f,0.5f),22.f));
    l.add(std::make_unique<F>(juce::ParameterID{"dmmShortDelay",1},"DMM Short Delay Time",juce::NormalisableRange<float>(5.f,35.f,0.5f),10.f));
    l.add(std::make_unique<C>(juce::ParameterID{"dmmMode",1},"DMM Modulation",juce::StringArray{"Chorus","Vibrato"},0));
    l.add(std::make_unique<C>(juce::ParameterID{"dmmEngine",1},"DMM Engine",juce::StringArray{"Short Modulation","Clocked BBD"},0));
    l.add(std::make_unique<F>(juce::ParameterID{"dmmFeedback",1},"DMM Feedback",juce::NormalisableRange<float>(0.f,0.92f,0.01f),0.0f));
    l.add(std::make_unique<C>(juce::ParameterID{"quality",1},"Quality",juce::StringArray{"Normal","High"},0));
    l.add(std::make_unique<F>(juce::ParameterID{"rate",1},"Rate",juce::NormalisableRange<float>(0.05f,6.0f,0.001f,0.4f),0.8f));
    l.add(std::make_unique<F>(juce::ParameterID{"depth",1},"Depth",juce::NormalisableRange<float>(0.0f,1.0f),0.55f));
    l.add(std::make_unique<F>(juce::ParameterID{"mix",1},"Mix",juce::NormalisableRange<float>(0.0f,1.0f),0.5f));
    l.add(std::make_unique<F>(juce::ParameterID{"width",1},"Width",juce::NormalisableRange<float>(0.0f,1.0f),0.8f));
    l.add(std::make_unique<F>(juce::ParameterID{"tone",1},"Tone",juce::NormalisableRange<float>(0.0f,1.0f),0.5f));
    l.add(std::make_unique<F>(juce::ParameterID{"drive",1},"Drive",juce::NormalisableRange<float>(0.0f,1.0f),0.15f));
    l.add(std::make_unique<F>(juce::ParameterID{"flangeManual",1},"Flanger Manual / Tune",juce::NormalisableRange<float>(0.f,1.f),0.5f));
    l.add(std::make_unique<F>(juce::ParameterID{"flangeFeedback",1},"Flanger Resonance / Color",juce::NormalisableRange<float>(-0.9f,0.9f),0.25f));
    l.add(std::make_unique<F>(juce::ParameterID{"level",1},"Level",juce::NormalisableRange<float>(-18.0f,18.0f),0.0f));
    l.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{"ceDepthMod",1},"CE-2 Depth Mod",false));
    l.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{"bfDepthMod",1},"BF-2 Depth Mod",false));
    l.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{"polySweepFilter",1},"Polychorus Sweep Filter",false));
    // A separate bank preserves the 11 original normalized model automation positions.
    l.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{"studio",1},"Studio bank",false));
    l.add(std::make_unique<F>(juce::ParameterID{"speedOffset",1},"Tape speed offset (%)",juce::NormalisableRange<float>(0.f,.3f,.001f),.15f));
    l.add(std::make_unique<F>(juce::ParameterID{"randomDepth",1},"Random depth",juce::NormalisableRange<float>(0.f,1.f,.001f),0.f));
    return l;
}
ChorusProcessor::ChorusProcessor()
: AudioProcessor(BusesProperties().withInput("Input",juce::AudioChannelSet::stereo(),true).withOutput("Output",juce::AudioChannelSet::stereo(),true)),
  parameters(*this,nullptr,"CHORUS",createLayout()) { startTimerHz(30); }
void ChorusProcessor::timerCallback()
{
    const int requested=requestedLatency.load();
    if(requested!=getLatencySamples())setLatencySamples(requested);
}
bool ChorusProcessor::isBusesLayoutSupported(const BusesLayout& l) const
{
    return l.getMainOutputChannelSet()==l.getMainInputChannelSet() &&
        (l.getMainOutputChannelSet()==juce::AudioChannelSet::mono() || l.getMainOutputChannelSet()==juce::AudioChannelSet::stereo());
}
void ChorusProcessor::prepareToPlay(double sr,int)
{
    fs=juce::jmax(8000.0,sr);
    for(auto& channel:voices) for(auto& voice:channel) voice.reset((int)(fs*0.85)+16);
    for(auto& line:studio) line.reset((int)(fs*0.08)+16);
    centre=(int)std::round(fs*.020);
    requestedLatency=parameters.getRawParameterValue("studio")->load()>.5f?centre:0;
    setLatencySamples(requestedLatency.load());
    studioReady=false;
    previousLine=-1;
}

void ChorusProcessor::renderStudio(juce::AudioBuffer<float>& buffer,int channels,float width,float mix,float gain)
{
    const std::array<double,5> target{.01*parameters.getRawParameterValue("speedOffset")->load(),
        parameters.getRawParameterValue("randomDepth")->load(),width,mix,gain};
    if(!studioReady)
    {
        studioControls=target;
        reels={};
        reels[0].phase=reels[1].phase=.002*fs;
        reels[0].seed=0x614ec3u;
        reels[1].seed=0x8c2b37u;
        studioReady=true;
    }
    const double smoothing=1.-std::exp(-1./(.025*fs));
    // Both tapes begin in sync. Each reads 1 +/- speed input samples per
    // output sample. Position is accumulated, never inferred from an LFO.
    const double travel=.016*fs;
    const double join=.00008*fs;
    for(int i=0;i<buffer.getNumSamples();++i)
    {
        for(size_t j=0;j<target.size();++j)
            studioControls[j]+=smoothing*(target[j]-studioControls[j]);
        const auto [speed,depth,spread,amount,level]=studioControls;
        float delay[2],alternate[2],fade[2];
        for(size_t j=0;j<2;++j)
        {
            auto& reel=reels[j];
            if(reel.randomPhase>=1. || (reel.from==0. && reel.to==0.))
            {
                reel.randomPhase-=std::floor(reel.randomPhase);
                reel.from=reel.to;
                reel.seed=reel.seed*1664525u+1013904223u;
                reel.to=reel.seed/2147483648.-1.;
            }
            const double x=reel.randomPhase;
            const double wander=reel.from+(reel.to-reel.from)*x*x*(3.-2.*x);
            reel.randomPhase+=(j==0?.83:.67)/fs;
            const double sign=j==0?-1.:1.;
            delay[j]=(float)(centre+sign*reel.phase);
            alternate[j]=(float)(centre+sign*(reel.phase-travel));
            // Bounded live buffer only. Bring the next take in over a short
            // overlap at the boundary, instead of mixing read heads throughout.
            const double t=juce::jlimit(0.,1.,(reel.phase-travel)/join);
            fade[j]=(float)(t*t*(3.-2.*t));
            reel.phase+=speed*(1.+.65*depth*wander);
            if(reel.phase>=travel+join)reel.phase-=travel;
        }
        for(int ch=0;ch<channels;++ch)
        {
            auto& line=studio[(size_t)ch];
            auto take=[&](size_t j){
                const float y=line.read(delay[j]);
                return fade[j]==0.f?y:y+fade[j]*(line.read(alternate[j])-y);
            };
            const float side=channels==1?0.f:(float)(ch==0?spread:-spread);
            const float wet=(.5f+.5f*side)*take(0)+(.5f-.5f*side)*take(1);
            const float centreTap=line.read((float)centre);
            line.push(buffer.getSample(ch,i));
            buffer.setSample(ch,i,(float)(level*((1.-amount)*centreTap+amount*wet)));
        }
    }
}
void ChorusProcessor::processBlock(juce::AudioBuffer<float>& buffer,juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int channels=juce::jmin(buffer.getNumChannels(),2);
    if(channels<=0 || voices[0][0].delay.empty()) return;
    const int model=juce::jlimit(0,10,(int)*parameters.getRawParameterValue("model"));
    const float rate=parameters.getRawParameterValue("rate")->load();
    const float depth=*parameters.getRawParameterValue("depth");
    const float mix=*parameters.getRawParameterValue("mix");
    const float width=*parameters.getRawParameterValue("width");
    
    const float drive=parameters.getRawParameterValue("drive")->load(); // DMM preamp gain only.
    const float gain=juce::Decibels::decibelsToGain(parameters.getRawParameterValue("level")->load());
    const bool studioSelected=parameters.getRawParameterValue("studio")->load()>.5f;
    requestedLatency=studioSelected?centre:0;
    if(studioSelected)
    {
        previousLine=-1;
        return renderStudio(buffer,channels,width,mix,gain);
    }
    studioReady=false;
    // Keep the short studio history current when switching banks.
    for(int ch=0;ch<channels;++ch)
        for(int i=0;i<buffer.getNumSamples();++i) studio[(size_t)ch].push(buffer.getSample(ch,i));
    const int mode=juce::jlimit(0,3,(int)*parameters.getRawParameterValue("mode"));
    const bool stereoMonoChorus=parameters.getRawParameterValue("monoStereo")->load()>.5f;
    const bool flanger=model>=8;
    const bool ceMod=*parameters.getRawParameterValue("ceDepthMod")>.5f, bfMod=*parameters.getRawParameterValue("bfDepthMod")>.5f, polyFilter=*parameters.getRawParameterValue("polySweepFilter")>.5f;
    const int voicesUsed=(model==7||flanger)?1:(model==3?3:(model>=5?6:(model==2?2:(model==4?2:1))));
    const int junoMode=juce::jlimit(0,2,(int)parameters.getRawParameterValue("junoMode")->load());
    const float dmmDelay=parameters.getRawParameterValue("dmmDelay")->load();
    const float dmmShortDelay=parameters.getRawParameterValue("dmmShortDelay")->load();
    const bool dmmVibrato=parameters.getRawParameterValue("dmmMode")->load()>.5f;
    const bool dmmShort=parameters.getRawParameterValue("dmmEngine")->load()<0.5f;
    const int lineId=model==1&&dmmShort?11:model==10&&mode>=2?12:model;
    if(previousLine!=lineId)
    {
        for(auto& channel:voices) for(auto& voice:channel) voice.clearHistory();
        previousLine=lineId;
    }
    const float dmmFeedback=parameters.getRawParameterValue("dmmFeedback")->load();
    const float flangeManual=parameters.getRawParameterValue("flangeManual")->load();
    const float flangeFeedback=parameters.getRawParameterValue("flangeFeedback")->load();
    const float baseMs[]={512000.f/131000.f,260.0f,8.0f,11.0f,18.0f,21.0f,19.0f,7.5f};
    const float sweepMs[]={0.85f,2.2f,0.65f,3.5f,3.0f,4.0f,3.2f,1.1f};
    const float rates[]={0.55f,1.0f,0.45f,0.72f,0.48f,0.31f,0.34f,1.0f};
    const float bandwidth[]={6500.0f,4300.0f,6700.0f,8000.0f,5300.0f,10500.0f,14500.0f,7000.f};
    for(int sample=0;sample<buffer.getNumSamples();++sample)
    {
        for(int ch=0;ch<channels;++ch)
        {
            const float dry=buffer.getSample(ch,sample);
            float wet=0.0f;
            for(int v=0;v<voicesUsed;++v)
            {
                auto& s=voices[(size_t)ch][(size_t)v];
                const double phaseOffset=(model==3||model>=5||model==2)?(double)v/(double)voicesUsed:(model==4&&v==1?0.5:0.0);
                // Linked modulation uses the same LFO on both channels;
                // optional stereo puts the right channel 180 degrees out of phase.
                const double stereoOffset=(model<=1||(flanger&&model!=10))
                    ? ((stereoMonoChorus && ch==1)?0.5:0.0)
                    : (model==7?(junoMode==2?0.0:(ch==1?0.5:0.0)):((ch==1)?width*(model==2?0.5:0.25):0.0));
                // Separate phase accumulators per voice/channel allow independent architecture and stable stereo offsets.
                const double phase=s.phase+phaseOffset+((model==3||model==10)?0.0:stereoOffset);
                const float sine=(float)std::sin(2.0*pi*phase);
                const float triangle=(float)(1.-4.*std::abs(phase-.25-std::floor(phase+.25)));
                // DMM switch changes LFO timing, not the oscillator waveform.
                const float lfo=(model==0||model==1||model==7)?triangle:(model==2?(0.75f*sine+0.25f*triangle):sine);
                const float jitter=(model>=4&&model<=6)?0.035f*std::sin((float)((s.jitterPhase+phaseOffset+stereoOffset)*2.0*pi)):0.0f;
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
                const float dmmBase=dmmShort?dmmShortDelay:dmmDelay;
                const float dmmSweep=2.2f*depth; // Provisional maximum excursion; not measured from hardware. // LFO controls clock frequency; short mode uses a reduced-stage BBD.
                const float spx990Lfo=model==6?(0.82f*sine+0.18f*static_cast<float>(std::sin(4.0*pi*phase))):lfo;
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
                float input=dry;
                // Independent analogue front-ends: CE-2 BBD, DMM preamp/BBD,
                // and Dimension BBD. These are informed approximations, not SPICE.
                if(model<=3||model==7)
                {
                    const float preHz=model==0?1050.f:(model==1?760.f:(model==7?1400.f:1200.f));
                    const float preLow=onePole(input,s.pre,preHz,fs);
                    const float emphasized=input+(model==1?.22f:.38f)*(input-preLow);
                    if(model==1) {
                        // Deluxe Memory Man preamp: soft asymmetric 9V-era
                        // analogue gain and AC-coupled signal path.
                        const float preGain=1.2f+3.2f*drive;
                        input=std::tanh(preGain*emphasized+.075f)-std::tanh(.075f);
                        input=highpass(input,s.preDcIn,s.preDc,18.f,fs);
                    } else input=model==0?emphasized:std::tanh(emphasized*1.08f);
                    // Envelope-following compander approximation: compress
                    // before BBD; expansion after delay uses same envelope.
                    const float envelope=onePole(std::abs(input),s.env,model==1?38.f:52.f,fs);
                    const float compGain=1.f/std::sqrt(1.f+4.f*envelope);
                    if(model!=0) input*=compGain;
                    // Clock-limited anti-aliasing before BBD.
                    input=onePole(input,s.antiAlias,model==1?5300.f:(model==7?7000.f:8500.f),fs);
                }
                else if(model>=4&&model<=6)
                {
                    // Model-specific converter input: separate analogue
                    // anti-alias filters, quantisation, and reconstruction.
                    const bool midiverb=model==4;
                    const float adcHz=midiverb?6500.f:(model==5?12000.f:18000.f);
                    input=onePole(input,s.adcLow,adcHz,fs);
                    input=std::tanh(input*(midiverb?1.12f:1.035f));
                    const float steps=midiverb?8192.f:(model==5?16384.f:32768.f); // approximate 13-bit MV-II quantisation
                    // Deterministic triangular dither avoids low-level
                    // quantisation dead zones without a shared random engine.
                    s.rng=s.rng*1664525u+1013904223u;
                    const float d1=(float)((s.rng>>8)&65535u)/65535.f;
                    s.rng=s.rng*1664525u+1013904223u;
                    const float d2=(float)((s.rng>>8)&65535u)/65535.f;
                    if(midiverb) s.dither=(d1-d2)/steps;
                    else input=std::round(input*steps+d1-d2)/steps;
                }
                else if(!flanger) input=onePole(input,s.antiAlias,9000.f,fs);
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
                    const float preCut=model==8?12000.f:(model==9?6500.f:7500.f);
                    input=onePole(input,s.flPre1,preCut,fs);
                    input=onePole(input,s.flPre2,preCut,fs);
                    input=highpass(input,s.flHpIn,s.flHpOut,20.f,fs);
                    // Resonance/Color acts in the feedback loop, before the delay.
                    // Prevent runaway with bounded feedback while preserving polarity.
                    // BF-2 and Polychorus expose bipolar regeneration. Mistress
                    // Color runs from no feedback to positive feedback.
                    const float regen=model==9?.95f*(flangeFeedback+.9f)/1.8f:flangeFeedback;
                    const float loop=input+regen*s.feedbackSample;
                    input=model==8?juce::jlimit(-1.5f,1.5f,loop):std::tanh(loop);
                    if(model==9)
                    {
                        // SAD1024-era Mistress treble pre-emphasis.
                        const float low=onePole(input,s.pre,1500.f,fs);
                        input=low+1.7f*(input-low);
                    }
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
                        clockHz=juce::jlimit(flanger?2500.:3000.,flanger?650000.:240000.,
                                              cells*1000./juce::jmax(.5f,dMs));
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
                        s.bbdWrite=(s.bbdWrite+1)%packets;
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
                        s.digitalHeld=s.read(delaySamples);
                        s.push(std::round((edge+s.dither)*8192.f)/8192.f);
                    }
                    s.adcPrevious=input;
                    delayed=s.digitalHeld;
                }
                else
                {
                    delayed=s.read(delaySamples);
                    s.push(input);
                }
                if(model==1) s.feedbackSample=onePole(delayed,s.feedbackLow,3600.f,fs);
                if(flanger)
                {
                    const float fbCutoff=model==8?8500.f:(model==9?5000.f:5200.f);
                    s.feedbackSample=onePole(delayed,s.feedbackLow,fbCutoff,fs);
                }
                if(model<=3||model==7)
                {
                    const float cutoff=model==3?bandwidth[model]*(.91f+.09f*v):bandwidth[model];
                    delayed=onePole(delayed,s.tone,cutoff,fs);
                    // Matched envelope expansion and de-emphasis; the
                    // nonlinear BBD output is intentionally subtle.
                    // Track the returning packet, so a new pick attack cannot
                    // change the gain of audio already travelling through the BBD.
                    const float rectified=onePole(std::abs(delayed),s.returnEnv,model==1?38.f:52.f,fs);
                    const float expansion=std::sqrt(1.f+4.f*rectified);
                    if(model!=0) delayed=std::tanh(delayed*expansion*1.08f);
                    delayed=onePole(delayed,s.deEmphasis,model==1?4300.f:6200.f,fs);
                    delayed=highpass(delayed,s.dcIn,s.dc,model==1?28.f:55.f,fs);
                }
                else if(model>=4&&model<=6)
                {
                    const bool midiverb=model==4;
                    delayed=onePole(delayed,s.dacLow,midiverb?5700.f:(model==5?11500.f:17000.f),fs);
                    delayed=onePole(delayed,s.tone,bandwidth[model],fs);
                    delayed=highpass(delayed,s.dcIn,s.dc,midiverb?95.f:24.f,fs);
                }
                else
                {
                    delayed=onePole(delayed,s.tone,flanger?(model==8?5500.f:6500.f):bandwidth[model],fs);
                    if(flanger)
                    {
                        const float postCut=model==8?9000.f:(model==9?5200.f:6200.f);
                        delayed=onePole(delayed,s.flPost1,postCut,fs);
                        delayed=onePole(delayed,s.flPost2,postCut,fs);
                    }
                    if(model==9) {const float low=onePole(delayed,s.deEmphasis,1500.f,fs);delayed=low+(delayed-low)/1.7f;}
                }
                // Different digital architectures: Midiverb uses two complementary
                // moving taps; SPX90 and SPX990 use multiple decorrelated
                // taps with different weighting and modulation distributions.
                // Equal weighting cancels Dimension stereo when the two LFOs swap sides.
                const float weight=model==2?(v==0?.75f:.25f):model==3?(v==1?.34f:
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
                const double step=(model==3?rate*(v==0?.72:v==1?.91:1.13):flanger?flangerRate:(model==0?ce2Rate:(model==1?dmmLfoHz:(model==2?dimensionRate:(model==7?junoRate:(model==5||model==6?yamahaRate*(model==6?ratios[v]:1.):(double)(rate*rates[model]*modeRate)))))))/fs;
                if(model>=4 && model<=6)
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
    for(int ch=channels;ch<buffer.getNumChannels();++ch) buffer.clear(ch,0,buffer.getNumSamples());
}
juce::AudioProcessorEditor* ChorusProcessor::createEditor(){return new ChorusEditor(*this);}
void ChorusProcessor::getStateInformation(juce::MemoryBlock& data)
{
    if(auto xml=parameters.copyState().createXml()) copyXmlToBinary(*xml,data);
}
void ChorusProcessor::setStateInformation(const void* data,int size)
{
    if(auto xml=getXmlFromBinary(data,size)) parameters.replaceState(juce::ValueTree::fromXml(*xml));
}
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter(){return new ChorusProcessor();}

