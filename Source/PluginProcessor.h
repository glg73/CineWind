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
#include <atomic>
#include "FastNoiseLite.h"
#include "SpatialRouting.h"

namespace CineWindStyle {
    static const juce::Colour COLOR1 = juce::Colour(0xFF8a3b4a); // Pantone 491 C
    static const juce::Colour COLOR2 = juce::Colour(0xFFD8D2CB); // Pantone Warm Grey 1 C
}

class CineWindAudioProcessor : public juce::AudioProcessor,
                                public juce::ChangeBroadcaster,
                                private juce::AudioProcessorValueTreeState::Listener,
                                private juce::Timer
{
public:
    CineWindAudioProcessor();
    ~CineWindAudioProcessor() override;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override;

    const juce::String getName() const override { return "CineWind"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int index) override {}
    const juce::String getProgramName(int index) override { return {}; }
    void changeProgramName(int index, const juce::String& newName) override {}

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;

    // Visualisation helper: meter before output volume (pre-fader)
    float getPreFaderLevel() const { return preFaderLevelAtomic.load(); }
    // Visualisation helper: final speed/turbulence after randomisation
    float getFinalSpeed() const { return finalSpeedAtomic.load(); }
    float getFinalTurbulence() const { return finalTurbulenceAtomic.load(); }

    cinewind::spatial::Configuration getOutputConfiguration(int availableChannels = -1) const noexcept;
    void selectOutputPreset(cinewind::spatial::Preset);
    void setOutputCounts(int satellites, int subwoofers);
    void assignOutput(bool satellite, int slot, int output);
    void processorLayoutsChanged() override;

private:
    void parameterChanged(const juce::String&, float) override;
    void timerCallback() override;
    void updateHostLayout() noexcept;
    void synchroniseRoutingParameters();
    void writeRoutingParameter(const juce::String&, float);
    static constexpr int numDepthLayers = 3;
    static constexpr int numCapsules = 12;
    static constexpr int generatorsPerLayer = numCapsules;
    static constexpr int totalGenerators = numDepthLayers * generatorsPerLayer;
    static constexpr int maxSpeakerOutputs = 24;

    using Direction3D = cinewind::spatial::Direction;

    // Each layer has a shared moving field; each capsule also has a private
    // field. Their blend changes by layer to model distinct source behavior.
    std::array<FastNoiseLite, numDepthLayers> layerNoiseGenerators {
        FastNoiseLite(1337), FastNoiseLite(7331), FastNoiseLite(19081)
    };
    std::array<FastNoiseLite, totalGenerators> generatorNoiseGenerators {};
    FastNoiseLite speedNoise, turbulenceNoise;
    FastNoiseLite directionTrajectoryX { 5101 }, directionTrajectoryY { 8101 }, directionTrajectoryZ { 11117 };

    // Stable APVTS parameter atomics cached once to keep lookups out of the audio callback.
    std::atomic<float>* speedParamValue = nullptr;
    std::atomic<float>* turbulenceParamValue = nullptr;
    std::atomic<float>* randomSpeedFreqParamValue = nullptr;
    std::atomic<float>* randomSpeedAmpParamValue = nullptr;
    std::atomic<float>* randomTurbulenceFreqParamValue = nullptr;
    std::atomic<float>* randomTurbulenceAmpParamValue = nullptr;
    std::atomic<float>* volumeParamValue = nullptr;
    std::atomic<float>* audioEnabledParamValue = nullptr;
    std::array<std::atomic<float>*, numDepthLayers> layerMixParamValues {};
    std::array<std::atomic<float>*, numDepthLayers> layerEnabledParamValues {};
    std::atomic<float>* satelliteCountParamValue = nullptr;
    std::atomic<float>* subwooferCountParamValue = nullptr;
    std::array<std::atomic<float>*, maxSpeakerOutputs> satelliteOutputParamValues {};
    std::array<std::atomic<float>*, maxSpeakerOutputs> subwooferOutputParamValues {};
    std::atomic<int> requestedOutputPreset { static_cast<int>(cinewind::spatial::Preset::custom) };
    std::atomic<bool> automaticOutputRouting { false };
    std::atomic<int> hostOutputCount { 2 };
    std::array<std::atomic<int>, maxSpeakerOutputs> hostOutputTypes {};

    // The 12 virtual microphone channels have fixed points on an evenly spread sphere.
    std::array<Direction3D, numCapsules> capsuleDirections {};
    std::array<float, numDepthLayers> layerPhases {};
    // Perceptual field parameters, not a physical mapping from meters to DSP.
    std::array<float, numDepthLayers> layerSpatialScales { 12.0f, 2.5f, 0.25f };
    // Near/Mid/Far local-field proportions; the remainder is the shared field.
    std::array<float, numDepthLayers> localFieldWeights { 0.92f, 0.55f, 0.08f };

    using DecodeMatrix = std::array<std::array<float, numCapsules>, maxSpeakerOutputs>;
    using LayerFieldFrame = std::array<std::array<float, numCapsules>, numDepthLayers>;
    DecodeMatrix decodeMatrixCurrent {};
    DecodeMatrix decodeMatrixTarget {};
    std::array<int, maxSpeakerOutputs> decodeSourceCountsCurrent {};
    std::array<int, maxSpeakerOutputs> decodeSourceCountsTarget {};
    std::array<int, maxSpeakerOutputs> cachedSatelliteOutputs {};
    std::array<int, maxSpeakerOutputs> cachedSubwooferOutputs {};
    int cachedSatelliteCount = -1;
    int cachedSubwooferCount = -1;
    int cachedOutputPreset = -1;
    int cachedAvailableOutputs = -1;
    int routingTransitionPosition = 0;
    int routingTransitionSamples = 0;
    bool routingConfigurationInitialized = false;
    LayerFieldFrame noiseFramePrevious {};
    LayerFieldFrame noiseFrameTarget {};
    int noiseFramePosition = 0;
    bool noiseFramesInitialized = false;

    float phaseSpeed = 0.0f;
    float phaseTurbulence = 1000.0f;

    // Keep time-based behaviour consistent across sample rates
    double currentSampleRate = 48000.0;
    float sampleRateScale = 1.0f; // scaled so behaviour matches 48 kHz baseline

    // Smoothed parameters to avoid zipper noise and improve stability
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> speedSmoothed;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> turbulenceSmoothed;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> volumeSmoothed;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> audioEnableSmoothed;
    std::array<juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear>, numDepthLayers> layerMixSmoothed;

    static constexpr int kRandSubsample = 8;
    static constexpr int kNoiseDecimation = 8;

    int speedNoiseInterpPos = kRandSubsample;
    float randSpeedPrev = 0.0f;
    float randSpeedNext = 0.0f;
    int turbulenceNoiseInterpPos = kRandSubsample;
    float randTurbPrev = 0.0f;
    float randTurbNext = 0.0f;
    bool speedNoiseInitialized = false;
    bool turbulenceNoiseInitialized = false;

    // Metering (audio thread updates, GUI thread reads atomically)
    std::atomic<float> preFaderLevelAtomic { 0.0f };
    float preFaderLevelSmoothed = 0.0f;
    std::atomic<float> finalSpeedAtomic { 0.0f };        // approx units of "speed" (0..~10)
    std::atomic<float> finalTurbulenceAtomic { 0.0f };   // approx units of "turbulence" (0..~0.4)
    float finalSpeedSmoothed = 0.0f;
    float finalTurbulenceSmoothed = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(CineWindAudioProcessor)
};
