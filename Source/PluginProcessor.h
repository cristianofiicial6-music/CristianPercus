#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <array>
#include <memory>
#include <vector>

namespace cp
{
    constexpr int numVoices = 12;

    struct VoiceInfo { const char* id; const char* name; int note; };
    extern const VoiceInfo voiceInfo[numVoices];

    inline juce::String paramId (const char* base, int voice)
    {
        return juce::String (base) + juce::String (voice);
    }
}

class CristianPercusAudioProcessor : public juce::AudioProcessor
{
public:
    CristianPercusAudioProcessor();
    ~CristianPercusAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "CristianPercus"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 4.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // Golpe desde la interfaz (clic en los pads)
    void triggerFromUI (int voice, int velocity);

    // Carga muestras propias: carpeta/<id_voz>/*.wav  (ver README)
    int loadSamplesFromFolder (const juce::File& root);
    int getSamplesLoaded() const { return samplesLoaded; }

    juce::AudioProcessorValueTreeState apvts;
    std::atomic<float> hitLevel[cp::numVoices];

private:
    struct Layer { juce::AudioBuffer<float> buf; double rate = 44100.0; };
    struct Bank  { std::vector<Layer> layers[cp::numVoices]; };

    struct Hit
    {
        bool active = false;
        int voice = 0;
        int64_t n = 0, life = 0;
        double phase = 0, phase2 = 0, pos = 0, ratio = 1;
        float velN = 0, lp = 0, gL = 1, gR = 1, freqScale = 1, decay = 1;
        float noiseCoef = 0.1f, noiseAmt = 0;
        float bodyEnv = 1, bodyK = 1, noiseEnv = 1, noiseK = 1, pitchEnv = 1, pitchK = 1;
        float ampEnv = 1, ampK = 1, sampAmp = 1;
        const juce::AudioBuffer<float>* buf = nullptr;
    };

    void startHit (int voice, int velocity);
    void renderHits (juce::AudioBuffer<float>& buffer, int start, int num);

    std::array<Hit, 64> hits;
    juce::MidiMessageCollector midiCollector;
    juce::Random rng;
    double sr = 44100.0;

    std::atomic<float>* pVol[cp::numVoices];
    std::atomic<float>* pPan[cp::numVoices];
    std::atomic<float>* pTune[cp::numVoices];
    std::atomic<float>* pDecay[cp::numVoices];
    std::atomic<float>* pTone[cp::numVoices];
    std::atomic<float>* pMaster = nullptr;
    std::atomic<float>* pCurve = nullptr;
    std::atomic<float>* pHuman = nullptr;

    juce::SpinLock bankLock;
    std::shared_ptr<Bank> bank, pending, trash;
    int samplesLoaded = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CristianPercusAudioProcessor)
};
