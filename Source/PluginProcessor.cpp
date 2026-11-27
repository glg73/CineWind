/*
    Created by Gianluigi Antonelli.

    Free software for creative, educational and research purposes,
    developed for audio, cinema and multimedia applications.

    Distributed under the GNU Affero General Public License.

    Copyright (C) 2026 Gianluigi Antonelli.
*/

#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cmath>

namespace
{
    using ParameterLayout = juce::AudioProcessorValueTreeState::ParameterLayout;
    thread_local const CineWindAudioProcessor* internalRoutingWriter = nullptr;

    ParameterLayout createCineWindParameterLayout()
    {
        ParameterLayout parameters;
        parameters.add(std::make_unique<juce::AudioParameterFloat>("speed", "Speed",
            juce::NormalisableRange<float>(0.0f, 1.0f), 0.7f));
        parameters.add(std::make_unique<juce::AudioParameterFloat>("randomSpeedFreq", "Random Speed Frequency",
            juce::NormalisableRange<float>(0.0f, 1.0f), 0.5f));
        parameters.add(std::make_unique<juce::AudioParameterFloat>("randomSpeedAmp", "Random Speed Amplitude",
            juce::NormalisableRange<float>(0.0f, 1.0f), 0.5f));
        parameters.add(std::make_unique<juce::AudioParameterFloat>("turbulence", "Turbulence",
            juce::NormalisableRange<float>(0.0f, 1.0f), 0.5f));
        parameters.add(std::make_unique<juce::AudioParameterFloat>("randomTurbulenceFreq", "Random Turbulence Frequency",
            juce::NormalisableRange<float>(0.0f, 1.0f), 0.5f));
        parameters.add(std::make_unique<juce::AudioParameterFloat>("randomTurbulenceAmp", "Random Turbulence Amplitude",
            juce::NormalisableRange<float>(0.0f, 1.0f), 0.5f));
        parameters.add(std::make_unique<juce::AudioParameterFloat>("volume", "Volume",
            juce::NormalisableRange<float>(-100.0f, 12.0f, 0.01f), -6.0f));
        parameters.add(std::make_unique<juce::AudioParameterFloat>("nearMix", "Near Mix",
            juce::NormalisableRange<float>(0.0f, 1.0f), 0.58f));
        parameters.add(std::make_unique<juce::AudioParameterFloat>("midMix", "Mid Mix",
            juce::NormalisableRange<float>(0.0f, 1.0f), 0.48f));
        parameters.add(std::make_unique<juce::AudioParameterFloat>("farMix", "Far Mix",
            juce::NormalisableRange<float>(0.0f, 1.0f), 0.36f));
        parameters.add(std::make_unique<juce::AudioParameterBool>("audioEnabled", "Audio Enabled", true));
        for (const auto* layer : { "near", "mid", "far" })
        {
            const juce::String prefix(layer);
            const juce::String label = prefix.substring(0, 1).toUpperCase() + prefix.substring(1);
            parameters.add(std::make_unique<juce::AudioParameterBool>(
                prefix + "Enabled", label + " Enabled", true));
        }
        parameters.add(std::make_unique<juce::AudioParameterInt>("satelliteCount", "Satellite Count", 1, 24, 24));
        parameters.add(std::make_unique<juce::AudioParameterInt>("subwooferCount", "Subwoofer Count", 0, 24, 0));

        for (int slot = 0; slot < 24; ++slot)
        {
            const juce::String number = slot < 9 ? "0" + juce::String(slot + 1)
                                                 : juce::String(slot + 1);

            parameters.add(std::make_unique<juce::AudioParameterInt>(
                "satelliteOutput" + number, "Satellite " + number + " Output", 0, 24, slot + 1));
            parameters.add(std::make_unique<juce::AudioParameterInt>(
                "subwooferOutput" + number, "Subwoofer " + number + " Output", 0, 24, 0));
        }

        juce::StringArray presetNames;
        for (const auto* name : cinewind::spatial::presetNames) presetNames.add(name);
        parameters.add(std::make_unique<juce::AudioParameterChoice>(
            juce::ParameterID("outputPreset", 1), "Output Preset", presetNames,
            static_cast<int>(cinewind::spatial::Preset::custom)));
        parameters.add(std::make_unique<juce::AudioParameterBool>(
            juce::ParameterID("automaticOutputRouting", 1), "Automatic Output Routing", false));
        return parameters;
    }
}

