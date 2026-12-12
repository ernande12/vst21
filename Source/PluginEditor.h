#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"

namespace Cores
{
    const juce::Colour fundo  { 0xff0a120e };
    const juce::Colour painel { 0xff101c15 };
    const juce::Colour linha  { 0xff1c3026 };
    const juce::Colour verde  { 0xff2ee59d };
    const juce::Colour verde2 { 0xff9dff5c };
    const juce::Colour texto  { 0xffdcefe5 };
    const juce::Colour mudo   { 0xff6f8f7e };
}

class LoboLookAndFeel : public juce::LookAndFeel_V4
{
public:
    LoboLookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float start, float end, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&,
                               bool highlighted, bool down) override;
};

class LoboTuneEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit LoboTuneEditor (LoboTuneProcessor&);
    ~LoboTuneEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    static void drawWolf (juce::Graphics&, juce::Rectangle<float> area);
    static juce::String noteName (float midi);

    LoboTuneProcessor& proc;
    LoboLookAndFeel lnf;

    static constexpr int N = 6;
    const char* ids[N]   = { "vel", "inten", "tom", "vib", "harm", "mix" };
    const char* nomes[N] = { "VELOCIDADE", "INTENSIDADE", "TOM", "VIBRATO", "HARMONIA", "MIX" };
    const char* subs[N]  = { "100 = robo", "quanto corrige", "semitons", "oscilacao", "nivel das vozes", "seco / efeito" };

    std::array<juce::Slider, N> knobs;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>, N> att;

    juce::ComboBox presetBox, notaBox, escBox, harmBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> notaAtt, escAtt, harmAtt;
    juce::TextButton prevBtn { "<" }, nextBtn { ">" }, bypassBtn { "BYPASS" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> bypassAtt;

    static constexpr int H = 150;   // pontos do historico (~5 s)
    std::array<float, H> trDet {}, trOut {};
    float center = 60.f, curDet = -1.f, curTarget = -1.f;

    juce::Rectangle<float> traceArea;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LoboTuneEditor)
};
