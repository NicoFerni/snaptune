#pragma once

#include "Telemetry.h"
#include "dsp/AutoTuneEngine.h"

#include <juce_audio_processors/juce_audio_processors.h>

class SnapTuneProcessor final : public juce::AudioProcessor, private juce::AsyncUpdater
{
public:
    SnapTuneProcessor();
    ~SnapTuneProcessor() override;

    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlockBypassed (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;
    using AudioProcessor::processBlockBypassed;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "SnapTune"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    // The output runs `latency` behind the input: a host that stops processing once the input falls
    // silent must keep going that long, or the end of each phrase is cut.
    double getTailLengthSeconds() const override { return getSampleRate() > 0.0 ? latencyToReport.load() / getSampleRate() : 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    snaptune::EngineSettings readSettings() const;

    /** The window's own settings that the session keeps (its size, page and last preset). The editor
        goes through these, never apvts.state directly: hosts may save or load the session from another
        thread, and the lock keeps that from racing the window's writes. */
    juce::var getUiProperty (const juce::Identifier& name, const juce::var& fallback) const;
    void setUiProperty (const juce::Identifier& name, const juce::var& value);

    juce::AudioProcessorValueTreeState apvts;

    /** The editor's Compare button: the original voice, at the same delay. Not a parameter: it isn't
        automated or saved, so a session can never come back silently untuned. */
    std::atomic<bool> compareOriginal { false };
    snaptune::AutoTuneEngine engine;

private:
    void run (juce::AudioBuffer<float>&, juce::MidiBuffer&, bool bypassed);
    void handleAsyncUpdate() override;

    /** A parameter as the audio thread reads it: never NaN, never outside its range. A host's automation
        or a damaged session can hand over anything, and one NaN reaching the engine can index memory
        with it. */
    struct SafeParameter
    {
        std::atomic<float>* raw = nullptr;
        float lowest = 0.0f, highest = 1.0f, fallback = 0.0f;

        float load() const noexcept
        {
            const float value = raw->load();
            return std::isfinite (value) ? juce::jlimit (lowest, highest, value) : fallback;
        }
    };

    SafeParameter safeParameter (const juce::String& id);

    SafeParameter key, scale, retune, humanize, amount, formant, tracking, mix, voice, midi, mode, transition,
        keepVibrato, vibratoDepth, vibratoAdd, vibratoRate, vibratoDelay, referenceHz;
    std::atomic<int> latencyToReport { 0 };
    juce::CriticalSection stateLock; // apvts.state's properties and replacing the whole state
    std::array<SafeParameter, 12> notes {};

    juce::SharedResourcePointer<snaptune::Telemetry> telemetry;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SnapTuneProcessor)
};
