#include "SynthEngine.h"

namespace
{
    // Band-limiting correction for saw / pulse edges
    float polyBlep (float t, float dt)
    {
        if (t < dt)
        {
            t /= dt;
            return t + t - t * t - 1.0f;
        }
        if (t > 1.0f - dt)
        {
            t = (t - 1.0f) / dt;
            return t * t + t + t + 1.0f;
        }
        return 0.0f;
    }

    float oscSample (int wave, float ph, float dt, float pw)
    {
        switch (wave)
        {
            case 0:  return std::sin (juce::MathConstants<float>::twoPi * ph);
            case 1:  return 2.0f * ph - 1.0f - polyBlep (ph, dt);
            case 2:
            {
                float v = ph < pw ? 1.0f : -1.0f;
                v += polyBlep (ph, dt);
                float t = ph - pw;
                if (t < 0.0f) t += 1.0f;
                v -= polyBlep (t, dt);
                return v;
            }
            default: return 4.0f * std::abs (ph - 0.5f) - 1.0f;
        }
    }

    float lfoValue (int shape, float ph, float hold)
    {
        switch (shape)
        {
            case 0:  return std::sin (juce::MathConstants<float>::twoPi * ph);
            case 1:  return 4.0f * std::abs (ph - 0.5f) - 1.0f;
            case 2:  return 2.0f * ph - 1.0f;
            case 3:  return ph < 0.5f ? 1.0f : -1.0f;
            default: return hold;
        }
    }

    inline float wrap01 (float x) { return x - std::floor (x); }
}

//==============================================================================
void SynthVoice::prepare (double sr, int maxBlockSize)
{
    sampleRate = sr;
    ampEnv.setSampleRate (sr);
    fltEnv.setSampleRate (sr);

    juce::dsp::ProcessSpec spec { sr, (juce::uint32) juce::jmax (1, maxBlockSize), 2 };
    filtA.prepare (spec);
    filtB.prepare (spec);
}

void SynthVoice::startNote (int midiNote, float velocity, juce::SynthesiserSound*, int pitchWheel)
{
    noteNumber = midiNote;
    targetFreq = (float) juce::MidiMessage::getMidiNoteInHertz (midiNote);
    curFreq = (params.glide > 0.001f && lastFreq > 0.0f) ? lastFreq : targetFreq;

    velGain = (1.0f - params.velSens) + params.velSens * velocity;
    bend = ((float) pitchWheel - 8192.0f) / 8192.0f * 2.0f;

    for (auto& row : phase)
        for (auto& p : row)
            p = params.uniVoices > 1 ? rng.nextFloat() : 0.0f;

    subPhase = 0.0f;
    lastO2 = 0.0f;
    for (int l = 0; l < 2; ++l)
    {
        lfoPhase[l] = 0.0f;
        lfoHold[l] = rng.nextFloat() * 2.0f - 1.0f;
    }

    filtA.reset();
    filtB.reset();

    ampEnv.setParameters (params.ampEnv);
    fltEnv.setParameters (params.fltEnv);
    ampEnv.noteOn();
    fltEnv.noteOn();
}

void SynthVoice::stopNote (float, bool allowTailOff)
{
    if (allowTailOff)
    {
        ampEnv.noteOff();
        fltEnv.noteOff();
    }
    else
    {
        ampEnv.reset();
        fltEnv.reset();
        clearCurrentNote();
    }
}

void SynthVoice::pitchWheelMoved (int newValue)
{
    bend = ((float) newValue - 8192.0f) / 8192.0f * 2.0f; // +/- 2 semitones
}

void SynthVoice::controllerMoved (int controller, int newValue)
{
    if (controller == 1)
        modWheel = (float) newValue / 127.0f;
}

