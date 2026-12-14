#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
    struct Preset
    {
        const char* name;
        std::vector<std::pair<const char*, float>> values; // applied on top of the defaults
    };

    const std::vector<Preset>& getPresets()
    {
        static const std::vector<Preset> presets =
        {
            { "Init", {} },

            { "Fat Saw Lead", {
                { "uni_voices", 5 }, { "uni_detune", 25 }, { "uni_spread", 0.8f },
                { "f_cutoff", 5000 }, { "f_res", 0.25f }, { "f_env", 1.5f },
                { "e_dec", 0.5f }, { "e_sus", 0.4f }, { "glide", 0.05f },
                { "ch_mix", 0.3f }, { "dl_mix", 0.2f }, { "dl_time", 375 }, { "rv_mix", 0.15f } } },

            { "Warm Pad", {
                { "o2_wave", 3 }, { "o2_fine", 5 }, { "o2_level", 0.6f },
                { "uni_voices", 3 }, { "uni_detune", 18 }, { "uni_spread", 0.9f },
                { "f_type", 0 }, { "f_cutoff", 1800 }, { "f_res", 0.15f },
                { "a_att", 0.9f }, { "a_dec", 1.0f }, { "a_rel", 1.8f },
                { "l1_dest", 1 }, { "l1_depth", 0.15f }, { "l1_rate", 0.25f },
                { "ch_mix", 0.5f }, { "ph_mix", 0.25f }, { "rv_mix", 0.4f }, { "rv_size", 0.85f } } },

            { "Pluck", {
                { "o1_wave", 2 }, { "o1_pw", 0.35f }, { "o2_level", 0.4f },
                { "a_dec", 0.28f }, { "a_sus", 0.0f }, { "a_rel", 0.25f },
                { "f_cutoff", 700 }, { "f_res", 0.3f }, { "f_env", 3.5f },
                { "e_dec", 0.22f }, { "e_sus", 0.0f },
                { "dl_mix", 0.25f }, { "dl_time", 375 }, { "dl_fb", 0.4f }, { "rv_mix", 0.15f } } },

            { "Sub Bass", {
                { "o1_oct", -1 }, { "o2_wave", 2 }, { "o2_oct", -1 }, { "o2_fine", 0 }, { "o2_level", 0.3f },
                { "sub_level", 0.6f }, { "f_cutoff", 450 }, { "f_res", 0.3f }, { "f_env", 2.5f },
                { "e_dec", 0.25f }, { "e_sus", 0.2f }, { "a_sus", 0.9f }, { "a_rel", 0.12f },
                { "dr_amount", 0.2f } } },

            { "FM Bells Arp", {
                { "o1_wave", 0 }, { "o2_wave", 0 }, { "o2_oct", 1 }, { "o2_fine", 0 }, { "o2_level", 0.0f },
                { "fm_amount", 0.35f }, { "f_type", 0 }, { "f_cutoff", 12000 },
                { "a_dec", 0.6f }, { "a_sus", 0.1f }, { "a_rel", 0.6f },
                { "arp_on", 1 }, { "arp_oct", 2 }, { "arp_rate", 3 }, { "arp_gate", 0.5f },
                { "dl_mix", 0.3f }, { "rv_mix", 0.3f }, { "rv_size", 0.7f } } },
        };
        return presets;
    }
}

//==============================================================================
SimpleSynthProcessor::SimpleSynthProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout())
{
    for (int i = 0; i < numVoices; ++i)
        synth.addVoice (new SynthVoice (synthParams));

    synth.addSound (new SynthSound());
}

juce::AudioProcessorValueTreeState::ParameterLayout SimpleSynthProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;

    for (const auto& d : getParamDefs())
    {
        const ParameterID pid { d.id, 1 };
        const String fullName = d.group + " " + d.name;

        switch (d.kind)
        {
            case ParamDef::Float:
                layout.add (std::make_unique<AudioParameterFloat> (
                    pid, fullName, NormalisableRange<float> (d.minV, d.maxV, 0.0f, d.skew), d.defV));
                break;
            case ParamDef::Int:
                layout.add (std::make_unique<AudioParameterInt> (pid, fullName, (int) d.minV, (int) d.maxV, (int) d.defV));
                break;
            case ParamDef::Choice:
                layout.add (std::make_unique<AudioParameterChoice> (
                    pid, fullName, StringArray::fromTokens (d.choices, "|", ""), (int) d.defV));
                break;
            case ParamDef::Bool:
                layout.add (std::make_unique<AudioParameterBool> (pid, fullName, d.defV > 0.5f));
                break;
        }
    }

    return layout;
}

