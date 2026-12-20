#include "PluginProcessor.h"
#include "Parameters.h"
#include "PluginEditor.h"

using namespace snaptune;

SnapTuneProcessor::SnapTuneProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "SnapTune", createParameterLayout())
{
    key = safeParameter (ids::key);
    scale = safeParameter (ids::scale);
    retune = safeParameter (ids::retune);
    humanize = safeParameter (ids::humanize);
    amount = safeParameter (ids::amount);
    formant = safeParameter (ids::formant);
    tracking = safeParameter (ids::tracking);
    mix = safeParameter (ids::mix);
    voice = safeParameter (ids::voice);
    midi = safeParameter (ids::midi);
    mode = safeParameter (ids::mode);
    transition = safeParameter (ids::transition);
    keepVibrato = safeParameter (ids::vibrato);
    vibratoDepth = safeParameter (ids::vibratoDepth);
    vibratoAdd = safeParameter (ids::vibratoAdd);
    vibratoRate = safeParameter (ids::vibratoRate);
    vibratoDelay = safeParameter (ids::vibratoDelay);
    referenceHz = safeParameter (ids::referenceHz);

    for (int pc = 0; pc < 12; ++pc)
        notes[(size_t) pc] = safeParameter (ids::note (pc));

    telemetry->pluginCreated (wrapperType);
}

SnapTuneProcessor::SafeParameter SnapTuneProcessor::safeParameter (const juce::String& id)
{
    auto* parameter = apvts.getParameter (id);
    jassert (parameter != nullptr);
    const auto& range = parameter->getNormalisableRange();
    return { apvts.getRawParameterValue (id), range.start, range.end, parameter->convertFrom0to1 (parameter->getDefaultValue()) };
}

SnapTuneProcessor::~SnapTuneProcessor()
{
    cancelPendingUpdate();
}

bool SnapTuneProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& in = layouts.getMainInputChannelSet();
    const auto& out = layouts.getMainOutputChannelSet();

    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;

    return in == out;
}

void SnapTuneProcessor::prepareToPlay (double sampleRate, int)
{
    engine.setSettings (readSettings());
    engine.prepare (sampleRate, std::max (getTotalNumInputChannels(), getTotalNumOutputChannels()));
    latencyToReport = engine.getLatencySamples();
    setLatencySamples (engine.getLatencySamples());
}

EngineSettings SnapTuneProcessor::readSettings() const
{
    EngineSettings s;
    s.key = juce::jlimit (0, 11, (int) key.load());
    s.scale = (Scale) juce::jlimit (0, (int) Scale::numScales - 1, (int) scale.load());
    s.retuneMs = retune.load();
    s.humanize = humanize.load() * 0.01f;
    s.amount = amount.load() * 0.01f;
    s.formantSemitones = formant.load();
    s.tracking = tracking.load() * 0.01f;
    s.mix = compareOriginal.load() ? 0.0f : mix.load() * 0.01f;
    s.voice = (VoiceType) juce::jlimit (0, (int) VoiceType::numTypes - 1, (int) voice.load());
    s.midiTargets = midi.load() > 0.5f;
    s.mode = mode.load() > 0.5f ? LatencyMode::live : LatencyMode::studio;
    s.transitionMs = transition.load();
    s.keepVibrato = keepVibrato.load() > 0.5f;
    s.vibratoDepth = vibratoDepth.load() * 0.01f;
    s.vibratoAddCents = vibratoAdd.load();
    s.vibratoRateHz = vibratoRate.load();
    s.vibratoDelayMs = vibratoDelay.load();
    s.referenceHz = referenceHz.load();

    uint16_t custom = 0;

    for (int pc = 0; pc < 12; ++pc)
        if (notes[(size_t) pc].load() > 0.5f)
            custom = (uint16_t) (custom | (1u << pc));

    s.customMask = custom;
    return s;
}

void SnapTuneProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    run (buffer, midiMessages, false);
}

void SnapTuneProcessor::processBlockBypassed (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    // Keep running so bypass stays latency-compensated and glides back in without a gap.
    run (buffer, midiMessages, true);
}

void SnapTuneProcessor::run (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages, bool bypassed)
{
    juce::ScopedNoDenormals noDenormals;

    const int numSamples = buffer.getNumSamples();
    const int numIn = getTotalNumInputChannels();

    for (int ch = numIn; ch < getTotalNumOutputChannels(); ++ch)
        buffer.clear (ch, 0, numSamples);

    engine.setSettings (readSettings());

    const int numChannels = std::min (numIn, buffer.getNumChannels());

    if (numChannels == 0)
        return;

    auto* const* channels = buffer.getArrayOfWritePointers();
    int position = 0;

    // Split the block at MIDI events so target notes change at the right sample.
    for (const auto metadata : midiMessages)
    {
        const int eventPosition = juce::jlimit (0, numSamples, metadata.samplePosition);

        if (eventPosition > position)
        {
            engine.process (channels, numChannels, position, eventPosition - position, bypassed);
            position = eventPosition;
        }

        const auto message = metadata.getMessage();

        if (message.isNoteOn())
            engine.noteOn (message.getNoteNumber());
        else if (message.isNoteOff())
            engine.noteOff (message.getNoteNumber());
        else if (message.isAllNotesOff() || message.isAllSoundOff())
            engine.allNotesOff();
    }

    if (position < numSamples)
        engine.process (channels, numChannels, position, numSamples - position, bypassed);

    midiMessages.clear();

    // Switching Studio/Live changes the latency; tell the host from the message thread.
    if (engine.getLatencySamples() != latencyToReport.load())
    {
        latencyToReport = engine.getLatencySamples();
        triggerAsyncUpdate();
    }
}

void SnapTuneProcessor::handleAsyncUpdate()
{
    setLatencySamples (latencyToReport.load());
}

juce::AudioProcessorEditor* SnapTuneProcessor::createEditor()
{
    return new SnapTuneEditor (*this);
}

juce::var SnapTuneProcessor::getUiProperty (const juce::Identifier& name, const juce::var& fallback) const
{
    const juce::ScopedLock sl (stateLock);
    return apvts.state.getProperty (name, fallback);
}

void SnapTuneProcessor::setUiProperty (const juce::Identifier& name, const juce::var& value)
{
    const juce::ScopedLock sl (stateLock);
    apvts.state.setProperty (name, value, nullptr);
}

void SnapTuneProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    const juce::ScopedLock sl (stateLock);

    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void SnapTuneProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
    {
        if (xml->hasTagName (apvts.state.getType()))
        {
            // A session saved before a parameter existed has no value for it: give it the default (what
            // that version did), not whatever this instance was set to before the session loaded.
            for (auto* parameter : getParameters())
            {
                if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (parameter))
                {
                    const auto fallback = ranged->convertFrom0to1 (ranged->getDefaultValue());
                    auto* child = xml->getChildByAttribute ("id", ranged->paramID);

                    if (child == nullptr)
                    {
                        child = xml->createNewChildElement ("PARAM");
                        child->setAttribute ("id", ranged->paramID);
                        child->setAttribute ("value", fallback);
                    }
                    else if (! std::isfinite (child->getDoubleAttribute ("value", fallback)))
                    {
                        // A damaged session: the knob comes back at its default instead of showing "nan".
                        child->setAttribute ("value", fallback);
                    }
                }
            }

            const juce::ScopedLock sl (stateLock);
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
        }
    }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new SnapTuneProcessor();
}
