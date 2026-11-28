#include "PluginProcessor.h"
#include "PluginEditor.h"

using APF = juce::AudioParameterFloat;
using Attr = juce::AudioParameterFloatAttributes;

namespace
{
    juce::NormalisableRange<float> range (float lo, float hi, float step, float centre = 0.0f)
    {
        juce::NormalisableRange<float> r (lo, hi, step);
        if (centre > 0.0f) r.setSkewForCentre (centre);
        return r;
    }

    Attr dB()  { return Attr().withLabel ("dB").withStringFromValueFunction ([] (float v, int) { return juce::String (v, 1) + " dB"; }); }
    Attr hz()  { return Attr().withLabel ("Hz").withStringFromValueFunction ([] (float v, int)
                 { return v >= 1000.0f ? juce::String (v / 1000.0f, 2) + " kHz" : juce::String ((int) v) + " Hz"; }); }
    Attr pct() { return Attr().withLabel ("%").withStringFromValueFunction ([] (float v, int) { return juce::String ((int) std::round (v * 100.0f)) + "%"; }); }

    void addF (juce::AudioProcessorValueTreeState::ParameterLayout& l, const juce::String& id, const juce::String& name,
               juce::NormalisableRange<float> r, float def, Attr a)
    {
        l.add (std::make_unique<APF> (juce::ParameterID { id, 1 }, name, r, def, a));
    }
}

juce::AudioProcessorValueTreeState::ParameterLayout BeefMasterProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;

    // Input
    addF (l, "input", "Input", range (-24, 24, 0.1f), 0.0f, dB());
    addF (l, "gate", "Gate", range (-90, -20, 0.1f), -90.0f,
          Attr().withLabel ("dB").withStringFromValueFunction ([] (float v, int) { return v <= -89.9f ? juce::String ("Off") : juce::String (v, 1) + " dB"; }));
    addF (l, "tight", "Tight", range (20, 400, 1, 90), 80.0f, hz());

    // Saturator
    const char* bandNames[4] = { "Low", "Low Mid", "High Mid", "High" };
    const float drives[4] = { 3, 6, 6, 2 };
    for (int b = 0; b < 4; ++b)
    {
        addF (l, "drive" + juce::String (b), juce::String (bandNames[b]) + " Drive", range (0, 24, 0.1f), drives[b], dB());
        addF (l, "level" + juce::String (b), juce::String (bandNames[b]) + " Level", range (-24, 12, 0.1f), 0.0f, dB());
    }
    addF (l, "x0", "Crossover Low", range (40, 600, 1, 160), 160.0f, hz());
    addF (l, "x1", "Crossover Mid", range (200, 3000, 1, 800), 800.0f, hz());
    addF (l, "x2", "Crossover High", range (1000, 12000, 1, 3200), 3200.0f, hz());
    addF (l, "shift", "Band Shift", range (-1, 1, 0.01f), 0.0f,
          Attr().withLabel ("oct").withStringFromValueFunction ([] (float v, int) { return (v > 0 ? "+" : "") + juce::String (v, 2) + " oct"; }));
    addF (l, "satChar", "Character", range (0, 1, 0.01f), 0.3f, pct());
    addF (l, "satMix", "Saturator Mix", range (0, 1, 0.01f), 1.0f, pct());

    // Octave
    addF (l, "octBlend", "Octave Blend", range (0, 1, 0.01f), 0.0f, pct());
    addF (l, "octGrowl", "Octave Growl", range (0, 1, 0.01f), 0.25f, pct());
    l.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "octPre", 1 }, "Octave Into Clipper", false));

    // Clip Me Daddy
    l.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "clipStages", 1 }, "Clip Me Daddy Stages",
                                                         juce::StringArray { "Off", "1 Stage", "2 Stages", "3 Stages" }, 1));
    const int modes[3] = { beef::kSoft, beef::kDiode, beef::kHard };
    for (int s = 0; s < 3; ++s)
    {
        const juce::String n = "Clip " + juce::String (s + 1) + " ";
        addF (l, "clipDrive" + juce::String (s), n + "Drive", range (0, 24, 0.1f), 6.0f, dB());
        addF (l, "clipCeil" + juce::String (s), n + "Ceiling", range (-18, 0, 0.1f), -1.0f, dB());
        addF (l, "clipTrim" + juce::String (s), n + "Trim", range (-12, 12, 0.1f), 0.0f, dB());
        l.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "clipMode" + juce::String (s), 1 }, n + "Mode",
                                                             juce::StringArray { "Soft", "Hard", "Diode" }, modes[s]));
    }

    // Output
    addF (l, "fizz", "Fizz Cut", range (2000, 20000, 1, 8000), 9000.0f, hz());
    addF (l, "wet", "Make Me Wet ;)", range (0, 1, 0.01f), 0.0f, pct());
    addF (l, "wetSize", "Wet Size", range (0, 1, 0.01f), 0.5f, pct());
    addF (l, "output", "Output", range (-24, 12, 0.1f), 0.0f, dB());

    // Fuck Me doubler
    l.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "fuckMe", 1 }, "Fuck Me", false));
    addF (l, "fuckBlend", "Fuck Me Blend", range (0, 1, 0.01f), 1.0f, pct());
    return l;
}

