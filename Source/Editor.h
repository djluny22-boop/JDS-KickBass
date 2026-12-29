#pragma once

namespace col
{
const juce::Colour back { 0xff101820 }, panel { 0xff19242e }, screen { 0xff0a1016 },
                   accent { 0xff2ee6c5 }, text { 0xffe8f1f2 }, dim { 0xff7d8f99 };
}

struct Look final : juce::LookAndFeel_V4
{
    Look()
    {
        setColour (juce::TextButton::buttonColourId, col::panel);
        setColour (juce::TextButton::buttonOnColourId, col::accent);
        setColour (juce::TextButton::textColourOffId, col::dim);
        setColour (juce::TextButton::textColourOnId, col::screen);
        setColour (juce::Slider::textBoxTextColourId, col::text);
        setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        setColour (juce::Slider::trackColourId, col::accent);
        setColour (juce::Slider::thumbColourId, col::text);
        setColour (juce::Slider::backgroundColourId, col::screen);
    }

    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float p,
                           float a0, float a1, juce::Slider&) override
    {
        auto r = juce::Rectangle<int> (x, y, w, h).toFloat().reduced (10);
        const float rad = std::min (r.getWidth(), r.getHeight()) * 0.5f;
        const auto c = r.getCentre();
        const float a = a0 + p * (a1 - a0);
        auto arc = [&] (float to, juce::Colour colour)
        {
            juce::Path path;
            path.addCentredArc (c.x, c.y, rad, rad, 0, a0, to, true);
            g.setColour (colour);
            g.strokePath (path, juce::PathStrokeType (9.0f, juce::PathStrokeType::curved,
                                                      juce::PathStrokeType::rounded));
        };
        arc (a1, col::screen);
        arc (a, col::accent);
        const auto cap = juce::Rectangle<float> (rad * 1.6f, rad * 1.6f).withCentre (c);
        g.setGradientFill ({ col::panel.brighter (0.25f), c.x, cap.getY(), col::screen, c.x, cap.getBottom(), false });
        g.fillEllipse (cap);
        g.setColour (col::accent);
        g.drawLine ({ c.getPointOnCircumference (rad * 0.4f, a), c.getPointOnCircumference (rad * 0.72f, a) }, 5.0f);
    }
};

struct CurveButton final : juce::Button
{
    int index = 0;
    CurveButton() : juce::Button ("curva") {}
    void paintButton (juce::Graphics& g, bool over, bool) override
    {
        auto r = getLocalBounds().toFloat().reduced (1);
        g.setColour (over ? col::panel.brighter (0.1f) : col::panel);
        g.fillRoundedRectangle (r, 5);
        if (getToggleState()) { g.setColour (col::accent); g.drawRoundedRectangle (r, 5, 2); }
        auto in = r.reduced (9);
        juce::Path p;
        for (int i = 0; i <= 40; ++i)
        {
            const float x = i / 40.0f;
            const juce::Point<float> pt (in.getX() + x * in.getWidth(),
                                         in.getBottom() - curves::gain (index, x) * in.getHeight());
            i == 0 ? p.startNewSubPath (pt) : p.lineTo (pt);
        }
        g.setColour (getToggleState() ? col::accent : col::dim);
        g.strokePath (p, juce::PathStrokeType (2.0f));
    }
};

// Grupo de botones ligado a un parámetro de opciones
struct Choices
{
    juce::OwnedArray<juce::Button> buttons;
    std::unique_ptr<juce::ParameterAttachment> link;

    void bind (juce::RangedAudioParameter& param)
    {
        for (int i = 0; i < buttons.size(); ++i)
        {
            buttons[i]->setClickingTogglesState (false);
            buttons[i]->onClick = [this, i] { link->setValueAsCompleteGesture ((float) i); };
        }
        link = std::make_unique<juce::ParameterAttachment> (param, [this] (float v)
        {
            for (int i = 0; i < buttons.size(); ++i)
                buttons[i]->setToggleState (i == juce::roundToInt (v), juce::dontSendNotification);
        });
        link->sendInitialUpdate();
    }
};

