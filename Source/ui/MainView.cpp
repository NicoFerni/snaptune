#include "MainView.h"
#include "../Parameters.h"
#include "../Presets.h"
#include "SnapLookAndFeel.h"

namespace snaptune
{
namespace
{
    // From project(VERSION) in CMakeLists.txt.
    constexpr const char* versionText = "v" SNAPTUNE_DISPLAY_VERSION;
    constexpr int margin = 20;

    // Knob order in `knobs` (the Correction page).
    enum KnobIndex
    {
        humanizeKnob,
        transitionKnob,
        amountKnob,
        formantKnob,
        trackingKnob,
        mixKnob,
        referenceKnob
    };

    // Knob order in `vibratoKnobs` (the Vibrato page).
    enum VibratoKnobIndex
    {
        depthKnob,
        addedKnob,
        rateKnob,
        delayKnob
    };

    enum Page
    {
        correctionPage,
        vibratoPage
    };

    const juce::Identifier pageProperty ("controlsPage");
    const juce::Identifier lastPresetProperty ("lastPreset");
} // namespace

MainView::MainView (SnapTuneProcessor& p)
    : audioProcessor (p)
{
    setOpaque (true);
    scratch.resize (2048);

    juce::StringArray keys, scales;

    for (auto* name : noteNames)
        keys.add (name);

    for (auto* name : scaleNames)
        scales.add (name);

    // Header: presets and Studio/Live.
    presetBox.addSectionHeading ("Factory presets");

    for (int i = 0; i < numFactoryPresets; ++i)
        presetBox.addItem (factoryPresets[i].name, i + 1);

    presetBox.setTextWhenNothingSelected ("Choose a preset");
    presetBox.setTitle ("Presets");
    presetBox.setTooltip ("Starting points for the correction knobs. Key, scale, voice and A4 Tuning are not changed.");
    presetBox.setHelpText (presetBox.getTooltip());
    presetBox.onChange = [this]
    {
        if (presetBox.getSelectedId() > 0)
            applyPreset (presetBox.getSelectedId() - 1);
    };
    addAndMakeVisible (presetBox);

    compareButton.setClickingTogglesState (true);
    compareButton.setWantsKeyboardFocus (true);
    compareButton.setTitle ("Compare with the original voice");
    compareButton.setToggleState (audioProcessor.compareOriginal.load(), juce::dontSendNotification);
    compareButton.setTooltip ("Hear your voice untuned, at the same delay and level, to compare. Click again to go back. Isn't saved with the session.");
    compareButton.setHelpText (compareButton.getTooltip());
    compareButton.onClick = [this] { audioProcessor.compareOriginal.store (compareButton.getToggleState()); };
    addAndMakeVisible (compareButton);

    modeSwitch = std::make_unique<ModeSwitch> (*audioProcessor.apvts.getParameter (ids::mode));
    modeSwitch->setTooltip ("Studio: best quality, formants preserved, 62 ms (FL compensates it). "
                            "Live: about 3 ms, for hearing yourself tuned while you record.");
    addAndMakeVisible (*modeSwitch);

    headerPill.onClick = [this] { pillClicked(); };
    addAndMakeVisible (headerPill);
    updates->start();
    feedbackPrompt->windowOpened();

    // Scale bar.
    setUpCombo (keyBox, "Key", keys, ids::key, keyAttachment, "The key of the song.");
    setUpCombo (scaleBox, "Scale", scales, ids::scale, scaleAttachment, "Which notes the voice may land on. Don't know the key? Click Detect.");

    detectButton.setClickingTogglesState (true);
    detectButton.setWantsKeyboardFocus (true);
    detectButton.setTitle ("Detect the key");
    detectButton.setTooltip ("Don't know the key? Click, then sing or play the vocal. After a few seconds SnapTune shows the scales that fit "
                             "what it hears; nothing changes until you pick one.");
    detectButton.setHelpText (detectButton.getTooltip());
    detectButton.onClick = [this] { setDetecting (detectButton.getToggleState()); };
    addAndMakeVisible (detectButton);

    pills.setTooltip ("Lit notes are in the scale; the solid one is being tuned to right now. Click to add or remove a note (switches to Custom).");
    pills.onToggle = [this] (int pc) { toggleNote (pc); };
    addAndMakeVisible (pills);

    midiButton.setTooltip ("Tune to the notes held on the MIDI input instead of the scale (e.g. from FL's piano roll via a MIDI Out channel).");
    midiButton.setHelpText (midiButton.getTooltip());
    addAndMakeVisible (midiButton);
    midiAttachment = std::make_unique<ButtonAttachment> (audioProcessor.apvts, ids::midi, midiButton);

    // Hero: tuner and retune speed.
    gauge.setTitle ("Tuner");
    gauge.setTooltip ("Sage: what you sang. Gold: what comes out. Centre: the note it is tuning to.");
    gauge.setHelpText (gauge.getTooltip());
    addAndMakeVisible (gauge);

    retuneKnob.getProperties().set ("hero", true);
    retuneKnob.getProperties().set ("startLabel", "Fast");
    retuneKnob.getProperties().set ("endLabel", "Slow");
    setUpKnob (retuneKnob, "Retune Speed", ids::retune, retuneAttachment, 20.0,
               "How fast the voice is pulled onto the note. 0 ms is the hard, robotic snap; slower keeps slides and vibrato. "
               "Double-click any knob to type its value; Alt+click resets it.");

    // Pitch graph.
    graph.setFramesPerSecond (audioProcessor.engine.getFramesPerSecond());
    graph.setTitle ("Pitch graph");
    graph.setTooltip ("Scroll or drag to move the note range (it then stays put). Double-click to follow the singer again.");
    graph.setHelpText ("Dashed sage: what you sang. Solid gold: what comes out.");
    addAndMakeVisible (graph);

    // Detect's answer, over the top of the graph while it listens.
    detectBanner.onChoose = [this] (int key, Scale scale) { chooseKey (key, scale); };
    detectBanner.onCancel = [this] { setDetecting (false); };
    addChildComponent (detectBanner);

    // Controls: the Correction page.
    addKnob (knobs, ids::humanize, "Humanize", false, 0.0, "Relaxes the correction on long notes so they keep their natural movement.");
    addKnob (knobs, ids::transition, "Transition", false, 0.0,
             "How long the voice takes to glide to the next note. Auto follows Retune Speed; longer makes note changes smooth while held notes stay tight. In Live, sudden leaps pass as sung: the new note is already playing by the time it's heard.");
    addKnob (knobs, ids::amount, "Amount", false, 100.0, "How much of the pitch error is corrected.");
    addKnob (knobs, ids::formant, "Formant", true, 0.0, "Moves the character of the voice up (smaller) or down (bigger) without changing pitch. Studio mode only.");
    addKnob (knobs, ids::tracking, "Tracking", false, 50.0, "Higher treats breathy or noisy singing as pitched; lower is stricter.");
    addKnob (knobs, ids::mix, "Mix", false, 100.0, "Blend of the original and the tuned voice.");
    addKnob (knobs, ids::referenceHz, "A4 Tuning", true, 440.0,
             "The pitch of A4 every note is tuned against. 440 Hz is standard; set 432, 442 or whatever your beat or sample uses. "
             "Each half hertz is about 2 cents. Double-click to type a value; Alt+click for 440.");

    // The Vibrato page.
    keepVibratoButton.setTooltip ("Keeps the vibrato you sing, even at hard tune: the note's centre is corrected and your vibrato rides on top.");
    keepVibratoButton.setHelpText (keepVibratoButton.getTooltip());
    addChildComponent (keepVibratoButton);
    keepVibratoAttachment = std::make_unique<ButtonAttachment> (audioProcessor.apvts, ids::vibrato, keepVibratoButton);

    addKnob (vibratoKnobs, ids::vibratoDepth, "Depth", false, 100.0,
             "How much of your vibrato is kept: 100% as sung, 0% removes it, 200% doubles it. Needs Keep my vibrato.");
    addKnob (vibratoKnobs, ids::vibratoAdd, "Add vibrato", false, 0.0, "Adds a vibrato to every held note, this many cents each way. Off at 0.");
    addKnob (vibratoKnobs, ids::vibratoRate, "Rate", false, 5.5, "Speed of the added vibrato. Singers sit around 5 to 6.5 Hz.");
    addKnob (vibratoKnobs, ids::vibratoDelay, "Delay", false, 200.0, "How long a note is held before the added vibrato starts; it then fades in.");

    controlTabs.setTitle ("Controls page");
    controlTabs.onChange = [this] (int page)
    {
        showPage (page);
        audioProcessor.apvts.state.setProperty (pageProperty, page, nullptr);
    };
    addAndMakeVisible (controlTabs);

    setUpCombo (voiceBox, "Voice", voiceTypeNames, ids::voice, voiceAttachment, "The range the pitch detector listens in. Pick Low Male for deep voices.");

    // Discard frames that piled up while the editor was closed.
    while (audioProcessor.engine.popFrames (scratch.data(), (int) scratch.size()) > 0)
    {
    }

    setSize (baseWidth, baseHeight);
    refreshPill();

    const int page = juce::jlimit ((int) correctionPage, (int) vibratoPage, (int) audioProcessor.apvts.state.getProperty (pageProperty, 0));
    controlTabs.setSelectedIndex (page, juce::dontSendNotification);
    showPage (page);

    refreshState();
    startTimerHz (60);
}

void MainView::showPage (int page)
{
    for (auto& knob : knobs)
        knob->slider.setVisible (page == correctionPage);

    for (auto& knob : vibratoKnobs)
        knob->slider.setVisible (page == vibratoPage);

    keepVibratoButton.setVisible (page == vibratoPage);
    repaint (controlsPanel);
}

MainView::~MainView()
{
    stopTimer();
}

void MainView::setUpCombo (juce::ComboBox& box, const juce::String& title, const juce::StringArray& items, const char* parameterId,
                           std::unique_ptr<ComboBoxAttachment>& attachment, const juce::String& tooltip)
{
    box.addItemList (items, 1);
    box.setJustificationType (juce::Justification::centredLeft);
    box.setTitle (title);
    box.setTooltip (tooltip);
    box.setHelpText (tooltip);
    addAndMakeVisible (box);
    attachment = std::make_unique<ComboBoxAttachment> (audioProcessor.apvts, parameterId, box);
}

void MainView::setUpKnob (juce::Slider& slider, const juce::String& title, const char* parameterId,
                          std::unique_ptr<SliderAttachment>& attachment, double resetValue, const juce::String& tooltip)
{
    slider.setTitle (title);
    slider.setHelpText (tooltip);
    slider.setWantsKeyboardFocus (true);
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
    slider.setMouseDragSensitivity (240);
    slider.setTooltip (tooltip);
    addAndMakeVisible (slider);

    attachment = std::make_unique<SliderAttachment> (audioProcessor.apvts, parameterId, slider);
    slider.setDoubleClickReturnValue (true, resetValue);
}

void MainView::addKnob (std::vector<std::unique_ptr<Knob>>& group, const char* parameterId, const juce::String& title, bool bipolar,
                        double resetValue, const juce::String& tooltip)
{
    auto knob = std::make_unique<Knob>();
    knob->caption = title;
    knob->slider.getProperties().set ("bipolar", bipolar);
    setUpKnob (knob->slider, title, parameterId, knob->attachment, resetValue, tooltip);
    group.push_back (std::move (knob));
}

//==============================================================================
void MainView::resized()
{
    header = { margin, 12, baseWidth - 2 * margin, 44 };
    presetBox.setBounds (232, 19, 196, 30);
    modeSwitch->setBounds (header.getRight() - 150, 19, 150, 30);
    latencyArea = { modeSwitch->getX() - 80, 14, 68, 40 };
    compareButton.setBounds (presetBox.getRight() + 10, 19, 84, 30);
    headerPill.setBounds (compareButton.getRight() + 12, 21, headerPill.getWidth(), 26);

    scaleBar = { margin, 66, baseWidth - 2 * margin, 64 };
    keyBox.setBounds (scaleBar.getX() + 16, scaleBar.getY() + 26, 70, 30);
    scaleBox.setBounds (keyBox.getRight() + 12, keyBox.getY(), 168, 30);
    midiButton.setBounds (scaleBar.getRight() - 16 - 118, keyBox.getY(), 118, 30);
    detectButton.setBounds (scaleBox.getRight() + 12, keyBox.getY(), 78, 30);
    pills.setBounds (detectButton.getRight() + 20, keyBox.getY(), midiButton.getX() - 28 - (detectButton.getRight() + 20), 30);

    heroPanel = { margin, 142, 310, 328 };
    gauge.setBounds (heroPanel.getX() + 10, heroPanel.getY() + 8, heroPanel.getWidth() - 20, 164);
    retuneKnob.setBounds (heroPanel.getCentreX() - 90, heroPanel.getY() + 196, 180, 128);

    graphPanel = { heroPanel.getRight() + 12, heroPanel.getY(), baseWidth - margin - (heroPanel.getRight() + 12), heroPanel.getHeight() };
    graph.setBounds (graphPanel.reduced (1));
    detectBanner.setBounds (graphPanel.reduced (10).withHeight (44));

    // Bottom panel: the page tabs, then a row of knobs and the voice selector on the right.
    controlsPanel = { margin, heroPanel.getBottom() + 12, baseWidth - 2 * margin, 170 };
    controlTabs.setBounds (controlsPanel.getX() + 16, controlsPanel.getY() + 8, 260, 30);
    const auto content = controlsPanel.withTrimmedTop (32);
    auto cells = content.reduced (16, 0);
    const int cellWidth = 110; // seven knobs on the Correction page
    auto knobBounds = [&content] (juce::Rectangle<int> cell) { return cell.withY (content.getY()).withHeight (content.getHeight()).withTrimmedTop (34).withTrimmedBottom (12).withSizeKeepingCentre (84, 92); };

    for (auto& knob : knobs)
        knob->slider.setBounds (knobBounds (cells.removeFromLeft (cellWidth)));

    cells.removeFromLeft (24);
    voiceBox.setBounds (cells.getX(), content.getY() + 56, cells.getWidth(), 30);

    // Vibrato page: the sung vibrato (keep it, and how deep), then the added one.
    auto vibratoCells = content.reduced (16, 0);
    keepVibratoButton.setBounds (vibratoCells.removeFromLeft (170).withY (content.getY() + 54).withHeight (30).withTrimmedLeft (14));
    const int vibratoCellWidth = 125;
    vibratoKnobs[depthKnob]->slider.setBounds (knobBounds (vibratoCells.removeFromLeft (vibratoCellWidth)));
    vibratoDivider = vibratoCells.removeFromLeft (40).withY (content.getY() + 18).withHeight (content.getHeight() - 36);

    for (int i = addedKnob; i <= delayKnob; ++i)
        vibratoKnobs[(size_t) i]->slider.setBounds (knobBounds (vibratoCells.removeFromLeft (vibratoCellWidth)));
}

void MainView::paint (juce::Graphics& g)
{
    using namespace juce;

    g.fillAll (palette::background);

    // Header: mark, wordmark, version.
    drawLogo (g, Rectangle<float> ((float) header.getX(), 19.0f, 30.0f, 30.0f));
    const auto wordmarkFont = displayFont (27.0f);
    const float wordmarkWidth = GlyphArrangement::getStringWidth (wordmarkFont, "SNAPTUNE");
    g.setColour (palette::accent);
    g.setFont (wordmarkFont);
    g.drawText ("SNAPTUNE", Rectangle<float> ((float) header.getX() + 42.0f, 18.0f, wordmarkWidth + 4.0f, 32.0f), Justification::centredLeft);

    g.setColour (palette::textDim);
    g.setFont (labelFont());
    g.drawText (versionText, Rectangle<float> ((float) header.getX() + 42.0f + wordmarkWidth + 10.0f, 26.0f, 40.0f, 19.0f),
                Justification::centredLeft);

    // Latency readout next to the mode switch.
    const double sampleRate = audioProcessor.getSampleRate();
    g.setFont (labelFont());
    g.setColour (palette::textDim);
    g.drawText ("Latency", latencyArea.withHeight (16).translated (0, 3), Justification::centredRight);
    g.setFont (uiFont (15.0f, true));
    g.setColour (palette::text);
    g.drawText (sampleRate > 0.0 ? String (1000.0 * audioProcessor.engine.getLatencySamples() / sampleRate, 1) + " ms" : String ("--"),
                latencyArea.withTrimmedTop (20), Justification::centredRight);

    // Panels.
    for (auto panel : { scaleBar, heroPanel, graphPanel, controlsPanel })
        drawPanel (g, panel.toFloat());

    g.setFont (labelFont());
    g.setColour (palette::textDim);

    auto captionAbove = [&] (const Component& c, const String& text, Justification just = Justification::centredLeft)
    { g.drawText (text, c.getX() + 2, c.getY() - 20, jmax (c.getWidth(), 100), 16, just); };

    captionAbove (keyBox, "Key");
    captionAbove (scaleBox, "Scale");
    captionAbove (detectButton, "Not sure?");
    captionAbove (pills, "Scale notes");
    captionAbove (midiButton, "Target");

    // Hero caption.
    g.drawText ("Retune speed", Rectangle<int> (heroPanel.getX(), retuneKnob.getY() - 18, heroPanel.getWidth(), 16), Justification::centred);

    // Control captions, for the page that is open.
    const int captionY = controlsPanel.getY() + 32 + 17;
    const bool vibratoOpen = controlTabs.getSelectedIndex() == vibratoPage;

    for (auto& knob : vibratoOpen ? vibratoKnobs : knobs)
    {
        const bool enabled = knob->slider.isEnabled();
        const bool studioOnly = ! enabled && knob == knobs[formantKnob];
        g.setColour (enabled ? palette::textDim : palette::textFaint);
        g.drawText (studioOnly ? knob->caption + " (Studio only)" : knob->caption, knob->slider.getX() - 40, captionY, knob->slider.getWidth() + 80, 16,
                    Justification::centred);
    }

    // A line under the tabs, and the divider before the voice selector.
    g.setColour (palette::line);
    g.fillRect (Rectangle<float> ((float) controlsPanel.getX() + 16.0f, (float) controlsPanel.getY() + 38.0f, (float) controlsPanel.getWidth() - 32.0f, 1.0f));

    const float dividerX = (float) voiceBox.getX() - 14.0f;
    g.fillRect (Rectangle<float> (dividerX, (float) captionY + 1.0f, 1.0f, (float) controlsPanel.getBottom() - 18.0f - (float) captionY));

    if (vibratoOpen)
    {
        g.fillRect (Rectangle<float> ((float) vibratoDivider.getCentreX(), (float) captionY + 1.0f, 1.0f,
                                      (float) controlsPanel.getBottom() - 18.0f - (float) captionY));
        g.setColour (palette::textDim);
        g.drawText ("Your vibrato", keepVibratoButton.getX() + 2, captionY, keepVibratoButton.getWidth(), 16, Justification::centredLeft);
        g.setFont (uiFont (11.5f));
        g.drawFittedText ("Kept on the tuned note,\neven at hard tune", keepVibratoButton.getX() + 2, keepVibratoButton.getBottom() + 6,
                          keepVibratoButton.getWidth(), 30, Justification::topLeft, 2);
        g.setFont (labelFont());
    }

    g.setColour (palette::textDim);
    g.drawText ("Voice", voiceBox.getX() + 2, captionY, voiceBox.getWidth(), 16, Justification::centredLeft);
    g.setFont (uiFont (11.5f));
    g.drawFittedText ("Pitch range the detector\nlistens for", voiceBox.getX() + 2, voiceBox.getBottom() + 8, voiceBox.getWidth(), 30,
                      Justification::topLeft, 2);
}

//==============================================================================
void MainView::timerCallback()
{
    const int count = audioProcessor.engine.popFrames (scratch.data(), (int) scratch.size());
    consumeFrames (scratch.data(), count);
    refreshState();

    if (--pillCountdown <= 0)
    {
        pillCountdown = 60;
        refreshPill();
    }
}

void MainView::refreshPill()
{
    const auto newer = updates->getNewerVersion();
    const auto notice = updates->getNotice();

    auto role = PillRole::feedback;
    juce::String text ("Feedback"), tooltip ("Tell me what works and what doesn't. Opens a short form in your browser; no account needed.");

    if (newer.isNotEmpty())
    {
        role = PillRole::update;
        text = "SnapTune " + (newer.endsWith (".0") ? newer.dropLastCharacters (2) : newer) + " is out";
        tooltip = "A newer SnapTune is out. Click to open the download page; quit your DAW before installing it.";
    }
    else if (notice.text.isNotEmpty())
    {
        role = PillRole::notice;
        text = notice.text;
        tooltip = "Opens getsnaptune.com in your browser.";
        noticeUrl = notice.url;
    }
    else if (feedbackPrompt->shouldAsk())
    {
        role = PillRole::askFeedback;
        text = "How is it going? Tell me";
    }

    if (role == pillRole && text == headerPill.getButtonText())
        return;

    pillRole = role;
    headerPill.quiet = role == PillRole::feedback;
    headerPill.setButtonText (text);
    headerPill.setTitle (role == PillRole::update ? text + ": open the download page" : text);
    headerPill.setTooltip (tooltip);
    headerPill.setHelpText (tooltip);

    // Sized to its words, and never into the latency readout.
    const float textWidth = juce::GlyphArrangement::getStringWidth (uiFont (13.0f, true), text);
    headerPill.setSize (juce::jmin (latencyArea.getX() - 16 - headerPill.getX(), (int) std::ceil (textWidth) + 46), 26);
    headerPill.repaint();
}

void MainView::pillClicked()
{
    switch (pillRole)
    {
        case PillRole::update:
            juce::URL ("https://getsnaptune.com/#install").launchInDefaultBrowser();
            break;

        case PillRole::notice:
            juce::URL (noticeUrl).launchInDefaultBrowser();
            updates->noticeOpened();
            break;

        case PillRole::askFeedback:
        case PillRole::feedback:
            feedbackUrl (audioProcessor.wrapperType).launchInDefaultBrowser();
            feedbackPrompt->opened();
            break;

        case PillRole::none:
            break;
    }

    refreshPill();
}

MainView::FocusSlider::FocusSlider()
{
    valueField.onEditorShow = [this]
    {
        auto& editor = *valueField.getCurrentTextEditor();
        editor.setJustification (juce::Justification::centred);
        editor.setBorder ({});
        editor.setIndents (0, 0);
        editor.setCaretPosition (0); // so that selecting it all leaves the caret after the number, not on it
        editor.setHighlightedRegion ({ 0, editor.getTotalNumChars() });
    };
    valueField.onEditorHide = [this] { valueField.setVisible (false); }; // hands the keyboard back to the knob
    valueField.onTextChange = [this] { applyTyped (valueField.getText()); };
    valueField.setEditable (true); // Tab leaves it for the next control
    addChildComponent (valueField);
}

void MainView::FocusSlider::mouseDoubleClick (const juce::MouseEvent& e)
{
    // With Alt held, both clicks have already reset the knob.
    if (! isEnabled() || e.mods.isAltDown())
        return;

    valueField.setFont (knobValueFont (*this));
    valueField.setBounds (knobValueArea (*this).toNearestInt());
    valueField.setText (getTextFromValue (getValue()), juce::dontSendNotification);
    valueField.setVisible (true);
    valueField.showEditor();
}

void MainView::FocusSlider::visibilityChanged()
{
    if (! isVisible())
        valueField.hideEditor (false);
}

void MainView::FocusSlider::applyTyped (const juce::String& typed)
{
    // The parameter's parser reads anything that isn't a number as 0, so only numbers get that far. A word
    // counts when it's the one the knob shows at its minimum: Hard, Auto or Off.
    static const juce::StringArray beforeDigits { "", "+", "-", ".", "+.", "-." };
    const auto text = typed.trim().replaceCharacter (',', '.');
    const auto start = text.initialSectionContainingOnly ("+-.");
    double value = getMinimum();

    if (beforeDigits.contains (start) && juce::CharacterFunctions::isDigit (text[start.length()]))
        value = getValueFromText (text);
    else if (! text.equalsIgnoreCase (getTextFromValue (value)))
        return;

    const ScopedDragNotification gesture (*this); // so the host records it as automation
    setValue (value, juce::sendNotificationSync);
}

void MainView::LitButton::paintButton (juce::Graphics& g, bool highlighted, bool down)
{
    using namespace juce;

    const auto r = getLocalBounds().toFloat().reduced (0.5f);
    const bool on = getToggleState();
    g.setColour (on ? palette::accent : palette::raised);
    g.fillRoundedRectangle (r, 4.0f);

    if (! on)
    {
        g.setColour (highlighted || down ? palette::textDim.withAlpha (0.6f) : palette::lineBright);
        g.drawRoundedRectangle (r, 4.0f, 1.0f);
    }

    if (hasKeyboardFocus (false))
        drawFocusRing (g, r.expanded (0.5f), 4.0f);

    g.setColour (on ? palette::panel : palette::text);
    g.setFont (uiFont (13.5f, true));
    g.drawText (on ? onText : getButtonText(), getLocalBounds(), Justification::centred);
}

void MainView::HeaderPill::paintButton (juce::Graphics& g, bool highlighted, bool down)
{
    using namespace juce;

    const auto font = uiFont (13.0f, true);
    const auto pill = getLocalBounds().toFloat().reduced (0.5f);
    const float lift = down ? 0.32f : highlighted ? 0.22f : 0.12f;

    // Gold when it has news; "Feedback" stays in the background until the pointer is on it.
    g.setColour (palette::accent.withAlpha (quiet ? lift - 0.12f : lift));
    g.fillRoundedRectangle (pill, pill.getHeight() / 2.0f);
    g.setColour (quiet ? palette::lineBright : palette::accent);
    g.drawRoundedRectangle (pill, pill.getHeight() / 2.0f, 1.0f);
    g.setColour (quiet ? (highlighted || down ? palette::text : palette::textDim) : palette::accent);

    // A small arrow up and out: it opens the browser.
    const auto arrow = Rectangle<float> (pill.getRight() - 22.0f, pill.getCentreY() - 4.0f, 8.0f, 8.0f);
    Path p;
    p.startNewSubPath (arrow.getBottomLeft());
    p.lineTo (arrow.getTopRight());
    p.startNewSubPath (arrow.getX() + 2.5f, arrow.getY());
    p.lineTo (arrow.getTopRight());
    p.lineTo (arrow.getRight(), arrow.getY() + 5.5f);
    g.strokePath (p, PathStrokeType (1.4f));

    g.setFont (font);
    g.drawText (getButtonText(), pill.withTrimmedLeft (14.0f).withTrimmedRight (26.0f), Justification::centredLeft);
}

void MainView::injectFrames (const PitchFrame* frames, int count)
{
    consumeFrames (frames, count);
    refreshState();

    // The snapshot has no timer running, so settle the animation immediately.
    for (int i = 0; i < 40; ++i)
        gauge.animate();
}

void MainView::consumeFrames (const PitchFrame* frames, int count)
{
    for (int i = 0; i < count; ++i)
    {
        if (frames[i].voiced)
        {
            lastVoiced = frames[i];
            framesSinceVoiced = 0;
        }
        else
        {
            ++framesSinceVoiced;
        }

        if (detecting)
            keyFinder.push (frames[i].inputNote, frames[i].voiced);
    }

    graph.setAllowedMask (allowedMask());

    if (count > 0)
        graph.pushFrames (frames, count);
}

void MainView::refreshState()
{
    const bool singing = framesSinceVoiced < (int) (audioProcessor.engine.getFramesPerSecond() * 0.3);
    const int target = lastVoiced.targetNote >= 0 ? lastVoiced.targetNote : (int) std::lround (lastVoiced.inputNote);

    pills.setState (allowedMask(), audioProcessor.engine.getHeldNoteMask(), singing && lastVoiced.targetNote >= 0 ? pitchClass (target) : -1);
    // While comparing, what comes out is what was sung.
    const float outputNote = compareButton.getToggleState() ? lastVoiced.inputNote : lastVoiced.outputNote;
    gauge.setState (singing, target, (lastVoiced.inputNote - (float) target) * 100.0f, (outputNote - (float) target) * 100.0f);
    gauge.setOutputContext (plainValue (ids::vibrato) > 0.5f || plainValue (ids::vibratoAdd) >= 0.5f, compareButton.getToggleState());
    gauge.animate();

    if (detecting && --detectionCountdown <= 0)
        refreshDetection();

    // Where the graph sits before anything is sung: the middle of the selected voice range.
    static constexpr int homeNotes[] = { 69, 57, 48, 60 }; // soprano A4, alto/tenor A3, low male C3, instrument C4
    graph.setHomeNote (homeNotes[juce::jlimit (0, 3, (int) audioProcessor.readSettings().voice)]);

    // Live mode reads the input directly, so there are no grains to move the formants with.
    const int mode = modeSwitch->getSelectedIndex();

    if (mode != shownMode)
    {
        shownMode = mode;
        auto& formant = knobs[formantKnob]->slider;
        formant.setEnabled (mode == 0);
        formant.setAlpha (mode == 0 ? 1.0f : 0.35f);
        repaint (controlsPanel);
    }

    // Depth acts on the kept vibrato, Rate and Delay on the added one: dimmed while those are off.
    const bool keep = plainValue (ids::vibrato) > 0.5f;
    const bool adding = plainValue (ids::vibratoAdd) >= 0.5f;
    const int vibratoState = (keep ? 1 : 0) | (adding ? 2 : 0);

    if (vibratoState != shownVibratoState)
    {
        shownVibratoState = vibratoState;
        vibratoKnobs[depthKnob]->slider.setAlpha (keep ? 1.0f : 0.45f);
        vibratoKnobs[rateKnob]->slider.setAlpha (adding ? 1.0f : 0.45f);
        vibratoKnobs[delayKnob]->slider.setAlpha (adding ? 1.0f : 0.45f);
        controlTabs.setMarked (vibratoPage, keep || adding);
    }

    if (audioProcessor.engine.getLatencySamples() != shownLatency)
    {
        shownLatency = audioProcessor.engine.getLatencySamples();
        repaint (latencyArea);
    }

    if (--presetCheckCountdown <= 0)
    {
        presetCheckCountdown = 15;
        showPreset();
    }
}

//==============================================================================
void MainView::setDetecting (bool shouldListen)
{
    detecting = shouldListen;
    detectButton.setToggleState (shouldListen, juce::dontSendNotification);
    detectBanner.setVisible (shouldListen);

    if (shouldListen)
    {
        keyFinder.reset (audioProcessor.engine.getFramesPerSecond());
        refreshDetection();
    }
    else
    {
        pills.setHeard (nullptr);
    }
}

void MainView::refreshDetection()
{
    // Four times a second: often enough to watch it fill, slow enough that the answer can be read.
    detectionCountdown = 15;

    // Not while the pointer is on the answers: they could change places just before a click.
    if (! detectBanner.isMouseOver (true))
    {
        KeyFinder::Suggestion suggestions[DetectBanner::maxSuggestions];
        const int count = keyFinder.suggest (suggestions, DetectBanner::maxSuggestions);
        detectBanner.setState (keyFinder.secondsSung(), suggestions, count, scaleMask());
    }

    const auto shares = keyFinder.noteShares();
    pills.setHeard (&shares);
}

void MainView::chooseKey (int key, Scale scale)
{
    setParameter (ids::key, (float) key);
    setParameter (ids::scale, (float) scale);
    setDetecting (false);
}

uint16_t MainView::scaleMask() const
{
    const auto settings = audioProcessor.readSettings();
    return pitchClassMask (settings.key, settings.scale, settings.customMask);
}

uint16_t MainView::allowedMask() const
{
    const auto settings = audioProcessor.readSettings();
    const auto held = audioProcessor.engine.getHeldNoteMask();

    if (settings.midiTargets && held != 0)
        return held;

    return pitchClassMask (settings.key, settings.scale, settings.customMask);
}

void MainView::toggleNote (int pc)
{
    const auto mask = (uint16_t) (scaleMask() ^ (1u << pc));

    for (int i = 0; i < 12; ++i)
        setParameter (ids::note (i), ((mask >> i) & 1u) != 0 ? 1.0f : 0.0f);

    setParameter (ids::scale, (float) Scale::custom);
}

float MainView::plainValue (const char* id) const
{
    return audioProcessor.apvts.getRawParameterValue (id)->load();
}

void MainView::showPreset()
{
    const int match = matchingPreset();

    if (match >= 0)
    {
        audioProcessor.apvts.state.setProperty (lastPresetProperty, match, nullptr);

        if (presetBox.getSelectedId() != match + 1)
            presetBox.setSelectedId (match + 1, juce::dontSendNotification);

        return;
    }

    // Moved off a preset: say which one this started from, instead of looking like none was chosen.
    const int last = (int) audioProcessor.apvts.state.getProperty (lastPresetProperty, -1);
    const auto text = last >= 0 && last < numFactoryPresets ? juce::String (factoryPresets[last].name) + " (edited)" : juce::String ("Choose a preset");

    if (presetBox.getText() != text)
        presetBox.setText (text, juce::dontSendNotification);
}

int MainView::matchingPreset() const
{
    for (int i = 0; i < numFactoryPresets; ++i)
    {
        const auto& p = factoryPresets[i];
        const bool same = std::abs (plainValue (ids::retune) - p.retune) < 0.05f && std::abs (plainValue (ids::humanize) - p.humanize) < 0.05f
                          && std::abs (plainValue (ids::amount) - p.amount) < 0.05f && std::abs (plainValue (ids::formant) - p.formant) < 0.005f
                          && std::abs (plainValue (ids::tracking) - p.tracking) < 0.05f && std::abs (plainValue (ids::mix) - p.mix) < 0.05f
                          && std::abs (plainValue (ids::transition) - p.transition) < 0.05f && (plainValue (ids::vibrato) > 0.5f) == p.keepVibrato
                          && std::abs (plainValue (ids::vibratoDepth) - p.vibratoDepth) < 0.05f && std::abs (plainValue (ids::vibratoAdd) - p.vibratoAdd) < 0.05f
                          && std::abs (plainValue (ids::vibratoRate) - p.vibratoRate) < 0.005f && std::abs (plainValue (ids::vibratoDelay) - p.vibratoDelay) < 0.5f;

        if (same)
            return i;
    }

    return -1;
}

void MainView::applyPreset (int index)
{
    if (index < 0 || index >= numFactoryPresets)
        return;

    const auto& p = factoryPresets[index];
    audioProcessor.apvts.state.setProperty (lastPresetProperty, index, nullptr);
    setParameter (ids::retune, p.retune);
    setParameter (ids::humanize, p.humanize);
    setParameter (ids::amount, p.amount);
    setParameter (ids::formant, p.formant);
    setParameter (ids::tracking, p.tracking);
    setParameter (ids::mix, p.mix);
    setParameter (ids::transition, p.transition);
    setParameter (ids::vibrato, p.keepVibrato ? 1.0f : 0.0f);
    setParameter (ids::vibratoDepth, p.vibratoDepth);
    setParameter (ids::vibratoAdd, p.vibratoAdd);
    setParameter (ids::vibratoRate, p.vibratoRate);
    setParameter (ids::vibratoDelay, p.vibratoDelay);
}

void MainView::setParameter (const juce::String& id, float value)
{
    if (auto* parameter = audioProcessor.apvts.getParameter (id))
    {
        const float normalised = parameter->convertTo0to1 (value);

        if (std::abs (parameter->getValue() - normalised) < 1.0e-6f)
            return;

        parameter->beginChangeGesture();
        parameter->setValueNotifyingHost (normalised);
        parameter->endChangeGesture();
    }
}
} // namespace snaptune
