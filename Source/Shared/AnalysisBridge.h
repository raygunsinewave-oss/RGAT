#pragma once

#include <juce_core/juce_core.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <atomic>

/**
    Lock-free hand-off of analysis data from the audio thread to the GUI.

    - Scalar values are plain std::atomics (written once per block, relaxed ordering is
      enough because every value is independently meaningful).
    - Audio for the spectrum / visualiser goes through a single-producer single-consumer
      juce::AbstractFifo. If the GUI falls behind, the audio thread simply drops samples.
*/
struct AnalysisBridge
{
    std::atomic<bool>  voiced          { false };
    std::atomic<float> detectedHz      { 0.0f };
    std::atomic<float> detectedMidi    { 0.0f };
    std::atomic<float> outputMidi      { 0.0f };
    std::atomic<float> confidence      { 0.0f };
    std::atomic<int>   targetNote      { -1 };
    std::atomic<float> deviationCents  { 0.0f };
    std::atomic<float> correctionCents { 0.0f };
    std::atomic<float> rms             { 0.0f };
    std::atomic<float> peak            { 0.0f };
    std::atomic<uint32_t> onsetCounter { 0 };
    std::array<std::atomic<uint32_t>, 4> heldMidiNotes {};
    std::atomic<bool>  midiTargetActive { false };
    std::atomic<int>   latencySamples  { 0 };
    std::atomic<double> sampleRate     { 44100.0 };

    static constexpr int fifoSize = 16384;

    /** Audio thread: push mono samples for the spectrum analyser. */
    void pushAudio (const float* const* channels, int numChannels, int numSamples) noexcept
    {
        if (numChannels <= 0)
            return;

        const int toWrite = juce::jmin (numSamples, fifo.getFreeSpace());
        if (toWrite <= 0)
            return;

        int start1, size1, start2, size2;
        fifo.prepareToWrite (toWrite, start1, size1, start2, size2);
        const float gain = 1.0f / (float) numChannels;

        auto copy = [&] (int destStart, int count, int srcOffset)
        {
            for (int i = 0; i < count; ++i)
            {
                float s = 0.0f;
                for (int ch = 0; ch < numChannels; ++ch)
                    s += channels[ch][srcOffset + i];
                buffer[(size_t) (destStart + i)] = s * gain;
            }
        };

        copy (start1, size1, 0);
        copy (start2, size2, size1);
        fifo.finishedWrite (size1 + size2);
    }

    /** GUI thread: pull up to maxSamples. Returns the number read. */
    int pullAudio (float* dest, int maxSamples) noexcept
    {
        const int toRead = juce::jmin (maxSamples, fifo.getNumReady());
        if (toRead <= 0)
            return 0;

        int start1, size1, start2, size2;
        fifo.prepareToRead (toRead, start1, size1, start2, size2);
        std::copy (buffer.begin() + start1, buffer.begin() + start1 + size1, dest);
        std::copy (buffer.begin() + start2, buffer.begin() + start2 + size2, dest + size1);
        fifo.finishedRead (size1 + size2);
        return size1 + size2;
    }

private:
    juce::AbstractFifo fifo { fifoSize };
    std::array<float, fifoSize> buffer {};
};