void SimpleSynthProcessor::updateSynthParams()
{
    auto f = [this] (const juce::String& id) { return apvts.getRawParameterValue (id)->load(); };
    auto& P = synthParams;

    for (int k = 0; k < 3; ++k)
    {
        const juce::String p = "o" + juce::String (k + 1) + "_";
        auto& o = P.osc[k];
        o.wave  = (int) f (p + "wave");
        o.oct   = f (p + "oct");
        o.semi  = f (p + "semi");
        o.fine  = f (p + "fine");
        o.pw    = f (p + "pw");
        o.level = f (p + "level");
    }

    P.subWave = (int) f ("sub_wave");
    P.subLevel = f ("sub_level");
    P.noiseLevel = f ("noise_level");

    P.uniVoices = (int) f ("uni_voices");
    P.uniDetune = f ("uni_detune");
    P.uniSpread = f ("uni_spread");

    P.fm = f ("fm_amount");
    P.ring = f ("ring_amount");

    P.fType = (int) f ("f_type");
    P.fCut = f ("f_cutoff");
    P.fRes = f ("f_res");
    P.fDrive = f ("f_drive");
    P.fKey = f ("f_key");
    P.fEnv = f ("f_env");

    P.ampEnv = { f ("a_att"), f ("a_dec"), f ("a_sus"), f ("a_rel") };
    P.fltEnv = { f ("e_att"), f ("e_dec"), f ("e_sus"), f ("e_rel") };

    for (int l = 0; l < 2; ++l)
    {
        const juce::String p = "l" + juce::String (l + 1) + "_";
        P.lfo[l].shape = (int) f (p + "shape");
        P.lfo[l].rate  = f (p + "rate");
        P.lfo[l].depth = f (p + "depth");
        P.lfo[l].dest  = (int) f (p + "dest");
    }

    P.glide = f ("glide");
    P.velSens = f ("vel_sens");
}

void SimpleSynthProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    synth.setCurrentPlaybackSampleRate (sampleRate);

    for (int i = 0; i < synth.getNumVoices(); ++i)
        if (auto* v = dynamic_cast<SynthVoice*> (synth.getVoice (i)))
            v->prepare (sampleRate, samplesPerBlock);

    fx.prepare (sampleRate, samplesPerBlock);
    arp.reset();
    arpWasOn = false;
}

bool SimpleSynthProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void SimpleSynthProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    buffer.clear();

    updateSynthParams();
    const int n = buffer.getNumSamples();

    auto f = [this] (const char* id) { return apvts.getRawParameterValue (id)->load(); };
    const bool arpOn = f ("arp_on") > 0.5f;

    if (arpOn)
    {
        double bpm = 120.0;
        if (auto* ph = getPlayHead())
            if (auto pos = ph->getPosition())
                if (auto b = pos->getBpm())
                    bpm = *b;

        juce::MidiBuffer out;
        arp.process (midi, out, n, getSampleRate(), bpm,
                     (int) f ("arp_mode"), (int) f ("arp_rate"), (int) f ("arp_oct"), f ("arp_gate"));
        midi.swapWith (out);
    }
    else if (arpWasOn)
    {
        if (arp.playingNote() >= 0)
            midi.addEvent (juce::MidiMessage::noteOff (1, arp.playingNote()), 0);
        arp.reset();
    }
    arpWasOn = arpOn;

    synth.renderNextBlock (buffer, midi, 0, n);
    fx.process (buffer, apvts);
}

juce::AudioProcessorEditor* SimpleSynthProcessor::createEditor()
{
    return new SimpleSynthEditor (*this);
}

//==============================================================================
int SimpleSynthProcessor::getNumPrograms() { return (int) getPresets().size(); }

const juce::String SimpleSynthProcessor::getProgramName (int index)
{
    const auto& p = getPresets();
    return juce::isPositiveAndBelow (index, (int) p.size()) ? p[(size_t) index].name : juce::String();
}

void SimpleSynthProcessor::setCurrentProgram (int index)
{
    const auto& presets = getPresets();
    if (! juce::isPositiveAndBelow (index, (int) presets.size()))
        return;

    currentProgram = index;

    for (const auto& d : getParamDefs())
        if (auto* p = apvts.getParameter (d.id))
            p->setValueNotifyingHost (p->getDefaultValue());

    for (const auto& kv : presets[(size_t) index].values)
        if (auto* p = apvts.getParameter (kv.first))
            p->setValueNotifyingHost (p->convertTo0to1 (kv.second));
}

void SimpleSynthProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void SimpleSynthProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new SimpleSynthProcessor();
}
