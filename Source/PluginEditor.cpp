#include "PluginEditor.h"

using namespace Cores;

// ---------------------------------------------------------------- LookAndFeel
LoboLookAndFeel::LoboLookAndFeel()
{
    setColour (juce::ComboBox::backgroundColourId, painel.brighter (0.05f));
    setColour (juce::ComboBox::outlineColourId, linha);
    setColour (juce::ComboBox::textColourId, texto);
    setColour (juce::ComboBox::arrowColourId, verde);
    setColour (juce::PopupMenu::backgroundColourId, painel);
    setColour (juce::PopupMenu::textColourId, texto);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, verde.withAlpha (0.25f));
    setColour (juce::PopupMenu::highlightedTextColourId, texto);
    setColour (juce::Slider::textBoxTextColourId, texto);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::TextButton::textColourOffId, texto);
    setColour (juce::TextButton::textColourOnId, fundo);
}

void LoboLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                        float start, float end, juce::Slider&)
{
    auto b = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (8.f);
    const float r = juce::jmin (b.getWidth(), b.getHeight()) * 0.5f;
    const auto c = b.getCentre();
    const juce::PathStrokeType st (9.f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);

    juce::Path track;
    track.addCentredArc (c.x, c.y, r, r, 0.f, start, end, true);
    g.setColour (linha);
    g.strokePath (track, st);

    const float ang = start + pos * (end - start);
    juce::Path val;
    val.addCentredArc (c.x, c.y, r, r, 0.f, start, ang, true);
    g.setGradientFill (juce::ColourGradient (verde, b.getX(), b.getBottom(),
                                             verde2, b.getRight(), b.getY(), false));
    g.strokePath (val, st);

    const float ri = r * 0.68f;
    g.setColour (juce::Colour (0xff0c1712));
    g.fillEllipse (c.x - ri, c.y - ri, ri * 2.f, ri * 2.f);
    g.setColour (linha.brighter (0.2f));
    g.drawEllipse (c.x - ri, c.y - ri, ri * 2.f, ri * 2.f, 1.5f);

    const float a = r * 0.22f, bb = r * 0.58f;
    g.setColour (texto);
    g.drawLine (c.x + a * std::sin (ang), c.y - a * std::cos (ang),
                c.x + bb * std::sin (ang), c.y - bb * std::cos (ang), 3.f);
}

void LoboLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& btn, const juce::Colour&,
                                            bool highlighted, bool)
{
    auto b = btn.getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (btn.getToggleState() ? verde : painel.brighter (0.05f));
    g.fillRoundedRectangle (b, 8.f);
    g.setColour (highlighted ? verde : linha);
    g.drawRoundedRectangle (b, 8.f, 1.f);
}

// ---------------------------------------------------------------- Editor
LoboTuneEditor::LoboTuneEditor (LoboTuneProcessor& p) : AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&lnf);
    setSize (940, 580);

    for (int i = 0; i < N; ++i)
    {
        auto& k = knobs[(size_t) i];
        k.setSliderStyle (juce::Slider::RotaryVerticalDrag);
        k.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 70, 20);
        k.setRotaryParameters (juce::MathConstants<float>::pi * 1.2f,
                               juce::MathConstants<float>::pi * 2.8f, true);
        k.setNumDecimalPlacesToDisplay (0);
        if (i == 2) { k.setTextValueSuffix (" st"); k.setDoubleClickReturnValue (true, 0.0); }
        else        { k.setTextValueSuffix (" %");  k.setDoubleClickReturnValue (true, i == 0 ? 70.0 : (i == 1 || i == 5) ? 100.0 : 0.0); }
        k.setLookAndFeel (&lnf);
        addAndMakeVisible (k);
        att[(size_t) i] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
                              proc.apvts, ids[i], k);
    }

    juce::StringArray notas, escalas;
    for (auto* n : kNotas) notas.add (n);
    for (auto* e : kEscalas) escalas.add (e);
    notaBox.addItemList (notas, 1);
    escBox.addItemList (escalas, 1);
    harmBox.addItemList (juce::StringArray { "Off", "Terca", "Quinta", "Oitava acima", "Oitava abaixo", "Acorde" }, 1);
    addAndMakeVisible (notaBox);
    addAndMakeVisible (escBox);
    addAndMakeVisible (harmBox);
    notaAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "nota", notaBox);
    escAtt  = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "esc", escBox);
    harmAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "harmTipo", harmBox);

    const auto& all = getPresets();
    for (size_t i = 0; i < all.size(); ++i)
        presetBox.addItem (juce::String (all[i].name), (int) i + 1);
    presetBox.setTextWhenNothingSelected ("Escolha um estilo de voz");
    presetBox.onChange = [this] { proc.setCurrentProgram (presetBox.getSelectedId() - 1); };
    addAndMakeVisible (presetBox);

    prevBtn.onClick = [this]
    {
        const int n = proc.getNumPrograms(), id = presetBox.getSelectedId();
        presetBox.setSelectedId (id <= 1 ? n : id - 1, juce::sendNotificationAsync);
    };
    nextBtn.onClick = [this]
    {
        const int n = proc.getNumPrograms(), id = presetBox.getSelectedId();
        presetBox.setSelectedId (id >= n || id == 0 ? 1 : id + 1, juce::sendNotificationAsync);
    };
    addAndMakeVisible (prevBtn);
    addAndMakeVisible (nextBtn);

    bypassBtn.setClickingTogglesState (true);
    addAndMakeVisible (bypassBtn);
    bypassAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
                    proc.apvts, "bypass", bypassBtn);

    trDet.fill (-1.f);
    trOut.fill (-1.f);
    startTimerHz (30);
}

