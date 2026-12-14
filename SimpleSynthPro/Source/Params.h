#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <vector>

// One table describes every parameter. The processor builds its parameter
// layout from it and the editor builds its knobs from it.
struct ParamDef
{
    enum Kind { Float, Choice, Bool, Int };

    juce::String id, name, group;
    Kind kind;
    float minV, maxV, defV, skew;
    juce::String choices; // '|' separated, for Choice only
};

inline const std::vector<ParamDef>& getParamDefs()
{
    static const std::vector<ParamDef> defs = []
    {
        std::vector<ParamDef> d;
        juce::String grp;

        auto F = [&] (const juce::String& id, const juce::String& n, float mn, float mx, float df, float sk = 1.0f)
        { d.push_back ({ id, n, grp, ParamDef::Float, mn, mx, df, sk, {} }); };
        auto C = [&] (const juce::String& id, const juce::String& n, const juce::String& ch, int df)
        { d.push_back ({ id, n, grp, ParamDef::Choice, 0.0f, 0.0f, (float) df, 1.0f, ch }); };
        auto B = [&] (const juce::String& id, const juce::String& n, bool df)
        { d.push_back ({ id, n, grp, ParamDef::Bool, 0.0f, 1.0f, df ? 1.0f : 0.0f, 1.0f, {} }); };
        auto I = [&] (const juce::String& id, const juce::String& n, int mn, int mx, int df)
        { d.push_back ({ id, n, grp, ParamDef::Int, (float) mn, (float) mx, (float) df, 1.0f, {} }); };

        const juce::String waves = "Sine|Saw|Square|Triangle";

        // ---- Oscillators ----
        for (int k = 1; k <= 3; ++k)
        {
            const juce::String s (k), p = "o" + s + "_";
            grp = "Osc " + s;
            C (p + "wave",  "Wave",  waves, k == 3 ? 2 : 1);
            I (p + "oct",   "Oct",   -3, 3, 0);
            I (p + "semi",  "Semi",  -12, 12, 0);
            F (p + "fine",  "Fine",  -100.0f, 100.0f, k == 2 ? 7.0f : 0.0f);
            F (p + "pw",    "PW",    0.05f, 0.95f, 0.5f);
            F (p + "level", "Level", 0.0f, 1.0f, k == 1 ? 0.8f : (k == 2 ? 0.5f : 0.0f));
        }

        grp = "Sub / Noise";
        C ("sub_wave",    "Sub Wave", "Sine|Square", 0);
        F ("sub_level",   "Sub",      0.0f, 1.0f, 0.0f);
        F ("noise_level", "Noise",    0.0f, 1.0f, 0.0f);

        grp = "Unison";
        I ("uni_voices", "Voices",  1, 7, 1);
        F ("uni_detune", "Detune",  0.0f, 100.0f, 20.0f);
        F ("uni_spread", "Spread",  0.0f, 1.0f, 0.5f);

        grp = "FM / Ring";
        F ("fm_amount",   "FM 2>1", 0.0f, 1.0f, 0.0f);
        F ("ring_amount", "Ring",   0.0f, 1.0f, 0.0f);

        grp = "Filter";
        C ("f_type",   "Type",   "LP12|LP24|HP12|Band|Notch", 1);
        F ("f_cutoff", "Cutoff", 20.0f, 20000.0f, 8000.0f, 0.25f);
        F ("f_res",    "Reso",   0.0f, 1.0f, 0.2f);
        F ("f_drive",  "Drive",  0.0f, 1.0f, 0.0f);
        F ("f_key",    "Key Trk", 0.0f, 1.0f, 0.0f);
        F ("f_env",    "Env Amt", -6.0f, 6.0f, 0.0f);

        grp = "Amp Env";
        F ("a_att", "Attack",  0.001f, 10.0f, 0.005f, 0.3f);
        F ("a_dec", "Decay",   0.001f, 10.0f, 0.3f,   0.3f);
        F ("a_sus", "Sustain", 0.0f, 1.0f, 0.8f);
        F ("a_rel", "Release", 0.001f, 10.0f, 0.3f,   0.3f);

        grp = "Filter Env";
        F ("e_att", "Attack",  0.001f, 10.0f, 0.005f, 0.3f);
        F ("e_dec", "Decay",   0.001f, 10.0f, 0.4f,   0.3f);
        F ("e_sus", "Sustain", 0.0f, 1.0f, 0.3f);
        F ("e_rel", "Release", 0.001f, 10.0f, 0.4f,   0.3f);

        for (int k = 1; k <= 2; ++k)
        {
            const juce::String s (k), p = "l" + s + "_";
            grp = "LFO " + s;
            C (p + "shape", "Shape", "Sine|Tri|Saw|Square|S&H", 0);
            F (p + "rate",  "Rate",  0.05f, 30.0f, 4.0f, 0.4f);
            F (p + "depth", "Depth", 0.0f, 1.0f, 0.0f);
            C (p + "dest",  "Dest",  "Pitch|Cutoff|Amp|PWM|Pan", k == 1 ? 0 : 1);
        }

        grp = "Voice";
        F ("glide",    "Glide",    0.0f, 2.0f, 0.0f, 0.4f);
        F ("vel_sens", "Vel Sens", 0.0f, 1.0f, 0.7f);

        grp = "Arpeggiator";
        B ("arp_on",   "On",    false);
        C ("arp_mode", "Mode",  "Up|Down|UpDown|Random", 0);
        C ("arp_rate", "Rate",  "1/4|1/8|1/8T|1/16|1/16T|1/32", 3);
        I ("arp_oct",  "Octs",  1, 4, 1);
        F ("arp_gate", "Gate",  0.1f, 1.0f, 0.6f);

        grp = "Drive";
        F ("dr_amount", "Amount", 0.0f, 1.0f, 0.0f);
        F ("dr_mix",    "Mix",    0.0f, 1.0f, 1.0f);

        grp = "Chorus";
        F ("ch_rate",  "Rate",  0.1f, 5.0f, 0.8f);
        F ("ch_depth", "Depth", 0.0f, 1.0f, 0.4f);
        F ("ch_mix",   "Mix",   0.0f, 1.0f, 0.0f);

        grp = "Phaser";
        F ("ph_rate",  "Rate",     0.05f, 5.0f, 0.4f);
        F ("ph_depth", "Depth",    0.0f, 1.0f, 0.6f);
        F ("ph_fb",    "Feedback", -0.9f, 0.9f, 0.3f);
        F ("ph_mix",   "Mix",      0.0f, 1.0f, 0.0f);

        grp = "Delay";
        F ("dl_time", "Time (ms)", 10.0f, 1500.0f, 350.0f, 0.5f);
        F ("dl_fb",   "Feedback",  0.0f, 0.95f, 0.35f);
        B ("dl_pp",   "PingPong",  true);
        F ("dl_mix",  "Mix",       0.0f, 1.0f, 0.0f);

        grp = "Reverb";
        F ("rv_size",  "Size",  0.0f, 1.0f, 0.5f);
        F ("rv_damp",  "Damp",  0.0f, 1.0f, 0.5f);
        F ("rv_width", "Width", 0.0f, 1.0f, 1.0f);
        F ("rv_mix",   "Mix",   0.0f, 1.0f, 0.0f);

        grp = "Master";
        F ("m_vol", "Volume", 0.0f, 1.0f, 0.7f);

        return d;
    }();

    return defs;
}
