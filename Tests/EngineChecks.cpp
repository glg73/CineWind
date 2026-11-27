/*
    Created by Gianluigi Antonelli.

    Free software for creative, educational and research purposes,
    developed for audio, cinema and multimedia applications.

    Distributed under the GNU Affero General Public License.

    Copyright (C) 2026 Gianluigi Antonelli.
*/

#include <JuceHeader.h>
#ifndef CINEWIND_PROCESSOR_HEADER
#define CINEWIND_PROCESSOR_HEADER "../Source/PluginProcessor.h"
#endif
#include CINEWIND_PROCESSOR_HEADER
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter();
#include <juce_audio_plugin_client/detail/juce_CreatePluginFilter.h>
#include "../Source/PulseUILayout.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <vector>
#include <cstdlib>
#include <new>
#if JUCE_MAC
#include <AudioUnit/AudioUnit.h>
#endif

namespace cinewind::testRealtime
{
thread_local bool auditing = false;
thread_local size_t allocations = 0;
}

void* operator new(std::size_t size)
{
    if (cinewind::testRealtime::auditing) ++cinewind::testRealtime::allocations;
    if (auto* memory = std::malloc(size == 0 ? 1 : size)) return memory;
    throw std::bad_alloc();
}
void* operator new[](std::size_t size) { return ::operator new(size); }
void operator delete(void* memory) noexcept { std::free(memory); }
void operator delete[](void* memory) noexcept { std::free(memory); }

#include "SpatialChecks.h"

