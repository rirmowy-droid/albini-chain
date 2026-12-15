#include "FundamentEditor.h"

using namespace fundament;

static const juce::Colour bg (0xff17181b), panel (0xff222428), accent (0xffe0a040), textC (0xffe8e4dc), dim (0xff8a8680);
static juce::String u8 (const char* s) { return juce::String::fromUTF8 (s); }

FundamentEditor::Look::Look()
{
    setColour (juce::ComboBox::backgroundColourId, panel.brighter (0.08f));
    setColour (juce::ComboBox::outlineColourId, dim.withAlpha (0.4f));
    setColour (juce::ComboBox::textColourId, textC);
    setColour (juce::ComboBox::arrowColourId, accent);
    setColour (juce::PopupMenu::backgroundColourId, panel);
    setColour (juce::PopupMenu::textColourId, textC);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, accent.withAlpha (0.35f));
    setColour (juce::PopupMenu::headerTextColourId, accent);
    setColour (juce::Slider::textBoxTextColourId, textC);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Label::textColourId, textC);
    setColour (juce::TextButton::buttonColourId, panel.brighter (0.1f));
    setColour (juce::TextButton::textColourOffId, textC);
}

void FundamentEditor::Look::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider&)
{
    const auto r = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (4);
    const float rad = juce::jmin (r.getWidth(), r.getHeight()) / 2, cx = r.getCentreX(), cy = r.getCentreY();
    const float ang = a0 + pos * (a1 - a0);
    juce::Path track; track.addCentredArc (cx, cy, rad - 2, rad - 2, 0, a0, a1, true);
    g.setColour (dim.withAlpha (0.35f)); g.strokePath (track, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    juce::Path val; val.addCentredArc (cx, cy, rad - 2, rad - 2, 0, a0, ang, true);
    g.setColour (accent); g.strokePath (val, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (panel.brighter (0.18f)); g.fillEllipse (cx - rad + 6, cy - rad + 6, (rad - 6) * 2, (rad - 6) * 2);
    juce::Path ptr; ptr.addRoundedRectangle (-1.5f, -(rad - 7), 3.0f, rad * 0.45f, 1.5f);
    g.setColour (textC); g.fillPath (ptr, juce::AffineTransform::rotation (ang).translated (cx, cy));
}

FundamentEditor::Knob* FundamentEditor::knob (const char* id)
{
    auto k = std::make_unique<Knob>();
    k->slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    k->slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 70, 16);
    k->slider.setPopupDisplayEnabled (false, false, nullptr);
    k->slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    k->slider.setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    for (auto& d : paramDefs()) if (std::strcmp (d.id, id) == 0) k->label.setText (u8 (d.name), juce::dontSendNotification);
    k->label.setJustificationType (juce::Justification::centred);
    k->label.setFont (juce::FontOptions (12.5f));
    k->label.setColour (juce::Label::textColourId, dim.brighter (0.4f));
    addAndMakeVisible (k->slider); addAndMakeVisible (k->label);
    k->att = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, id, k->slider);
    auto* raw = k.get(); knobs[id] = std::move (k); return raw;
}

FundamentEditor::Choice* FundamentEditor::choice (const char* id)
{
    auto c = std::make_unique<Choice>();
    for (auto& d : paramDefs()) if (std::strcmp (d.id, id) == 0)
    {
        int i = 1; for (auto* s : d.choices) c->box.addItem (u8 (s), i++);
        c->label.setText (u8 (d.name), juce::dontSendNotification);
    }
    c->label.setFont (juce::FontOptions (12.0f));
    c->label.setColour (juce::Label::textColourId, dim.brighter (0.4f));
    addAndMakeVisible (c->box); addAndMakeVisible (c->label);
    c->att = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, id, c->box);
    auto* raw = c.get(); choices[id] = std::move (c); return raw;
}