CineWindAudioProcessor::CineWindAudioProcessor()
    : AudioProcessor([]
    {
        BusesProperties buses;
#if !JucePlugin_IsMidiEffect
        const bool standalone = juce::PluginHostType::getPluginLoadedAs() == juce::AudioProcessor::wrapperType_Standalone;
 #if !JucePlugin_IsSynth
        buses = buses.withInput("Input", juce::AudioChannelSet::disabled(), true);
 #else
        // AudioProcessorPlayer negotiates one disabled input bus for output-only devices.
        if (standalone) buses = buses.withInput("Input", juce::AudioChannelSet::disabled(), false);
 #endif
        // JUCE's standalone selector reads its maximum from the default bus layout.
        buses = buses.withOutput("Output", standalone
            ? juce::AudioChannelSet::discreteChannels(maxSpeakerOutputs)
            : juce::AudioChannelSet::stereo(), true);
#endif
        return buses;
    }()),
      apvts(*this, nullptr, "PARAMETERS", createCineWindParameterLayout())
{
    if (wrapperType == wrapperType_Standalone)
    {
        auto layout = getBusesLayout();
        layout.outputBuses.getReference(0) = juce::AudioChannelSet::stereo();
        setBusesLayout(layout);
    }
    speedParamValue = apvts.getRawParameterValue("speed");
    turbulenceParamValue = apvts.getRawParameterValue("turbulence");
    randomSpeedFreqParamValue = apvts.getRawParameterValue("randomSpeedFreq");
    randomSpeedAmpParamValue = apvts.getRawParameterValue("randomSpeedAmp");
    randomTurbulenceFreqParamValue = apvts.getRawParameterValue("randomTurbulenceFreq");
    randomTurbulenceAmpParamValue = apvts.getRawParameterValue("randomTurbulenceAmp");
    volumeParamValue = apvts.getRawParameterValue("volume");
    audioEnabledParamValue = apvts.getRawParameterValue("audioEnabled");

    const char* const layerNames[numDepthLayers] { "near", "mid", "far" };
    for (int layer = 0; layer < numDepthLayers; ++layer)
    {
        const juce::String prefix (layerNames[layer]);
        const auto index = static_cast<std::size_t>(layer);
        layerMixParamValues[index] = apvts.getRawParameterValue(prefix + "Mix");
        layerEnabledParamValues[index] = apvts.getRawParameterValue(prefix + "Enabled");
    }

    satelliteCountParamValue = apvts.getRawParameterValue("satelliteCount");
    subwooferCountParamValue = apvts.getRawParameterValue("subwooferCount");
    for (int slot = 0; slot < maxSpeakerOutputs; ++slot)
    {
        const juce::String number = slot < 9 ? "0" + juce::String(slot + 1)
                                             : juce::String(slot + 1);
        const auto index = static_cast<std::size_t>(slot);
        satelliteOutputParamValues[index] = apvts.getRawParameterValue("satelliteOutput" + number);
        subwooferOutputParamValues[index] = apvts.getRawParameterValue("subwooferOutput" + number);
        apvts.addParameterListener("satelliteOutput" + number, this);
        apvts.addParameterListener("subwooferOutput" + number, this);
    }

    for (auto& layerNoise : layerNoiseGenerators)
        layerNoise.SetNoiseType(FastNoiseLite::NoiseType_Perlin);
    for (int generator = 0; generator < totalGenerators; ++generator)
    {
        auto& localNoise = generatorNoiseGenerators[static_cast<std::size_t>(generator)];
        localNoise.SetNoiseType(FastNoiseLite::NoiseType_Perlin);
        localNoise.SetSeed(2903 + 7919 * generator);
    }
    speedNoise.SetNoiseType(FastNoiseLite::NoiseType_Perlin);
    turbulenceNoise.SetNoiseType(FastNoiseLite::NoiseType_Perlin);
    directionTrajectoryX.SetNoiseType(FastNoiseLite::NoiseType_Perlin);
    directionTrajectoryY.SetNoiseType(FastNoiseLite::NoiseType_Perlin);
    directionTrajectoryZ.SetNoiseType(FastNoiseLite::NoiseType_Perlin);
    for (const auto* id : { "outputPreset", "automaticOutputRouting", "satelliteCount", "subwooferCount" })
        apvts.addParameterListener(id, this);
    updateHostLayout();
    startTimerHz(25);
}

CineWindAudioProcessor::~CineWindAudioProcessor()
{
    stopTimer();
    for (const auto* id : { "outputPreset", "automaticOutputRouting", "satelliteCount", "subwooferCount" })
        apvts.removeParameterListener(id, this);
    for (int slot = 1; slot <= maxSpeakerOutputs; ++slot)
    {
        const auto suffix = juce::String(slot).paddedLeft('0', 2);
        apvts.removeParameterListener("satelliteOutput" + suffix, this);
        apvts.removeParameterListener("subwooferOutput" + suffix, this);
    }
}

void CineWindAudioProcessor::parameterChanged(const juce::String& id, float value)
{
    if (internalRoutingWriter == this) return;
    if (id == "outputPreset")
    {
        const int preset = juce::jlimit(0, cinewind::spatial::presetCount - 1, juce::roundToInt(value));
        automaticOutputRouting.store(preset != static_cast<int>(cinewind::spatial::Preset::custom));
        requestedOutputPreset.store(preset);
    }
    else if (id == "automaticOutputRouting") automaticOutputRouting.store(value >= 0.5f);
    else if (id == "satelliteCount" || id == "subwooferCount")
    {
        const auto preset = static_cast<cinewind::spatial::Preset>(requestedOutputPreset.load());
        if (preset != cinewind::spatial::Preset::custom)
        {
            const auto layout = cinewind::spatial::makeLayout(preset);
            const int expected = id == "satelliteCount" ? layout.satellites : layout.subwoofers;
            if (juce::roundToInt(value) == expected) return;
        }
        requestedOutputPreset.store(static_cast<int>(cinewind::spatial::Preset::custom));
    }
    else automaticOutputRouting.store(false);
}

void CineWindAudioProcessor::updateHostLayout() noexcept
{
    if (const auto* bus = getBus(false, 0))
    {
        const auto& layout = bus->getCurrentLayout();
        const int count = juce::jlimit(0, maxSpeakerOutputs, layout.size());
        for (int i = 0; i < maxSpeakerOutputs; ++i)
            hostOutputTypes[static_cast<size_t>(i)].store(i < count ? static_cast<int>(layout.getTypeOfChannel(i)) : 0);
        hostOutputCount.store(count);
    }
}

void CineWindAudioProcessor::processorLayoutsChanged() { updateHostLayout(); }

