#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "BeefMasterDSP.h"

class BeefMasterProcessor : public juce::AudioProcessor
{
public:
    BeefMasterProcessor();
    ~BeefMasterProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.05; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    juce::AudioProcessorValueTreeState apvts;

private:
    std::atomic<float>* raw (const char* id) { return apvts.getRawParameterValue (id); }
    void readParams (beef::Params& p) const;

    beef::BeefMasterDSP dsp;
    std::vector<float> scratchR;

    std::atomic<float> *pInput, *pGate, *pTight, *pX[3], *pShift, *pDrive[4], *pLevel[4],
                       *pChar, *pSatMix, *pOctBlend, *pOctGrowl, *pOctPre, *pStages,
                       *pClipDrive[3], *pClipCeil[3], *pClipTrim[3], *pClipMode[3],
                       *pFizz, *pWet, *pWetSize, *pOutput, *pFuck, *pFuckBlend;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BeefMasterProcessor)
};
