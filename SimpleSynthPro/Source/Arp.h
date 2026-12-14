#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <algorithm>
#include <vector>

// Simple host-synced arpeggiator working on a MidiBuffer.
class Arpeggiator
{
public:
    void reset()
    {
        held.clear();
        idx = 0;
        current = -1;
        nextStep = 0.0;
        gateOff = -1.0;
    }

    int playingNote() const { return current; }

    void process (juce::MidiBuffer& in, juce::MidiBuffer& out, int numSamples, double sampleRate, double bpm,
                  int mode, int rateIndex, int octaves, float gate)
    {
        static const double beats[] = { 1.0, 0.5, 1.0 / 3.0, 0.25, 1.0 / 6.0, 0.125 };

        bpm = juce::jlimit (20.0, 400.0, bpm);
        rateIndex = juce::jlimit (0, 5, rateIndex);
        const double stepLen = sampleRate * 60.0 / bpm * beats[rateIndex];

        for (const auto metadata : in)
        {
            const auto m = metadata.getMessage();
            const int pos = metadata.samplePosition;

            if (m.isNoteOn())
            {
                if (held.empty())
                {
                    nextStep = pos;
                    idx = 0;
                }
                if (std::find (held.begin(), held.end(), m.getNoteNumber()) == held.end())
                    held.push_back (m.getNoteNumber());
                lastVel = m.getFloatVelocity();
            }
            else if (m.isNoteOff())
            {
                held.erase (std::remove (held.begin(), held.end(), m.getNoteNumber()), held.end());
                if (held.empty() && current >= 0)
                {
                    out.addEvent (juce::MidiMessage::noteOff (1, current), pos);
                    current = -1;
                    gateOff = -1.0;
                }
            }
            else if (m.isAllNotesOff() || m.isAllSoundOff())
            {
                held.clear();
                if (current >= 0)
                    out.addEvent (juce::MidiMessage::noteOff (1, current), pos);
                current = -1;
                gateOff = -1.0;
            }
            else
            {
                out.addEvent (m, pos); // pitch bend, mod wheel, ...
            }
        }

        // Generate steps inside this block
        for (;;)
        {
            double evT = nextStep;
            bool isStep = true;
            if (gateOff >= 0.0 && gateOff < nextStep)
            {
                evT = gateOff;
                isStep = false;
            }

            if (evT >= (double) numSamples)
                break;

            const int pos = juce::jmax (0, (int) evT);

            if (isStep)
            {
                if (current >= 0)
                {
                    out.addEvent (juce::MidiMessage::noteOff (1, current), pos);
                    current = -1;
                }
                gateOff = -1.0;

                if (! held.empty())
                {
                    const int note = pickNote (mode, octaves);
                    out.addEvent (juce::MidiMessage::noteOn (1, note, lastVel > 0.0f ? lastVel : 0.8f), pos);
                    current = note;
                    gateOff = evT + stepLen * (double) gate;
                }
                nextStep += stepLen;
            }
            else
            {
                if (current >= 0)
                    out.addEvent (juce::MidiMessage::noteOff (1, current), pos);
                current = -1;
                gateOff = -1.0;
            }
        }

        nextStep -= (double) numSamples;
        if (gateOff >= 0.0)
            gateOff -= (double) numSamples;
    }

private:
    int pickNote (int mode, int octaves)
    {
        std::vector<int> sorted (held);
        std::sort (sorted.begin(), sorted.end());

        std::vector<int> seq;
        for (int o = 0; o < octaves; ++o)
            for (int n : sorted)
                if (n + 12 * o <= 127)
                    seq.push_back (n + 12 * o);

        if (seq.empty())
            return sorted.front();

        const int n = (int) seq.size();
        int note;

        switch (mode)
        {
            case 1: // Down
                note = seq[(size_t) (n - 1 - (idx % n))];
                break;
            case 2: // UpDown
            {
                const int m = n > 1 ? 2 * n - 2 : 1;
                const int p = idx % m;
                note = seq[(size_t) (p < n ? p : m - p)];
                break;
            }
            case 3: // Random
                note = seq[(size_t) rng.nextInt (n)];
                break;
            default: // Up
                note = seq[(size_t) (idx % n)];
                break;
        }

        ++idx;
        if (idx > 100000) idx = 0;
        return note;
    }

    std::vector<int> held;
    int idx = 0;
    int current = -1;
    double nextStep = 0.0;
    double gateOff = -1.0;
    float lastVel = 0.8f;
    juce::Random rng;
};
