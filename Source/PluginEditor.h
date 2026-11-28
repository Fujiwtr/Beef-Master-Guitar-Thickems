#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <map>
#include "PluginProcessor.h"

// Nightclub look: mirror-ball knobs with neon rings, neon section signs.
class ClubLook : public juce::LookAndFeel_V4
{
public:
    ClubLook();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool highlighted, bool down) override;
    void drawComboBox (juce::Graphics&, int w, int h, bool down, int bx, int by, int bw, int bh, juce::ComboBox&) override;

private:
    const juce::Image& discoBall (int diameter);
    std::map<int, juce::Image> ballCache;
};

// The "Fuck Me" switch: red velvet curtains that slide open to reveal a neon sign.
class CurtainButton : public juce::Button, private juce::Timer
{
public:
    CurtainButton();
    void paintButton (juce::Graphics&, bool highlighted, bool down) override;

private:
    void timerCallback() override;
    float openAmt = 0.0f;
    float flicker = 1.0f;
    int frame = 0;
};

class BeefMasterEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit BeefMasterEditor (BeefMasterProcessor&);
    ~BeefMasterEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    using SliderAtt = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ComboAtt  = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    using ButtonAtt = juce::AudioProcessorValueTreeState::ButtonAttachment;

    struct Knob  { juce::Slider slider; juce::Label label; std::unique_ptr<SliderAtt> att; };
    struct Combo { juce::ComboBox box; juce::Label label; std::unique_ptr<ComboAtt> att; };
    struct Section { juce::String title; juce::Colour colour; juce::Rectangle<int> area; };

    Knob& knob (const juce::String& paramId, const juce::String& text, juce::Colour c);
    Combo& combo (const juce::String& paramId, const juce::String& text);
    void placeKnob (Knob&, int x, int y);
    void placeCombo (Combo&, int x, int y, int w);
    void timerCallback() override;
    void buildBackground();

    BeefMasterProcessor& proc;
    ClubLook look;
    juce::Image background;

    std::vector<std::unique_ptr<Knob>> knobs;
    std::vector<std::unique_ptr<Combo>> combos;

    Knob *kInput, *kGate, *kTight;
    Knob *kDrive[4], *kLevel[4], *kX[3], *kShift, *kChar, *kSatMix;
    Knob *kOctBlend, *kOctGrowl;
    Knob *kClipDrive[3], *kClipCeil[3], *kClipTrim[3];
    Knob *kWet, *kWetSize, *kFizz, *kOutput, *kFuckBlend;
    Combo *cStages, *cMode[3];

    juce::ToggleButton octPre { "Octave into clipper" };
    std::unique_ptr<ButtonAtt> octPreAtt;
    CurtainButton fuckBtn;
    std::unique_ptr<ButtonAtt> fuckAtt;

    Section sInput, sSat, sOct, sClip, sWet, sFuck, sOut;
    juce::Rectangle<int> stageAreas[3];

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BeefMasterEditor)
};