class Editor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit Editor (KickBass& p) : AudioProcessorEditor (p), proc (p)
    {
        setLookAndFeel (&look);
        addText (rates, { "1/8", "1/4", "1/2", "1", "2", "4" }, ids::rate);
        addText (modes, { "SYNC", "AUDIO", "MIDI" }, ids::mode);
        for (int i = 0; i < curves::count; ++i)
        {
            auto* b = new CurveButton();
            b->index = i;
            addAndMakeVisible (shapes.buttons.add (b));
        }
        shapes.bind (*proc.state.getParameter (ids::curve));

        setup (mix, ids::mix, juce::Slider::RotaryHorizontalVerticalDrag, " %", mixLink);
        setup (offset, ids::offset, juce::Slider::LinearHorizontal, " %", offsetLink);
        setup (thresh, ids::thresh, juce::Slider::LinearHorizontal, " dB", threshLink);
        setSize (900, 600);
        startTimerHz (30);
    }
    ~Editor() override { setLookAndFeel (nullptr); }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (col::back);
        g.setColour (col::text);
        g.setFont (juce::Font (juce::FontOptions (30.0f, juce::Font::bold)));
        g.drawText ("JDS KickBass", 24, 14, 260, 40, juce::Justification::centredLeft);

        g.setColour (col::screen);
        g.fillRoundedRectangle (screen.toFloat(), 8);
        const auto r = screen.toFloat().reduced (10);
        g.setColour (col::panel);
        for (int i = 1; i < 4; ++i)
            g.drawVerticalLine ((int) (r.getX() + r.getWidth() * i / 4), r.getY(), r.getBottom());

        g.setColour (col::dim.withAlpha (0.55f));
        const float bw = r.getWidth() / numBins;
        for (int i = 0; i < numBins; ++i)
        {
            const float h = juce::jmin (1.0f, proc.wave[(size_t) i].load()) * r.getHeight();
            g.fillRect (r.getX() + i * bw, r.getCentreY() - h * 0.5f, bw, h);
        }

        const int curve = (int) proc.value (ids::curve);
        const float m = proc.value (ids::mix) * 0.01f;
        juce::Path path;
        for (int i = 0; i <= 300; ++i)
        {
            const float x = i / 300.0f;
            const float y = 1.0f - m * (1.0f - curves::gain (curve, x));
            const juce::Point<float> pt (r.getX() + x * r.getWidth(), r.getBottom() - y * r.getHeight());
            i == 0 ? path.startNewSubPath (pt) : path.lineTo (pt);
        }
        g.setColour (col::accent);
        g.strokePath (path, juce::PathStrokeType (3.5f));
        const float phase = proc.uiPhase.load();
        if (phase < 1.0f)
        {
            g.setColour (col::text.withAlpha (0.6f));
            g.drawVerticalLine ((int) (r.getX() + phase * r.getWidth()), r.getY(), r.getBottom());
        }

        g.setColour (col::dim);
        g.setFont (juce::Font (juce::FontOptions (15.0f)));
        g.drawText ("Mix", 24, 560, 230, 24, juce::Justification::centred);
        g.drawText ("Desfase", 280, 550, 70, 24, juce::Justification::centredLeft);
        g.drawText ("Umbral", 590, 550, 60, 24, juce::Justification::centredLeft);
    }

    void resized() override
    {
        for (int i = 0; i < rates.buttons.size(); ++i)
            rates.buttons[i]->setBounds (300 + i * 50, 20, 46, 30);
        for (int i = 0; i < modes.buttons.size(); ++i)
            modes.buttons[i]->setBounds (660 + i * 74, 20, 70, 30);
        screen = { 24, 66, 852, 270 };
        mix.setBounds (24, 350, 230, 208);
        for (int i = 0; i < shapes.buttons.size(); ++i)
            shapes.buttons[i]->setBounds (280 + (i % 8) * 75, 356 + (i / 8) * 90, 71, 84);
        offset.setBounds (350, 548, 220, 28);
        thresh.setBounds (652, 548, 224, 28);
    }

private:
    using Link = std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>;

    void addText (Choices& group, const juce::StringArray& names, const char* id)
    {
        for (auto& n : names)
            addAndMakeVisible (group.buttons.add (new juce::TextButton (n)));
        group.bind (*proc.state.getParameter (id));
    }
    void setup (juce::Slider& s, const char* id, juce::Slider::SliderStyle style,
                const juce::String& suffix, Link& link)
    {
        s.setSliderStyle (style);
        const bool knob = style == juce::Slider::RotaryHorizontalVerticalDrag;
        s.setTextBoxStyle (knob ? juce::Slider::TextBoxBelow : juce::Slider::TextBoxRight,
                           false, knob ? 90 : 64, 22);
        addAndMakeVisible (s);
        link = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.state, id, s);
        s.setTextValueSuffix (suffix);
        s.updateText();
    }
    void timerCallback() override
    {
        thresh.setEnabled (proc.value (ids::mode) == Audio);
        thresh.setAlpha (thresh.isEnabled() ? 1.0f : 0.35f);
        repaint (screen);
    }

    KickBass& proc;
    Look look;
    Choices rates, modes, shapes;
    juce::Slider mix, offset, thresh;
    Link mixLink, offsetLink, threshLink;
    juce::Rectangle<int> screen;
};