//==============================================================================
void SynthVoice::renderNextBlock (juce::AudioBuffer<float>& buffer, int startSample, int numSamples)
{
    if (! isVoiceActive())
        return;

    const auto& P = params;
    const float sr = (float) sampleRate;
    const float twoPi = juce::MathConstants<float>::twoPi;

    ampEnv.setParameters (P.ampEnv);
    fltEnv.setParameters (P.fltEnv);

    // Unison layout
    const int nUni = juce::jlimit (1, maxUnison, P.uniVoices);
    float uniRatio[maxUnison], uniL[maxUnison], uniR[maxUnison];
    for (int u = 0; u < nUni; ++u)
    {
        const float pos = nUni > 1 ? 2.0f * (float) u / (float) (nUni - 1) - 1.0f : 0.0f;
        uniRatio[u] = std::exp2 (pos * P.uniDetune / 1200.0f);
        const float angle = (pos * P.uniSpread + 1.0f) * juce::MathConstants<float>::pi * 0.25f;
        uniL[u] = std::cos (angle);
        uniR[u] = std::sin (angle);
    }
    const float uniNorm = 1.4142f / std::sqrt ((float) nUni);

    // Filter setup
    using FT = juce::dsp::StateVariableTPTFilterType;
    filtA.setType (P.fType == 2 ? FT::highpass : (P.fType == 3 ? FT::bandpass : FT::lowpass));
    filtB.setType (P.fType == 4 ? FT::highpass : FT::lowpass);
    const float q = 0.5f + P.fRes * P.fRes * 11.0f;
    filtA.setResonance (q);
    filtB.setResonance (q);
    const float maxCut = juce::jmin (20000.0f, 0.45f * sr);

    const float glideCoef = P.glide > 0.001f ? 1.0f - std::exp (-3.0f / (P.glide * sr)) : 1.0f;
    const bool stereoOut = buffer.getNumChannels() > 1;

    for (int i = 0; i < numSamples; ++i)
    {
        curFreq += (targetFreq - curFreq) * glideCoef;

        // ---- LFOs ----
        float pitchMod = 0.0f, cutMod = 0.0f, ampMod = 1.0f, pwMod = 0.0f, panMod = 0.0f;
        for (int l = 0; l < 2; ++l)
        {
            const auto& L = P.lfo[l];
            const float depth = juce::jmin (1.0f, L.depth + (l == 0 ? modWheel : 0.0f));

            if (depth > 0.0001f)
            {
                const float v = lfoValue (L.shape, lfoPhase[l], lfoHold[l]);
                switch (L.dest)
                {
                    case 0:  pitchMod += v * depth * 12.0f; break;
                    case 1:  cutMod   += v * depth * 4.0f;  break;
                    case 2:  ampMod   *= 1.0f - depth * (0.5f - 0.5f * v); break;
                    case 3:  pwMod    += v * depth * 0.4f;  break;
                    default: panMod   += v * depth;         break;
                }
            }

            lfoPhase[l] += L.rate / sr;
            if (lfoPhase[l] >= 1.0f)
            {
                lfoPhase[l] -= 1.0f;
                lfoHold[l] = rng.nextFloat() * 2.0f - 1.0f;
            }
        }

        const float fenv = fltEnv.getNextSample();
        const float freq = curFreq * std::exp2 ((pitchMod + bend) / 12.0f);

        // ---- Oscillators ----
        float mixL = 0.0f, mixR = 0.0f;
        float mono[3] { 0.0f, 0.0f, 0.0f };

        for (int k = 0; k < 3; ++k)
        {
            const auto& o = P.osc[k];
            const bool needed = o.level > 0.0001f
                             || (k == 1 && P.fm > 0.0001f)
                             || (k < 2 && P.ring > 0.0001f);
            if (! needed)
                continue;

            const float oscFreq = freq * std::exp2 ((o.oct * 12.0f + o.semi + o.fine / 100.0f) / 12.0f);
            const float pw = juce::jlimit (0.05f, 0.95f, o.pw + pwMod);
            const float fmOffset = (k == 0) ? P.fm * lastO2 : 0.0f;

            float sum = 0.0f;
            for (int u = 0; u < nUni; ++u)
            {
                const float dt = juce::jmin (0.45f, oscFreq * uniRatio[u] / sr);
                float ph = phase[k][u];
                const float pm = fmOffset != 0.0f ? wrap01 (ph + fmOffset) : ph;

                const float s = oscSample (o.wave, pm, dt, pw);
                sum += s;
                mixL += s * o.level * uniL[u];
                mixR += s * o.level * uniR[u];

                ph += dt;
                if (ph >= 1.0f) ph -= 1.0f;
                phase[k][u] = ph;
            }
            mono[k] = sum / (float) nUni;
        }

        lastO2 = mono[1];
        mixL *= uniNorm * 0.5f;
        mixR *= uniNorm * 0.5f;

        // Ring modulation (osc1 x osc2)
        if (P.ring > 0.0001f)
        {
            const float r = P.ring * mono[0] * mono[1] * 0.5f;
            mixL += r;
            mixR += r;
        }

        // Sub oscillator (one octave below)
        if (P.subLevel > 0.0001f)
        {
            const float sdt = juce::jmin (0.45f, 0.5f * freq / sr);
            float s;
            if (P.subWave == 0)
                s = std::sin (twoPi * subPhase);
            else
                s = oscSample (2, subPhase, sdt, 0.5f);

            subPhase += sdt;
            if (subPhase >= 1.0f) subPhase -= 1.0f;

            mixL += s * P.subLevel * 0.5f;
            mixR += s * P.subLevel * 0.5f;
        }

        // Noise
        if (P.noiseLevel > 0.0001f)
        {
            const float n = (rng.nextFloat() * 2.0f - 1.0f) * P.noiseLevel * 0.3f;
            mixL += n;
            mixR += n;
        }

        // ---- Filter ----
        if (P.fDrive > 0.001f)
        {
            const float g = 1.0f + P.fDrive * 8.0f;
            const float comp = 1.0f / std::sqrt (g);
            mixL = std::tanh (mixL * g) * comp;
            mixR = std::tanh (mixR * g) * comp;
        }

        if ((ctrlCounter++ & 7) == 0)
        {
            const float oct = P.fEnv * fenv
                            + P.fKey * (float) (noteNumber - 60) / 12.0f
                            + cutMod;
            const float fc = juce::jlimit (20.0f, maxCut, P.fCut * std::exp2 (oct));
            filtA.setCutoffFrequency (fc);
            filtB.setCutoffFrequency (fc);
        }

        auto runFilter = [&] (int ch, float x)
        {
            switch (P.fType)
            {
                case 1:  return filtB.processSample (ch, filtA.processSample (ch, x));
                case 4:  return filtA.processSample (ch, x) + filtB.processSample (ch, x);
                default: return filtA.processSample (ch, x);
            }
        };

        float outL = runFilter (0, mixL);
        float outR = runFilter (1, mixR);

        if (! std::isfinite (outL) || ! std::isfinite (outR))
        {
            outL = outR = 0.0f;
            filtA.reset();
            filtB.reset();
        }

        // ---- Amp ----
        const float amp = ampEnv.getNextSample() * velGain * ampMod;
        outL *= amp;
        outR *= amp;

        if (panMod != 0.0f)
        {
            const float a = (juce::jlimit (-1.0f, 1.0f, panMod) + 1.0f) * juce::MathConstants<float>::pi * 0.25f;
            outL *= std::cos (a) * 1.4142f;
            outR *= std::sin (a) * 1.4142f;
        }

        buffer.addSample (0, startSample + i, outL);
        if (stereoOut)
            buffer.addSample (1, startSample + i, outR);
    }

    lastFreq = curFreq;

    if (! ampEnv.isActive())
        clearCurrentNote();
}
