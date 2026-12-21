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
    const juce::String getName() const override { return "Analog Chorus Collection"; }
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
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ChorusProcessor)
};
