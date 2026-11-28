#include "PluginEditor.h"

namespace club
{
    const juce::Colour night  { 0xff07040d };
    const juce::Colour panel  { 0xd9120a1f };
    const juce::Colour edge   { 0xff2a1840 };
    const juce::Colour text   { 0xfff6eefe };
    const juce::Colour dim    { 0xffa894c4 };
    const juce::Colour pink   { 0xffff2fa0 };
    const juce::Colour cyan   { 0xff22e6ff };
    const juce::Colour purple { 0xffa066ff };
    const juce::Colour gold   { 0xffffc94d };
    const juce::Colour orange { 0xffff8f2e };
    const juce::Colour lime   { 0xff8dff5a };
    const juce::Colour red    { 0xffff3b4e };
    const juce::Colour velvet { 0xff8a0f1e };
}

static constexpr int kKnobW = 76, kKnobH = 96;

// Draw text as a glowing neon tube.
static void neonText (juce::Graphics& g, const juce::String& s, juce::Rectangle<float> r, juce::Colour c,
                      float size, juce::Justification j, float intensity = 1.0f)
{
    g.setFont (juce::FontOptions (size, juce::Font::bold));
    const float spread = juce::jmax (1.5f, size * 0.09f);
    for (int ring = 3; ring >= 1; --ring)
    {
        g.setColour (c.withAlpha (0.09f * intensity));
        const float d = spread * (float) ring;
        for (int k = 0; k < 8; ++k)
        {
            const float a = juce::MathConstants<float>::twoPi * (float) k / 8.0f;
            g.drawText (s, r.translated (d * std::cos (a), d * std::sin (a)), j, false);
        }
    }
    g.setColour (c.interpolatedWith (juce::Colours::white, 0.35f).withMultipliedAlpha (0.35f + 0.65f * intensity));
    g.drawText (s, r, j, false);
}

static void neonRect (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c, float radius, float intensity = 1.0f)
{
    for (int i = 4; i >= 1; --i)
    {
        g.setColour (c.withAlpha (0.06f * intensity));
        g.drawRoundedRectangle (r.expanded ((float) i * 1.5f), radius + (float) i, 3.0f);
    }
    g.setColour (c.withAlpha (0.9f * intensity));
    g.drawRoundedRectangle (r, radius, 1.4f);
}

// ============================================================== ClubLook ====
ClubLook::ClubLook()
{
    setColour (juce::Slider::textBoxTextColourId, club::text);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::Label::textColourId, club::text);
    setColour (juce::ComboBox::backgroundColourId, club::night);
    setColour (juce::ComboBox::outlineColourId, club::pink);
    setColour (juce::ComboBox::textColourId, club::text);
    setColour (juce::ComboBox::arrowColourId, club::pink);
    setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff140a22));
    setColour (juce::PopupMenu::textColourId, club::text);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, club::pink.withAlpha (0.6f));
    setColour (juce::ToggleButton::textColourId, club::text);
}

const juce::Image& ClubLook::discoBall (int d)
{
    auto it = ballCache.find (d);
    if (it != ballCache.end()) return it->second;

    juce::Image img (juce::Image::ARGB, d, d, true);
    juce::Graphics g (img);
    const float r = (float) d * 0.5f;
    juce::Path circle; circle.addEllipse (0, 0, (float) d, (float) d);
    g.reduceClipRegion (circle);

    g.setGradientFill (juce::ColourGradient (juce::Colour (0xffe9e6f2), r * 0.6f, r * 0.5f,
                                             juce::Colour (0xff2a2438), r * 1.6f, r * 1.8f, true));
    g.fillAll();

    // mirror tiles: rows of squares, shaded by pseudo-random sparkle
    const int rows = juce::jmax (6, d / 6);
    const float tile = (float) d / (float) rows;
    juce::Random rnd (1234 + d);
    for (int row = 0; row < rows; ++row)
    {
        const float yy = (float) row * tile;
        const float lat = std::abs ((yy + tile * 0.5f - r) / r);            // 0 at equator
        const float squash = std::sqrt (juce::jmax (0.05f, 1.0f - lat * lat));
        const float tw = tile * juce::jmax (0.45f, squash);
        const float offs = (row % 2) * tw * 0.5f;
        for (float xx = -offs; xx < (float) d; xx += tw)
        {
            const float b = rnd.nextFloat();
            juce::Colour c = b > 0.93f ? juce::Colours::white
                           : b > 0.80f ? club::pink.interpolatedWith (juce::Colours::white, 0.5f)
                           : b > 0.70f ? club::cyan.interpolatedWith (juce::Colours::white, 0.5f)
                           : juce::Colours::white.withAlpha (0.05f + 0.25f * b);
            g.setColour (c.withAlpha (b > 0.7f ? 0.55f : c.getFloatAlpha()));
            g.fillRect (xx + 0.6f, yy + 0.6f, tw - 1.2f, tile - 1.2f);
        }
        g.setColour (juce::Colours::black.withAlpha (0.35f));
        g.fillRect (0.0f, yy, (float) d, 0.8f);
    }
    // spherical shading + specular hotspot
    g.setGradientFill (juce::ColourGradient (juce::Colours::transparentBlack, r, r,
                                             juce::Colours::black.withAlpha (0.65f), r * 2.0f, r, true));
    g.fillAll();
    g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.85f), r * 0.65f, r * 0.55f,
                                             juce::Colours::transparentWhite, r * 0.65f + r * 0.45f, r * 0.55f, true));
    g.fillEllipse (r * 0.2f, r * 0.1f, r * 0.9f, r * 0.9f);

    return ballCache.emplace (d, img).first->second;
}

