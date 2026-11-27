/*
    Created by Gianluigi Antonelli.

    Free software for creative, educational and research purposes,
    developed for audio, cinema and multimedia applications.

    Distributed under the GNU Affero General Public License.

    Copyright (C) 2026 Gianluigi Antonelli.
*/

#pragma once

namespace cinewind::tests
{
inline void check(bool condition, const char* message)
{
    if (!condition) throw std::runtime_error(message);
}

inline void setBus(CineWindAudioProcessor& processor, const juce::AudioChannelSet& channels)
{
    auto bus = processor.getBusesLayout();
    bus.outputBuses.getReference(0) = channels;
    check(processor.setBusesLayout(bus), "Host bus layout rejected");
    check(processor.getChannelLayoutOfBus(false, 0) == channels, "Host bus layout not applied");
}

inline juce::AudioChannelSet channelSet(const spatial::Layout& layout)
{
    juce::AudioChannelSet channels;
    for (int i = 0; i < layout.size(); ++i) channels.addChannel(layout.speakers[static_cast<size_t>(i)].channel);
    return channels;
}

inline std::array<spatial::Direction, spatial::capsuleCount> capsules()
{
    std::array<spatial::Direction, spatial::capsuleCount> result {};
    for (int c = 0; c < spatial::capsuleCount; ++c)
    {
        const float z = 1.0f - 2.0f * (static_cast<float>(c) + 0.5f) / spatial::capsuleCount;
        const float radius = std::sqrt(1.0f - z * z), a = 2.39996323f * static_cast<float>(c);
        result[static_cast<size_t>(c)] = { radius * std::cos(a), radius * std::sin(a), z };
    }
    return result;
}

inline void checkEnergy(const spatial::Layout& layout, const spatial::Matrix& matrix)
{
    std::array<bool, spatial::maximumOutputs> mainOutputs {};
    for (int s = 0; s < layout.satellites; ++s)
        if (const int output = layout.speakers[static_cast<size_t>(s)].output)
            mainOutputs[static_cast<size_t>(output - 1)] = true;
    for (int c = 0; c < spatial::capsuleCount; ++c)
    {
        double energy = 0.0;
        for (int o = 0; o < spatial::maximumOutputs; ++o)
        {
            const auto coefficient = matrix[static_cast<size_t>(o)][static_cast<size_t>(c)];
            check(std::isfinite(coefficient) && coefficient >= 0.0f, "Invalid matrix coefficient");
            if (mainOutputs[static_cast<size_t>(o)]) energy += coefficient * coefficient;
        }
        check(std::abs(energy - 1.0 / 144.0) < 1.0e-8, "Capsule energy changed with output geometry");
    }
    for (const auto& row : matrix)
    {
        double sum = 0.0;
        for (float coefficient : row) sum += coefficient;
        check(sum <= 1.000001, "Coherent full-scale capsule input can clip");
    }
}

inline void spatialChecks()
{
    using namespace spatial;
    constexpr std::array<int, 16> expectedSatellites { 2, 2, 3, 4, 4, 5, 5, 7, 7, 7, 9, 9, 11, 13, 13, 15 };
    constexpr std::array<int, 16> expectedSubs { 0, 1, 0, 0, 1, 0, 1, 0, 1, 1, 1, 1, 1, 1, 1, 1 };
    const auto positions = capsules();
    juce::MidiBuffer midi;
    for (int index = 0; index < static_cast<int>(Preset::custom); ++index)
    {
        const auto preset = static_cast<Preset>(index);
        auto geometry = makeLayout(preset);
        check(geometry.satellites == expectedSatellites[static_cast<size_t>(index)], "Wrong satellite count");
        check(geometry.subwoofers == expectedSubs[static_cast<size_t>(index)], "Wrong subwoofer count");
        CineWindAudioProcessor processor;
        const auto host = channelSet(geometry);
        setBus(processor, host);
        processor.selectOutputPreset(preset);
        auto config = processor.getOutputConfiguration();
        check(config.automatic, "Preset did not enable automatic routing");
        check(processor.apvts.getRawParameterValue("satelliteCount")->load() == geometry.satellites, "Count parameter not updated");
        for (int s = 0; s < config.layout.size(); ++s)
        {
            const auto& speaker = config.layout.speakers[static_cast<size_t>(s)];
            if (speaker.output != host.getChannelIndexForType(speaker.channel) + 1)
                std::cerr << "Mapping mismatch: " << presetNames[static_cast<size_t>(index)] << " role=" << speaker.id
                          << " actual=" << speaker.output << " expected=" << host.getChannelIndexForType(speaker.channel) + 1
                          << " available=" << config.availableOutputs << " automatic=" << config.automatic << '\n';
            if (speaker.output != host.getChannelIndexForType(speaker.channel) + 1)
                std::cerr << "Actual processor bus: " << processor.getTotalNumOutputChannels() << ' '
                          << processor.getChannelLayoutOfBus(false, 0).getSpeakerArrangementAsString() << '\n';
            check(speaker.output == host.getChannelIndexForType(speaker.channel) + 1, "Incorrect semantic host channel mapping");
            if (speaker.kind == Kind::lfe) continue;
            const auto d = speaker.direction;
            check(std::abs(d.x * d.x + d.y * d.y + d.z * d.z - 1.0f) < 1.0e-6f, "Non-unit speaker direction");
            check((speaker.kind == Kind::upper) == (d.z > 0.0f), "Height speaker has no elevation");
        }
        const auto matrix = makeMatrix(config.layout, positions);
        checkEnergy(config.layout, matrix);
        for (int s = config.layout.satellites; s < config.layout.size(); ++s)
            for (float value : matrix[static_cast<size_t>(config.layout.speakers[static_cast<size_t>(s)].output - 1)])
                check(value == 1.0f / 12.0f, "LFE must preserve the full-range capsule mean");
        if (index >= static_cast<int>(Preset::fiveOneTwo))
        {
            auto vertical = positions;
            vertical[0] = { 0.0f, 0.0f, 1.0f };
            vertical[1] = { 0.0f, 0.0f, -1.0f };
            const auto verticalMatrix = makeMatrix(config.layout, vertical);
            float above = 0.0f, below = 0.0f;
            for (int s = 0; s < config.layout.satellites; ++s)
            {
                const auto& speaker = config.layout.speakers[static_cast<size_t>(s)];
                if (speaker.kind != Kind::upper) continue;
                const auto& row = verticalMatrix[static_cast<size_t>(speaker.output - 1)];
                above += row[0] * row[0];
                below += row[1] * row[1];
            }
            check(above > below * 10.0f, "Vertical field not localized toward upper speakers");
        }

        processor.prepareToPlay(48000.0, 128);
        juce::AudioBuffer<float> audio(host.size(), 128);
        for (int block = 0; block < 16; ++block) processor.processBlock(audio, midi);
        for (int o = 0; o < host.size(); ++o)
            check(audio.getMagnitude(o, 0, 128) > 0.0f && audio.getMagnitude(o, 0, 128) <= 1.0f, "Preset output silent or clipped");
        const auto originalAssignments = config.layout;
        processor.assignOutput(true, 0, host.size());
        config = processor.getOutputConfiguration();
        check(!config.automatic && config.layout.preset == preset, "Manual assignment lost the preset geometry");
        check(config.layout.speakers[0].output == host.size(), "Manual output assignment failed");
        for (int s = 1; s < config.layout.size(); ++s)
            check(config.layout.speakers[static_cast<size_t>(s)].output == originalAssignments.speakers[static_cast<size_t>(s)].output,
                  "Manual edit changed another output");
        processor.assignOutput(true, 0, maximumOutputs + 1);
        check(processor.getOutputConfiguration().layout.speakers[0].output == host.size(), "Accepted nonexistent physical output");

        juce::MemoryBlock state;
        processor.getStateInformation(state);
        CineWindAudioProcessor restored;
        setBus(restored, host);
        restored.setStateInformation(state.getData(), static_cast<int>(state.getSize()));
        const auto recall = restored.getOutputConfiguration();
        check(recall.layout.preset == preset && !recall.automatic, "Preset/routing mode not restored");
        for (int s = 0; s < config.layout.size(); ++s)
            check(recall.layout.speakers[static_cast<size_t>(s)].output == config.layout.speakers[static_cast<size_t>(s)].output,
                  "Manual assignment not restored");
        restored.setOutputCounts(4, 1);
        const auto custom = restored.getOutputConfiguration();
        check(custom.layout.preset == Preset::custom && custom.layout.satellites == 4 && custom.layout.subwoofers == 1,
              "Manual count did not switch to Custom");
        std::cout << "PASS preset=" << presetNames[static_cast<size_t>(index)]
                  << " satellites=" << geometry.satellites << " sub=" << geometry.subwoofers
                  << " capsules=12 energy=1/144 host-order/manual/state/height\n";
    }

    CineWindAudioProcessor reduced;
    setBus(reduced, juce::AudioChannelSet::stereo());
    reduced.selectOutputPreset(Preset::nineOneSix);
    const auto fallback = reduced.getOutputConfiguration();
    for (int s = 0; s < fallback.layout.size(); ++s)
        check(fallback.layout.speakers[static_cast<size_t>(s)].output <= 2, "Routing exceeds host capacity");
    checkEnergy(fallback.layout, makeMatrix(fallback.layout, positions));
    setBus(reduced, juce::AudioChannelSet::mono());
    reduced.selectOutputPreset(Preset::stereo);
    auto mono = reduced.getOutputConfiguration();
    checkEnergy(mono.layout, makeMatrix(mono.layout, positions));

    setBus(reduced, juce::AudioChannelSet::discreteChannels(24));
    reduced.selectOutputPreset(Preset::sevenOneFour);
    const auto discrete = reduced.getOutputConfiguration();
    const auto namedOrder = channelSet(discrete.layout);
    for (int s = 0; s < discrete.layout.size(); ++s)
        check(discrete.layout.speakers[static_cast<size_t>(s)].output
              == namedOrder.getChannelIndexForType(discrete.layout.speakers[static_cast<size_t>(s)].channel) + 1,
              "Discrete canonical channel order failed");
    auto* countParameter = reduced.apvts.getParameter("satelliteCount");
    countParameter->setValueNotifyingHost(countParameter->convertTo0to1(8.0f));
    check(reduced.getOutputConfiguration().layout.preset == Preset::custom, "Automated count did not switch to Custom");
    auto* presetParameter = reduced.apvts.getParameter("outputPreset");
    presetParameter->setValueNotifyingHost(presetParameter->convertTo0to1(static_cast<float>(Preset::nineOneSix)));
    check(reduced.getOutputConfiguration().layout.satellites == 15, "Headless preset automation failed");
    countParameter->setValueNotifyingHost(countParameter->convertTo0to1(15.0f));
    check(reduced.getOutputConfiguration().layout.preset == Preset::nineOneSix,
          "DAW replay of derived count overrode the matching preset");
    juce::MemoryBlock automated;
    reduced.getStateInformation(automated);
    CineWindAudioProcessor automationRecall;
    automationRecall.setStateInformation(automated.getData(), static_cast<int>(automated.getSize()));
    check(automationRecall.getOutputConfiguration().layout.preset == Preset::nineOneSix, "Headless preset not serialized");

    CineWindAudioProcessor original, decoded;
    setBus(original, juce::AudioChannelSet::discreteChannels(24));
    setBus(decoded, juce::AudioChannelSet::create7point1point4());
    decoded.selectOutputPreset(Preset::sevenOneFour);
    original.prepareToPlay(48000.0, 128);
    decoded.prepareToPlay(48000.0, 128);
    juce::AudioBuffer<float> oldAudio(24, 128), newAudio(12, 128);
    for (int block = 0; block < 100; ++block)
    {
        if (block % 3 == 0) decoded.selectOutputPreset(static_cast<Preset>(block % presetCount));
        original.processBlock(oldAudio, midi);
        decoded.processBlock(newAudio, midi);
        check(original.getPreFaderLevel() == decoded.getPreFaderLevel(), "Output preset changed the native field");
        check(original.getFinalSpeed() == decoded.getFinalSpeed() && original.getFinalTurbulence() == decoded.getFinalTurbulence(),
              "Output preset changed generator controls");
        for (int o = 0; o < newAudio.getNumChannels(); ++o)
            for (int n = 0; n < newAudio.getNumSamples(); ++n)
                check(std::isfinite(newAudio.getSample(o, n)), "Invalid sample during matrix transition");
    }

    auto legacy = original.apvts.copyState();
    for (int i = legacy.getNumChildren(); --i >= 0;)
    {
        const auto id = legacy.getChild(i).getProperty("id").toString();
        if (id == "outputPreset" || id == "automaticOutputRouting") legacy.removeChild(i, nullptr);
    }
    juce::MemoryBlock legacyState;
    juce::AudioProcessor::copyXmlToBinary(*legacy.createXml(), legacyState);
    decoded.setStateInformation(legacyState.getData(), static_cast<int>(legacyState.getSize()));
    check(decoded.getOutputConfiguration().layout.preset == Preset::custom && !decoded.getOutputConfiguration().automatic,
          "Old sessions must restore Custom/manual");

    CineWindAudioProcessor oldRoute, changingRoute, newRoute;
    for (auto* p : { &oldRoute, &changingRoute, &newRoute })
    {
        setBus(*p, juce::AudioChannelSet::discreteChannels(24));
        p->prepareToPlay(48000.0, 128);
    }
    newRoute.selectOutputPreset(Preset::sevenOneFour);
    juce::AudioBuffer<float> oldBlock(24, 128), changingBlock(24, 128), targetBlock(24, 128);
    oldRoute.processBlock(oldBlock, midi);
    changingRoute.processBlock(changingBlock, midi);
    newRoute.processBlock(targetBlock, midi);
    changingRoute.selectOutputPreset(Preset::sevenOneFour);
    double transitionError = 0.0;
    for (int block = 0; block < 5; ++block)
    {
        oldRoute.processBlock(oldBlock, midi);
        changingRoute.processBlock(changingBlock, midi);
        newRoute.processBlock(targetBlock, midi);
        for (int o = 0; o < 24; ++o)
            for (int n = 0; n < 128; ++n)
            {
                const float alpha = juce::jmin(1.0f, (block * 128 + n + 1) / 480.0f);
                const float expected = oldBlock.getSample(o, n)
                    + alpha * (targetBlock.getSample(o, n) - oldBlock.getSample(o, n));
                transitionError = std::max(transitionError, std::abs(double(changingBlock.getSample(o, n)) - expected));
            }
    }
    check(transitionError < 2.0e-7, "Matrix transition departed from the sample-accurate 10 ms fade");
    testRealtime::allocations = 0;
    for (int index = 0; index < presetCount; ++index)
    {
        changingRoute.selectOutputPreset(static_cast<Preset>(index));
        testRealtime::auditing = true;
        for (int block = 0; block < 8; ++block) changingRoute.processBlock(changingBlock, midi);
        testRealtime::auditing = false;
    }
    check(testRealtime::allocations == 0, "C++ allocation during audio processing or matrix rebuild");
    std::cout << "PASS: zero C++ allocations in 136 audio blocks, including all matrix changes\n";
    std::cout << "PASS: 10 ms transition, max sample error=" << transitionError << '\n';
    std::cout << "PASS: Custom, stereo/mono fallback, discrete order, headless automation, native field invariant, rapid transitions, legacy sessions\n";
}

inline juce::Component* findControl(juce::Component& root, const juce::String& text)
{
    if (auto* label = dynamic_cast<juce::Label*>(&root)) if (label->getText() == text) return label;
    if (auto* button = dynamic_cast<juce::Button*>(&root)) if (button->getButtonText() == text) return button;
    if (auto* combo = dynamic_cast<juce::ComboBox*>(&root)) if (combo->getText() == text) return combo;
    for (auto* child : root.getChildren()) if (auto* result = findControl(*child, text)) return result;
    return nullptr;
}

inline void spatialGuiChecks()
{
    CineWindAudioProcessor processor;
    processor.setOutputCounts(5, 1);
    std::unique_ptr<juce::AudioProcessorEditor> editor(processor.createEditor());
    editor->setVisible(true);
    for (const auto dimensions : { juce::Point<int>(486, 402), { 810, 670 }, { 1620, 1340 } })
    {
        editor->setSize(dimensions.x, dimensions.y);
        const float scale = dimensions.x / 810.0f;
        const auto metrics = pulseui::LayoutModel::metrics(scale);
        const auto firstKnob = pulseui::LayoutModel::knobSlot(metrics, 0, 0);
        auto bounds = [&](const char* text)
        {
            auto* control = findControl(*editor, text);
            check(control != nullptr, "GUI control missing");
            return editor->getLocalArea(control, control->getLocalBounds());
        };
        const auto start = bounds("START"), stop = bounds("STOP"), on = bounds("ON");
        check(start == juce::Rectangle<int>(pulseui::LayoutModel::columnX(metrics, 3), firstKnob.getBottom() - metrics.comboHeight,
                                          metrics.knob, metrics.comboHeight), "START moved");
        check(stop.getY() == start.getY() && stop.getX() == pulseui::LayoutModel::columnX(metrics, 4), "STOP moved");
        check(on.getX() == metrics.margin && on.getY() == firstKnob.getBottom() + metrics.valueOffset + metrics.labelHeight + 4,
              "Layer ON/OFF moved");
        auto* presets = dynamic_cast<juce::ComboBox*>(findControl(*editor, "Custom"));
        check(presets != nullptr && presets->getNumItems() == spatial::presetCount, "Preset menu incomplete");
        const auto presetBounds = editor->getLocalArea(presets, presets->getLocalBounds());
        auto* subLabel = findControl(*editor, "SUBWOOFERS");
        const auto subBounds = editor->getLocalArea(subLabel, subLabel->getLocalBounds());
        check(presetBounds.getY() >= subBounds.getBottom() && presetBounds.getBottom() < start.getY(),
              "Preset not between Subwoofers and START/STOP");
        check(presetBounds.getX() == stop.getX() && presetBounds.getWidth() == metrics.knob
              && presetBounds.getHeight() == metrics.comboHeight, "Preset does not match existing selectors");
        auto* hit = editor->getComponentAt(presetBounds.getCentre());
        if (hit != presets && !presets->isParentOf(hit))
        {
            std::cerr << "Preset click: size=" << dimensions.x << 'x' << dimensions.y
                      << " preset=" << presetBounds.toString() << " hit=" << (hit ? typeid(*hit).name() : "null") << '\n';
            for (auto* child : editor->getChildren())
                std::cerr << typeid(*child).name() << ' ' << child->getBounds().toString()
                          << " visible=" << child->isVisible() << '\n';
        }
        check(hit == presets || presets->isParentOf(hit), "Preset menu click intercepted");
        presets->setSelectedId(static_cast<int>(spatial::Preset::sevenOneFour) + 1, juce::sendNotificationSync);
        check(processor.getOutputConfiguration().layout.preset == spatial::Preset::sevenOneFour, "Preset menu not connected");
        check(bounds("START") == start && bounds("STOP") == stop && bounds("ON") == on, "Preset selection moved existing controls");
        check(findControl(*editor, "Ltf") != nullptr, "Height channel identity missing from routing rows");
        presets->setSelectedId(static_cast<int>(spatial::Preset::custom) + 1, juce::sendNotificationSync);
        auto* navigation = dynamic_cast<juce::Button*>(findControl(*editor, "WIND"));
        check(navigation != nullptr, "Page button missing");
        navigation->onClick();
        check(findControl(*editor, "MAIN") != nullptr, "WIND page unavailable");
        dynamic_cast<juce::Button*>(findControl(*editor, "MAIN"))->onClick();
    }
    std::cout << "PASS: GUI 0.6x/1x/2x, unchanged controls, preset position/menu/clicks and both pages\n";
}

inline void standaloneOutputChecks()
{
    class OutputDevice final : public juce::AudioIODevice
    {
    public:
        explicit OutputDevice(int count) : AudioIODevice("Output test", "Test"), active(count) {}
        juce::StringArray getOutputChannelNames() override
        {
            juce::StringArray names;
            for (int i = 0; i < active; ++i) names.add("Output " + juce::String(i + 1));
            return names;
        }
        juce::StringArray getInputChannelNames() override { return {}; }
        juce::Array<double> getAvailableSampleRates() override { return { 48000.0 }; }
        juce::Array<int> getAvailableBufferSizes() override { return { 128 }; }
        int getDefaultBufferSize() override { return 128; }
        juce::String open(const juce::BigInteger&, const juce::BigInteger&, double, int) override { return {}; }
        void close() override {}
        bool isOpen() override { return true; }
        void start(juce::AudioIODeviceCallback*) override {}
        void stop() override {}
        bool isPlaying() override { return true; }
        juce::String getLastError() override { return {}; }
        int getCurrentBufferSizeSamples() override { return 128; }
        double getCurrentSampleRate() override { return 48000.0; }
        int getCurrentBitDepth() override { return 32; }
        juce::BigInteger getActiveOutputChannels() const override
        {
            juce::BigInteger mask;
            mask.setRange(0, active, true);
            return mask;
        }
        juce::BigInteger getActiveInputChannels() const override { return {}; }
        int getOutputLatencyInSamples() override { return 0; }
        int getInputLatencyInSamples() override { return 0; }
    private:
        const int active;
    };
    const juce::ScopedValueSetter<juce::AudioProcessor::WrapperType> wrapperGuard(
        juce::PluginHostType::jucePlugInClientCurrentWrapperType,
        juce::PluginHostType::getPluginLoadedAs());
    auto instance = juce::createPluginFilterOfType(juce::AudioProcessor::wrapperType_Standalone);
    auto* processor = dynamic_cast<CineWindAudioProcessor*>(instance.get());
    check(processor != nullptr, "Standalone factory returned another processor");
    const auto* bus = processor->getBus(false, 0);
    check(bus != nullptr && bus->getDefaultLayout().size() == spatial::maximumOutputs,
          "Standalone settings still limit selectable outputs to stereo");
    check(processor->getMainBusNumOutputChannels() == 2, "Standalone startup no longer preserves the stereo default");
    juce::AudioProcessorPlayer player;
    player.setProcessor(processor);
    for (int active : { 2, 6, 24, 2 })
    {
        OutputDevice device(active);
        player.audioDeviceAboutToStart(&device);
        check(processor->getMainBusNumOutputChannels() == active,
              "AudioProcessorPlayer failed to negotiate the device's active output channels");
        check(bus->getDefaultLayout().size() == 24, "Device change reduced the selector's output limit");
        const auto config = processor->getOutputConfiguration();
        check(config.availableOutputs == active, "Routing does not track active device channels");
        for (int s = 0; s < config.layout.size(); ++s)
            check(config.layout.speakers[static_cast<size_t>(s)].output <= active,
                  "Standalone exposes an inactive output");
        juce::AudioBuffer<float> audio(active, 128);
        player.audioDeviceIOCallbackWithContext(nullptr, 0, audio.getArrayOfWritePointers(), active, 128, {});
        for (int channel = 0; channel < active; ++channel)
            check(audio.getMagnitude(channel, 0, 128) > 0.0f, "Enabled standalone output is silent");
        player.audioDeviceStopped();
    }
    player.setProcessor(nullptr);
    for (auto type : { juce::AudioProcessor::wrapperType_AudioUnit, juce::AudioProcessor::wrapperType_VST3 })
    {
        auto plugin = juce::createPluginFilterOfType(type);
        check(plugin->getBus(false, 0)->getDefaultLayout() == juce::AudioChannelSet::stereo(),
              "Standalone output fix altered a plugin's default bus");
    }
    std::cout << "PASS: standalone selector limit 24; real AudioProcessorPlayer negotiation and rendering at 2/6/24/2 outputs; AU/VST3 defaults unchanged\n";
}

#if JUCE_MAC
inline void checkFreshAudioUnit()
{
    const auto file = juce::File::getCurrentWorkingDirectory().getChildFile("Builds/MacOSX/build/Debug/CineWind.component");
    const auto path = file.getFullPathName().toStdString();
    const auto url = CFURLCreateFromFileSystemRepresentation(nullptr, reinterpret_cast<const UInt8*>(path.data()), path.size(), true);
    check(url != nullptr, "Cannot create AU bundle URL");
    const auto bundle = CFBundleCreate(nullptr, url);
    CFRelease(url);
    check(bundle != nullptr, "Cannot open freshly built AU bundle");
    struct BundleGuard { CFBundleRef bundle; ~BundleGuard() { CFRelease(bundle); } } bundleGuard { bundle };
    const auto factory = reinterpret_cast<AudioComponentFactoryFunction>(CFBundleGetFunctionPointerForName(bundle, CFSTR("CineWindAUFactory")));
    check(factory != nullptr, "Fresh AU factory missing");
    AudioComponentDescription description { kAudioUnitType_MusicDevice, 'CiWi', 'GLG1', 0, 0 };
    const auto component = AudioComponentRegister(&description, CFSTR("CineWind spatial test"), 0x10000, factory);
    check(component != nullptr, "Cannot register the exact AU binary in-process");
    AudioUnit unit = nullptr;
    check(AudioComponentInstanceNew(component, &unit) == noErr, "Fresh AU instantiation failed");
    struct UnitGuard { AudioUnit unit; ~UnitGuard() { AudioUnitUninitialize(unit); AudioComponentInstanceDispose(unit); } } unitGuard { unit };
    UInt32 bytes = 0;
    Boolean writable = false;
    check(AudioUnitGetPropertyInfo(unit, kAudioUnitProperty_ParameterList, kAudioUnitScope_Global, 0, &bytes, &writable) == noErr,
          "AU parameter enumeration failed");
    std::vector<AudioUnitParameterID> ids(bytes / sizeof(AudioUnitParameterID));
    check(AudioUnitGetProperty(unit, kAudioUnitProperty_ParameterList, kAudioUnitScope_Global, 0, ids.data(), &bytes) == noErr,
          "AU parameter list failed");
    check(ids.size() == 66, "AU binary does not contain all 66 current parameters");
    AudioUnitParameterID presetId = 0;
    bool foundPreset = false;
    for (auto id : ids)
    {
        AudioUnitParameterInfo info {};
        bytes = sizeof(info);
        check(AudioUnitGetProperty(unit, kAudioUnitProperty_ParameterInfo, kAudioUnitScope_Global, id, &info, &bytes) == noErr,
              "AU parameter info failed");
        char text[256] {};
        if (info.cfNameString != nullptr) CFStringGetCString(info.cfNameString, text, sizeof(text), kCFStringEncodingUTF8);
        else juce::CharPointer_UTF8(text).writeAll(juce::CharPointer_UTF8(info.name));
        if (juce::String(text) == "Output Preset") { presetId = id; foundPreset = true; }
        if ((info.flags & kAudioUnitParameterFlag_CFNameRelease) != 0 && info.cfNameString != nullptr) CFRelease(info.cfNameString);
    }
    check(foundPreset, "Output Preset not exposed by AU wrapper");
    AudioStreamBasicDescription format {};
    format.mSampleRate = 48000.0;
    format.mFormatID = kAudioFormatLinearPCM;
    format.mFormatFlags = kAudioFormatFlagsNativeFloatPacked | kAudioFormatFlagIsNonInterleaved;
    format.mBytesPerPacket = format.mBytesPerFrame = sizeof(float);
    format.mFramesPerPacket = 1;
    format.mChannelsPerFrame = 16;
    format.mBitsPerChannel = 32;
    check(AudioUnitSetProperty(unit, kAudioUnitProperty_StreamFormat, kAudioUnitScope_Output, 0, &format, sizeof(format)) == noErr,
          "AU 16-channel output rejected");
    AudioChannelLayout layout {};
    layout.mChannelLayoutTag = kAudioChannelLayoutTag_Atmos_9_1_6;
    check(AudioUnitSetProperty(unit, kAudioUnitProperty_AudioChannelLayout, kAudioUnitScope_Output, 0, &layout, sizeof(layout)) == noErr,
          "AU Atmos channel identities rejected");
    check(AudioUnitSetParameter(unit, presetId, kAudioUnitScope_Global, 0, static_cast<float>(spatial::Preset::nineOneSix), 0) == noErr,
          "AU preset automation rejected");
    check(AudioUnitInitialize(unit) == noErr, "Fresh AU initialization failed");
    struct Buffers { UInt32 count = 16; AudioBuffer buffers[16] {}; } buffers;
    std::array<std::array<float, 128>, 16> audio {};
    for (int o = 0; o < 16; ++o) buffers.buffers[o] = { 1, sizeof(float) * 128, audio[static_cast<size_t>(o)].data() };
    for (int block = 0; block < 16; ++block)
    {
        AudioTimeStamp time {};
        time.mFlags = kAudioTimeStampSampleTimeValid;
        time.mSampleTime = block * 128;
        AudioUnitRenderActionFlags flags = 0;
        check(AudioUnitRender(unit, &flags, &time, 0, 128, reinterpret_cast<AudioBufferList*>(&buffers)) == noErr,
              "Fresh AU render failed");
    }
    for (const auto& channel : audio)
    {
        bool audible = false;
        for (float value : channel) { check(std::isfinite(value), "AU rendered invalid samples"); audible |= value != 0.0f; }
        check(audible, "AU 9.1.6 output is silent");
    }
    std::cout << "PASS: exact fresh AU binary, 66 parameters, preset automation, Atmos 9.1.6 bus, 16 non-silent finite outputs\n";
}
#endif
} // namespace cinewind::tests