BeefMasterProcessor::BeefMasterProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "BeefMaster", createLayout())
{
    pInput = raw ("input"); pGate = raw ("gate"); pTight = raw ("tight");
    for (int i = 0; i < 3; ++i) pX[i] = raw (("x" + juce::String (i)).toRawUTF8());
    pShift = raw ("shift");
    for (int b = 0; b < 4; ++b)
    {
        pDrive[b] = raw (("drive" + juce::String (b)).toRawUTF8());
        pLevel[b] = raw (("level" + juce::String (b)).toRawUTF8());
    }
    pChar = raw ("satChar"); pSatMix = raw ("satMix");
    pOctBlend = raw ("octBlend"); pOctGrowl = raw ("octGrowl"); pOctPre = raw ("octPre");
    pStages = raw ("clipStages");
    for (int s = 0; s < 3; ++s)
    {
        pClipDrive[s] = raw (("clipDrive" + juce::String (s)).toRawUTF8());
        pClipCeil[s]  = raw (("clipCeil"  + juce::String (s)).toRawUTF8());
        pClipTrim[s]  = raw (("clipTrim"  + juce::String (s)).toRawUTF8());
        pClipMode[s]  = raw (("clipMode"  + juce::String (s)).toRawUTF8());
    }
    pFuck = raw ("fuckMe"); pFuckBlend = raw ("fuckBlend");
    pFizz = raw ("fizz"); pWet = raw ("wet"); pWetSize = raw ("wetSize"); pOutput = raw ("output");
}

bool BeefMasterProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet(), out = layouts.getMainOutputChannelSet();
    const bool inOk  = in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo();
    const bool outOk = out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo();
    return inOk && outOk;
}

void BeefMasterProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    scratchR.assign ((size_t) juce::jmax (samplesPerBlock, 512), 0.0f);
    beef::Params p; readParams (p);
    dsp.setParams (p);
    dsp.prepare (sampleRate);
}

void BeefMasterProcessor::readParams (beef::Params& p) const
{
    p.inputDb = *pInput; p.gateDb = *pGate; p.tightHz = *pTight;
    for (int i = 0; i < 3; ++i) p.xover[i] = *pX[i];
    p.shiftOct = *pShift;
    for (int b = 0; b < 4; ++b) { p.bandDrive[b] = *pDrive[b]; p.bandLevel[b] = *pLevel[b]; }
    p.satChar = *pChar; p.satMix = *pSatMix;
    p.octBlend = *pOctBlend; p.octGrowl = *pOctGrowl; p.octPreClip = *pOctPre > 0.5f;
    p.clipStages = (int) std::lround (pStages->load());
    for (int s = 0; s < 3; ++s)
    {
        p.clipDriveDb[s] = *pClipDrive[s]; p.clipCeilDb[s] = *pClipCeil[s];
        p.clipTrimDb[s] = *pClipTrim[s];   p.clipMode[s] = (int) std::lround (pClipMode[s]->load());
    }
    p.fizzHz = *pFizz; p.wet = *pWet; p.wetSize = *pWetSize; p.outputDb = *pOutput;
    p.fuckMe = *pFuck > 0.5f; p.fuckBlend = *pFuckBlend;
}

void BeefMasterProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int numIn = getTotalNumInputChannels(), numOut = getTotalNumOutputChannels();
    const int n = buffer.getNumSamples();
    if (numOut == 0 || n == 0) return;

    beef::Params p; readParams (p);
    dsp.setParams (p);

    // processing is in-place safe: each sample is read before it is written
    const float* inL = buffer.getReadPointer (0);
    const float* inR = numIn > 1 ? buffer.getReadPointer (1) : nullptr;
    float* outL = buffer.getWritePointer (0);
    float* outR = numOut > 1 ? buffer.getWritePointer (1) : nullptr;

    if (outR != nullptr)
    {
        dsp.process (inL, inR, outL, outR, n);
    }
    else // mono out: the side signal cancels, so left == mono sum
    {
        const int cap = (int) scratchR.size();
        for (int off = 0; off < n; off += cap)
        {
            const int len = juce::jmin (cap, n - off);
            dsp.process (inL + off, inR ? inR + off : nullptr, outL + off, scratchR.data(), len);
        }
    }
}

void BeefMasterProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void BeefMasterProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessorEditor* BeefMasterProcessor::createEditor() { return new BeefMasterEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new BeefMasterProcessor(); }