void ClubLook::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                 float startAngle, float endAngle, juce::Slider& s)
{
    const auto base = s.findColour (juce::Slider::rotarySliderFillColourId);
    // the further you crank it, the hotter (pinker) it glows
    const auto accent = base.interpolatedWith (club::pink, juce::jlimit (0.0f, 1.0f, (pos - 0.35f) / 0.65f));
    auto bounds = juce::Rectangle<int> (x, y, w, h).toFloat().reduced (5.0f);
    const float r = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto c = bounds.getCentre();
    const float angle = startAngle + pos * (endAngle - startAngle);
    const float ringR = r - 2.5f;

    // dark track
    juce::Path track;
    track.addCentredArc (c.x, c.y, ringR, ringR, 0.0f, startAngle, endAngle, true);
    g.setColour (club::edge);
    g.strokePath (track, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // neon value ring with glow
    if (s.isEnabled())
    {
        juce::Path val;
        val.addCentredArc (c.x, c.y, ringR, ringR, 0.0f, startAngle, angle, true);
        for (int i = 3; i >= 1; --i)
        {
            g.setColour (accent.withAlpha (0.12f));
            g.strokePath (val, juce::PathStrokeType (3.0f + (float) i * 3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
        g.setColour (accent.interpolatedWith (juce::Colours::white, 0.25f));
        g.strokePath (val, juce::PathStrokeType (2.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    const int d = juce::roundToInt ((ringR - 6.0f) * 2.0f);

    // master knobs: a long party balloon that rises (and inflates) as you turn it up
    if ((bool) s.getProperties().getWithDefault ("balloon", false) && d > 8)
    {
        const float br = (float) d * 0.5f;
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff1c0f2c), c.x, c.y - br, club::night, c.x, c.y + br, false));
        g.fillEllipse (c.x - br, c.y - br, (float) d, (float) d);

        juce::Graphics::ScopedSaveState save (g);
        juce::Path clip; clip.addEllipse (c.x - br, c.y - br, (float) d, (float) d);
        g.reduceClipRegion (clip);

        const float rise = -pos * juce::MathConstants<float>::halfPi;     // 0 = flat, max = straight up
        const float len  = br * (1.05f + 0.45f * pos);                     // inflates as it rises
        const float th   = br * (0.30f + 0.10f * pos);
        const juce::Point<float> pivot (c.x - br * 0.55f + br * 0.55f * pos, c.y + br * 0.55f);
        const auto xf = juce::AffineTransform::rotation (rise).translated (pivot);
        const auto col = s.isEnabled() ? accent : club::dim;

        juce::Path body; body.addRoundedRectangle (th * 0.35f, -th * 0.5f, len, th, th * 0.5f);
        juce::Path knot; knot.addTriangle (0.0f, -th * 0.22f, 0.0f, th * 0.22f, th * 0.42f, 0.0f);

        g.setColour (col.withAlpha (0.25f));                                // glow
        g.strokePath (body, juce::PathStrokeType (5.0f), xf);
        g.setGradientFill (juce::ColourGradient (col.interpolatedWith (juce::Colours::white, 0.35f), 0, -th * 0.5f,
                                                 col.darker (0.45f), 0, th * 0.5f, false));
        g.fillPath (body, xf);
        g.fillPath (knot, xf);
        juce::Path shine; shine.addRoundedRectangle (th * 0.9f, -th * 0.32f, len * 0.55f, th * 0.16f, th * 0.08f);
        g.setColour (juce::Colours::white.withAlpha (0.55f));
        g.fillPath (shine, xf);
        return;
    }

    // mirror ball (cached image)
    if (d > 4)
    {
        const auto& ball = discoBall (d);
        g.setOpacity (s.isEnabled() ? 1.0f : 0.4f);
        g.drawImageAt (ball, juce::roundToInt (c.x - (float) d * 0.5f), juce::roundToInt (c.y - (float) d * 0.5f));
        g.setOpacity (1.0f);
    }

    // pointer: a bright neon "spotlight" dot on the ball's rim
    const float pr = (float) d * 0.5f - 4.0f;
    const float px = c.x + pr * std::sin (angle), py = c.y - pr * std::cos (angle);
    g.setColour (accent.withAlpha (0.35f));
    g.fillEllipse (px - 5.5f, py - 5.5f, 11.0f, 11.0f);
    g.setColour (juce::Colours::white);
    g.fillEllipse (px - 2.5f, py - 2.5f, 5.0f, 5.0f);
}

void ClubLook::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool, bool)
{
    auto r = b.getLocalBounds().toFloat();
    auto box = r.removeFromLeft (r.getHeight()).reduced (5.0f);
    const bool on = b.getToggleState();
    neonRect (g, box, club::purple, 4.0f, on ? 1.0f : 0.4f);
    if (on)
    {
        g.setColour (club::purple);
        g.fillRoundedRectangle (box.reduced (3.5f), 2.0f);
    }
    g.setColour (on ? club::text : club::dim);
    g.setFont (juce::FontOptions (13.0f));
    g.drawText (b.getButtonText(), r.withTrimmedLeft (6.0f), juce::Justification::centredLeft);
}

void ClubLook::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box)
{
    auto r = juce::Rectangle<float> (0, 0, (float) w, (float) h).reduced (1.5f);
    g.setColour (club::night);
    g.fillRoundedRectangle (r, 5.0f);
    neonRect (g, r, box.findColour (juce::ComboBox::outlineColourId), 5.0f, box.isEnabled() ? 0.9f : 0.3f);
    juce::Path arrow;
    const float ax = (float) w - 16.0f, ay = (float) h * 0.5f;
    arrow.addTriangle (ax - 4.5f, ay - 2.5f, ax + 4.5f, ay - 2.5f, ax, ay + 3.5f);
    g.setColour (box.findColour (juce::ComboBox::arrowColourId));
    g.fillPath (arrow);
}

// ========================================================= CurtainButton ====
CurtainButton::CurtainButton() : juce::Button ("Fuck Me")
{
    setClickingTogglesState (true);
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    startTimerHz (30);
}

void CurtainButton::timerCallback()
{
    const float target = getToggleState() ? 1.0f : 0.0f;
    bool dirty = false;
    if (std::abs (target - openAmt) > 0.001f)
    {
        openAmt += 0.16f * (target - openAmt);
        dirty = true;
    }
    else openAmt = target;

    // neon flickers once as it powers up, then holds
    ++frame;
    // flashing neon: steady pulse plus the odd flicker
    const float pulse = 0.72f + 0.28f * std::sin ((float) frame * 0.35f);
    const float fl = (frame % 97 < 2) ? 0.35f : pulse;
    if (openAmt > 0.02f) { flicker = fl; dirty = true; }
    if (dirty) repaint();
}

void CurtainButton::paintButton (juce::Graphics& g, bool highlighted, bool)
{
    auto full = getLocalBounds().toFloat();
    auto stage = full.reduced (6.0f);

    // stage back wall + neon sign
    g.setColour (juce::Colour (0xff05020a));
    g.fillRoundedRectangle (stage, 6.0f);
    const float on = openAmt;
    {
        const float glow = 0.12f + 0.88f * on * flicker;
        // neon lips (outline tubes), upper ~55% of the stage
        auto lipArea = stage.withTrimmedTop (stage.getHeight() * 0.18f).withHeight (stage.getHeight() * 0.42f)
                            .withSizeKeepingCentre (stage.getHeight() * 0.8f, stage.getHeight() * 0.36f);
        const float lx = lipArea.getX(), rx = lipArea.getRight(), cx = lipArea.getCentreX();
        const float ty = lipArea.getY(), by = lipArea.getBottom(), my = lipArea.getCentreY() + lipArea.getHeight() * 0.05f;
        const float lw = lipArea.getWidth();
        juce::Path upper;               // cupid's bow
        upper.startNewSubPath (lx, my);
        upper.cubicTo (lx + lw * 0.15f, my - lipArea.getHeight() * 0.25f, cx - lw * 0.22f, ty, cx - lw * 0.12f, ty);
        upper.quadraticTo (cx - lw * 0.05f, ty, cx, ty + lipArea.getHeight() * 0.14f);
        upper.quadraticTo (cx + lw * 0.05f, ty, cx + lw * 0.12f, ty);
        upper.cubicTo (cx + lw * 0.22f, ty, rx - lw * 0.15f, my - lipArea.getHeight() * 0.25f, rx, my);
        juce::Path lower;
        lower.startNewSubPath (lx, my);
        lower.cubicTo (lx + lw * 0.2f, by, rx - lw * 0.2f, by, rx, my);
        juce::Path seam;                // where the lips meet
        seam.startNewSubPath (lx + lw * 0.04f, my);
        seam.quadraticTo (cx, my + lipArea.getHeight() * 0.12f, rx - lw * 0.04f, my);
        for (auto* path : { &upper, &lower, &seam })
        {
            for (int i = 3; i >= 1; --i)
            {
                g.setColour (club::pink.withAlpha (0.10f * glow));
                g.strokePath (*path, juce::PathStrokeType (2.0f + (float) i * 3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            }
            g.setColour (club::pink.interpolatedWith (juce::Colours::white, 0.35f).withAlpha (0.3f + 0.7f * glow));
            g.strokePath (*path, juce::PathStrokeType (2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
        neonText (g, "FUCK ME", stage.withTrimmedTop (stage.getHeight() * 0.62f).withTrimmedBottom (stage.getHeight() * 0.06f),
                  club::cyan, stage.getHeight() * 0.22f, juce::Justification::centred, glow);
    }

    // curtains: each side covers half the stage when closed, bunches to 10% when open
    const float half = stage.getWidth() * 0.5f;
    const float cw = half * (1.0f - 0.82f * on);
    auto drawCurtain = [&] (juce::Rectangle<float> r, bool left)
    {
        const int folds = 6;
        const float fw = r.getWidth() / (float) folds;
        for (int f = 0; f < folds; ++f)
        {
            const float fx = r.getX() + (float) f * fw;
            juce::ColourGradient grad (club::velvet.darker (0.7f), fx, 0, club::velvet.darker (0.7f), fx + fw, 0, false);
            grad.addColour (0.5, club::velvet.brighter (0.35f));
            g.setGradientFill (grad);
            g.fillRect (fx, r.getY(), fw + 0.5f, r.getHeight());
        }
        // tie-back sash when open
        if (on > 0.6f)
        {
            g.setColour (club::gold.withAlpha ((on - 0.6f) * 2.5f));
            const float sy = r.getY() + r.getHeight() * 0.58f;
            g.fillRoundedRectangle (r.getX() - 1.0f, sy, r.getWidth() + 2.0f, 5.0f, 2.5f);
        }
        // inner shadow toward the opening
        juce::ColourGradient sh (juce::Colours::black.withAlpha (0.0f), left ? r.getRight() - 10.0f : r.getX() + 10.0f, 0,
                                 juce::Colours::black.withAlpha (0.45f), left ? r.getRight() : r.getX(), 0, false);
        g.setGradientFill (sh);
        g.fillRect (r);
    };
    drawCurtain ({ stage.getX(), stage.getY(), cw, stage.getHeight() }, true);
    drawCurtain ({ stage.getRight() - cw, stage.getY(), cw, stage.getHeight() }, false);

    // valance (scalloped top drape)
    const float vh = stage.getHeight() * 0.14f;
    juce::Path val;
    val.startNewSubPath (stage.getX(), stage.getY());
    val.lineTo (stage.getRight(), stage.getY());
    val.lineTo (stage.getRight(), stage.getY() + vh * 0.6f);
    const int scallops = 6;
    const float sw = stage.getWidth() / (float) scallops;
    for (int i = scallops - 1; i >= 0; --i)
    {
        const float x0 = stage.getX() + (float) i * sw;
        val.quadraticTo (x0 + sw * 0.5f, stage.getY() + vh * 1.25f, x0, stage.getY() + vh * 0.6f);
    }
    val.closeSubPath();
    g.setGradientFill (juce::ColourGradient (club::velvet.brighter (0.2f), 0, stage.getY(), club::velvet.darker (0.5f), 0, stage.getY() + vh, false));
    g.fillPath (val);
    g.setColour (club::gold.withAlpha (0.8f));
    g.strokePath (val, juce::PathStrokeType (1.2f));

    // gold stage frame, glows hot pink when on
    neonRect (g, stage, on > 0.5f ? club::pink : club::gold, 6.0f, highlighted ? 1.0f : 0.75f);

    if (on < 0.05f)
    {
        g.setColour (club::gold.withAlpha (highlighted ? 1.0f : 0.75f));
        g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
        g.drawText ("click to open", stage.removeFromBottom (18.0f), juce::Justification::centred);
    }
}

// ================================================================= Editor ====
BeefMasterEditor::BeefMasterEditor (BeefMasterProcessor& p)
    : AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&look);

    sInput = { "INPUT",            club::cyan,   {} };
    sSat   = { "4-BAND SATURATOR", club::orange, {} };
    sOct   = { "PURE LOW OCTAVE",  club::purple, {} };
    sClip  = { "CLIP ME DADDY",    club::pink,   {} };
    sWet   = { "MAKE ME WET ;)",   club::cyan,   {} };
    sFuck  = { "FUCK ME",          club::red,    {} };
    sOut   = { "OUTPUT",           club::lime,   {} };

    kInput = &knob ("input", "Input", club::cyan);
    kGate  = &knob ("gate", "Gate", club::cyan);
    kTight = &knob ("tight", "Tight", club::cyan);

    const char* bn[4] = { "Low", "Low Mid", "High Mid", "High" };
    for (int b = 0; b < 4; ++b)
    {
        kDrive[b] = &knob ("drive" + juce::String (b), juce::String (bn[b]) + " Drive", club::orange);
        kLevel[b] = &knob ("level" + juce::String (b), juce::String (bn[b]) + " Lvl", club::gold);
    }
    const char* xn[3] = { "Split 1", "Split 2", "Split 3" };
    for (int i = 0; i < 3; ++i) kX[i] = &knob ("x" + juce::String (i), xn[i], club::gold);
    kShift  = &knob ("shift", "Shift", club::orange);
    kChar   = &knob ("satChar", "Character", club::orange);
    kSatMix = &knob ("satMix", "Mix", club::orange);

    kOctBlend = &knob ("octBlend", "Blend", club::purple);
    kOctGrowl = &knob ("octGrowl", "Growl", club::purple);
    addAndMakeVisible (octPre);
    octPreAtt = std::make_unique<ButtonAtt> (proc.apvts, "octPre", octPre);

    cStages = &combo ("clipStages", "Stages");
    for (int s = 0; s < 3; ++s)
    {
        cMode[s]      = &combo ("clipMode" + juce::String (s), "Mode");
        kClipDrive[s] = &knob ("clipDrive" + juce::String (s), "Drive", club::pink);
        kClipCeil[s]  = &knob ("clipCeil" + juce::String (s), "Ceiling", club::pink);
        kClipTrim[s]  = &knob ("clipTrim" + juce::String (s), "Trim", club::purple);
    }

    kWet       = &knob ("wet", "Wetness", club::cyan);
    kWetSize   = &knob ("wetSize", "Size", club::cyan);
    kFuckBlend = &knob ("fuckBlend", "Blend", club::red);
    kFizz      = &knob ("fizz", "Fizz Cut", club::lime);
    kOutput    = &knob ("output", "Output", club::lime);
    kFizz->slider.getProperties().set ("balloon", true);
    kOutput->slider.getProperties().set ("balloon", true);

    addAndMakeVisible (fuckBtn);
    fuckAtt = std::make_unique<ButtonAtt> (proc.apvts, "fuckMe", fuckBtn);

    setSize (1450, 680);
    startTimerHz (20);
}

BeefMasterEditor::~BeefMasterEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

BeefMasterEditor::Knob& BeefMasterEditor::knob (const juce::String& id, const juce::String& text, juce::Colour c)
{
    auto k = std::make_unique<Knob>();
    k->slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    k->slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, kKnobW, 16);
    k->slider.setColour (juce::Slider::rotarySliderFillColourId, c);
    k->label.setText (text, juce::dontSendNotification);
    k->label.setJustificationType (juce::Justification::centred);
    k->label.setFont (juce::FontOptions (12.5f, juce::Font::bold));
    k->label.setColour (juce::Label::textColourId, c.interpolatedWith (club::text, 0.45f));
    addAndMakeVisible (k->slider);
    addAndMakeVisible (k->label);
    k->att = std::make_unique<SliderAtt> (proc.apvts, id, k->slider);
    knobs.push_back (std::move (k));
    return *knobs.back();
}

BeefMasterEditor::Combo& BeefMasterEditor::combo (const juce::String& id, const juce::String& text)
{
    auto c = std::make_unique<Combo>();
    if (auto* param = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter (id)))
        c->box.addItemList (param->choices, 1);
    c->label.setText (text, juce::dontSendNotification);
    c->label.setFont (juce::FontOptions (12.5f, juce::Font::bold));
    c->label.setColour (juce::Label::textColourId, club::dim);
    addAndMakeVisible (c->box);
    addAndMakeVisible (c->label);
    c->att = std::make_unique<ComboAtt> (proc.apvts, id, c->box);
    combos.push_back (std::move (c));
    return *combos.back();
}

void BeefMasterEditor::placeKnob (Knob& k, int x, int y)
{
    k.label.setBounds (x, y, kKnobW, 16);
    k.slider.setBounds (x, y + 16, kKnobW, kKnobH - 16);
}

void BeefMasterEditor::placeCombo (Combo& c, int x, int y, int w)
{
    c.label.setBounds (x, y, 52, 24);
    c.box.setBounds (x + 52, y, w - 52, 24);
}

void BeefMasterEditor::resized()
{
    const int top = 84, gap = 10, rowH = 270;
    const int row2 = top + rowH + gap;
    const int h2 = getHeight() - row2 - gap;

    sInput.area = { gap, top, 200, rowH };
    sSat.area   = { sInput.area.getRight() + gap, top, 680, rowH };
    sOct.area   = { sSat.area.getRight() + gap, top, getWidth() - sSat.area.getRight() - 2 * gap, rowH };
    sClip.area  = { gap, row2, 720, h2 };
    sWet.area   = { sClip.area.getRight() + gap, row2, 230, h2 };
    sFuck.area  = { sWet.area.getRight() + gap, row2, 260, h2 };
    sOut.area   = { sFuck.area.getRight() + gap, row2, getWidth() - sFuck.area.getRight() - 2 * gap, h2 };

    { // INPUT
        auto a = sInput.area; const int y = a.getY() + 42;
        placeKnob (*kInput, a.getX() + 18, y);
        placeKnob (*kGate, a.getX() + 18 + kKnobW + 8, y);
        placeKnob (*kTight, a.getCentreX() - kKnobW / 2, y + kKnobH + 14);
    }
    { // SATURATOR
        auto a = sSat.area; const int x0 = a.getX() + 14, y = a.getY() + 42;
        for (int b = 0; b < 4; ++b)
        {
            placeKnob (*kDrive[b], x0 + b * (kKnobW + 4), y);
            placeKnob (*kLevel[b], x0 + b * (kKnobW + 4), y + kKnobH + 14);
        }
        const int x1 = x0 + 4 * (kKnobW + 4) + 24;
        for (int i = 0; i < 3; ++i) placeKnob (*kX[i], x1 + i * (kKnobW + 4), y);
        placeKnob (*kShift,  x1, y + kKnobH + 14);
        placeKnob (*kChar,   x1 + (kKnobW + 4), y + kKnobH + 14);
        placeKnob (*kSatMix, x1 + 2 * (kKnobW + 4), y + kKnobH + 14);
    }
    { // OCTAVE
        auto a = sOct.area; const int y = a.getY() + 42;
        placeKnob (*kOctBlend, a.getCentreX() - kKnobW - 8, y);
        placeKnob (*kOctGrowl, a.getCentreX() + 8, y);
        octPre.setBounds (a.getCentreX() - 100, y + kKnobH + 16, 200, 26);
    }
    { // CLIP ME DADDY
        auto a = sClip.area;
        placeCombo (*cStages, a.getRight() - 200, a.getY() + 9, 186);
        const int sw = (a.getWidth() - 28) / 3;
        for (int s = 0; s < 3; ++s)
        {
            const int sx = a.getX() + 14 + s * sw;
            stageAreas[s] = { sx, a.getY() + 44, sw - 8, a.getHeight() - 56 };
            placeCombo (*cMode[s], sx + 10, a.getY() + 76, sw - 28);
            const int ky = a.getY() + 118;
            placeKnob (*kClipDrive[s], sx + 4, ky);
            placeKnob (*kClipCeil[s],  sx + 4 + (kKnobW - 4), ky);
            placeKnob (*kClipTrim[s],  sx + 4 + 2 * (kKnobW - 4), ky);
        }
    }
    { // MAKE ME WET
        auto a = sWet.area; const int y = a.getY() + 62;
        placeKnob (*kWet, a.getCentreX() - kKnobW - 4, y);
        placeKnob (*kWetSize, a.getCentreX() + 4, y);
    }
    { // FUCK ME
        auto a = sFuck.area;
        fuckBtn.setBounds (a.getX() + 18, a.getY() + 42, a.getWidth() - 36, 140);
        placeKnob (*kFuckBlend, a.getCentreX() - kKnobW / 2, a.getY() + 188);
    }
    { // OUTPUT
        auto a = sOut.area; const int y = a.getY() + 62;
        placeKnob (*kFizz, a.getCentreX() - kKnobW - 4, y);
        placeKnob (*kOutput, a.getCentreX() + 4, y);
    }

    buildBackground();
}

// Static club backdrop (spotlights, lasers, light-up dance floor), rendered once.
void BeefMasterEditor::buildBackground()
{
    const int w = getWidth(), h = getHeight();
    background = juce::Image (juce::Image::RGB, w, h, true);
    juce::Graphics g (background);
    g.fillAll (club::night);

    // light-up dance floor (perspective tiles) along the bottom half
    const float horizon = (float) h * 0.42f;
    juce::Random rnd (77);
    const juce::Colour tileCols[4] = { club::pink, club::cyan, club::purple, club::gold };
    const int rowsN = 9, colsN = 14;
    for (int row = 0; row < rowsN; ++row)
    {
        const float t0 = (float) row / rowsN, t1 = (float) (row + 1) / rowsN;
        const float y0 = horizon + ((float) h - horizon) * t0 * t0;
        const float y1 = horizon + ((float) h - horizon) * t1 * t1;
        for (int col = -colsN; col < colsN; ++col)
        {
            auto xAt = [&] (float t, int c) { return (float) w * 0.5f + (float) c * (60.0f + 170.0f * t); };
            juce::Path tile;
            tile.startNewSubPath (xAt (t0, col), y0);
            tile.lineTo (xAt (t0, col + 1), y0);
            tile.lineTo (xAt (t1, col + 1), y1);
            tile.lineTo (xAt (t1, col), y1);
            tile.closeSubPath();
            const float lit = rnd.nextFloat();
            g.setColour (tileCols[rnd.nextInt (4)].withAlpha (lit > 0.75f ? 0.20f * t1 + 0.04f : 0.025f));
            g.fillPath (tile);
            g.setColour (juce::Colours::white.withAlpha (0.03f));
            g.strokePath (tile, juce::PathStrokeType (0.8f));
        }
    }

    // spotlight cones from the ceiling
    auto spot = [&] (float x, juce::Colour c, float dx)
    {
        juce::Path cone;
        cone.startNewSubPath (x, -10.0f);
        cone.lineTo (x + dx - 160.0f, (float) h);
        cone.lineTo (x + dx + 160.0f, (float) h);
        cone.closeSubPath();
        g.setGradientFill (juce::ColourGradient (c.withAlpha (0.20f), x, 0, c.withAlpha (0.0f), x + dx, (float) h, false));
        g.fillPath (cone);
    };
    spot ((float) w * 0.12f, club::pink, 200.0f);
    spot ((float) w * 0.50f, club::purple, -60.0f);
    spot ((float) w * 0.86f, club::cyan, -220.0f);

    // a few laser beams
    for (int i = 0; i < 7; ++i)
    {
        const float x0 = (float) w * (0.2f + 0.1f * (float) i);
        g.setColour ((i % 2 ? club::cyan : club::lime).withAlpha (0.07f));
        g.drawLine (x0, 0.0f, x0 + (float) (i - 3) * 260.0f, (float) h, 1.2f);
    }
}

void BeefMasterEditor::paint (juce::Graphics& g)
{
    g.drawImageAt (background, 0, 0);

    // header: neon sign
    auto header = getLocalBounds().removeFromTop (76).reduced (20, 6).toFloat();
    neonText (g, "BEEF MASTER", header, club::pink, 40.0f, juce::Justification::centredLeft);
    neonText (g, "after-hours tone club", header.withTrimmedLeft (318.0f), club::cyan, 17.0f, juce::Justification::centredLeft, 0.8f);
    neonText (g, "OPEN ALL NIGHT", header, club::lime, 15.0f, juce::Justification::centredRight, 0.9f);

    for (auto* s : { &sInput, &sSat, &sOct, &sClip, &sWet, &sFuck, &sOut })
    {
        auto r = s->area.toFloat();
        g.setColour (club::panel);
        g.fillRoundedRectangle (r, 12.0f);
        neonRect (g, r.reduced (1.0f), s->colour, 12.0f, 0.55f);
        neonText (g, s->title, { r.getX() + 18, r.getY() + 8, r.getWidth() - 36, 26 }, s->colour, 16.0f,
                  juce::Justification::centredLeft);
    }

    g.setFont (juce::FontOptions (11.5f));
    g.setColour (club::dim);
    auto note = [&] (const Section& s, int fromBottom, const juce::String& t)
    {
        g.drawText (t, s.area.getX() + 18, s.area.getBottom() - fromBottom, s.area.getWidth() - 30, 16, juce::Justification::centredLeft);
    };
    note (sOct, 70, "single notes track best - like a real OC-2.");
    note (sOct, 52, "sub stays dead-centre, guitar lows step aside.");
    note (sWet, 62, "100% mono-safe, lows stay centred.");
    note (sWet, 44, "attacks punch, sustain blooms wide.");
    note (sOut, 62, "last call: watch your peaks.");

    const int stages = (int) std::lround (proc.apvts.getRawParameterValue ("clipStages")->load());
    for (int s = 0; s < 3; ++s)
    {
        auto r = stageAreas[s].toFloat();
        const bool on = s < stages;
        g.setColour (club::night.withAlpha (on ? 0.6f : 0.3f));
        g.fillRoundedRectangle (r, 9.0f);
        neonRect (g, r, on ? club::pink : club::edge, 9.0f, on ? 0.7f : 0.35f);
        neonText (g, "STAGE " + juce::String (s + 1) + (on ? "" : "  (off)"),
                  { r.getX() + 12, r.getY() + 4, 200, 22 }, on ? club::pink : club::dim, 13.0f,
                  juce::Justification::centredLeft, on ? 0.9f : 0.3f);
    }
}

void BeefMasterEditor::timerCallback()
{
    const int stages = (int) std::lround (proc.apvts.getRawParameterValue ("clipStages")->load());
    bool changed = false;
    for (int s = 0; s < 3; ++s)
    {
        const bool on = s < stages;
        for (juce::Component* c : { (juce::Component*) &kClipDrive[s]->slider, (juce::Component*) &kClipCeil[s]->slider,
                                    (juce::Component*) &kClipTrim[s]->slider, (juce::Component*) &cMode[s]->box })
        {
            if (c->isEnabled() != on) { c->setEnabled (on); changed = true; }
            c->setAlpha (on ? 1.0f : 0.4f);
        }
    }
    // the blend knob only matters when the curtain is open
    const bool fk = fuckBtn.getToggleState();
    if (kFuckBlend->slider.isEnabled() != fk) { kFuckBlend->slider.setEnabled (fk); kFuckBlend->slider.setAlpha (fk ? 1.0f : 0.45f); }
    if (changed) repaint();
}