cinewind::spatial::Configuration CineWindAudioProcessor::getOutputConfiguration(int available) const noexcept
{
    using namespace cinewind::spatial;
    Configuration result;
    const auto preset = static_cast<Preset>(requestedOutputPreset.load());
    result.layout = makeLayout(preset, juce::roundToInt(satelliteCountParamValue->load()),
                              juce::roundToInt(subwooferCountParamValue->load()));
    result.automatic = automaticOutputRouting.load() && preset != Preset::custom;
    HostLayout host;
    host.channels = juce::jlimit(0, maxSpeakerOutputs, hostOutputCount.load());
    if (available >= 0) host.channels = juce::jmin(host.channels, available);
    result.availableOutputs = host.channels;
    for (int i = 0; i < host.channels; ++i)
        host.types[static_cast<size_t>(i)] = static_cast<Channel>(hostOutputTypes[static_cast<size_t>(i)].load());
    for (int i = 0; i < result.layout.size(); ++i)
    {
        const bool satellite = i < result.layout.satellites;
        const int slot = satellite ? i : i - result.layout.satellites;
        auto& speaker = result.layout.speakers[static_cast<size_t>(i)];
        int output = result.automatic ? automaticOutput(result.layout, i, host)
            : juce::roundToInt((satellite ? satelliteOutputParamValues : subwooferOutputParamValues)[static_cast<size_t>(slot)]->load());
        speaker.output = output > 0 && output <= host.channels ? output : 0;
    }
    return result;
}

void CineWindAudioProcessor::writeRoutingParameter(const juce::String& id, float value)
{
    if (auto* parameter = apvts.getParameter(id))
    {
        if (parameter->convertFrom0to1(parameter->getValue()) == value) return;
        parameter->beginChangeGesture();
        parameter->setValueNotifyingHost(parameter->convertTo0to1(value));
        parameter->endChangeGesture();
    }
}

void CineWindAudioProcessor::synchroniseRoutingParameters()
{
    const auto config = getOutputConfiguration();
    const juce::ScopedValueSetter<const CineWindAudioProcessor*> guard(internalRoutingWriter, this);
    writeRoutingParameter("satelliteCount", static_cast<float>(config.layout.satellites));
    writeRoutingParameter("subwooferCount", static_cast<float>(config.layout.subwoofers));
    writeRoutingParameter("outputPreset", static_cast<float>(config.layout.preset));
    writeRoutingParameter("automaticOutputRouting", config.automatic ? 1.0f : 0.0f);
}

void CineWindAudioProcessor::timerCallback() { synchroniseRoutingParameters(); }

void CineWindAudioProcessor::selectOutputPreset(cinewind::spatial::Preset preset)
{
    if (static_cast<int>(preset) < 0 || static_cast<int>(preset) >= cinewind::spatial::presetCount) return;
    const auto previous = getOutputConfiguration();
    const juce::ScopedValueSetter<const CineWindAudioProcessor*> guard(internalRoutingWriter, this);
    if (preset == cinewind::spatial::Preset::custom)
    {
        writeRoutingParameter("satelliteCount", static_cast<float>(previous.layout.satellites));
        writeRoutingParameter("subwooferCount", static_cast<float>(previous.layout.subwoofers));
        for (int i = 0; previous.automatic && i < previous.layout.size(); ++i)
        {
            const bool satellite = i < previous.layout.satellites;
            const int slot = satellite ? i : i - previous.layout.satellites;
            writeRoutingParameter((satellite ? "satelliteOutput" : "subwooferOutput")
                + juce::String(slot + 1).paddedLeft('0', 2), static_cast<float>(previous.layout.speakers[static_cast<size_t>(i)].output));
        }
    }
    requestedOutputPreset.store(static_cast<int>(preset));
    automaticOutputRouting.store(preset != cinewind::spatial::Preset::custom);
    synchroniseRoutingParameters();
}

void CineWindAudioProcessor::setOutputCounts(int satellites, int subs)
{
    selectOutputPreset(cinewind::spatial::Preset::custom);
    satellites = juce::jlimit(1, maxSpeakerOutputs, satellites);
    subs = juce::jlimit(0, maxSpeakerOutputs - satellites, subs);
    writeRoutingParameter("satelliteCount", static_cast<float>(satellites));
    writeRoutingParameter("subwooferCount", static_cast<float>(subs));
}

void CineWindAudioProcessor::assignOutput(bool satellite, int slot, int output)
{
    if (slot < 0 || slot >= maxSpeakerOutputs || output < 0 || output > hostOutputCount.load()) return;
    const auto config = getOutputConfiguration();
    const juce::ScopedValueSetter<const CineWindAudioProcessor*> guard(internalRoutingWriter, this);
    if (config.automatic)
        for (int i = 0; i < config.layout.size(); ++i)
        {
            const bool sat = i < config.layout.satellites;
            const int index = sat ? i : i - config.layout.satellites;
            writeRoutingParameter((sat ? "satelliteOutput" : "subwooferOutput")
                + juce::String(index + 1).paddedLeft('0', 2), static_cast<float>(config.layout.speakers[static_cast<size_t>(i)].output));
        }
    automaticOutputRouting.store(false);
    writeRoutingParameter("automaticOutputRouting", 0.0f);
    writeRoutingParameter((satellite ? "satelliteOutput" : "subwooferOutput")
        + juce::String(slot + 1).paddedLeft('0', 2), static_cast<float>(output));
}

