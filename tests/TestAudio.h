#pragma once

#include <juce_audio_formats/juce_audio_formats.h>
#include <cmath>
#include <vector>

// Per ascoltare i test: i WAV finiscono in test-wav/ nella cartella del progetto.
namespace TestAudio
{
    constexpr double sampleRate = 44100.0;

    inline juce::File folder()
    {
        return juce::File (BESSEL_SOURCE_DIR).getChildFile ("test-wav");
    }

    inline bool writeWav (const juce::String& name, const std::vector<float>& samples)
    {
        folder().createDirectory();
        const auto file = folder().getChildFile (name + ".wav");
        file.deleteFile();

        std::unique_ptr<juce::OutputStream> stream = file.createOutputStream();

        if (stream == nullptr)
            return false;

        juce::WavAudioFormat wav;
        const auto options = juce::AudioFormatWriterOptions().withSampleRate (sampleRate).withNumChannels (1).withBitsPerSample (16);
        auto writer = wav.createWriterFor (stream, options);

        if (writer == nullptr)
            return false;

        const float* channel = samples.data();
        return writer->writeFromFloatArrays (&channel, 1, (int) samples.size());
    }

    inline float peak (const std::vector<float>& s, size_t from = 0, size_t to = 0)
    {
        float p = 0.0f;

        for (size_t i = from; i < (to == 0 ? s.size() : to); ++i)
            p = std::max (p, std::abs (s[i]));

        return p;
    }

    inline float rms (const std::vector<float>& s, size_t from, size_t to)
    {
        double sum = 0.0;

        for (size_t i = from; i < to; ++i)
            sum += (double) s[i] * s[i];

        return (float) std::sqrt (sum / (double) std::max<size_t> (1, to - from));
    }

    // L'ampiezza di una frequenza (Goertzel), normalizzata: un seno di ampiezza 1 dà circa 1
    inline float magnitudeAt (const std::vector<float>& s, size_t from, size_t count, double hz)
    {
        const auto w = 2.0 * juce::MathConstants<double>::pi * hz / sampleRate;
        const auto coefficient = 2.0 * std::cos (w);
        double q1 = 0.0, q2 = 0.0;

        for (size_t i = 0; i < count; ++i)
        {
            // una finestra di Hann, per non sentire i bordi
            const auto window = 0.5 - 0.5 * std::cos (2.0 * juce::MathConstants<double>::pi * (double) i / (double) (count - 1));
            const auto q0 = coefficient * q1 - q2 + s[from + i] * window;
            q2 = q1;
            q1 = q0;
        }

        const auto power = q1 * q1 + q2 * q2 - q1 * q2 * coefficient;
        return (float) (std::sqrt (std::max (0.0, power)) * 4.0 / (double) count);
    }
}
