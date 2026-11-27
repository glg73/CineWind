/*
    Created by Gianluigi Antonelli.

    Free software for creative, educational and research purposes,
    developed for audio, cinema and multimedia applications.

    Distributed under the GNU Affero General Public License.

    Copyright (C) 2026 Gianluigi Antonelli.
*/

#pragma once

#include <JuceHeader.h>
#include <array>
#include <cmath>

namespace cinewind::spatial
{
constexpr int capsuleCount = 12;
constexpr int maximumOutputs = 24;
enum class Preset { stereo, twoOne, lcr, quad, fourOne, fiveZero, fiveOne,
                    sevenZero, sevenOne, fiveOneTwo, fiveOneFour, sevenOneTwo,
                    sevenOneFour, sevenOneSix, nineOneFour, nineOneSix, custom };
constexpr int presetCount = 17;
constexpr std::array<const char*, presetCount> presetNames {
    "Stereo", "2.1", "LCR", "Quad", "4.1", "5.0", "5.1", "7.0", "7.1",
    "5.1.2", "5.1.4", "7.1.2", "7.1.4", "7.1.6", "9.1.4", "9.1.6", "Custom"
};
using Channel = juce::AudioChannelSet::ChannelType;
enum class Kind { horizontal, upper, lfe };
struct Direction { float x = 0.0f, y = 0.0f, z = 0.0f; };
struct Speaker
{
    const char* id = "";
    Channel channel = juce::AudioChannelSet::unknown;
    float azimuth = 0.0f, elevation = 0.0f;
    Direction direction;
    int output = 0; // One-based physical destination; zero is disconnected.
    Kind kind = Kind::horizontal;
};
struct Layout
{
    Preset preset = Preset::custom;
    std::array<Speaker, maximumOutputs> speakers {};
    int satellites = 0, subwoofers = 0;
    int size() const noexcept { return satellites + subwoofers; }
};
struct HostLayout
{
    int channels = 0;
    std::array<Channel, maximumOutputs> types {};
};
struct Configuration
{
    Layout layout;
    int availableOutputs = 0;
    bool automatic = false;
};
using Matrix = std::array<std::array<float, capsuleCount>, maximumOutputs>;

inline Direction directionFor(float azimuth, float elevation) noexcept
{
    const float a = juce::degreesToRadians(azimuth), e = juce::degreesToRadians(elevation);
    return { std::cos(e) * std::cos(a), std::cos(e) * std::sin(a), std::sin(e) };
}

inline Layout makeLayout(Preset preset, int customSatellites = 24, int customSubs = 0) noexcept
{
    using C = juce::AudioChannelSet;
    Layout layout;
    layout.preset = preset;
    if (preset == Preset::custom)
    {
        layout.satellites = juce::jlimit(1, maximumOutputs, customSatellites);
        layout.subwoofers = juce::jlimit(0, maximumOutputs - layout.satellites, customSubs);
        for (int i = 0; i < layout.satellites; ++i)
        {
            auto& s = layout.speakers[static_cast<size_t>(i)];
            s.id = "SAT";
            s.azimuth = 360.0f * static_cast<float>(i) / static_cast<float>(layout.satellites);
            const float a = s.azimuth * juce::MathConstants<float>::pi / 180.0f;
            s.direction = { std::cos(a), std::sin(a), 0.0f };
        }
        for (int i = layout.satellites; i < layout.size(); ++i)
        {
            layout.speakers[static_cast<size_t>(i)].id = "SUB";
            layout.speakers[static_cast<size_t>(i)].kind = Kind::lfe;
        }
        return layout;
    }

    constexpr std::array<int, 16> beds { 2, 2, 3, 4, 4, 5, 5, 7, 7, 5, 5, 7, 7, 7, 9, 9 };
    constexpr std::array<int, 16> tops { 0, 0, 0, 0, 0, 0, 0, 0, 0, 2, 4, 2, 4, 6, 4, 6 };
    constexpr std::array<int, 16> subs { 0, 1, 0, 0, 1, 0, 1, 0, 1, 1, 1, 1, 1, 1, 1, 1 };
    const auto index = static_cast<size_t>(preset);
    const int bed = beds[index], top = tops[index];
    auto add = [&](const char* id, Channel channel, float azimuth, float elevation = 0.0f)
    {
        auto& speaker = layout.speakers[static_cast<size_t>(layout.satellites++)];
        speaker = { id, channel, azimuth, elevation, directionFor(azimuth, elevation), 0,
                    elevation > 0.0f ? Kind::upper : Kind::horizontal };
    };
    add("L", C::left, bed == 4 ? 45.0f : 30.0f);
    add("R", C::right, bed == 4 ? -45.0f : -30.0f);
    if (bed != 2 && bed != 4) add("C", C::centre, 0.0f);
    if (bed == 4 || bed == 5)
    {
        add("Ls", C::leftSurround, bed == 4 ? 135.0f : 110.0f);
        add("Rs", C::rightSurround, bed == 4 ? -135.0f : -110.0f);
    }
    if (bed >= 7)
    {
        add("Lss", C::leftSurroundSide, 100.0f);
        add("Rss", C::rightSurroundSide, -100.0f);
        add("Lrs", C::leftSurroundRear, 145.0f);
        add("Rrs", C::rightSurroundRear, -145.0f);
    }
    if (bed == 9)
    {
        add("Lw", C::wideLeft, 60.0f);
        add("Rw", C::wideRight, -60.0f);
    }
    if (top >= 4)
    {
        add("Ltf", C::topFrontLeft, 45.0f, 45.0f);
        add("Rtf", C::topFrontRight, -45.0f, 45.0f);
    }
    if (top == 2 || top == 6)
    {
        add("Ltm", C::topSideLeft, 90.0f, 45.0f);
        add("Rtm", C::topSideRight, -90.0f, 45.0f);
    }
    if (top >= 4)
    {
        add("Ltr", C::topRearLeft, 135.0f, 45.0f);
        add("Rtr", C::topRearRight, -135.0f, 45.0f);
    }
    layout.subwoofers = subs[index];
    if (layout.subwoofers > 0)
        layout.speakers[static_cast<size_t>(layout.satellites)] =
            { "LFE", C::LFE, 0.0f, 0.0f, {}, 0, Kind::lfe };
    return layout;
}

inline int automaticOutput(const Layout& layout, int speakerIndex, const HostLayout& host) noexcept
{
    using C = juce::AudioChannelSet;
    const auto role = layout.speakers[static_cast<size_t>(speakerIndex)].channel;
    const bool discrete = host.channels > 0 && host.types[0] >= C::discreteChannel0;
    if (discrete)
    {
        int rank = 1;
        for (int i = 0; i < layout.size(); ++i)
            if (layout.speakers[static_cast<size_t>(i)].channel < role) ++rank;
        return rank <= host.channels ? rank : 0;
    }
    auto find = [&](Channel type)
    {
        for (int i = 0; i < host.channels; ++i)
            if (host.types[static_cast<size_t>(i)] == type) return i + 1;
        return 0;
    };
    if (const int exact = find(role)) return exact;
    if (role == C::leftSurroundSide) return find(C::leftSurround);
    if (role == C::rightSurroundSide) return find(C::rightSurround);
    if (role == C::leftSurround) return find(C::leftSurroundSide);
    if (role == C::rightSurround) return find(C::rightSurroundSide);
    if (host.channels == 1 && (role == C::left || role == C::right)) return 1;
    return 0;
}

inline Matrix makeMatrix(const Layout& layout, const std::array<Direction, capsuleCount>& capsules) noexcept
{
    Matrix matrix {};
    std::array<int, maximumOutputs> contributors {};
    if (layout.preset == Preset::custom)
    {
        for (int s = 0; s < layout.satellites; ++s)
        {
            const auto& speaker = layout.speakers[static_cast<size_t>(s)];
            if (speaker.output <= 0 || speaker.output > maximumOutputs) continue;
            std::array<float, capsuleCount> weights {};
            float sum = 0.0f;
            for (int c = 0; c < capsuleCount; ++c)
            {
                const auto& d = capsules[static_cast<size_t>(c)];
                const float dot = juce::jlimit(-1.0f, 1.0f, speaker.direction.x * d.x
                    + speaker.direction.y * d.y + speaker.direction.z * d.z);
                sum += weights[static_cast<size_t>(c)] = std::exp(10.0f * (dot - 1.0f));
            }
            if (sum > 0.0f)
            {
                auto& row = matrix[static_cast<size_t>(speaker.output - 1)];
                for (int c = 0; c < capsuleCount; ++c) row[static_cast<size_t>(c)] += weights[static_cast<size_t>(c)] / sum;
                ++contributors[static_cast<size_t>(speaker.output - 1)];
            }
        }
    }
    else
    {
        // Fixed capsule energy across layouts; 1/12 also bounds coherent full-scale capsules.
        for (int c = 0; c < capsuleCount; ++c)
        {
            const auto& d = capsules[static_cast<size_t>(c)];
            std::array<float, maximumOutputs> weights {};
            for (int s = 0; s < layout.satellites; ++s)
            {
                const auto& speaker = layout.speakers[static_cast<size_t>(s)];
                if (speaker.output <= 0 || speaker.output > maximumOutputs) continue;
                const float dot = juce::jlimit(-1.0f, 1.0f, speaker.direction.x * d.x
                    + speaker.direction.y * d.y + speaker.direction.z * d.z);
                weights[static_cast<size_t>(speaker.output - 1)] += std::exp(10.0f * (dot - 1.0f));
            }
            float energy = 0.0f;
            for (float w : weights) energy += w * w;
            if (energy > 0.0f)
            {
                const float gain = 1.0f / (static_cast<float>(capsuleCount) * std::sqrt(energy));
                for (int o = 0; o < maximumOutputs; ++o)
                {
                    matrix[static_cast<size_t>(o)][static_cast<size_t>(c)] = weights[static_cast<size_t>(o)] * gain;
                    if (weights[static_cast<size_t>(o)] > 0.0f) contributors[static_cast<size_t>(o)] = 1;
                }
            }
        }
    }
    for (int s = layout.satellites; s < layout.size(); ++s)
    {
        const int output = layout.speakers[static_cast<size_t>(s)].output - 1;
        if (output < 0 || output >= maximumOutputs) continue;
        for (auto& coefficient : matrix[static_cast<size_t>(output)]) coefficient += 1.0f / capsuleCount;
        ++contributors[static_cast<size_t>(output)];
    }
    for (int o = 0; o < maximumOutputs; ++o)
        if (contributors[static_cast<size_t>(o)] > 1)
            for (auto& coefficient : matrix[static_cast<size_t>(o)]) coefficient /= static_cast<float>(contributors[static_cast<size_t>(o)]);
    return matrix;
}
} // namespace cinewind::spatial