FundamentEditor::FundamentEditor (FundamentProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    setLookAndFeel (&look);

    for (auto* id : { "in_gain", "lowcut", "comp", "clank", "audible", "wah_pos", "fuzz", "boost", "di_lvl", "split",
                      "cl_lvl", "cl_drive", "cl_bass", "cl_mid", "cl_treble", "dt_lvl", "dt_drive", "dt_tone",
                      "eq_low", "eq_lomid", "eq_himid", "eq_high", "out_gain" })
        knob (id);
    for (auto* id : { "wah_mode", "cl_amp", "cl_cab", "cl_lowonly", "dt_amp", "dt_cab", "grunt", "attack" })
        choice (id);

    // presety pogrupowane według zespołów
    {
        const auto& ps = presets();
        juce::String group;
        for (size_t i = 0; i < ps.size(); ++i)
        {
            if (group != u8 (ps[i].group)) { group = u8 (ps[i].group); presetBox.addSectionHeading (group); }
            presetBox.addItem (u8 (ps[i].name), (int) i + 1);
        }
        presetBox.setTextWhenNothingSelected ("Preset...");
        presetBox.onChange = [this]
        {
            const int idx = presetBox.getSelectedId() - 1;
            if (idx >= 0 && idx != proc.currentPreset) proc.applyPreset (idx);
            updateHint();
        };
        addAndMakeVisible (presetBox);
    }
    hint.setFont (juce::FontOptions (13.0f));
    hint.setColour (juce::Label::textColourId, dim.brighter (0.5f));
    hint.setJustificationType (juce::Justification::centredLeft);
    hint.setMinimumHorizontalScale (0.8f);
    addAndMakeVisible (hint);

    for (int s = 0; s < 2; ++s)
    {
        irLoad[s].setButtonText (s == 0 ? u8 ("Wczytaj IR A") : u8 ("Wczytaj IR B"));
        irLoad[s].onClick = [this, s] { chooseIR (s); };
        irClear[s].setButtonText ("x");
        irClear[s].onClick = [this, s] { proc.clearIR (s); };
        irName[s].setFont (juce::FontOptions (12.5f));
        irName[s].setColour (juce::Label::textColourId, dim.brighter (0.4f));
        for (juce::Component* c : { (juce::Component*) &irLoad[s], (juce::Component*) &irClear[s], (juce::Component*) &irName[s] }) addAndMakeVisible (c);
    }

    setSize (1120, 640);
    startTimerHz (10);
    timerCallback();
}

FundamentEditor::~FundamentEditor() { stopTimer(); setLookAndFeel (nullptr); }

void FundamentEditor::updateHint()
{
    const auto& ps = presets();
    const int i = proc.currentPreset;
    if (juce::isPositiveAndBelow (i, (int) ps.size()))
        hint.setText (u8 (ps[(size_t) i].hint), juce::dontSendNotification);
    lastPreset = i;
}

void FundamentEditor::timerCallback()
{
    if (proc.currentPreset != lastPreset)
    {
        presetBox.setSelectedId (proc.currentPreset + 1, juce::dontSendNotification);
        updateHint();
    }
    for (int s = 0; s < 2; ++s)
    {
        const auto n = proc.getIRName (s);
        irName[s].setText (n.isEmpty() ? u8 ("brak - wybierz kolumnę IR A/B w torze, żeby jej użyć") : n, juce::dontSendNotification);
        irClear[s].setEnabled (n.isNotEmpty());
    }
}

void FundamentEditor::chooseIR (int slot)
{
    chooser = std::make_unique<juce::FileChooser> (u8 ("Wybierz plik IR kolumny (.wav)"),
                                                   lastFolder.isDirectory() ? lastFolder : juce::File::getSpecialLocation (juce::File::userDocumentsDirectory),
                                                   "*.wav;*.aif;*.aiff");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
        [this, slot] (const juce::FileChooser& fc)
        {
            const auto f = fc.getResult();
            if (f.existsAsFile())
            {
                lastFolder = f.getParentDirectory();
                if (! proc.loadIR (slot, f))
                    juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Fundament", u8 ("Nie udało się wczytać tego pliku."));
            }
        });
}

void FundamentEditor::paint (juce::Graphics& g)
{
    g.fillAll (bg);
    g.setColour (accent);
    g.setFont (juce::FontOptions (26.0f, juce::Font::bold));
    g.drawText ("FUNDAMENT", 18, 10, 220, 34, juce::Justification::centredLeft);
    g.setColour (dim);
    g.setFont (juce::FontOptions (12.0f));
    g.drawText (u8 ("bas · metal · rock"), 20, 40, 220, 16, juce::Justification::centredLeft);

    for (auto& s : sections)
    {
        g.setColour (panel);
        g.fillRoundedRectangle (s.area.toFloat(), 8.0f);
        g.setColour (accent.withAlpha (0.9f));
        g.setFont (juce::FontOptions (13.5f, juce::Font::bold));
        g.drawText (s.title, s.area.getX() + 12, s.area.getY() + 6, s.area.getWidth() - 20, 18, juce::Justification::centredLeft);
    }
}

