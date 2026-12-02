#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <algorithm>
#include <cmath>

namespace cp
{
    const VoiceInfo voiceInfo[numVoices] = {
        { "cajon_bajo",         "Cajón Bajo",    36 },
        { "cajon_slap",         "Cajón Slap",    38 },
        { "conga_alta_abierta", "Conga Alta",    40 },
        { "conga_alta_slap",    "Conga Slap",    41 },
        { "conga_baja_abierta", "Conga Baja",    43 },
        { "conga_baja_tapada",  "Conga Tapada",  45 },
        { "bongo_hembra",       "Bongó Hembra",  47 },
        { "bongo_macho",        "Bongó Macho",   48 },
        { "shaker",             "Shaker",        50 },
        { "pandereta",          "Pandereta",     52 },
        { "cowbell",            "Cencerro",      53 },
        { "claves",             "Claves",        55 }
    };
}

namespace
{
    // Modelo sintético de respaldo (se usa si no hay muestras cargadas)
    struct SynthDef
    {
        float f0, fEnd, pitchTau, bodyAmt, bodyTau, partRatio, partAmt;
        float noiseAmt, noiseTau; bool noiseHP; float noiseCoef;
    };

    const SynthDef defs[cp::numVoices] = {
        { 115,  62, 0.035f, 1.0f,  0.20f, 2.1f,   0.15f, 0.30f, 0.045f, false, 0.12f }, // cajón bajo
        { 190, 150, 0.020f, 0.35f, 0.07f, 2.7f,   0.30f, 0.90f, 0.100f, true,  0.25f }, // cajón slap
        { 430, 340, 0.030f, 0.9f,  0.38f, 2.4f,   0.25f, 0.25f, 0.030f, true,  0.30f }, // conga alta
        { 520, 470, 0.010f, 0.3f,  0.10f, 2.6f,   0.40f, 0.90f, 0.080f, true,  0.15f }, // conga slap
        { 290, 225, 0.035f, 1.0f,  0.48f, 2.3f,   0.20f, 0.25f, 0.030f, true,  0.30f }, // conga baja
        { 270, 250, 0.020f, 0.8f,  0.09f, 2.0f,   0.10f, 0.25f, 0.020f, true,  0.30f }, // conga tapada
        { 560, 470, 0.020f, 0.9f,  0.24f, 2.5f,   0.30f, 0.30f, 0.025f, true,  0.25f }, // bongó hembra
        { 410, 340, 0.020f, 0.9f,  0.28f, 2.5f,   0.30f, 0.30f, 0.025f, true,  0.25f }, // bongó macho
        {   0,   0, 1.000f, 0.0f,  0.01f, 1.0f,   0.00f, 1.00f, 0.090f, true,  0.05f }, // shaker
        {4200,4200, 1.000f, 0.12f, 0.22f, 1.37f,  0.60f, 0.80f, 0.280f, true,  0.06f }, // pandereta
        { 545, 545, 1.000f, 0.9f,  0.35f, 1.504f, 0.80f, 0.03f, 0.020f, true,  0.20f }, // cencerro
        {2400,2300, 0.020f, 0.9f,  0.06f, 1.5f,   0.20f, 0.10f, 0.010f, true,  0.20f }  // claves
    };

    juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
    {
        using namespace juce;
        AudioProcessorValueTreeState::ParameterLayout layout;

        for (int i = 0; i < cp::numVoices; ++i)
        {
            const auto name = String::fromUTF8 (cp::voiceInfo[i].name);
            const float defPan = jmap ((float) i, 0.f, (float) (cp::numVoices - 1), -0.4f, 0.4f);

            layout.add (std::make_unique<AudioParameterFloat> (ParameterID { cp::paramId ("vol", i), 1 },   name + " Vol",   NormalisableRange<float> (0.f, 1.5f, 0.001f), 1.f));
            layout.add (std::make_unique<AudioParameterFloat> (ParameterID { cp::paramId ("pan", i), 1 },   name + " Pan",   NormalisableRange<float> (-1.f, 1.f, 0.001f), defPan));
            layout.add (std::make_unique<AudioParameterFloat> (ParameterID { cp::paramId ("tune", i), 1 },  name + " Tune",  NormalisableRange<float> (-12.f, 12.f, 0.01f), 0.f));
            layout.add (std::make_unique<AudioParameterFloat> (ParameterID { cp::paramId ("decay", i), 1 }, name + " Decay", NormalisableRange<float> (0.2f, 2.f, 0.001f), 1.f));
            layout.add (std::make_unique<AudioParameterFloat> (ParameterID { cp::paramId ("tone", i), 1 },  name + " Tone",  NormalisableRange<float> (0.f, 1.f, 0.001f), 0.5f));
        }

        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "master", 1 }, "Master",       NormalisableRange<float> (0.f, 1.5f, 0.001f), 0.9f));
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "vcurve", 1 }, "Velocity",     NormalisableRange<float> (0.5f, 2.f, 0.001f), 1.f));
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "human", 1 },  "Humanize",     NormalisableRange<float> (0.f, 1.f, 0.001f), 0.3f));
        return layout;
    }
}

//==============================================================================
CristianPercusAudioProcessor::CristianPercusAudioProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "CristianPercus", createLayout())
{
    for (int i = 0; i < cp::numVoices; ++i)
    {
        pVol[i]   = apvts.getRawParameterValue (cp::paramId ("vol", i));
        pPan[i]   = apvts.getRawParameterValue (cp::paramId ("pan", i));
        pTune[i]  = apvts.getRawParameterValue (cp::paramId ("tune", i));
        pDecay[i] = apvts.getRawParameterValue (cp::paramId ("decay", i));
        pTone[i]  = apvts.getRawParameterValue (cp::paramId ("tone", i));
        hitLevel[i].store (0.f);
    }
    pMaster = apvts.getRawParameterValue ("master");
    pCurve  = apvts.getRawParameterValue ("vcurve");
    pHuman  = apvts.getRawParameterValue ("human");

    auto defaultDir = juce::File::getSpecialLocation (juce::File::userMusicDirectory)
                          .getChildFile ("CristianPercus").getChildFile ("Samples");
    if (defaultDir.isDirectory())
        loadSamplesFromFolder (defaultDir);
}

bool CristianPercusAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void CristianPercusAudioProcessor::prepareToPlay (double sampleRate, int)
{
    sr = sampleRate;
    midiCollector.reset (sampleRate);
    for (auto& h : hits) h.active = false;
}

//==============================================================================
void CristianPercusAudioProcessor::triggerFromUI (int voice, int velocity)
{
    if (voice < 0 || voice >= cp::numVoices) return;
    auto m = juce::MidiMessage::noteOn (1, cp::voiceInfo[voice].note, (juce::uint8) juce::jlimit (1, 127, velocity));
    m.setTimeStamp (juce::Time::getMillisecondCounterHiRes() * 0.001);
    midiCollector.addMessageToQueue (m);
}

