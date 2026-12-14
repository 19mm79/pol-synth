#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>

// Plain-data snapshot of all synth parameters, refreshed once per audio block.
struct OscParams
{
    int wave = 1;
    float oct = 0.0f, semi = 0.0f, fine = 0.0f, pw = 0.5f, level = 0.0f;
};

struct LfoParams
{
    int shape = 0, dest = 0;
    float rate = 4.0f, depth = 0.0f;
};

struct SynthParams
{
    OscParams osc[3];
    int subWave = 0;
    float subLevel = 0.0f, noiseLevel = 0.0f;

    int uniVoices = 1;
    float uniDetune = 20.0f, uniSpread = 0.5f;

    float fm = 0.0f, ring = 0.0f;

    int fType = 1;
    float fCut = 8000.0f, fRes = 0.2f, fDrive = 0.0f, fKey = 0.0f, fEnv = 0.0f;

    juce::ADSR::Parameters ampEnv { 0.005f, 0.3f, 0.8f, 0.3f };
    juce::ADSR::Parameters fltEnv { 0.005f, 0.4f, 0.3f, 0.4f };

    LfoParams lfo[2];
    float glide = 0.0f, velSens = 0.7f;
};

struct SynthSound : public juce::SynthesiserSound
{
    bool appliesToNote (int) override    { return true; }
    bool appliesToChannel (int) override { return true; }
};

class SynthVoice : public juce::SynthesiserVoice
{
public:
    explicit SynthVoice (const SynthParams& p) : params (p) {}

    bool canPlaySound (juce::SynthesiserSound* s) override { return dynamic_cast<SynthSound*> (s) != nullptr; }

    void prepare (double sampleRate, int maxBlockSize);

    void startNote (int midiNote, float velocity, juce::SynthesiserSound*, int pitchWheel) override;
    void stopNote (float velocity, bool allowTailOff) override;
    void pitchWheelMoved (int newValue) override;
    void controllerMoved (int controller, int newValue) override;
    void renderNextBlock (juce::AudioBuffer<float>&, int startSample, int numSamples) override;

private:
    static constexpr int maxUnison = 7;

    const SynthParams& params;
    double sampleRate = 44100.0;

    juce::ADSR ampEnv, fltEnv;
    juce::dsp::StateVariableTPTFilter<float> filtA, filtB;
    juce::Random rng;

    float phase[3][maxUnison] {};
    float subPhase = 0.0f;
    float lfoPhase[2] { 0.0f, 0.0f };
    float lfoHold[2] { 0.0f, 0.0f };

    float targetFreq = 440.0f, curFreq = 440.0f, lastFreq = 0.0f;
    int noteNumber = 60;
    float velGain = 1.0f;
    float bend = 0.0f;      // semitones
    float modWheel = 0.0f;  // 0..1
    float lastO2 = 0.0f;
    int ctrlCounter = 0;
};
