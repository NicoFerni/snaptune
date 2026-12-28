#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace snaptune
{
/** SnapTune's colours: bottle green and gold. The window's panels sit darker than its ground, text is
    ivory in two strengths, and colour goes on data only: gold for the pitch that comes out (and the one
    selected thing in a group), sage for the pitch as sung. */
namespace palette
{
    inline const juce::Colour background { 0xff194229 }; // the window's ground
    inline const juce::Colour panel { 0xff113320 };      // panels and the graph's white-key lanes
    inline const juce::Colour raised { 0xff265c3b };     // controls
    inline const juce::Colour line { 0xff34694a };       // panel edges and dividers
    inline const juce::Colour lineBright { 0xff75a585 }; // control edges and minor ticks; at least 4:1 on the ground and panels
    inline const juce::Colour track { 0xff3b7350 };      // the unlit part of an arc, highlighted menu rows
    inline const juce::Colour grid { 0xff1f4a30 };       // the graph's row lines
    inline const juce::Colour laneBlack { 0xff0c2717 };  // the graph's black-key lanes
    inline const juce::Colour text { 0xffefe8cf };       // ivory
    inline const juce::Colour textDim { 0xffd6dbc4 };    // labels; 4.5:1 or better on every surface
    inline const juce::Colour textFaint { 0xffa9b5a1 };  // placeholders and disabled controls only
    inline const juce::Colour accent { 0xfff4d96c };     // gold: corrected pitch, the selection
    inline const juce::Colour input { 0xffb0dcbb };      // sage: detected pitch
    inline const juce::Colour held { 0xffefe8cf };       // held MIDI notes
} // namespace palette

/** Literata, the text face, with tabular figures (Source/fonts). */
juce::Font uiFont (float height, bool bold = false);

/** Rokkitt ExtraBold, the display face: the wordmark and the tuner's note name. */
juce::Font displayFont (float height);

/** Labels above and beside controls: sentence case, regular weight. 14 is still 12.7 pt at the
    smallest window size (0.91x). */
juce::Font labelFont (float height = 14.0f);

/** Keyboard focus ring drawn around a control's bounds. */
void drawFocusRing (juce::Graphics&, juce::Rectangle<float> bounds, float radius);

/** A flat panel, one step darker than the ground, with a 1px edge. */
void drawPanel (juce::Graphics&, juce::Rectangle<float> bounds, float radius = 6.0f);

/** The SnapTune mark: a cent sign drawn as a tuner, an arc with the needle through it, green on a gold tile. */
void drawLogo (juce::Graphics&, juce::Rectangle<float> bounds);

/** Where a knob's value is written, and its font: on the face of the hero knob, under a small one.
    Typing a value happens in the same place. */
juce::Rectangle<float> knobValueArea (const juce::Slider&);
juce::Font knobValueFont (const juce::Slider&);

/** Knobs read these component properties:
      "hero"       large style with the value inside and end labels
      "bipolar"    value arc grows from the centre
      "startLabel" / "endLabel"   text under the two ends of the arc (hero only) */
class SnapLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    SnapLookAndFeel();
    ~SnapLookAndFeel() override;

    struct Typefaces;

    void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height, float sliderPos,
                           float rotaryStartAngle, float rotaryEndAngle, juce::Slider&) override;

    void drawComboBox (juce::Graphics&, int width, int height, bool isButtonDown, int buttonX, int buttonY,
                       int buttonW, int buttonH, juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;

    juce::Font getPopupMenuFont() override;
    void drawPopupMenuBackground (juce::Graphics&, int width, int height) override;

    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool shouldDrawButtonAsHighlighted,
                           bool shouldDrawButtonAsDown) override;

    void drawTooltip (juce::Graphics&, const juce::String& text, int width, int height) override;
    void drawCornerResizer (juce::Graphics&, int w, int h, bool isMouseOver, bool isMouseDragging) override;
    juce::Rectangle<int> getTooltipBounds (const juce::String& tipText, juce::Point<int> screenPos, juce::Rectangle<int> parentArea) override;

private:
    void drawSmallKnob (juce::Graphics&, juce::Rectangle<float>, float sliderPos, float startAngle, float endAngle, juce::Slider&);
    void drawHeroKnob (juce::Graphics&, juce::Rectangle<float>, float sliderPos, float startAngle, float endAngle, juce::Slider&);

    // Keeps the fonts loaded while this look is in use (see Typefaces in the .cpp).
    juce::SharedResourcePointer<Typefaces> typefaces;
};
} // namespace snaptune
