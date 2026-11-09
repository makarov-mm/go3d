#include "Sound.h"

#include "Win32.h"

#include <mmsystem.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <numbers>
#include <random>
#include <utility>

namespace {

constexpr int Rate = 44100;
constexpr double TwoPi = 2 * std::numbers::pi;

using Samples = std::vector<float>;

Samples Silence(double seconds) { return Samples(static_cast<std::size_t>(seconds * Rate), 0.0f); }

void Add(Samples& target, const Samples& source, double at, float gain = 1)
{
    const auto offset = static_cast<std::size_t>(at * Rate);
    if (target.size() < offset + source.size())
        target.resize(offset + source.size(), 0.0f);
    for (std::size_t i = 0; i < source.size(); ++i)
        target[offset + i] += source[i] * gain;
}

// A stone on wood: a sharp burst of filtered noise and quickly damped resonances of the board; `length`
// shortens or lengthens how it rings, `brightness` how much of the click there is.
Samples Knock(double pitch, std::uint32_t seed, double length = 1, double brightness = 1)
{
    Samples samples = Silence(0.18 * length);
    std::minstd_rand random(seed);
    std::uniform_real_distribution<float> noise(-1.0f, 1.0f);
    float filtered = 0, previous = 0;
    for (std::size_t i = 0; i < samples.size(); ++i) {
        const double t = static_cast<double>(i) / Rate;
        // The click: noise with the low end taken out, very short.
        const float white = noise(random);
        filtered += (white - filtered) * 0.6f;
        const float high = filtered - previous;
        previous = filtered;
        const double click = high * std::exp(-t / 0.0025) * 2.2 * brightness;
        const double body = 0.6 * std::sin(TwoPi * 880 * pitch * t) * std::exp(-t / (0.02 * length)) +
                            0.35 * std::sin(TwoPi * 2150 * pitch * t) * std::exp(-t / (0.008 * length)) +
                            0.5 * std::sin(TwoPi * 210 * pitch * t) * std::exp(-t / (0.05 * length));
        const double attack = std::min(1.0, t / 0.0004);
        samples[i] = static_cast<float>((click + body) * attack);
    }
    return samples;
}

// A small bell: inharmonic partials dying away at their own rates.
Samples Bell(double frequency, double length)
{
    Samples samples = Silence(length);
    const double partials[4][3] = {{1.0, 1.0, 1.0}, {2.0, 0.45, 0.6}, {2.76, 0.3, 0.4}, {5.4, 0.12, 0.25}};
    for (std::size_t i = 0; i < samples.size(); ++i) {
        const double t = static_cast<double>(i) / Rate;
        double value = 0;
        for (const auto& [ratio, gain, decay] : partials)
            value += gain * std::sin(TwoPi * frequency * ratio * t) * std::exp(-t / (length * 0.35 * decay));
        samples[i] = static_cast<float>(value * std::min(1.0, t / 0.004));
    }
    return samples;
}

std::vector<std::uint8_t> Wave(const Samples& samples, float volume)
{
    float peak = 1e-6f;
    for (float sample : samples)
        peak = std::max(peak, std::abs(sample));
    const auto dataSize = static_cast<std::uint32_t>(samples.size() * 2);
    std::vector<std::uint8_t> wave(44 + dataSize);
    auto write32 = [&](std::size_t at, std::uint32_t value) { std::memcpy(&wave[at], &value, 4); };
    auto write16 = [&](std::size_t at, std::uint16_t value) { std::memcpy(&wave[at], &value, 2); };
    std::memcpy(&wave[0], "RIFF", 4);
    write32(4, 36 + dataSize);
    std::memcpy(&wave[8], "WAVEfmt ", 8);
    write32(16, 16);
    write16(20, 1); // PCM
    write16(22, 1); // mono
    write32(24, Rate);
    write32(28, Rate * 2);
    write16(32, 2);
    write16(34, 16);
    std::memcpy(&wave[36], "data", 4);
    write32(40, dataSize);
    for (std::size_t i = 0; i < samples.size(); ++i) {
        const auto value = static_cast<std::int16_t>(std::clamp(samples[i] / peak * volume, -1.0f, 1.0f) * 32000);
        std::memcpy(&wave[44 + i * 2], &value, 2);
    }
    return wave;
}

} // namespace

SoundBank::SoundBank()
{
    auto index = [](Effect effect) { return std::to_underlying(effect); };

    m_waves[index(Effect::Place)] = Wave(Knock(1.0, 1, 1.0, 1.0), 0.62f);

    // Stones taken dropping into a lid: a few light knocks close together.
    Samples clatter = Silence(0.3);
    Add(clatter, Knock(1.7, 4, 0.5, 0.8), 0.0, 1.0f);
    Add(clatter, Knock(2.05, 5, 0.4, 0.7), 0.042, 0.6f);
    Add(clatter, Knock(1.85, 7, 0.35, 0.6), 0.075, 0.35f);
    m_waves[index(Effect::Capture)] = Wave(clatter, 0.36f);
    m_waves[index(Effect::Return)] = Wave(Knock(1.45, 6, 0.6, 0.5), 0.26f);
    m_waves[index(Effect::Pass)] = Wave(Bell(659.25, 0.8), 0.22f);

    Samples chord = Silence(1.8);
    const double notes[4] = {523.25, 659.25, 783.99, 1046.5};
    for (int i = 0; i < 4; ++i)
        Add(chord, Bell(notes[i], 1.5), i * 0.11, 0.8f);
    m_waves[index(Effect::GameOver)] = Wave(chord, 0.35f);

    Samples click = Silence(0.03);
    for (std::size_t i = 0; i < click.size(); ++i) {
        const double t = static_cast<double>(i) / Rate;
        click[i] = static_cast<float>(std::sin(TwoPi * 2600 * t) * std::exp(-t / 0.004));
    }
    m_waves[index(Effect::Click)] = Wave(click, 0.18f);
}

void SoundBank::Play(Effect effect) const
{
    if (!enabled)
        return;
    const auto& wave = m_waves[std::to_underlying(effect)];
    PlaySoundW(reinterpret_cast<LPCWSTR>(wave.data()), nullptr, SND_MEMORY | SND_ASYNC | SND_NODEFAULT);
}