void CineWindAudioProcessor::prepareToPlay(double sampleRate, int)
{
    currentSampleRate = (sampleRate > 0.0 ? sampleRate : 48000.0);
    // Maintain the same effective behaviour as at 48 kHz
    sampleRateScale = static_cast<float>(48000.0 / currentSampleRate);

    phaseSpeed = 0.0f;
    phaseTurbulence = 1000.0f;
    noiseFramePosition = 0;
    noiseFramesInitialized = false;
    decodeMatrixCurrent = {};
    decodeMatrixTarget = {};
    decodeSourceCountsCurrent.fill(0);
    decodeSourceCountsTarget.fill(0);
    cachedSatelliteOutputs.fill(-1);
    cachedSubwooferOutputs.fill(-1);
    cachedSatelliteCount = -1;
    cachedSubwooferCount = -1;
    cachedOutputPreset = -1;
    cachedAvailableOutputs = -1;
    updateHostLayout();
    routingTransitionPosition = 0;
    routingTransitionSamples = 0;
    routingConfigurationInitialized = false;
    preFaderLevelSmoothed = 0.0f;
    preFaderLevelAtomic.store(0.0f, std::memory_order_relaxed);
    finalSpeedSmoothed = 0.0f;
    finalSpeedAtomic.store(0.0f, std::memory_order_relaxed);
    finalTurbulenceSmoothed = 0.0f;
    finalTurbulenceAtomic.store(0.0f, std::memory_order_relaxed);

    speedNoiseInitialized = false;
    turbulenceNoiseInitialized = false;
    speedNoiseInterpPos = kRandSubsample;
    turbulenceNoiseInterpPos = kRandSubsample;
    randSpeedPrev = randSpeedNext = 0.0f;
    randTurbPrev = randTurbNext = 0.0f;

    for (auto& layerNoise : layerNoiseGenerators)
        layerNoise.SetFrequency(1.0f);
    for (auto& localNoise : generatorNoiseGenerators)
        localNoise.SetFrequency(1.0f);
    speedNoise.SetFrequency(1.0f);
    turbulenceNoise.SetFrequency(1.0f);
    directionTrajectoryX.SetFrequency(1.0f);
    directionTrajectoryY.SetFrequency(1.0f);
    directionTrajectoryZ.SetFrequency(1.0f);

    // Fixed virtual microphone capsule positions on one evenly spread sphere.
    constexpr float goldenAngle = 2.39996323f;
    for (int capsule = 0; capsule < numCapsules; ++capsule)
    {
        const float vertical = 1.0f - 2.0f * (static_cast<float>(capsule) + 0.5f)
                                              / static_cast<float>(numCapsules);
        const float horizontal = std::sqrt(juce::jmax(0.0f, 1.0f - vertical * vertical));
        const float azimuth = goldenAngle * static_cast<float>(capsule);
        capsuleDirections[static_cast<std::size_t>(capsule)] = {
            horizontal * std::cos(azimuth),
            horizontal * std::sin(azimuth),
            vertical
        };
    }

    for (int layer = 0; layer < numDepthLayers; ++layer)
    {
        layerPhases[static_cast<std::size_t>(layer)] = 19.0f + 37.0f * static_cast<float>(layer);
    }
    // Configure smoothing ramps (~40ms) for stable parameter changes
    const double sr = currentSampleRate;
    const double rampSeconds = 0.04;
    speedSmoothed.reset(sr, rampSeconds);
    turbulenceSmoothed.reset(sr, rampSeconds);
    volumeSmoothed.reset(sr, rampSeconds);
    audioEnableSmoothed.reset(sr, 0.01); // 10 ms start/stop fade to prevent clicks

    for (int layer = 0; layer < numDepthLayers; ++layer)
    {
        const auto index = static_cast<std::size_t>(layer);
        layerMixSmoothed[index].reset(sr, 0.025);
    }

    // Initialize smoothing from the current state, including start/stop and
    // per-layer enables, so prepare/reprepare never resurrects disabled audio.
    speedSmoothed.setCurrentAndTargetValue(speedParamValue->load());
    turbulenceSmoothed.setCurrentAndTargetValue(turbulenceParamValue->load());
    volumeSmoothed.setCurrentAndTargetValue(juce::Decibels::decibelsToGain(
        juce::jlimit(-100.0f, 12.0f, volumeParamValue->load())));
    audioEnableSmoothed.setCurrentAndTargetValue(
        audioEnabledParamValue->load(std::memory_order_relaxed) >= 0.5f ? 1.0f : 0.0f);

    for (int layer = 0; layer < numDepthLayers; ++layer)
    {
        const auto index = static_cast<std::size_t>(layer);
        const bool enabled = layerEnabledParamValues[index]->load(std::memory_order_relaxed) >= 0.5f;
        const float requestedMix = layerMixParamValues[index]->load(std::memory_order_relaxed);
        layerMixSmoothed[index].setCurrentAndTargetValue(enabled ? requestedMix : 0.0f);
    }
}

void CineWindAudioProcessor::releaseResources() {}

bool CineWindAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    const auto set = layouts.getMainOutputChannelSet();
    if (set.size() <= 0 || set.size() > maxSpeakerOutputs) return false;
    if (set.isDiscreteLayout())
        for (int i = 0; i < set.size(); ++i)
            if (set.getTypeOfChannel(i) != static_cast<juce::AudioChannelSet::ChannelType>(juce::AudioChannelSet::discreteChannel0 + i))
                return false;
    return true;
}

void CineWindAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int totalNumSamples = buffer.getNumSamples();
    const int totalNumChannels = buffer.getNumChannels();

    std::array<float*, maxSpeakerOutputs> channelData {};
    for (int output = 0; output < totalNumChannels && output < maxSpeakerOutputs; ++output)
    {
        channelData[static_cast<std::size_t>(output)] = buffer.getWritePointer(output);
        buffer.clear(output, 0, totalNumSamples);
    }

    const bool audioEnabled = audioEnabledParamValue->load(std::memory_order_relaxed) >= 0.5f;
    audioEnableSmoothed.setTargetValue(audioEnabled ? 1.0f : 0.0f);
    if (!audioEnabled && audioEnableSmoothed.getCurrentValue() <= 0.0f
        && !audioEnableSmoothed.isSmoothing())
    {
        preFaderLevelSmoothed = 0.0f;
        preFaderLevelAtomic.store(0.0f, std::memory_order_relaxed);
        finalSpeedSmoothed = 0.0f;
        finalSpeedAtomic.store(0.0f, std::memory_order_relaxed);
        finalTurbulenceSmoothed = 0.0f;
        finalTurbulenceAtomic.store(0.0f, std::memory_order_relaxed);
        noiseFramePosition = 0;
        noiseFramesInitialized = false;
        speedNoiseInitialized = false;
        turbulenceNoiseInitialized = false;
        return;
    }

    speedSmoothed.setTargetValue(*speedParamValue);
    turbulenceSmoothed.setTargetValue(*turbulenceParamValue);
    const float targetVolumeGain = juce::Decibels::decibelsToGain(
        juce::jlimit(-100.0f, 12.0f, volumeParamValue->load()));
    volumeSmoothed.setTargetValue(targetVolumeGain);

    for (int layer = 0; layer < numDepthLayers; ++layer)
    {
        const auto index = static_cast<std::size_t>(layer);
        const bool layerEnabled = layerEnabledParamValues[index]->load(std::memory_order_relaxed) >= 0.5f;
        const float requestedMix = layerMixParamValues[index]->load(std::memory_order_relaxed);
        layerMixSmoothed[index].setTargetValue(layerEnabled ? requestedMix : 0.0f);
    }

    // Read the routing signature each block, but rebuild the expensive spatial
    // matrix only when counts or assignments actually change.
    const auto outputConfiguration = getOutputConfiguration(totalNumChannels);
    const auto& outputLayout = outputConfiguration.layout;
    const int satelliteCount = outputLayout.satellites;
    const int subwooferCount = outputLayout.subwoofers;
    std::array<int, maxSpeakerOutputs> satelliteAssignments {};
    std::array<int, maxSpeakerOutputs> subwooferAssignments {};
    satelliteAssignments.fill(-1);
    subwooferAssignments.fill(-1);
    for (int satellite = 0; satellite < satelliteCount; ++satellite)
        satelliteAssignments[static_cast<std::size_t>(satellite)] = outputLayout.speakers[static_cast<size_t>(satellite)].output;
    for (int subwoofer = 0; subwoofer < subwooferCount; ++subwoofer)
        subwooferAssignments[static_cast<std::size_t>(subwoofer)] = outputLayout.speakers[static_cast<size_t>(satelliteCount + subwoofer)].output;

    bool routingChanged = !routingConfigurationInitialized
        || satelliteCount != cachedSatelliteCount
        || subwooferCount != cachedSubwooferCount
        || static_cast<int>(outputLayout.preset) != cachedOutputPreset
        || outputConfiguration.availableOutputs != cachedAvailableOutputs;
    for (int slot = 0; slot < maxSpeakerOutputs && !routingChanged; ++slot)
    {
        const auto index = static_cast<std::size_t>(slot);
        routingChanged = satelliteAssignments[index] != cachedSatelliteOutputs[index]
                      || subwooferAssignments[index] != cachedSubwooferOutputs[index];
    }

    if (routingChanged)
    {
        // If another routing edit arrives during a transition, materialize the
        // exact matrix currently being heard before replacing its destination.
        if (routingConfigurationInitialized && routingTransitionSamples > 0
            && routingTransitionPosition < routingTransitionSamples)
        {
            const float alpha = static_cast<float>(routingTransitionPosition)
                              / static_cast<float>(routingTransitionSamples);
            for (int output = 0; output < maxSpeakerOutputs; ++output)
            {
                const auto outputIndex = static_cast<std::size_t>(output);
                float rowMagnitude = 0.0f;
                for (int capsule = 0; capsule < numCapsules; ++capsule)
                {
                    const auto capsuleIndex = static_cast<std::size_t>(capsule);
                    auto& current = decodeMatrixCurrent[outputIndex][capsuleIndex];
                    current += alpha * (decodeMatrixTarget[outputIndex][capsuleIndex] - current);
                    rowMagnitude += std::abs(current);
                }
                decodeSourceCountsCurrent[outputIndex] = rowMagnitude > 1.0e-8f ? 1 : 0;
            }
        }

        decodeMatrixTarget = cinewind::spatial::makeMatrix(outputLayout, capsuleDirections);
        decodeSourceCountsTarget.fill(0);
        for (int output = 0; output < maxSpeakerOutputs; ++output)
        {
            for (float coefficient : decodeMatrixTarget[static_cast<size_t>(output)])
                if (coefficient != 0.0f) { decodeSourceCountsTarget[static_cast<size_t>(output)] = 1; break; }
        }

        if (!routingConfigurationInitialized)
        {
            decodeMatrixCurrent = decodeMatrixTarget;
            decodeSourceCountsCurrent = decodeSourceCountsTarget;
            routingConfigurationInitialized = true;
            routingTransitionPosition = 0;
            routingTransitionSamples = 0;
        }
        else
        {
            routingTransitionPosition = 0;
            routingTransitionSamples = juce::jmax(1, juce::roundToInt(currentSampleRate * 0.01));
        }

        cachedSatelliteCount = satelliteCount;
        cachedSubwooferCount = subwooferCount;
        cachedSatelliteOutputs = satelliteAssignments;
        cachedSubwooferOutputs = subwooferAssignments;
        cachedOutputPreset = static_cast<int>(outputLayout.preset);
        cachedAvailableOutputs = outputConfiguration.availableOutputs;
    }

    const bool applySoftClip = (targetVolumeGain > 1.0f) || (volumeSmoothed.getCurrentValue() > 1.0f);

    // Map parameters as in the mono reference implementation
    const float randomSpeedFreq = *randomSpeedFreqParamValue * 0.016f;
    const float randomSpeedAmp = *randomSpeedAmpParamValue * 3.4f;
    const float randomTurbulenceFreq = *randomTurbulenceFreqParamValue * 3.0f;
    const float randomTurbulenceAmp = *randomTurbulenceAmpParamValue;

    // Configure noise frequencies like mono behaviour
    speedNoise.SetFrequency(randomSpeedFreq * 0.1f);
    turbulenceNoise.SetFrequency(randomTurbulenceFreq * 0.1f);

    if (!speedNoiseInitialized)
    {
        randSpeedPrev = randSpeedNext = speedNoise.GetNoise(phaseSpeed, 0.0f) * randomSpeedAmp;
        speedNoiseInterpPos = 0;
        speedNoiseInitialized = true;
    }

    if (!turbulenceNoiseInitialized)
    {
        randTurbPrev = randTurbNext = turbulenceNoise.GetNoise(phaseTurbulence, 1000.0f) * randomTurbulenceAmp;
        turbulenceNoiseInterpPos = 0;
        turbulenceNoiseInitialized = true;
    }

    // Accumulate pre-master RMS across the 12 internal capsule channels.
    double sumSquares = 0.0;
    double sumAbsSpeed = 0.0;
    double sumAbsTurb = 0.0;

    const bool modulationDownsampled = kRandSubsample > 1;
    const float invRandSubsample = modulationDownsampled
        ? 1.0f / static_cast<float>(kRandSubsample - 1)
        : 0.0f;

    // Evaluate the expensive Perlin fields at a bounded control rate. Future
    // frame coordinates are extrapolated from the current normalized controls,
    // then interpolated sample by sample in processBlock.
    auto generatePerlinFrame = [this](const std::array<float, numDepthLayers>& phases,
                                      float speedPhase, float turbulencePhase,
                                      float speedControl, float turbulenceControl,
                                      LayerFieldFrame& destination)
    {
        const float trajectoryPhase = turbulencePhase + speedPhase * 0.37f;
        std::array<Direction3D, numCapsules> trajectories {};
        for (int capsule = 0; capsule < numCapsules; ++capsule)
        {
            const auto index = static_cast<std::size_t>(capsule);
            const auto& direction = capsuleDirections[index];
            constexpr float trajectoryScale = 3.0f;
            trajectories[index] = {
                directionTrajectoryX.GetNoise(trajectoryPhase + direction.x * trajectoryScale,
                                              direction.y * trajectoryScale, direction.z * trajectoryScale),
                directionTrajectoryY.GetNoise(trajectoryPhase + direction.y * trajectoryScale,
                                              direction.z * trajectoryScale, direction.x * trajectoryScale),
                directionTrajectoryZ.GetNoise(trajectoryPhase + direction.z * trajectoryScale,
                                              direction.x * trajectoryScale, direction.y * trajectoryScale)
            };
        }

        const std::array<float, numDepthLayers> spatialDrift {
            2.0f * turbulenceControl + 0.8f * speedControl,
            0.3f * turbulenceControl + 0.18f * speedControl,
            0.03f * turbulenceControl + 0.02f * speedControl
        };

        for (int layer = 0; layer < numDepthLayers; ++layer)
        {
            const auto layerIndex = static_cast<std::size_t>(layer);
            const float spatialScale = layerSpatialScales[layerIndex];
            const float jitter = spatialDrift[layerIndex];
            for (int capsule = 0; capsule < numCapsules; ++capsule)
            {
                const auto capsuleIndex = static_cast<std::size_t>(capsule);
                const auto generatorIndex = static_cast<std::size_t>(layer * numCapsules + capsule);
                const auto& direction = capsuleDirections[capsuleIndex];
                const auto& trajectory = trajectories[capsuleIndex];
                const float phase = phases[layerIndex];
                const float sharedField = layerNoiseGenerators[layerIndex].GetNoise(
                    phase + direction.x * spatialScale + jitter * trajectory.x,
                    phase * 0.83f + direction.y * spatialScale + jitter * trajectory.y,
                    phase * 1.17f + direction.z * spatialScale + jitter * trajectory.z);
                const float localField = generatorNoiseGenerators[generatorIndex].GetNoise(
                    phase * (1.0f + 0.12f * static_cast<float>(layer))
                        + direction.x * 3.7f + jitter * trajectory.y,
                    phase * 0.91f + direction.y * 3.7f + jitter * trajectory.z,
                    phase * 1.23f + direction.z * 3.7f + jitter * trajectory.x);
                const float localWeight = localFieldWeights[layerIndex];
                destination[layerIndex][capsuleIndex]
                    = sharedField * (1.0f - localWeight) + localField * localWeight;
            }
        }
    };

    for (int i = 0; i < totalNumSamples; ++i)
    {
        if (modulationDownsampled)
        {
            if (speedNoiseInterpPos >= kRandSubsample)
            {
                randSpeedPrev = randSpeedNext;
                randSpeedNext = speedNoise.GetNoise(phaseSpeed, 0.0f) * randomSpeedAmp;
                speedNoiseInterpPos = 0;
            }
        }
        else
        {
            randSpeedPrev = randSpeedNext = speedNoise.GetNoise(phaseSpeed, 0.0f) * randomSpeedAmp;
            speedNoiseInterpPos = 0;
        }

        if (modulationDownsampled)
        {
            if (turbulenceNoiseInterpPos >= kRandSubsample)
            {
                randTurbPrev = randTurbNext;
                randTurbNext = turbulenceNoise.GetNoise(phaseTurbulence, 1000.0f) * randomTurbulenceAmp;
                turbulenceNoiseInterpPos = 0;
            }
        }
        else
        {
            randTurbPrev = randTurbNext = turbulenceNoise.GetNoise(phaseTurbulence, 1000.0f) * randomTurbulenceAmp;
            turbulenceNoiseInterpPos = 0;
        }

        const float randSpeedAlpha = modulationDownsampled
            ? juce::jlimit(0.0f, 1.0f, static_cast<float>(speedNoiseInterpPos) * invRandSubsample)
            : 0.0f;
        const float randomSpeed = randSpeedPrev + (randSpeedNext - randSpeedPrev) * randSpeedAlpha;
        if (modulationDownsampled)
            ++speedNoiseInterpPos;

        const float randTurbAlpha = modulationDownsampled
            ? juce::jlimit(0.0f, 1.0f, static_cast<float>(turbulenceNoiseInterpPos) * invRandSubsample)
            : 0.0f;
        const float randomTurbulence = randTurbPrev + (randTurbNext - randTurbPrev) * randTurbAlpha;
        if (modulationDownsampled)
            ++turbulenceNoiseInterpPos;

        const float speedBase = speedSmoothed.getNextValue();
        const float turbulenceBase = turbulenceSmoothed.getNextValue();
        const float volumeGain = volumeSmoothed.getNextValue();
        const float startStopGain = audioEnableSmoothed.getNextValue();
        const float speedControl = juce::jlimit(0.0f, 1.0f, speedBase * (1.0f + randomSpeed));
        const float turbulenceControl = juce::jlimit(0.0f, 1.0f,
            turbulenceBase * (1.0f + randomTurbulence));

        // Layer order is Near, Mid, Far. Speed changes each field's traversal
        // rate; turbulence changes its spatial trajectory; each gain has its
        // own normalized control mapping.
        const std::array<float, numDepthLayers> phaseRates {
            0.5f + 2.5f * speedControl,
            0.5f + 1.5f * speedControl,
            0.2f + 0.8f * speedControl
        };
        const std::array<float, numDepthLayers> layerGains {
            turbulenceControl * (0.05f + 0.95f * speedControl),
            turbulenceControl * (0.1f + 0.9f * speedControl),
            turbulenceControl * (0.2f + 0.8f * speedControl)
        };

        std::array<float, numDepthLayers> layerMixGains {};
        for (int layer = 0; layer < numDepthLayers; ++layer)
        {
            const auto layerIndex = static_cast<std::size_t>(layer);
            layerMixGains[layerIndex] = layerMixSmoothed[layerIndex].getNextValue() * layerGains[layerIndex];
        }

        if (!noiseFramesInitialized || noiseFramePosition >= kNoiseDecimation)
        {
            if (noiseFramesInitialized)
                noiseFramePrevious = noiseFrameTarget;
            else
                generatePerlinFrame(layerPhases, phaseSpeed, phaseTurbulence,
                                    speedControl, turbulenceControl, noiseFramePrevious);

            auto predictedPhases = layerPhases;
            for (int layer = 0; layer < numDepthLayers; ++layer)
                predictedPhases[static_cast<std::size_t>(layer)]
                    += phaseRates[static_cast<std::size_t>(layer)] * 0.001f * sampleRateScale
                     * static_cast<float>(kNoiseDecimation);
            const float predictedSpeedPhase = phaseSpeed
                + speedControl * 0.01f * sampleRateScale * static_cast<float>(kNoiseDecimation);
            const float predictedTurbulencePhase = phaseTurbulence
                + turbulenceControl * 0.0004f * sampleRateScale * static_cast<float>(kNoiseDecimation);
            generatePerlinFrame(predictedPhases, predictedSpeedPhase, predictedTurbulencePhase,
                                speedControl, turbulenceControl, noiseFrameTarget);
            noiseFramesInitialized = true;
            noiseFramePosition = 0;
        }

        phaseSpeed += speedControl * 0.01f * sampleRateScale;
        phaseTurbulence += turbulenceControl * 0.0004f * sampleRateScale;
        for (int layer = 0; layer < numDepthLayers; ++layer)
            layerPhases[static_cast<std::size_t>(layer)]
                += phaseRates[static_cast<std::size_t>(layer)] * 0.001f * sampleRateScale;

        const float noiseAlpha = static_cast<float>(noiseFramePosition)
                               / static_cast<float>(kNoiseDecimation);
        std::array<float, numCapsules> capsuleSignals {};
        for (int capsule = 0; capsule < numCapsules; ++capsule)
        {
            const auto capsuleIndex = static_cast<std::size_t>(capsule);
            for (int layer = 0; layer < numDepthLayers; ++layer)
            {
                const auto layerIndex = static_cast<std::size_t>(layer);
                const float field = noiseFramePrevious[layerIndex][capsuleIndex]
                    + noiseAlpha * (noiseFrameTarget[layerIndex][capsuleIndex]
                                  - noiseFramePrevious[layerIndex][capsuleIndex]);
                capsuleSignals[capsuleIndex] += field * layerMixGains[layerIndex];
            }

            sumSquares += static_cast<double>(capsuleSignals[capsuleIndex]) * capsuleSignals[capsuleIndex];
        }
        ++noiseFramePosition;

        const bool routingTransitionActive = routingTransitionSamples > 0;
        const float routingAlpha = routingTransitionActive
            ? static_cast<float>(routingTransitionPosition + 1)
                / static_cast<float>(routingTransitionSamples)
            : 1.0f;
        for (int output = 0; output < totalNumChannels && output < maxSpeakerOutputs; ++output)
        {
            const auto outputIndex = static_cast<std::size_t>(output);
            if (routingTransitionActive)
            {
                if (decodeSourceCountsCurrent[outputIndex] == 0
                    && decodeSourceCountsTarget[outputIndex] == 0)
                    continue;
            }
            else if (decodeSourceCountsTarget[outputIndex] == 0)
                continue;

            float decoded = 0.0f;
            for (int capsule = 0; capsule < numCapsules; ++capsule)
            {
                const auto capsuleIndex = static_cast<std::size_t>(capsule);
                const float coefficient = routingTransitionActive
                    ? decodeMatrixCurrent[outputIndex][capsuleIndex]
                        + routingAlpha * (decodeMatrixTarget[outputIndex][capsuleIndex]
                                        - decodeMatrixCurrent[outputIndex][capsuleIndex])
                    : decodeMatrixTarget[outputIndex][capsuleIndex];
                decoded += capsuleSignals[capsuleIndex] * coefficient;
            }
            if (channelData[static_cast<std::size_t>(output)] != nullptr)
                channelData[static_cast<std::size_t>(output)][i] = decoded * volumeGain * startStopGain;
        }

        if (routingTransitionActive && ++routingTransitionPosition >= routingTransitionSamples)
        {
            decodeMatrixCurrent = decodeMatrixTarget;
            decodeSourceCountsCurrent = decodeSourceCountsTarget;
            routingTransitionPosition = 0;
            routingTransitionSamples = 0;
        }

        sumAbsSpeed += std::abs(static_cast<double>(speedControl * 10.0f));
        sumAbsTurb += std::abs(static_cast<double>(turbulenceControl * 0.4f));
    }

    // Metering is per 12-channel internal sample, before the master volume.
    const int samplesCounted = totalNumSamples * numCapsules;

    // Simple phase wrap to avoid runaway growth
    const float phaseLimit = 10000.0f;
    phaseSpeed = static_cast<float>(std::fmod(phaseSpeed, phaseLimit));
    if (phaseSpeed < 0.0f) phaseSpeed += phaseLimit;
    phaseTurbulence = static_cast<float>(std::fmod(phaseTurbulence, phaseLimit));
    if (phaseTurbulence < 0.0f) phaseTurbulence += phaseLimit;
    for (auto& phase : layerPhases)
    {
        phase = static_cast<float>(std::fmod(phase, phaseLimit));
        if (phase < 0.0f) phase += phaseLimit;
    }

    // Gentle soft clip across the discrete capsule channels when the master is above unity.
    if (applySoftClip)
    {
        for (int ch = 0; ch < totalNumChannels; ++ch)
        {
            if (auto* data = buffer.getWritePointer(ch))
            {
                for (int i = 0; i < totalNumSamples; ++i)
                    data[i] = static_cast<float>(std::tanh(data[i]));
            }
        }
    }

    // Update pre-fader meter and expose final speed/turbulence with gentle smoothing
    if (samplesCounted > 0)
    {
        const float rms = std::sqrt((float) (sumSquares / (double) samplesCounted));
        const float a = 0.85f; // release
        preFaderLevelSmoothed = a * preFaderLevelSmoothed + (1.0f - a) * rms;
        preFaderLevelAtomic.store(juce::jlimit(0.0f, 1.5f, preFaderLevelSmoothed));

        const float avgAbsSpeed = (float) (sumAbsSpeed / (double) totalNumSamples);
        const float avgAbsTurb = (float) (sumAbsTurb / (double) totalNumSamples);
        finalSpeedSmoothed = a * finalSpeedSmoothed + (1.0f - a) * avgAbsSpeed;
        finalTurbulenceSmoothed = a * finalTurbulenceSmoothed + (1.0f - a) * avgAbsTurb;
        finalSpeedAtomic.store(juce::jlimit(0.0f, 20.0f, finalSpeedSmoothed));
        finalTurbulenceAtomic.store(juce::jlimit(0.0f, 2.0f, finalTurbulenceSmoothed));
    }
}

void CineWindAudioProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    const auto config = getOutputConfiguration();
    for (auto parameter : state)
    {
        const auto id = parameter.getProperty("id").toString();
        if (id == "outputPreset") parameter.setProperty("value", static_cast<int>(config.layout.preset), nullptr);
        else if (id == "automaticOutputRouting") parameter.setProperty("value", config.automatic ? 1.0f : 0.0f, nullptr);
        else if (id == "satelliteCount") parameter.setProperty("value", config.layout.satellites, nullptr);
        else if (id == "subwooferCount") parameter.setProperty("value", config.layout.subwoofers, nullptr);
    }
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    copyXmlToBinary(*xml, destData);
}

void CineWindAudioProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xmlState(getXmlFromBinary(data, sizeInBytes));
    if (xmlState && xmlState->hasTagName(apvts.state.getType()))
    {
        auto state = juce::ValueTree::fromXml(*xmlState);
        bool hasPreset = false, hasAutomatic = false;
        for (auto parameter : state)
        {
            hasPreset |= parameter.getProperty("id") == juce::var("outputPreset");
            hasAutomatic |= parameter.getProperty("id") == juce::var("automaticOutputRouting");
        }
        const juce::ScopedValueSetter<const CineWindAudioProcessor*> guard(internalRoutingWriter, this);
        apvts.replaceState(state);
        requestedOutputPreset.store(hasPreset ? juce::jlimit(0, cinewind::spatial::presetCount - 1,
            juce::roundToInt(apvts.getRawParameterValue("outputPreset")->load()))
            : static_cast<int>(cinewind::spatial::Preset::custom));
        automaticOutputRouting.store(hasAutomatic && apvts.getRawParameterValue("automaticOutputRouting")->load() >= 0.5f);
    }
}

bool CineWindAudioProcessor::hasEditor() const { return true; }
juce::AudioProcessorEditor* CineWindAudioProcessor::createEditor() { return new CineWindAudioProcessorEditor(*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new CineWindAudioProcessor(); }