namespace
{
void require(bool condition, const char* message)
{
    if (!condition) throw std::runtime_error(message);
}

void set(CineWindAudioProcessor& processor, const char* id, float value)
{
    auto* parameter = processor.apvts.getParameter(id);
    require(parameter != nullptr, "Missing parameter");
    parameter->setValueNotifyingHost(parameter->convertTo0to1(value));
}

void render(const std::string& mode, const std::string& path)
{
    const bool compare = mode == "compare";
    std::ifstream reference;
    std::ofstream recording;
    if (compare) reference.open(path, std::ios::binary);
    else recording.open(path, std::ios::binary | std::ios::trunc);
    require(compare ? reference.good() : recording.good(), "Cannot open sample reference");

    double worstError = 0.0;
    uint64_t samplesChecked = 0;
    for (const double rate : { 44100.0, 48000.0, 96000.0 })
    {
        for (const int blockSize : { 32, 128, 512 })
        {
            CineWindAudioProcessor processor;
            cinewind::tests::setBus(processor, juce::AudioChannelSet::discreteChannels(24));
            processor.prepareToPlay(rate, blockSize);
            juce::AudioBuffer<float> buffer(24, blockSize);
            juce::MidiBuffer midi;
            std::vector<double> timings;
            timings.reserve(128);
            std::vector<float> expected(static_cast<size_t>(blockSize));
            for (int block = 0; block < 128; ++block)
            {
                if (block == 16) { set(processor, "speed", 0.2f); set(processor, "turbulence", 0.85f); }
                if (block == 32) set(processor, "nearEnabled", 0.0f);
                if (block == 48) { set(processor, "nearEnabled", 1.0f); set(processor, "farMix", 0.8f); }
                if (block == 64) set(processor, "volume", 3.0f);
                if (block == 80) { set(processor, "volume", -6.0f); set(processor, "audioEnabled", 0.0f); }
                if (block == 96) set(processor, "audioEnabled", 1.0f);
                if (block == 112) { set(processor, "randomSpeedAmp", 0.2f); set(processor, "randomTurbulenceFreq", 0.1f); }
                const auto before = std::chrono::steady_clock::now();
                processor.processBlock(buffer, midi);
                const auto after = std::chrono::steady_clock::now();
                timings.push_back(std::chrono::duration<double, std::micro>(after - before).count());
                for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
                {
                    const auto* actual = buffer.getReadPointer(ch);
                    if (compare)
                    {
                        reference.read(reinterpret_cast<char*>(expected.data()), blockSize * sizeof(float));
                        require(reference.good(), "Truncated reference");
                    }
                    else recording.write(reinterpret_cast<const char*>(actual), blockSize * sizeof(float));
                    for (int i = 0; i < blockSize; ++i)
                    {
                        require(std::isfinite(actual[i]), "Non-finite audio sample");
                        if (compare) worstError = std::max(worstError, std::abs(double(actual[i]) - expected[static_cast<size_t>(i)]));
                        ++samplesChecked;
                    }
                }
            }
            std::sort(timings.begin(), timings.end());
            const double deadline = blockSize / rate * 1.0e6;
            std::cout << "rate=" << rate << " block=" << blockSize
                      << " median_us=" << timings[64] << " p95_us=" << timings[121]
                      << " deadline_us=" << deadline << '\n';
        }
    }
    std::cout << "samples=" << samplesChecked << " max_abs_error=" << worstError << '\n';
    if (compare) require(reference.peek() == std::char_traits<char>::eof(), "Reference has unexpected extra samples");
    require(!compare || worstError <= 0.000001, "Audio changed beyond floating-point tolerance");
}

void regressions()
{
    juce::MidiBuffer midi;
    juce::AudioBuffer<float> buffer(24, 128);
    CineWindAudioProcessor processor;
    cinewind::tests::setBus(processor, juce::AudioChannelSet::discreteChannels(24));
    set(processor, "nearEnabled", 0.0f);
    set(processor, "midEnabled", 0.0f);
    set(processor, "farEnabled", 0.0f);
    processor.prepareToPlay(48000.0, 128);
    processor.processBlock(buffer, midi);
    require(buffer.getMagnitude(0, 128) == 0.0f, "Disabled layers audible at prepareToPlay");
    set(processor, "nearEnabled", 1.0f);
    for (int i = 0; i < 20; ++i) processor.processBlock(buffer, midi);
    require(buffer.getMagnitude(0, 128) > 0.0f, "Layer did not resume");
    set(processor, "audioEnabled", 0.0f);
    for (int i = 0; i < 8; ++i) processor.processBlock(buffer, midi);
    require(buffer.getMagnitude(0, 128) == 0.0f, "STOP did not reach silence");
    set(processor, "audioEnabled", 1.0f);
    for (int i = 0; i < 8; ++i) processor.processBlock(buffer, midi);
    require(buffer.getMagnitude(0, 128) > 0.0f, "START did not resume");

    auto stereoLayout = processor.getBusesLayout();
    stereoLayout.getMainOutputChannelSet() = juce::AudioChannelSet::stereo();
    require(processor.isBusesLayoutSupported(stereoLayout), "Stereo output layout rejected");
    juce::AudioBuffer<float> stereoBuffer(2, 128);
    processor.processBlock(stereoBuffer, midi);
    require(stereoBuffer.getMagnitude(0, 0, 128) > 0.0f, "Stereo output channel 1 is silent");
    require(stereoBuffer.getMagnitude(1, 0, 128) > 0.0f, "Stereo output channel 2 is silent");

    set(processor, "satelliteOutput01", 0.0f);
    processor.processBlock(buffer, midi);
    require(buffer.getMagnitude(0, 0, 128) > 0.0f, "Disconnect cut the channel without a fade");
    for (int i = 0; i < 4; ++i) processor.processBlock(buffer, midi);
    require(buffer.getMagnitude(0, 0, 128) == 0.0f, "Disconnected channel not silent");

    set(processor, "satelliteCount", 5.0f);
    set(processor, "subwooferCount", 1.0f);
    set(processor, "subwooferOutput01", 24.0f);
    set(processor, "midMix", 0.23f);
    juce::MemoryBlock state;
    processor.getStateInformation(state);
    CineWindAudioProcessor restored;
    cinewind::tests::setBus(restored, juce::AudioChannelSet::discreteChannels(24));
    restored.setStateInformation(state.getData(), static_cast<int>(state.getSize()));
    require(std::abs(restored.apvts.getRawParameterValue("midMix")->load() - 0.23f) < 1.0e-6f,
            "Latest parameters not saved/restored");
    require(restored.apvts.getRawParameterValue("subwooferOutput01")->load() == 24.0f,
            "Routing not saved/restored");
    restored.prepareToPlay(96000.0, 128);
    for (int i = 0; i < 32; ++i) restored.processBlock(buffer, midi);
    require(buffer.getMagnitude(23, 0, 128) > 0.0f, "Subwoofer routing did not produce full-range output");
    restored.releaseResources();
    restored.prepareToPlay(44100.0, 128);
    restored.processBlock(buffer, midi);
    for (int ch = 0; ch < 24; ++ch)
        for (int i = 0; i < 128; ++i)
            require(std::isfinite(buffer.getSample(ch, i)), "Invalid sample after reprepare");
    juce::AudioBuffer<float> empty(24, 0);
    restored.processBlock(empty, midi);
    std::cout << "PASS: prepare/off, START/STOP, stereo output, routing fade, state restore, sub output, reprepare, empty block\n";
}

void describeComponents(juce::Component& component, std::ostream& output, int depth = 0)
{
    const auto bounds = component.getBounds();
    output << std::string(static_cast<size_t>(depth), ' ') << bounds.toString()
           << " visible=" << component.isVisible();
    if (auto* button = dynamic_cast<juce::Button*>(&component)) output << " button=" << button->getButtonText();
    if (auto* label = dynamic_cast<juce::Label*>(&component)) output << " label=" << label->getText();
    if (auto* combo = dynamic_cast<juce::ComboBox*>(&component)) output << " combo=" << combo->getText();
    output << '\n';
    for (auto* child : component.getChildren()) describeComponents(*child, output, depth + 1);
}

void checkGui(const std::string& destination)
{
    const juce::File directory = juce::File::getCurrentWorkingDirectory().getChildFile(destination);
    require(directory.createDirectory().wasOk(), "Cannot create GUI check directory");
    CineWindAudioProcessor processor;
    for (const auto* id : { "nearEnabled", "midEnabled", "farEnabled" }) set(processor, id, 0.0f);
    processor.prepareToPlay(48000.0, 128);
    std::unique_ptr<juce::AudioProcessorEditor> editor(processor.createEditor());
    std::ofstream layout(directory.getChildFile("layout.txt").getFullPathName().toStdString());
    require(layout.good(), "Cannot write GUI layout");
    // Public component snapshots check both pages without needing screen permissions.
    for (const auto dimensions : { juce::Point<int>(810, 675), { 1012, 844 }, { 1215, 1012 } })
    {
        editor->setSize(dimensions.x, dimensions.y);
        for (int page = 0; page < 2; ++page)
        {
            const auto label = juce::String(dimensions.x) + "x" + juce::String(dimensions.y)
                             + "-page" + juce::String(page + 1);
            layout << label << '\n';
            describeComponents(*editor, layout);
            const auto snapshot = editor->createComponentSnapshot(editor->getLocalBounds());
            juce::FileOutputStream stream(directory.getChildFile(label + ".png"));
            require(stream.openedOk(), "Cannot write GUI snapshot");
            juce::PNGImageFormat format;
            require(format.writeImageToStream(snapshot, stream), "Cannot encode GUI snapshot");
            juce::Button* navigation = nullptr;
            for (auto* child : editor->getChildren())
                if (auto* button = dynamic_cast<juce::Button*>(child))
                    if (button->getButtonText() == (page == 0 ? "WIND" : "MAIN")) navigation = button;
            require(navigation != nullptr && navigation->onClick != nullptr, "Page navigation missing");
            navigation->onClick();
        }
    }
    auto* timer = dynamic_cast<juce::Timer*>(editor.get());
    require(timer != nullptr, "GUI animation timer missing");
    juce::AudioBuffer<float> buffer(24, 128);
    juce::MidiBuffer midi;
    for (const auto* id : { "nearEnabled", "midEnabled", "farEnabled" }) set(processor, id, 1.0f);
    for (int frame = 0; frame < 200; ++frame)
    {
        processor.processBlock(buffer, midi);
        timer->timerCallback();
    }
    const auto animated = editor->createComponentSnapshot(editor->getLocalBounds());
    int visibleWindPixels = 0;
    const juce::Colour background(0xffd8d2cb);
    for (int y = 60; y < 460; ++y)
        for (int x = 60; x < 1150; ++x)
            if (animated.getPixelAt(x, y) != background) ++visibleWindPixels;
    require(visibleWindPixels > 0, "Enabled wind layers not drawn");
    for (const auto* id : { "nearEnabled", "midEnabled", "farEnabled" }) set(processor, id, 0.0f);
    for (int frame = 0; frame < 5; ++frame) timer->timerCallback();
    const auto disabled = editor->createComponentSnapshot(editor->getLocalBounds());
    for (int y = 60; y < 460; ++y)
        for (int x = 60; x < 1150; ++x)
            require(disabled.getPixelAt(x, y) == background, "Disabled wind layer remained visible");
    std::cout << "PASS: snapshots and control bounds for both pages at three sizes; wind ON/OFF\n";
}
}

int main(int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI juce;
    try
    {
        require(argc >= 2, "Usage: EngineChecks record|compare <file>, gui <directory>, or regressions");
        const std::string mode = argv[1];
        if (mode == "regressions") regressions();
        else if (mode == "spatial") cinewind::tests::spatialChecks();
        else if (mode == "spatial-gui") cinewind::tests::spatialGuiChecks();
        else if (mode == "standalone-outputs") cinewind::tests::standaloneOutputChecks();
#if JUCE_MAC
        else if (mode == "au") cinewind::tests::checkFreshAudioUnit();
#endif
        else if (mode == "gui") { require(argc == 3, "Missing GUI check directory"); checkGui(argv[2]); }
        else
        {
            require(mode == "record" || mode == "compare", "Unknown check mode");
            require(argc == 3, "Missing reference path");
            render(mode, argv[2]);
        }
    }
    catch (const std::exception& error)
    {
        std::cerr << "FAIL: " << error.what() << '\n';
        return 1;
    }
}