LoboTuneEditor::~LoboTuneEditor()
{
    stopTimer();
    for (auto& k : knobs) k.setLookAndFeel (nullptr);
    setLookAndFeel (nullptr);
}

juce::String LoboTuneEditor::noteName (float midi)
{
    if (midi < 0.f) return "--";
    const int m = (int) std::lround (midi);
    return juce::String (kNotas[((m % 12) + 12) % 12]) + juce::String (m / 12 - 1);
}

void LoboTuneEditor::timerCallback()
{
    const float d = proc.uiDet.load(), o = proc.uiOut.load();
    curDet = d;
    curTarget = proc.uiTarget.load();
    for (int i = 0; i < H - 1; ++i) { trDet[(size_t) i] = trDet[(size_t) i + 1]; trOut[(size_t) i] = trOut[(size_t) i + 1]; }
    trDet[H - 1] = d;
    trOut[H - 1] = o;
    if (d > 0.f) center += (d - center) * 0.05f;
    repaint();
}

void LoboTuneEditor::resized()
{
    auto r = getLocalBounds().reduced (16);
    auto top = r.removeFromTop (44);
    top.removeFromLeft (230);                     // logo + titulo
    bypassBtn.setBounds (top.removeFromRight (90).reduced (0, 4));
    top.removeFromRight (10);
    prevBtn.setBounds (top.removeFromLeft (36).reduced (0, 4));
    top.removeFromLeft (6);
    nextBtn.setBounds (top.removeFromRight (36).reduced (0, 4));
    top.removeFromRight (6);
    presetBox.setBounds (top.reduced (0, 4));

    r.removeFromTop (10);
    auto row = r.removeFromTop (46);
    const int cw = 170;
    notaBox.setBounds (row.removeFromLeft (cw).withTrimmedTop (18));
    row.removeFromLeft (14);
    escBox.setBounds (row.removeFromLeft (cw).withTrimmedTop (18));
    row.removeFromLeft (14);
    harmBox.setBounds (row.removeFromLeft (cw).withTrimmedTop (18));

    r.removeFromTop (8);
    traceArea = r.removeFromTop (230).toFloat();
    r.removeFromTop (12);

    const int w = r.getWidth() / N;
    for (int i = 0; i < N; ++i)
    {
        auto cell = r.removeFromLeft (w);
        cell.removeFromBottom (36);
        knobs[(size_t) i].setBounds (cell.withTrimmedTop (2));
    }
}

void LoboTuneEditor::drawWolf (juce::Graphics& g, juce::Rectangle<float> area)
{
    juce::Path head;
    const float hp[][2] = { {12,4},{36,30},{50,27},{64,30},{88,4},{94,46},{82,68},{63,82},{57,96},{50,100},{43,96},{37,82},{18,68},{6,46} };
    head.startNewSubPath (hp[0][0], hp[0][1]);
    for (int i = 1; i < 14; ++i) head.lineTo (hp[i][0], hp[i][1]);
    head.closeSubPath();

    auto tri = [] (std::initializer_list<std::pair<float, float>> pts)
    {
        juce::Path p; bool first = true;
        for (auto& q : pts) { if (first) p.startNewSubPath (q.first, q.second); else p.lineTo (q.first, q.second); first = false; }
        p.closeSubPath();
        return p;
    };

    const auto tf = juce::AffineTransform::fromTargetPoints (0.f, 0.f, area.getX(), area.getY(),
                                                             100.f, 0.f, area.getRight(), area.getY(),
                                                             0.f, 100.f, area.getX(), area.getBottom());
    g.setGradientFill (juce::ColourGradient (verde2, area.getX(), area.getY(),
                                             verde, area.getRight(), area.getBottom(), false));
    g.fillPath (head, tf);

    g.setColour (fundo);
    g.fillPath (tri ({ {19,16},{32,33},{21,42} }), tf);
    g.fillPath (tri ({ {81,16},{68,33},{79,42} }), tf);
    g.fillPath (tri ({ {24,47},{43,52},{34,58} }), tf);
    g.fillPath (tri ({ {76,47},{57,52},{66,58} }), tf);
    g.fillPath (tri ({ {47,58},{53,58},{52,84},{48,84} }), tf);
    g.fillPath (tri ({ {43,88},{57,88},{50,97} }), tf);
}

