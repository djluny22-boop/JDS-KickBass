#include <juce_audio_utils/juce_audio_utils.h>
#include <array>
#include <atomic>
#include "Curves.h"

namespace ids { constexpr auto mix = "mix", rate = "rate", curve = "curve", mode = "mode",
                               offset = "offset", thresh = "thresh"; }
// Longitud de cada ciclo en negras
static constexpr double beatsFor[] { 0.5, 1.0, 2.0, 4.0, 8.0, 16.0 };
static constexpr int numBins = 300;
enum Mode { Sync, Audio, Midi };

class KickBass final : public juce::AudioProcessor
{
public:
    juce::AudioProcessorValueTreeState state;
    std::array<std::atomic<float>, numBins> wave {};
    std::atomic<float> uiPhase { 1.0f };

    KickBass()
        : AudioProcessor (BusesProperties()
              .withInput  ("Input",     juce::AudioChannelSet::stereo(), true)
              .withInput  ("Sidechain", juce::AudioChannelSet::stereo(), false)
              .withOutput ("Output",    juce::AudioChannelSet::stereo(), true)),
          state (*this, nullptr, "JDSKickBass", layout()) {}

    static juce::AudioProcessorValueTreeState::ParameterLayout layout()
    {
        using namespace juce;
        StringArray names;
        for (int i = 1; i <= curves::count; ++i) names.add ("Curva " + String (i));
        return {
            std::make_unique<AudioParameterFloat>  (ParameterID { ids::mix, 1 }, "Mix",
                                                    NormalisableRange<float> (0.0f, 100.0f, 0.1f), 100.0f),
            std::make_unique<AudioParameterChoice> (ParameterID { ids::rate, 1 }, "Rate",
                                                    StringArray { "1/8", "1/4", "1/2", "1", "2", "4" }, 1),
            std::make_unique<AudioParameterChoice> (ParameterID { ids::curve, 1 }, "Curve", names, 0),
            std::make_unique<AudioParameterChoice> (ParameterID { ids::mode, 1 }, "Mode",
                                                    StringArray { "Sync", "Audio", "MIDI" }, 0),
            std::make_unique<AudioParameterFloat>  (ParameterID { ids::offset, 1 }, "Offset",
                                                    NormalisableRange<float> (-50.0f, 50.0f, 1.0f), 0.0f),
            std::make_unique<AudioParameterFloat>  (ParameterID { ids::thresh, 1 }, "Threshold",
                                                    NormalisableRange<float> (-48.0f, 0.0f, 0.1f), -18.0f) };
    }

    bool isBusesLayoutSupported (const BusesLayout& l) const override
    {
        const auto main = l.getMainOutputChannelSet();
        if (main != l.getMainInputChannelSet()) return false;
        if (main != juce::AudioChannelSet::mono() && main != juce::AudioChannelSet::stereo()) return false;
        const auto sc = l.getChannelSet (true, 1);
        return sc.isDisabled() || sc == juce::AudioChannelSet::mono() || sc == juce::AudioChannelSet::stereo();
    }

    void prepareToPlay (double sampleRate, int) override
    {
        sr = sampleRate;
        smoothCoef = (float) std::exp (-1.0 / (0.0008 * sr));   // ~0,8 ms, evita clics
        envCoef    = (float) std::exp (-1.0 / (0.010 * sr));
        mixSmooth.reset (sr, 0.02);
        mixSmooth.setCurrentAndTargetValue (value (ids::mix) * 0.01f);
        currentGain = 1.0f; env = 0.0f; pos = 1.0; armed = true; holdoff = 0; lastBin = -1;
    }
    void releaseResources() override {}

    void processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) override
    {
        juce::ScopedNoDenormals noDenormals;
        auto main = getBusBuffer (buffer, true, 0);
        auto side = getBusCount (true) > 1 ? getBusBuffer (buffer, true, 1) : juce::AudioBuffer<float>();

        const int mode  = (int) value (ids::mode);
        const int curve = (int) value (ids::curve);
        const double beats  = beatsFor[(int) value (ids::rate)];
        const double offset = value (ids::offset) * 0.01;
        const float threshold = juce::Decibels::decibelsToGain (value (ids::thresh));
        mixSmooth.setTargetValue (value (ids::mix) * 0.01f);

        double bpm = 120.0, ppq = 0.0;
        bool playing = false;
        if (auto* ph = getPlayHead())
            if (auto info = ph->getPosition())
            {
                bpm = info->getBpm().orFallback (120.0);
                ppq = info->getPpqPosition().orFallback (0.0);
                playing = info->getIsPlaying();
            }
        const double ppqPerSample = bpm / (60.0 * sr);
        const double step = ppqPerSample / beats;   // avance de fase por muestra

        auto note = midi.cbegin();
        for (int n = 0; n < buffer.getNumSamples(); ++n)
        {
            bool trigger = false;
            for (; note != midi.cend() && (*note).samplePosition <= n; ++note)
                if (mode == Midi && (*note).getMessage().isNoteOn())
                    trigger = true;

            if (mode == Audio)
            {
                float in = 0.0f;
                for (int c = 0; c < side.getNumChannels(); ++c)
                    in = std::max (in, std::abs (side.getSample (c, n)));
                env = std::max (in, env * envCoef);
                if (holdoff > 0) --holdoff;
                if (armed && holdoff == 0 && env >= threshold)
                {
                    trigger = true; armed = false; holdoff = (int) (0.06 * sr);
                }
                else if (env < threshold * 0.5f) armed = true;
            }

            double phase = 1.0;                      // 1 = sin atenuación
            if (mode == Sync)
            {
                if (playing)
                {
                    phase = (ppq + n * ppqPerSample) / beats - offset;
                    phase -= std::floor (phase);
                }
            }
            else
            {
                if (trigger) pos = 0.0;
                phase = juce::jlimit (0.0, 1.0, pos - offset);
                pos = std::min (2.0, pos + step);
            }

            const float target = curves::gain (curve, (float) phase);
            currentGain = target + smoothCoef * (currentGain - target);
            const float m = mixSmooth.getNextValue();
            const float g = 1.0f - m * (1.0f - currentGain);

            float peak = 0.0f;
            for (int c = 0; c < main.getNumChannels(); ++c)
            {
                auto* d = main.getWritePointer (c);
                peak = std::max (peak, std::abs (d[n]));
                d[n] *= g;
            }

            const int bin = juce::jlimit (0, numBins - 1, (int) (phase * numBins));
            if (phase < 1.0)
            {
                if (bin != lastBin) { wave[(size_t) bin] = peak; lastBin = bin; }
                else if (peak > wave[(size_t) bin]) wave[(size_t) bin] = peak;
            }
            uiPhase = (float) phase;
        }
    }

    float value (const char* id) const { return state.getRawParameterValue (id)->load(); }

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "JDS KickBass"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& data) override
    {
        if (auto xml = state.copyState().createXml()) copyXmlToBinary (*xml, data);
    }
    void setStateInformation (const void* data, int size) override
    {
        if (auto xml = getXmlFromBinary (data, size))
            if (xml->hasTagName (state.state.getType()))
                state.replaceState (juce::ValueTree::fromXml (*xml));
    }

private:
    double sr = 44100.0, pos = 1.0;
    float smoothCoef = 0, envCoef = 0, currentGain = 1, env = 0;
    bool armed = true;
    int holdoff = 0, lastBin = -1;
    juce::SmoothedValue<float> mixSmooth;
};

#include "Editor.h"
juce::AudioProcessorEditor* KickBass::createEditor() { return new Editor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new KickBass(); }
