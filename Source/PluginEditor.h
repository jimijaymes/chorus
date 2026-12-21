#pragma once
#include "PluginProcessor.h"

class ChorusEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit ChorusEditor(ChorusProcessor&);
    ~ChorusEditor() override;
    void paint(juce::Graphics&) override;
    void resized() override;
private:
    struct Style final : juce::LookAndFeel_V4
    {
        void drawRotarySlider(juce::Graphics&, int,int,int,int,float,float,float,juce::Slider&) override;
        void drawComboBox(juce::Graphics&,int,int,bool,int,int,int,int,juce::ComboBox&) override;
        juce::Font getComboBoxFont(juce::ComboBox&) override;
        void positionComboBoxText(juce::ComboBox&,juce::Label&) override;
        void drawButtonBackground(juce::Graphics&,juce::Button&,const juce::Colour&,bool,bool) override;
        juce::Font getTextButtonFont(juce::TextButton&,int) override;
    } style;
    juce::TextButton prevModel{"<"}, nextModel{">"};
    void browse(int);
    juce::TooltipWindow hints{this,600};
    ChorusProcessor& processor;
    juce::ComboBox model, path, sync, swapLfo;
    juce::StringArray modelNames;
    juce::TextButton editA, editB;
    juce::Slider offset;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> offsetLink;
    bool second=false, dual=false, canSync=false, synced=false;
    juce::String stageId(const juce::String&) const;
    void selectStage(bool);
    void bindKnobs();
    std::array<juce::ComboBox,4> options;
    std::array<juce::String,4> optionIds, captions;
    std::array<juce::Slider,15> knobs;
    std::array<juce::String,15> names;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>,15> links;
    std::array<uint32_t,256> history{};
    int historyCount=0;
    int active=-1, lastMode=-1, lastEngine=-1, count=0;
    int value(const juce::String&) const;
    void set(const juce::String&,int);
    void timerCallback() override;
    void rebuild();
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ChorusEditor)
};
