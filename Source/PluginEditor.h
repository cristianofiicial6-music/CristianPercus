#pragma once
#include "PluginProcessor.h"

// Aspecto de potenciómetro metálico con aguja naranja
class CristianKnobLAF : public juce::LookAndFeel_V4
{
public:
    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;
};

class CristianPercusAudioProcessorEditor : public juce::AudioProcessorEditor,
                                           private juce::Timer
{
public:
    explicit CristianPercusAudioProcessorEditor (CristianPercusAudioProcessor&);
    ~CristianPercusAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    void timerCallback() override;
    void selectVoice (int v);

    using Att = juce::AudioProcessorValueTreeState::SliderAttachment;

    CristianPercusAudioProcessor& proc;
    CristianKnobLAF laf;

    int selected = 0;
    float flash[cp::numVoices] {};
    juce::Rectangle<float> padBounds[cp::numVoices];

    juce::Slider knobs[5], globals[3];
    std::unique_ptr<Att> att[5], gatt[3];

    juce::TextButton loadButton { juce::String::fromUTF8 ("Cargar muestras...") };
    juce::Label status;
    std::unique_ptr<juce::FileChooser> chooser;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CristianPercusAudioProcessorEditor)
};
