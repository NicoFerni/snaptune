#pragma once

#include "../PluginProcessor.h"
#include "../Feedback.h"
#include "../UpdateCheck.h"
#include "../dsp/KeyFinder.h"
#include "DetectBanner.h"
#include "ModeSwitch.h"
#include "NotePills.h"
#include "PitchGraph.h"
#include "TabSwitch.h"
#include "TunerGauge.h"

#include <juce_audio_processors/juce_audio_processors.h>

namespace snaptune
{
/** The whole interface, laid out at a fixed 1000 x 672; the editor scales it to the window. */
class MainView final : public juce::Component, private juce::Timer
{
public:
    static constexpr int baseWidth = 1000;
    static constexpr int baseHeight = 672;

    explicit MainView (SnapTuneProcessor&);
    ~MainView() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    /** Feeds pitch frames straight to the display (used by the offline snapshot test). */
    void injectFrames (const PitchFrame* frames, int count);

    /** Detect: listens to the voice and suggests the key. Starting it forgets what it heard before;
        stopping it leaves Key and Scale alone. */
    void setDetecting (bool shouldListen);

private:
    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ComboBoxAttachment = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;

    /** A knob that takes keyboard focus (arrow keys move it) and repaints to show its focus ring.
        Double-click types its value; Alt+click resets it (juce::Slider's own gesture). */
    struct FocusSlider final : public juce::Slider
    {
        FocusSlider();

        void focusGained (FocusChangeType) override { repaint(); }
        void focusLost (FocusChangeType) override { repaint(); }

        // Holding Shift as the drag starts moves the knob five times slower, for exact settings.
        void mouseDown (const juce::MouseEvent& e) override
        {
            valueField.hideEditor (false); // applies what was typed, before the drag moves it
            setMouseDragSensitivity (e.mods.isShiftDown() ? 1200 : 240);
            juce::Slider::mouseDown (e);
        }

        void mouseDoubleClick (const juce::MouseEvent&) override;
        void visibilityChanged() override;

    private:
        void applyTyped (const juce::String&);

        // Sits over the number, only while it's being typed. The Label takes care of when to apply: on Enter,
        // a click outside or lost focus, once, and never on Esc or if the text wasn't edited.
        juce::Label valueField;
    };

    /** A switch that is lit gold, with other words on it, while it's on: Compare says Original while
        the untuned voice plays, Detect says Listening. */
    struct LitButton final : public juce::Button
    {
        LitButton (const juce::String& name, const juce::String& textWhenOn) : juce::Button (name), onText (textWhenOn) {}
        void paintButton (juce::Graphics&, bool highlighted, bool down) override;

        const juce::String onText;
    };

    /** The header's link to the website, one at a time: a newer version ("SnapTune 2.1 is out"), the
        website's notice, the request for feedback, or otherwise a quiet "Feedback". The first three are
        gold; all of them open the browser. */
    struct HeaderPill final : public juce::Button
    {
        HeaderPill() : juce::Button ("Feedback") {}
        void paintButton (juce::Graphics&, bool highlighted, bool down) override;

        bool quiet = true;
    };

    enum class PillRole
    {
        none,
        feedback,
        askFeedback,
        notice,
        update
    };

    struct Knob
    {
        FocusSlider slider;
        juce::String caption;
        std::unique_ptr<SliderAttachment> attachment;
    };

    void timerCallback() override;
    void refreshPill();
    void pillClicked();
    void consumeFrames (const PitchFrame* frames, int count);
    void refreshState();
    void refreshDetection();
    void chooseKey (int key, Scale scale);
    uint16_t scaleMask() const;
    void toggleNote (int pitchClass);
    void applyPreset (int index);
    int matchingPreset() const;
    void showPreset();
    void setParameter (const juce::String& id, float plainValue);
    float plainValue (const char* id) const;
    uint16_t allowedMask() const;

    void setUpCombo (juce::ComboBox&, const juce::String& title, const juce::StringArray& items, const char* parameterId,
                     std::unique_ptr<ComboBoxAttachment>&, const juce::String& tooltip);
    void setUpKnob (juce::Slider&, const juce::String& title, const char* parameterId, std::unique_ptr<SliderAttachment>&, double resetValue,
                    const juce::String& tooltip);
    void addKnob (std::vector<std::unique_ptr<Knob>>& group, const char* parameterId, const juce::String& title, bool bipolar,
                  double resetValue, const juce::String& tooltip);
    void showPage (int page);

    SnapTuneProcessor& audioProcessor;

    juce::ComboBox presetBox, keyBox, scaleBox, voiceBox;
    juce::ToggleButton midiButton { "MIDI notes" };
    std::unique_ptr<ComboBoxAttachment> keyAttachment, scaleAttachment, voiceAttachment;
    std::unique_ptr<ButtonAttachment> midiAttachment;
    std::unique_ptr<ModeSwitch> modeSwitch;

    FocusSlider retuneKnob;
    std::unique_ptr<SliderAttachment> retuneAttachment;
    std::vector<std::unique_ptr<Knob>> knobs, vibratoKnobs;

    // The bottom panel's two pages: correction knobs, and vibrato.
    TabSwitch controlTabs { juce::StringArray { "Correction", "Vibrato" } };
    juce::ToggleButton keepVibratoButton { "Keep my vibrato" };
    std::unique_ptr<ButtonAttachment> keepVibratoAttachment;
    int shownVibratoState = -1;

    juce::SharedResourcePointer<UpdateCheck> updates;
    juce::SharedResourcePointer<FeedbackPrompt> feedbackPrompt;
    HeaderPill headerPill;
    PillRole pillRole = PillRole::none;
    juce::String noticeUrl;
    LitButton compareButton { "Compare", "Original" };
    int pillCountdown = 0;

    TunerGauge gauge;
    PitchGraph graph;
    NotePills pills;

    // Detect: the key, from what is being sung. It lives in the window, on the pitch frames the
    // display already gets; the audio is never touched.
    LitButton detectButton { "Detect", "Listening" };
    DetectBanner detectBanner;
    KeyFinder keyFinder;
    bool detecting = false;
    int detectionCountdown = 0;

    std::vector<PitchFrame> scratch;
    PitchFrame lastVoiced;
    int framesSinceVoiced = 1 << 20;
    int shownMode = -1, shownLatency = -1, presetCheckCountdown = 0;

    juce::Rectangle<int> header, scaleBar, heroPanel, graphPanel, controlsPanel, latencyArea, vibratoDivider;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainView)
};
} // namespace snaptune
