#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include <vector>

class FxChain
{
public:
    void prepare (double sr, int maxBlock)
    {
        sampleRate = sr;
        maxBlockSize = juce::jmax (1, maxBlock);

        juce::dsp::ProcessSpec spec { sr, (juce::uint32) maxBlockSize, 2 };
        chorus.prepare (spec);
        chorus.setCentreDelay (7.0f);
        chorus.setFeedback (0.0f);
        phaser.prepare (spec);
        phaser.setCentreFrequency (800.0f);
        limiter.prepare (spec);
        limiter.setThreshold (-1.0f);
        limiter.setRelease (60.0f);

        reverb.setSampleRate (sr);
        reverb.reset();

        delaySize = (int) (sr * 2.0) + 8;
        for (auto& b : delayBuf)
            b.assign ((size_t) delaySize, 0.0f);
        delayWrite = 0;
        delayTime.reset (sr, 0.05);
        delayTime.setCurrentAndTargetValue ((float) (0.35 * sr));
    }

    void process (juce::AudioBuffer<float>& buffer, juce::AudioProcessorValueTreeState& s)
    {
        if (buffer.getNumChannels() < 2)
            return;

        auto f = [&s] (const char* id) { return s.getRawParameterValue (id)->load(); };
        const int n = buffer.getNumSamples();
        float* L = buffer.getWritePointer (0);
        float* R = buffer.getWritePointer (1);

        // ---- Drive ----
        const float drive = f ("dr_amount");
        if (drive > 0.001f)
        {
            const float mix = f ("dr_mix");
            const float g = 1.0f + drive * 15.0f;
            const float comp = 1.0f / (1.0f + drive * 1.5f);
            for (int i = 0; i < n; ++i)
            {
                L[i] = L[i] * (1.0f - mix) + std::tanh (L[i] * g) * comp * mix;
                R[i] = R[i] * (1.0f - mix) + std::tanh (R[i] * g) * comp * mix;
            }
        }

        juce::dsp::AudioBlock<float> block (buffer);

        // ---- Chorus ----
        chorus.setRate (f ("ch_rate"));
        chorus.setDepth (f ("ch_depth"));
        chorus.setMix (f ("ch_mix"));
        for (size_t pos = 0; pos < (size_t) n; pos += (size_t) maxBlockSize)
        {
            auto sub = block.getSubBlock (pos, std::min ((size_t) maxBlockSize, (size_t) n - pos));
            juce::dsp::ProcessContextReplacing<float> ctx (sub);
            chorus.process (ctx);
        }

        // ---- Phaser ----
        phaser.setRate (f ("ph_rate"));
        phaser.setDepth (f ("ph_depth"));
        phaser.setFeedback (f ("ph_fb"));
        phaser.setMix (f ("ph_mix"));
        for (size_t pos = 0; pos < (size_t) n; pos += (size_t) maxBlockSize)
        {
            auto sub = block.getSubBlock (pos, std::min ((size_t) maxBlockSize, (size_t) n - pos));
            juce::dsp::ProcessContextReplacing<float> ctx (sub);
            phaser.process (ctx);
        }

        // ---- Delay (stereo, optional ping-pong) ----
        const float dMix = f ("dl_mix");
        if (dMix > 0.001f || delayTail > 0)
        {
            const float fb = f ("dl_fb");
            const bool pingPong = f ("dl_pp") > 0.5f;
            delayTime.setTargetValue (juce::jlimit (1.0f, (float) (delaySize - 4),
                                                    f ("dl_time") * 0.001f * (float) sampleRate));
            auto& bufL = delayBuf[0];
            auto& bufR = delayBuf[1];

            for (int i = 0; i < n; ++i)
            {
                const float d = delayTime.getNextValue();
                float rp = (float) delayWrite - d;
                if (rp < 0.0f) rp += (float) delaySize;
                const int i0 = (int) rp % delaySize;
                const int i1 = (i0 + 1) % delaySize;
                const float fr = rp - std::floor (rp);

                const float dl = bufL[(size_t) i0] + fr * (bufL[(size_t) i1] - bufL[(size_t) i0]);
                const float dr = bufR[(size_t) i0] + fr * (bufR[(size_t) i1] - bufR[(size_t) i0]);

                const float inL = L[i], inR = R[i];
                if (pingPong)
                {
                    bufL[(size_t) delayWrite] = (inL + inR) * 0.5f + fb * dr;
                    bufR[(size_t) delayWrite] = fb * dl;
                }
                else
                {
                    bufL[(size_t) delayWrite] = inL + fb * dl;
                    bufR[(size_t) delayWrite] = inR + fb * dr;
                }

                L[i] = inL + dMix * dl;
                R[i] = inR + dMix * dr;

                if (++delayWrite >= delaySize)
                    delayWrite = 0;
            }

            // keep running for a while after the mix is turned down so the tail does not click
            delayTail = dMix > 0.001f ? (int) (sampleRate * 4.0) : juce::jmax (0, delayTail - n);
        }

        // ---- Reverb ----
        juce::Reverb::Parameters rp;
        const float rMix = f ("rv_mix");
        rp.roomSize = f ("rv_size");
        rp.damping = f ("rv_damp");
        rp.width = f ("rv_width");
        rp.wetLevel = rMix * 0.33f;
        rp.dryLevel = 1.0f - rMix * 0.4f;
        rp.freezeMode = 0.0f;
        reverb.setParameters (rp);
        reverb.processStereo (L, R, n);

        // ---- Master volume + safety limiter ----
        buffer.applyGain (f ("m_vol"));
        for (size_t pos = 0; pos < (size_t) n; pos += (size_t) maxBlockSize)
        {
            auto sub = block.getSubBlock (pos, std::min ((size_t) maxBlockSize, (size_t) n - pos));
            juce::dsp::ProcessContextReplacing<float> ctx (sub);
            limiter.process (ctx);
        }
    }

private:
    double sampleRate = 44100.0;
    int maxBlockSize = 512;

    juce::dsp::Chorus<float> chorus;
    juce::dsp::Phaser<float> phaser;
    juce::dsp::Limiter<float> limiter;
    juce::Reverb reverb;

    std::vector<float> delayBuf[2];
    int delaySize = 1, delayWrite = 0, delayTail = 0;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> delayTime;
};
