#pragma once

#include <algorithm>
#include <cmath>

namespace snaptune
{
/** The last thing the audio goes through: silences the output if a bug makes it dangerous to listen to.

    Pitch correction plays the voice back at about the level it came in, so a sample that isn't a number,
    is far louder than the recent input, or is past any real signal, is a fault. The output then goes
    silent at that very sample and fades back in once it has been sound for `muteSeconds`. A sound
    output is left exactly as it is.
*/
class OutputGuard
{
public:
    static constexpr float maxGain = 4.0f;       // +12 dB over the recent input peak
    static constexpr float quietCeiling = 0.01f; // -40 dBFS: always allowed, even after silence
    static constexpr float maxLevel = 16.0f;     // +24 dBFS: never allowed, whatever came in

    void prepare (double sampleRate) noexcept
    {
        peakDecay = (float) std::exp (-1.0 / sampleRate); // 1/e per second, far slower than the engine's delay
        muteLength = std::max (1, (int) std::lround (sampleRate * muteSeconds));
        fadeLength = std::max (1, (int) std::lround (sampleRate * fadeSeconds));
        reset();
    }

    void reset() noexcept
    {
        inputPeak = 0.0f;
        recovery = muteLength + fadeLength;
    }

    /** Call once per sample with the loudest input channel. */
    void trackInput (float level) noexcept { inputPeak = std::max (level, inputPeak * peakDecay); }

    /** Checks one sample of every channel, in place. Returns false if it was a fault. */
    bool apply (float* samples, int numChannels) noexcept
    {
        const float ceiling = std::min (maxLevel, std::max (quietCeiling, maxGain * inputPeak));
        bool sound = true;

        for (int c = 0; c < numChannels; ++c)
            sound = sound && std::abs (samples[c]) <= ceiling; // false for NaN too

        if (! sound)
            recovery = 0;
        else if (recovery < muteLength + fadeLength)
            ++recovery;
        else
            return true;

        const float gain = (float) std::max (0, recovery - muteLength) / (float) fadeLength;

        for (int c = 0; c < numChannels; ++c)
            samples[c] = gain > 0.0f ? gain * samples[c] : 0.0f;

        return sound;
    }

#if SNAPTUNE_DIAGNOSTICS
    /** Output level over the recent input peak: how close a sample comes to maxGain. */
    float gainOf (const float* samples, int numChannels) const noexcept
    {
        float level = 0.0f;

        for (int c = 0; c < numChannels; ++c)
            level = std::max (level, std::abs (samples[c]));

        return level > quietCeiling && inputPeak > 0.0f ? level / inputPeak : 0.0f;
    }
#endif

private:
    static constexpr double muteSeconds = 0.05, fadeSeconds = 0.02;

    float inputPeak = 0.0f, peakDecay = 0.0f;
    int muteLength = 1, fadeLength = 1;
    int recovery = 2; // sound samples since the last fault, up to muteLength + fadeLength
};
} // namespace snaptune