void FundamentEditor::resized()
{
    sections.clear();
    presetBox.setBounds (250, 14, 300, 28);
    hint.setBounds (566, 10, getWidth() - 580, 36);

    const int kw = 74, kh = 92, top = 64, pad = 10;
    auto placeKnob = [this] (const char* id, int x, int y)
    {
        auto* k = knobs[id].get();
        k->label.setBounds (x - 6, y, 86, 16);
        k->slider.setBounds (x, y + 16, 74, 74);
    };
    auto placeChoice = [this] (const char* id, int x, int y, int w)
    {
        auto* c = choices[id].get();
        c->label.setBounds (x, y, w, 16);
        c->box.setBounds (x, y + 16, w, 24);
    };
    auto section = [this] (const char* title, int x, int y, int w, int h)
    {
        sections.push_back ({ u8 (title), { x, y, w, h } });
    };

    // rząd 1: wejście | efekty
    int y = top;
    section ("Wejście", pad, y, 5 * kw + 30, kh + 34);
    { int x = pad + 14; for (auto* id : { "in_gain", "lowcut", "comp", "clank", "audible" }) { placeKnob (id, x, y + 26); x += kw; } }
    const int fxX = pad + 5 * kw + 30 + pad;
    section ("Efekty (kaczka, fuzz, boost)", fxX, y, 150 + 3 * (kw + 6) + 4, kh + 34);
    placeChoice ("wah_mode", fxX + 14, y + 40, 120);
    { int x = fxX + 150; for (auto* id : { "wah_pos", "fuzz", "boost" }) { placeKnob (id, x, y + 26); x += kw + 6; } }
    { const int dx = fxX + 150 + 3 * (kw + 6) + 4 + pad; section ("Tor DI (czysty dół)", dx, y, getWidth() - dx - pad, kh + 34);
      placeKnob ("di_lvl", dx + 14, y + 26); placeKnob ("split", dx + 14 + kw + 6, y + 26); }

    // rząd 2: czysty wzmacniacz
    y += kh + 34 + pad;
    section ("Czysty wzmacniacz", pad, y, getWidth() - 2 * pad, kh + 34);
    placeChoice ("cl_amp", pad + 14, y + 26, 160);
    placeChoice ("cl_cab", pad + 14, y + 72, 160);
    placeChoice ("cl_lowonly", pad + 190, y + 26, 130);
    { int x = pad + 340; for (auto* id : { "cl_lvl", "cl_drive", "cl_bass", "cl_mid", "cl_treble" }) { placeKnob (id, x, y + 26); x += kw + 10; } }

    // rząd 3: brudny wzmacniacz
    y += kh + 34 + pad;
    section ("Brudny wzmacniacz (góra pasma od podziału)", pad, y, getWidth() - 2 * pad, kh + 34);
    placeChoice ("dt_amp", pad + 14, y + 26, 160);
    placeChoice ("dt_cab", pad + 14, y + 72, 160);
    placeChoice ("grunt", pad + 190, y + 26, 130);
    placeChoice ("attack", pad + 190, y + 72, 130);
    { int x = pad + 340; for (auto* id : { "dt_lvl", "dt_drive", "dt_tone" }) { placeKnob (id, x, y + 26); x += kw + 10; } }

    // rząd 4: korektor + wyjście
    y += kh + 34 + pad;
    section ("Korektor i wyjście", pad, y, getWidth() - 2 * pad, kh + 34);
    { int x = pad + 14; for (auto* id : { "eq_low", "eq_lomid", "eq_himid", "eq_high" }) { placeKnob (id, x, y + 26); x += kw + 10; }
      placeKnob ("out_gain", x + 20, y + 26); }
    // IR na prawo w tym samym rzędzie
    {
        const int ix = pad + 5 * (kw + 10) + 60;
        for (int s = 0; s < 2; ++s)
        {
            const int iy = y + 34 + s * 34;
            irLoad[s].setBounds (ix, iy, 120, 26);
            irClear[s].setBounds (ix + 124, iy, 26, 26);
            irName[s].setBounds (ix + 156, iy, getWidth() - ix - 170, 26);
        }
    }
}
