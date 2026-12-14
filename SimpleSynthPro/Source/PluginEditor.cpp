#include "PluginEditor.h"

namespace
{
    constexpr int cellW = 68;
    constexpr int rowH = 112;
    constexpr int pad = 8;
}

//==============================================================================
ParamPanel::ParamPanel (juce::AudioProcessorValueTreeState& state)
{
    const auto& defs = getParamDefs();

    for (int i = 0; i < (int) defs.size(); ++i)
    {
        const auto& d = defs[(size_t) i];

        // find or create the group
        int gi = -1;
        for (int g = 0; g < (int) groups.size(); ++g)
            if (groups[(size_t) g].name == d.group)
                gi = g;
        if (gi < 0)
        {
            groups.push_back ({ d.group, {}, {} });
            gi = (int) groups.size() - 1;
        }
        groups[(size_t) gi].items.push_back (i);

        auto label = std::make_unique<juce::Label> ();
        label->setText (d.name, juce::dontSendNotification);
        label->setJustificationType (juce::Justification::centred);
        label->setFont (juce::Font (juce::FontOptions (12.0f)));
        addAndMakeVisible (*label);
        labels.push_back (std::move (label));

        switch (d.kind)
        {
            case ParamDef::Float:
            case ParamDef::Int:
            {
                auto s = std::make_unique<juce::Slider> (juce::Slider::RotaryHorizontalVerticalDrag,
                                                         juce::Slider::TextBoxBelow);
                s->setTextBoxStyle (juce::Slider::TextBoxBelow, false, cellW - 4, 14);
                s->setDoubleClickReturnValue (true, d.defV);
                sliderAtt.push_back (std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (state, d.id, *s));
                addAndMakeVisible (*s);
                controls.push_back (std::move (s));
                break;
            }
            case ParamDef::Choice:
            {
                auto c = std::make_unique<juce::ComboBox>();
                c->addItemList (juce::StringArray::fromTokens (d.choices, "|", ""), 1);
                comboAtt.push_back (std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (state, d.id, *c));
                addAndMakeVisible (*c);
                controls.push_back (std::move (c));
                break;
            }
            case ParamDef::Bool:
            {
                auto b = std::make_unique<juce::ToggleButton> ("On");
                buttonAtt.push_back (std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (state, d.id, *b));
                addAndMakeVisible (*b);
                controls.push_back (std::move (b));
                break;
            }
        }
    }
}

int ParamPanel::layoutFor (int width)
{
    const auto& defs = getParamDefs();
    int x = pad, y = pad;

    for (auto& g : groups)
    {
        const int gw = (int) g.items.size() * cellW + 12;
        if (x + gw > width - pad && x > pad)
        {
            x = pad;
            y += rowH + pad;
        }

        g.area = { x, y, gw, rowH };

        int cx = x + 6;
        for (int idx : g.items)
        {
            labels[(size_t) idx]->setBounds (cx, y + 22, cellW, 14);

            auto& c = *controls[(size_t) idx];
            switch (defs[(size_t) idx].kind)
            {
                case ParamDef::Float:
                case ParamDef::Int:    c.setBounds (cx, y + 38, cellW, 70); break;
                case ParamDef::Choice: c.setBounds (cx + 2, y + 58, cellW - 4, 22); break;
                case ParamDef::Bool:   c.setBounds (cx + 8, y + 58, cellW - 12, 24); break;
            }
            cx += cellW;
        }

        x += gw + pad;
    }

    return y + rowH + pad;
}

void ParamPanel::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff15171c));

    for (const auto& grp : groups)
    {
        g.setColour (juce::Colour (0xff22252d));
        g.fillRoundedRectangle (grp.area.toFloat(), 8.0f);

        g.setColour (juce::Colour (0xff4fc3f7));
        g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
        g.drawText (grp.name, grp.area.getX() + 8, grp.area.getY() + 4, grp.area.getWidth() - 16, 16,
                    juce::Justification::centredLeft);
    }
}

//==============================================================================
SimpleSynthEditor::SimpleSynthEditor (SimpleSynthProcessor& p)
    : AudioProcessorEditor (&p), panel (p.apvts)
{
    laf.setColourScheme (juce::LookAndFeel_V4::getMidnightColourScheme());
    laf.setColour (juce::Slider::rotarySliderFillColourId, juce::Colour (0xff4fc3f7));
    setLookAndFeel (&laf);

    viewport.setViewedComponent (&panel, false);
    viewport.setScrollBarsShown (true, false);
    addAndMakeVisible (viewport);

    setResizeLimits (480, 300, 1800, 1400);
    setResizable (true, true);
    setSize (1040, 640);
}

SimpleSynthEditor::~SimpleSynthEditor()
{
    setLookAndFeel (nullptr);
}

void SimpleSynthEditor::resized()
{
    viewport.setBounds (getLocalBounds());
    const int w = viewport.getMaximumVisibleWidth();
    const int h = panel.layoutFor (w);
    panel.setSize (w, h);
}
