#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <atomic>
#include "Dsp.h"
#include "Presets.h"

class LoboTuneProcessor : public juce::AudioProcessor
{
public:
    LoboTuneProcessor();
    ~LoboTuneProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Lobo Tune"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return (int) getPresets().size(); }
    int getCurrentProgram() override { return currentProgram; }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;

    // valores para a interface (nota MIDI, -1 = sem voz)
    std::atomic<float> uiDet { -1.f }, uiTarget { -1.f }, uiOut { -1.f };

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void updateTarget (int root, const bool* mask, float inten);
    static float quantize (float midi, int root, const bool* mask);

    PitchDetector detector;
    PitchShifter shMain, shH1, shH2;
    FixedDelay dlL, dlR, dlM;

    std::atomic<float> *pVel, *pInt, *pTom, *pVib, *pHarm, *pMix, *pNota, *pEsc, *pHarmTipo, *pBypass;

    double sr = 44100.0;
    float targetCorr = 0.f, corrSmooth = 0.f, lfoPhase = 0.f, blendSmooth = 0.f;
    int unvoicedCount = 0, currentProgram = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LoboTuneProcessor)
};
