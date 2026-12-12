#include "PluginProcessor.h"
#include "PluginEditor.h"

juce::AudioProcessorValueTreeState::ParameterLayout LoboTuneProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;

    auto f = [&] (const char* id, const char* nome, float lo, float hi, float def)
    {
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, nome,
                                                      NormalisableRange<float> (lo, hi, 0.1f), def));
    };
    f ("vel",   "Velocidade",  0.f, 100.f, 70.f);
    f ("inten", "Intensidade", 0.f, 100.f, 100.f);
    f ("tom",   "Tom",        -12.f, 12.f, 0.f);
    f ("vib",   "Vibrato",     0.f, 100.f, 0.f);
    f ("harm",  "Harmonia",    0.f, 100.f, 0.f);
    f ("mix",   "Mix",         0.f, 100.f, 100.f);

    StringArray notas, escalas;
    for (auto* n : kNotas) notas.add (n);
    for (auto* e : kEscalas) escalas.add (e);
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "nota", 1 }, "Nota", notas, 0));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "esc", 1 }, "Escala", escalas, 0));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "harmTipo", 1 }, "Tipo de harmonia",
               StringArray { "Off", "Terca", "Quinta", "Oitava acima", "Oitava abaixo", "Acorde" }, 0));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "bypass", 1 }, "Bypass", false));
    return l;
}

LoboTuneProcessor::LoboTuneProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
    pVel = apvts.getRawParameterValue ("vel");
    pInt = apvts.getRawParameterValue ("inten");
    pTom = apvts.getRawParameterValue ("tom");
    pVib = apvts.getRawParameterValue ("vib");
    pHarm = apvts.getRawParameterValue ("harm");
    pMix = apvts.getRawParameterValue ("mix");
    pNota = apvts.getRawParameterValue ("nota");
    pEsc = apvts.getRawParameterValue ("esc");
    pHarmTipo = apvts.getRawParameterValue ("harmTipo");
    pBypass = apvts.getRawParameterValue ("bypass");
}

bool LoboTuneProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    return l.getMainInputChannelSet() == juce::AudioChannelSet::stereo()
        && l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void LoboTuneProcessor::prepareToPlay (double sampleRate, int)
{
    sr = sampleRate;
    int win = (int) (0.035 * sr);
    win &= ~1;
    shMain.prepare (win);
    shH1.prepare (win);
    shH2.prepare (win);
    dlL.prepare (win / 2);
    dlR.prepare (win / 2);
    dlM.prepare (win / 2);
    detector.prepare (sr);
    setLatencySamples (win / 2);
    targetCorr = corrSmooth = lfoPhase = blendSmooth = 0.f;
    unvoicedCount = 0;
}

float LoboTuneProcessor::quantize (float midi, int root, const bool* mask)
{
    const int base = (int) std::floor (midi);
    float best = midi, bd = 1.0e9f;
    for (int c = base - 7; c <= base + 8; ++c)
    {
        const int pc = ((c - root) % 12 + 12) % 12;
        if (! mask[pc]) continue;
        const float d = std::abs ((float) c - midi);
        if (d < bd) { bd = d; best = (float) c; }
    }
    return best;
}

void LoboTuneProcessor::updateTarget (int root, const bool* mask, float inten)
{
    if (detector.voiced)
    {
        const float midi = 69.f + 12.f * std::log2 (detector.hz / 440.f);
        const float alvo = quantize (midi, root, mask);
        targetCorr = (alvo - midi) * inten;
        unvoicedCount = 0;
        uiDet.store (midi);
        uiTarget.store (alvo);
        uiOut.store (midi + corrSmooth);
    }
    else
    {
        if (++unvoicedCount > 6) targetCorr = 0.f;
        uiDet.store (-1.f);
        uiTarget.store (-1.f);
        uiOut.store (-1.f);
    }
}

void LoboTuneProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    if (n == 0 || buffer.getNumChannels() < 2) return;

    float* L = buffer.getWritePointer (0);
    float* R = buffer.getWritePointer (1);

    const bool byp = pBypass->load() > 0.5f;
    const float vel = pVel->load(), inten = pInt->load() / 100.f, tom = pTom->load();
    const float vib = pVib->load(), harmLvl = pHarm->load() / 100.f, mix = pMix->load() / 100.f;
    const int root = (int) pNota->load(), esc = (int) pEsc->load(), hTipo = (int) pHarmTipo->load();
    const bool* mask = scaleMask (esc);

    // intervalos de harmonia
    const int terca = scaleIsMinorish (esc) ? 3 : 4;
    int iv1 = 0, iv2 = 0; bool h1On = false, h2On = false;
    switch (hTipo)
    {
        case 1: iv1 = terca; h1On = true; break;
        case 2: iv1 = 7;     h1On = true; break;
        case 3: iv1 = 12;    h1On = true; break;
        case 4: iv1 = -12;   h1On = true; break;
        case 5: iv1 = terca; iv2 = 7; h1On = h2On = true; break;
        default: break;
    }
    const float hNorm = 1.f / (1.f + 0.5f * (h1On ? harmLvl : 0.f));
    const float r1 = std::exp2 ((float) iv1 / 12.f), r2 = std::exp2 ((float) iv2 / 12.f);

    // tempo de resposta da afinacao
    const float tau = 0.0005f * std::pow (1200.f, 1.f - vel / 100.f);
    const float coef = 1.f - std::exp (-1.f / (tau * (float) sr));
    const float vibDepth = vib / 100.f * 0.35f;   // semitons
    const float lfoInc = 6.28318530718f * 5.5f / (float) sr;

    for (int i = 0; i < n; ++i)
    {
        const float l = L[i], r = R[i];
        const float mono = 0.5f * (l + r);
        const float dL = dlL.process (l), dR = dlR.process (r), dM = dlM.process (mono);

        if (byp) { L[i] = dL; R[i] = dR; continue; }

        if (detector.push (mono)) updateTarget (root, mask, inten);

        corrSmooth += (targetCorr - corrSmooth) * coef;
        lfoPhase += lfoInc; if (lfoPhase > 6.28318530718f) lfoPhase -= 6.28318530718f;
        const float semis = corrSmooth + tom + std::sin (lfoPhase) * vibDepth;
        const float ratio = std::exp2 (semis / 12.f);

        // perto de 1.0 o shifter vira filtro "comb": mistura com o sinal seco atrasado
        const float b = std::min (1.f, std::abs (ratio - 1.f) / 0.012f);
        blendSmooth += (b - blendSmooth) * 0.002f;
        const float shifted = shMain.process (mono, ratio);
        const float main = blendSmooth * shifted + (1.f - blendSmooth) * dM;

        float wetL = main, wetR = main;
        if (h1On)
        {
            const float h1 = shH1.process (mono, ratio * r1);
            float h2 = 0.f;
            if (h2On) h2 = shH2.process (mono, ratio * r2);
            wetL = (main + harmLvl * (0.8f * h1 + 0.4f * h2)) * hNorm;
            wetR = (main + harmLvl * (0.4f * h1 + 0.8f * h2)) * hNorm;
        }

        L[i] = dL * (1.f - mix) + wetL * mix;
        R[i] = dR * (1.f - mix) + wetR * mix;
    }
}

void LoboTuneProcessor::setCurrentProgram (int index)
{
    const auto& all = getPresets();
    if (index < 0 || index >= (int) all.size()) return;
    currentProgram = index;
    const auto& p = all[(size_t) index];

    auto setP = [this] (const char* id, float v)
    {
        if (auto* prm = apvts.getParameter (id))
        {
            prm->beginChangeGesture();
            prm->setValueNotifyingHost (prm->convertTo0to1 (v));
            prm->endChangeGesture();
        }
    };
    setP ("vel", p.vel);   setP ("inten", p.inten); setP ("tom", p.tom);
    setP ("vib", p.vib);   setP ("mix", p.mix);     setP ("harm", p.harm);
    setP ("harmTipo", (float) p.harmTipo);
    setP ("esc", (float) p.escala);
}

const juce::String LoboTuneProcessor::getProgramName (int index)
{
    const auto& all = getPresets();
    if (index < 0 || index >= (int) all.size()) return {};
    return juce::String (all[(size_t) index].name);
}

void LoboTuneProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void LoboTuneProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessorEditor* LoboTuneProcessor::createEditor() { return new LoboTuneEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new LoboTuneProcessor(); }