void LoboTuneEditor::paint (juce::Graphics& g)
{
    g.fillAll (fundo);
    g.setColour (painel);
    g.fillRoundedRectangle (getLocalBounds().toFloat().reduced (6.f), 14.f);

    // logo + titulo
    drawWolf (g, { 22.f, 20.f, 40.f, 40.f });
    g.setColour (verde);
    g.setFont (juce::Font (juce::FontOptions (20.f, juce::Font::bold)));
    g.drawText ("LOBO TUNE", 72, 22, 160, 36, juce::Justification::centredLeft);

    // legendas das caixas
    g.setColour (mudo);
    g.setFont (11.f);
    g.drawText ("NOTA (tom)", notaBox.getX(), notaBox.getY() - 16, 120, 14, juce::Justification::left);
    g.drawText ("ESCALA", escBox.getX(), escBox.getY() - 16, 120, 14, juce::Justification::left);
    g.drawText ("HARMONIA", harmBox.getX(), harmBox.getY() - 16, 120, 14, juce::Justification::left);

    // ---- area do grafico de pitch
    g.setColour (juce::Colour (0xff0b140f));
    g.fillRoundedRectangle (traceArea, 10.f);
    g.setColour (linha);
    g.drawRoundedRectangle (traceArea, 10.f, 1.f);

    const auto ta = traceArea.reduced (10.f, 8.f).withTrimmedLeft (26.f);
    const float range = 24.f;                       // semitons visiveis
    const float lo = center - range * 0.5f;
    auto yOf = [&] (float m) { return ta.getBottom() - (m - lo) / range * ta.getHeight(); };

    const int root = (int) proc.apvts.getRawParameterValue ("nota")->load();
    const bool* mask = scaleMask ((int) proc.apvts.getRawParameterValue ("esc")->load());
    {
        juce::Graphics::ScopedSaveState ss (g);
        g.reduceClipRegion (traceArea.toNearestInt());
        g.setFont (9.f);
        for (int m = (int) std::floor (lo) - 1; m <= (int) std::ceil (lo + range) + 1; ++m)
        {
            const int pc = ((m - root) % 12 + 12) % 12;
            const float y = yOf ((float) m);
            if (y < ta.getY() - 2 || y > ta.getBottom() + 2) continue;
            const bool ok = mask[pc];
            g.setColour (ok ? (pc == 0 ? verde.withAlpha (0.45f) : verde.withAlpha (0.16f)) : linha.withAlpha (0.35f));
            g.drawHorizontalLine ((int) y, ta.getX(), ta.getRight());
            if (ok)
            {
                g.setColour (pc == 0 ? verde : mudo);
                g.drawText (noteName ((float) m), (int) traceArea.getX() + 6, (int) y - 6, 30, 12, juce::Justification::left);
            }
        }

        auto drawTrace = [&] (const std::array<float, H>& tr, juce::Colour c, float thick)
        {
            juce::Path p; bool pen = false;
            for (int i = 0; i < H; ++i)
            {
                if (tr[(size_t) i] < 0.f) { pen = false; continue; }
                const float x = ta.getX() + ta.getWidth() * (float) i / (float) (H - 1);
                const float y = juce::jlimit (ta.getY(), ta.getBottom(), yOf (tr[(size_t) i]));
                if (! pen) { p.startNewSubPath (x, y); pen = true; } else p.lineTo (x, y);
            }
            g.setColour (c);
            g.strokePath (p, juce::PathStrokeType (thick, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        };
        drawTrace (trDet, juce::Colour (0xff6f8f7e), 1.6f);
        drawTrace (trOut, verde, 2.6f);
    }

    g.setFont (juce::Font (juce::FontOptions (22.f, juce::Font::bold)));
    g.setColour (texto);
    g.drawText (curDet >= 0.f ? noteName (curDet) + "  >  " + noteName (curTarget) : "--",
                traceArea.toNearestInt().removeFromTop (34).removeFromRight (190).withTrimmedRight (12),
                juce::Justification::centredRight);
    g.setFont (11.f);
    g.setColour (mudo);
    g.drawText ("cinza = voz original   verde = voz corrigida",
                traceArea.toNearestInt().removeFromBottom (18).withTrimmedLeft (36),
                juce::Justification::left);

    // ---- rotulos dos knobs
    for (int i = 0; i < N; ++i)
    {
        auto kb = knobs[(size_t) i].getBounds();
        g.setColour (texto);
        g.setFont (juce::Font (juce::FontOptions (13.f, juce::Font::bold)));
        g.drawText (nomes[i], kb.getX(), kb.getBottom() + 4, kb.getWidth(), 16, juce::Justification::centred);
        g.setColour (mudo);
        g.setFont (11.f);
        g.drawText (subs[i], kb.getX(), kb.getBottom() + 19, kb.getWidth(), 14, juce::Justification::centred);
    }
}
