/*
    Created by Gianluigi Antonelli.

    Free software for creative, educational and research purposes,
    developed for audio, cinema and multimedia applications.

    Distributed under the GNU Affero General Public License.

    Copyright (C) 2026 Gianluigi Antonelli.
*/

#pragma once

#include <JuceHeader.h>
#include "PluginProcessor.h"
#include "FastNoiseLite.h"
#include "PulseUILayout.h"
#include <array>
#include <atomic>
#include <vector>

class CineWindRoutingMatrix;

class CineWindDonationHitTarget final : public juce::Component
{
public:
    std::function<void()> onClick;

    void paint(juce::Graphics&) override {}

    void mouseUp(const juce::MouseEvent& event) override
    {
        if (event.mouseWasClicked() && onClick != nullptr)
            onClick();
    }
};

class CineWindAudioProcessorEditor : public juce::AudioProcessorEditor,
                                     public juce::ChangeListener,
                                     public juce::Timer
{
public:
    CineWindAudioProcessorEditor(CineWindAudioProcessor&);
    ~CineWindAudioProcessorEditor() override;

    void paint(juce::Graphics&) override;
    void resized() override;
    void changeListenerCallback(juce::ChangeBroadcaster* source) override;
    void timerCallback() override;

private:
    void configureKnob(juce::Slider&);
    void setPage(int page);

    juce::Rectangle<int> donationLinkBounds;
    juce::Rectangle<int> donationTextBounds;
    CineWindDonationHitTarget donationHitTarget;
    CineWindDonationHitTarget websiteHitTarget;
    CineWindAudioProcessor& processorRef;

    juce::Slider knob1, knob2, knob3, knob4, knob5, knob6, knob7;
    juce::Font customFont;
    juce::Image donationIconImage, smokeImage, logoImage;
    std::unique_ptr<juce::LookAndFeel> buttonLookAndFeel;
    juce::TextButton pageShortcutButton;
    std::array<juce::Slider, 3> layerMixKnobs;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>, 3> layerMixAttachments;
    std::unique_ptr<CineWindRoutingMatrix> routingMatrix;
    int currentPage = 0; // 0 = layer mixer, 1 = existing scene/global controls
    int routingRefreshFrames = 0;

    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att1, att2, att3, att4, att5, att6, att7;

    float uiScale = 1.0f;

    // Lightweight wind visualisation
    struct Particle
    {
        juce::Point<float> pos;
        juce::Point<float> vel;
        float life = 0.0f; // seconds
        float maxLife = 1.0f; // seconds
        std::array<juce::Point<float>, 48> trail {};
        int trailStart = 0;
        int trailSize = 0;
        int trailMax = 16; // segments
        // Visual multipliers to simulate depth (near vs far)
        float alphaMul = 1.0f;
        float thicknessMul = 1.0f;
        float speedMul = 1.0f;
        int layer = 0; // 0 = Near, 1 = Mid, 2 = Far

        void appendTrail(juce::Point<float> point) noexcept
        {
            if (trailSize < static_cast<int>(trail.size()))
            {
                trail[static_cast<std::size_t>((trailStart + trailSize) % static_cast<int>(trail.size()))] = point;
                ++trailSize;
            }
            else
            {
                trail[static_cast<std::size_t>(trailStart)] = point;
                trailStart = (trailStart + 1) % static_cast<int>(trail.size());
            }
        }

        void trimTrail(int maximum) noexcept
        {
            const int keep = juce::jlimit(0, static_cast<int>(trail.size()), maximum);
            while (trailSize > keep)
            {
                trailStart = (trailStart + 1) % static_cast<int>(trail.size());
                --trailSize;
            }
        }

        juce::Point<float> trailPoint(int index) const noexcept
        {
            return trail[static_cast<std::size_t>((trailStart + index) % static_cast<int>(trail.size()))];
        }
    };

    juce::Rectangle<float> getVisualRect() const;
    juce::Rectangle<float> visualRect;
    void resetParticles();
    void stepParticles(float dt);
    void drawParticles(juce::Graphics& g);

    juce::Random rng;
    std::vector<Particle> particles;
    float visTime = 0.0f; // seconds
    FastNoiseLite visNoise;      // 2D vector field
    FastNoiseLite visSmokeNoise; // for smoke alpha modulation

    // Visual response to volume (0..1), used to scale alpha and count
    float volumeVisualFactor = 1.0f;
    // Softer speed factor for alpha/trails (keeps some visibility at low speed)
    float alphaSpeedFactor = 1.0f;

    // Layer population densities from Near to Far.
    std::array<float, 3> layerSpawnRates { 140.0f, 300.0f, 1000.0f };
    std::array<float, 3> layerSpawnAccumulators {};
    std::array<float, 3> visualLayerMix { 0.58f, 0.48f, 0.36f };
    std::array<bool, 3> visualLayerEnabled { true, true, true };
    std::array<std::atomic<float>*, 3> layerMixParameterValues {};
    std::array<std::atomic<float>*, 3> layerEnabledParameterValues {};

    // Smoothed alpha for smoke image
    float smokeAlphaSmoothed = 0.0f;
    float smokeTargetAlpha = 0.0f;
    float smokeFlickerTimer = 0.0f;
    float smokeFlickerInterval = 0.25f; // seconds between target updates
    float smokeFadeTau = 0.15f;         // seconds (exponential smoothing time constant)

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(CineWindAudioProcessorEditor)
};
