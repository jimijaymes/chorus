#pragma once
#include <JuceHeader.h>
#include <array>
#include <vector>

class ChorusProcessor final : public juce::AudioProcessor, private juce::Timer
{
public:
    ChorusProcessor();
    ~ChorusProcessor() override {stopTimer();}
    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    bool isBusesLayoutSupported(const BusesLayout&) const override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Ultimate Chorus Collection"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return dual && dual->load()>.5f ? 0.30 : 0.15; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return "Default"; }
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;
    juce::AudioProcessorValueTreeState parameters;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

private:
    struct PhaseFrame {
        std::array<double,6> phase{}, jitter{}, increment{};
        int model = -1;
    };
    struct Stage {
        struct Input {
            std::atomic<float>* model = nullptr;
            std::atomic<float>* monoStereo = nullptr;
            std::atomic<float>* mode = nullptr;
            std::atomic<float>* junoMode = nullptr;
            std::atomic<float>* dmmSeparation = nullptr;
            std::atomic<float>* dmmDelay = nullptr;
            std::atomic<float>* dmmShortDelay = nullptr;
            std::atomic<float>* dmmMode = nullptr;
            std::atomic<float>* dmmEngine = nullptr;
            std::atomic<float>* dmmFeedback = nullptr;
            std::atomic<float>* rate = nullptr;
            std::atomic<float>* depth = nullptr;
            std::atomic<float>* mix = nullptr;
            std::atomic<float>* width = nullptr;
            std::atomic<float>* drive = nullptr;
            std::atomic<float>* flangeManual = nullptr;
            std::atomic<float>* flangeFeedback = nullptr;
            std::atomic<float>* level = nullptr;
            std::atomic<float>* ceDepthMod = nullptr;
            std::atomic<float>* bfDepthMod = nullptr;
            std::atomic<float>* polySweepFilter = nullptr;
            std::atomic<float>* studio = nullptr;
            std::atomic<float>* studioRate = nullptr;
            std::atomic<float>* studioDepth = nullptr;
            std::atomic<float>* varispeed = nullptr;
        } params;
        void bind(juce::AudioProcessorValueTreeState&, const juce::String&);
        void prepare(double sampleRate, uint32_t seed);
        void resetHistory();
        void process(juce::AudioBuffer<float>&, int begin, int end, bool useStudio,
                     PhaseFrame* send, const PhaseFrame* receive, double offset, bool invert);
        // 1.28 s of first-tap times, packed in microseconds. The editor reads
        // snapshots only. The audio callback never waits for a reader.
        struct Sweep {
            static_assert(std::atomic<uint32_t>::is_always_lock_free);
            std::array<std::atomic<uint32_t>,256> points{};
            std::atomic<uint32_t> cursor{0};
            int countdown=0, period=240;
            float left=0.f;
            void clear(){ countdown=0; cursor.store(0,std::memory_order_release); }
            bool due(){
                if(countdown>0){--countdown;return false;}
                countdown=period-1;
                return true;
            }
            void push(float l,float r){
                auto us=[](float t){return uint32_t(juce::jlimit(0.f,65535.f,t*1000.f+.5f));};
                const auto pos=cursor.load(std::memory_order_relaxed);
                points[pos&255].store(us(l)|(us(r)<<16),std::memory_order_relaxed);
                cursor.store(pos+1,std::memory_order_release);
            }
            void record(int channel,int count,float ms){
                if(channel==0)left=ms;
                if(channel+1==count)push(left,ms);
            }
        } sweep;
        uint32_t randomSeed = 0;
        double phaseShift = 0.;
        float polarity = 1.f;
        bool wasLinked = false;
        struct Voice
        {
            std::vector<float> delay;
            // Clocked BBD charge-transfer storage, independent of the host rate.
            // One cell corresponds to one complete two-phase clock period.
            std::vector<float> bbd;
            int bbdWrite=0;
            double clockPhase=0.0;
            double digitalPhase=0.0;
            float previousDigital=0.f,digitalHeld=0.0f;
            float heldBbd=0.0f, previousBbd=0.0f;
            float bbdCharge=0.0f, bbdInput=0.f, adcPrevious=0.f, dither=0.f, returnEnv=0.f;
            int write = 0, valid=0, bbdValid=0;
            void clearHistory();
            double phase = 0.0, jitterPhase = 0.0;
            float dc = 0.0f, dcIn = 0.0f, tone = 0.0f, comp = 0.0f, pre = 0.0f;
            float preDcIn=0,preDc=0,env=0,antiAlias=0,deEmphasis=0,adcLow=0,dacLow=0;
            float feedbackSample=0,feedbackLow=0;
            float flPre1=0,flPre2=0,flPost1=0,flPost2=0,flHpIn=0,flHpOut=0;
            uint32_t rng=0x91e10da5u;
            float read(float delaySamples) const;
            void push(float sample);
            void reset(int size);
        };
        std::array<std::array<Voice, 6>, 2> voices;
        std::array<Voice,2> studio;
        struct Transport {
            std::vector<double> travel;
            double distance=0., velocity=1., phase=1., rateScale=1., target=0., start=0.;
            int oldest=0, write=0, intervals=0;
            uint32_t seed=1;
            void reset(double gap, uint32_t initialSeed);
            double step(double gap,double command,double depth,double increment,double inertia);
        };
        Transport transport;
        std::array<double,6> studioControls{};
        bool studioReady=false;
        int previousLine=-1;
        std::array<float,12> controls{}, destination{}, slope{};
        std::array<int,12> remaining{};
        void renderStudio(juce::AudioBuffer<float>&, int channels, int begin, int end, float width, float mix, float gain);
        double fs = 48000.0;
    };
    Stage a, b;
    std::array<PhaseFrame,256> clockFrames{};
    std::atomic<int> centreSamples{0};
    std::atomic<float> *dual=nullptr, *linked=nullptr, *offsetDegrees=nullptr, *swapLfo=nullptr;
    bool wasDual=false;
    int currentLatency() const;
    void timerCallback() override;
public:
    int readSweep(bool second,std::array<uint32_t,256>& out) const {
        const auto& scope=second?b.sweep:a.sweep;
        const auto end=scope.cursor.load(std::memory_order_acquire);
        const auto count=juce::jmin(end,uint32_t(256));
        for(uint32_t i=0;i<count;++i)
            out[i]=scope.points[(end-count+i)&255].load(std::memory_order_relaxed);
        return (int)count;
    }
private:
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ChorusProcessor)
};
