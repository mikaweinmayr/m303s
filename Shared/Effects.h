#pragma once

#include <juce_dsp/juce_dsp.h>
#include <array>
#include <vector>

// Circular delay line with fractional (linear interpolated) reads.
class DelayLine
{
public:
    void prepare (int maxSamples) { buffer.assign ((size_t) maxSamples + 2, 0.0f); pos = 0; }
    void clear()                  { std::fill (buffer.begin(), buffer.end(), 0.0f); }
    void push (float x)           { buffer[(size_t) pos] = x; pos = (pos + 1) % (int) buffer.size(); }

    // delay in samples, measured from the most recently pushed sample
    float read (float delay) const
    {
        const auto size = (int) buffer.size();
        delay = juce::jlimit (1.0f, (float) size - 2.0f, delay);
        const auto readPos = (float) pos - delay;
        const auto i0 = (int) std::floor (readPos);
        const auto frac = readPos - (float) i0;
        const auto a = buffer[(size_t) ((i0 + size) % size)];
        const auto b = buffer[(size_t) ((i0 + 1 + size) % size)];
        return a + frac * (b - a);
    }

private:
    std::vector<float> buffer;
    int pos = 0;
};

// Slow wow + flutter pitch drift with soft saturation and a darkening lowpass.
class Tape
{
public:
    void prepare (double sampleRate);
    void reset();
    void process (juce::AudioBuffer<float>& buffer, float wobble, float warmth);

private:
    double sampleRate = 44100.0;
    DelayLine lineL, lineR;
    float wowPhase = 0.0f, flutterPhase = 0.0f, lpL = 0.0f, lpR = 0.0f;
};

// Tempo-synced ping-pong delay with filtered feedback.
class PingPongDelay
{
public:
    void prepare (double sampleRate);
    void reset();
    void process (juce::AudioBuffer<float>& buffer, float delaySeconds, float feedback, float mix);

private:
    double sampleRate = 44100.0;
    DelayLine lineL, lineR;
    float smoothedDelay = -1.0f;
    float lpL = 0.0f, lpR = 0.0f, hpL = 0.0f, hpR = 0.0f;
};

// Octave-up pitch shifter: two crossfaded read heads sweeping a short buffer.
class OctaveShifter
{
public:
    void prepare (int windowSamples);
    void reset();
    float process (float x);

private:
    DelayLine line;
    float window = 2048.0f, phase = 0.0f;
};

// 8-line feedback delay network reverb with diffusion, damping, modulation and
// a shimmer (octave-up) path inside the feedback loop.
class ShimmerReverb
{
public:
    void prepare (double sampleRate);
    void reset();
    void process (juce::AudioBuffer<float>& buffer, float mix, float size, float decaySeconds, float damping, float shimmer);

private:
    static constexpr int numLines = 8;
    static constexpr int numDiffusers = 4;

    double sampleRate = 44100.0;
    std::array<DelayLine, numLines> lines;
    std::array<float, numLines> damp {};
    std::array<DelayLine, numDiffusers> diffusers;
    std::array<int, numDiffusers> diffuserDelays {};
    OctaveShifter shifter;
    float smoothedSize = -1.0f, modPhase = 0.0f;
};