void CristianPercusAudioProcessor::startHit (int voice, int velocity)
{
    hitLevel[voice].store (velocity / 127.f);

    const float hum = pHuman->load();
    float velN = std::pow ((float) velocity / 127.f, pCurve->load());
    velN *= 1.f + (rng.nextFloat() - 0.5f) * 0.2f * hum;
    velN = juce::jlimit (0.f, 1.2f, velN);

    Hit* h = nullptr;
    for (auto& x : hits) if (! x.active) { h = &x; break; }
    if (h == nullptr) { h = &hits[0]; for (auto& x : hits) if (x.n > h->n) h = &x; }

    *h = Hit{};
    h->active = true;
    h->voice = voice;
    h->velN = velN;
    h->decay = pDecay[voice]->load();

    const float semis = pTune[voice]->load() + (rng.nextFloat() - 0.5f) * 0.3f * hum + 0.35f * velN;
    h->freqScale = std::pow (2.f, semis / 12.f);

    const float gain = pVol[voice]->load() * pMaster->load();
    const float angle = (pPan[voice]->load() + 1.f) * juce::MathConstants<float>::pi * 0.25f;
    h->gL = std::cos (angle) * 1.4142f * gain;
    h->gR = std::sin (angle) * 1.4142f * gain;

    // ¿Hay muestras reales para esta voz?
    if (bank != nullptr && ! bank->layers[voice].empty())
    {
        auto& L = bank->layers[voice];
        const int idx = juce::jmin ((int) L.size() - 1, (int) (velN * (float) L.size()));
        h->buf = &L[(size_t) idx].buf;
        h->ratio = L[(size_t) idx].rate / sr * h->freqScale;
        h->sampAmp = L.size() > 1 ? (0.5f + 0.5f * velN) : velN;
        h->ampK = std::exp (-1.f / (4.f * h->decay * (float) sr));
        return;
    }

    // Respaldo sintético
    const auto& d = defs[voice];
    const float tone = pTone[voice]->load();
    const float s = (float) sr;
    h->bodyK  = std::exp (-1.f / (d.bodyTau  * h->decay * s));
    h->noiseK = std::exp (-1.f / (d.noiseTau * h->decay * s));
    h->pitchK = std::exp (-1.f / (d.pitchTau * s));
    h->noiseCoef = juce::jlimit (0.005f, 0.95f, d.noiseHP ? d.noiseCoef / (0.5f + tone) : d.noiseCoef * (0.5f + tone));
    h->noiseAmt  = d.noiseAmt * (0.4f + 1.2f * tone) * (0.5f + 0.5f * velN);
    const float tau = juce::jmax (d.bodyAmt > 0 ? d.bodyTau : 0.f, d.noiseTau);
    h->life = (int64_t) (s * 7.f * tau * h->decay);
}

void CristianPercusAudioProcessor::renderHits (juce::AudioBuffer<float>& buffer, int start, int num)
{
    if (num <= 0) return;
    auto* outL = buffer.getWritePointer (0);
    auto* outR = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : nullptr;
    const float twoPi = juce::MathConstants<float>::twoPi;
    const float invAtk = 1.f / (0.0008f * (float) sr);

    for (auto& h : hits)
    {
        if (! h.active) continue;

        for (int i = start; i < start + num; ++i)
        {
            float sL = 0.f, sR = 0.f;

            if (h.buf != nullptr)
            {
                const int ip = (int) h.pos;
                if (ip + 1 >= h.buf->getNumSamples() || h.ampEnv < 0.0005f) { h.active = false; break; }
                const float fr = (float) (h.pos - ip);
                const auto* l = h.buf->getReadPointer (0);
                const auto* r = h.buf->getNumChannels() > 1 ? h.buf->getReadPointer (1) : l;
                const float a = h.sampAmp * h.ampEnv;
                sL = (l[ip] + fr * (l[ip + 1] - l[ip])) * a;
                sR = (r[ip] + fr * (r[ip + 1] - r[ip])) * a;
                h.pos += h.ratio;
                h.ampEnv *= h.ampK;
            }
            else
            {
                const auto& d = defs[h.voice];
                float body = 0.f;
                if (d.bodyAmt > 0.f)
                {
                    const float f = (d.fEnd + (d.f0 - d.fEnd) * h.pitchEnv) * h.freqScale;
                    body = (std::sin ((float) h.phase) + d.partAmt * std::sin ((float) h.phase2)) * h.bodyEnv * d.bodyAmt;
                    h.phase  += twoPi * f / (float) sr;
                    h.phase2 += twoPi * f * d.partRatio / (float) sr;
                    if (h.phase > 1000.0) { h.phase = std::fmod (h.phase, (double) twoPi); h.phase2 = std::fmod (h.phase2, (double) twoPi); }
                    h.bodyEnv *= h.bodyK;
                    h.pitchEnv *= h.pitchK;
                }
                const float w = rng.nextFloat() * 2.f - 1.f;
                h.lp += h.noiseCoef * (w - h.lp);
                const float nz = (d.noiseHP ? (w - h.lp) : h.lp * 3.f) * h.noiseEnv * h.noiseAmt;
                h.noiseEnv *= h.noiseK;

                const float atk = juce::jmin (1.f, (float) h.n * invAtk);
                sL = sR = (body + nz) * h.velN * 0.7f * atk;

                if (++h.n > h.life) { h.active = false; break; }
            }

            outL[i] += sL * h.gL;
            if (outR != nullptr) outR[i] += sR * h.gR;
            if (h.buf != nullptr) ++h.n;
        }
    }
}

void CristianPercusAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    buffer.clear();
    const int numSamples = buffer.getNumSamples();

    // Cambio de banco de muestras (sin bloquear el hilo de audio)
    if (bankLock.tryEnter())
    {
        if (pending != nullptr)
        {
            for (auto& h : hits) h.active = false;
            trash = std::move (bank);
            bank = std::move (pending);
            pending = nullptr;
        }
        bankLock.exit();
    }

    midiCollector.removeNextBlockOfMessages (midi, numSamples);

    int pos = 0;
    for (const auto meta : midi)
    {
        const int p = juce::jlimit (pos, numSamples, meta.samplePosition);
        renderHits (buffer, pos, p - pos);
        pos = p;

        const auto m = meta.getMessage();
        if (m.isNoteOn())
        {
            for (int v = 0; v < cp::numVoices; ++v)
                if (cp::voiceInfo[v].note == m.getNoteNumber()) { startHit (v, m.getVelocity()); break; }
        }
        else if (m.isAllNotesOff() || m.isAllSoundOff())
        {
            for (auto& h : hits) h.active = false;
        }
    }
    renderHits (buffer, pos, numSamples - pos);
}

//==============================================================================
int CristianPercusAudioProcessor::loadSamplesFromFolder (const juce::File& root)
{
    juce::AudioFormatManager fm;
    fm.registerBasicFormats();

    auto nb = std::make_shared<Bank>();
    int total = 0;

    for (int v = 0; v < cp::numVoices; ++v)
    {
        auto dir = root.getChildFile (cp::voiceInfo[v].id);
        if (! dir.isDirectory()) continue;

        auto files = dir.findChildFiles (juce::File::findFiles, false, "*.wav;*.aif;*.aiff;*.flac");
        std::sort (files.begin(), files.end(), [] (const juce::File& a, const juce::File& b)
                   { return a.getFileName().compareNatural (b.getFileName()) < 0; });

        for (auto& f : files)
        {
            std::unique_ptr<juce::AudioFormatReader> r (fm.createReaderFor (f));
            if (r == nullptr || r->lengthInSamples <= 0 || r->lengthInSamples > (juce::int64) (r->sampleRate * 12)) continue;

            Layer layer;
            layer.rate = r->sampleRate;
            layer.buf.setSize (juce::jmin (2, (int) r->numChannels), (int) r->lengthInSamples);
            r->read (&layer.buf, 0, (int) r->lengthInSamples, 0, true, layer.buf.getNumChannels() > 1);
            nb->layers[v].push_back (std::move (layer));
            ++total;
        }
    }

    {
        juce::SpinLock::ScopedLockType sl (bankLock);
        trash.reset();
        pending = nb;
    }

    apvts.state.setProperty ("samplePath", root.getFullPathName(), nullptr);
    samplesLoaded = total;
    return total;
}

//==============================================================================
juce::AudioProcessorEditor* CristianPercusAudioProcessor::createEditor()
{
    return new CristianPercusAudioProcessorEditor (*this);
}

void CristianPercusAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void CristianPercusAudioProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
        {
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
            const auto path = apvts.state.getProperty ("samplePath").toString();
            if (path.isNotEmpty() && juce::File (path).isDirectory())
                loadSamplesFromFolder (juce::File (path));
        }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new CristianPercusAudioProcessor();
}
