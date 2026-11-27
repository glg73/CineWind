/*
    Created by Gianluigi Antonelli.

    Free software for creative, educational and research purposes,
    developed for audio, cinema and multimedia applications.

    Distributed under the GNU Affero General Public License.

    Copyright (C) 2026 Gianluigi Antonelli.
*/

#include "PluginEditor.h"
#include "BinaryData.h"
#include "PluginProcessor.h"
#include <array>
#include <cmath>
#include <vector>

using namespace CineWindStyle;

namespace
{
struct TrailCurves
{
    std::array<std::array<float, 49>, 49> alpha {};
    std::array<std::array<float, 49>, 49> width {};

    TrailCurves()
    {
        for (int count = 2; count <= 48; ++count)
            for (int point = 1; point < count; ++point)
            {
                const float t = static_cast<float>(point) / static_cast<float>(count - 1);
                alpha[static_cast<size_t>(count)][static_cast<size_t>(point)] = std::pow(t, 1.6f);
                width[static_cast<size_t>(count)][static_cast<size_t>(point)] = std::pow(t, 0.6f);
            }
    }
};

const TrailCurves& getTrailCurves()
{
    static const TrailCurves curves;
    return curves;
}

constexpr auto donationLabel = "click here and buy me a cappuccino! :)";
constexpr auto websiteLabel = "gianluigiantonelli.eu";

const juce::Typeface::Ptr& getManropeTypeface()
{
    static const juce::Typeface::Ptr typeface = juce::Typeface::createSystemTypefaceFor(
        BinaryData::ManropeVariable_ttf,
        static_cast<size_t>(BinaryData::ManropeVariable_ttfSize));
    return typeface;
}

juce::Font makeManropeFont(float height)
{
    if (const auto typeface = getManropeTypeface())
        return juce::Font(juce::FontOptions(typeface).withHeight(height));

    return juce::Font(juce::FontOptions("Default", height, juce::Font::plain));
}

juce::Font makeManropeBoldFont(float height)
{
    auto font = makeManropeFont(height);
    // The variable Manrope resource registers its named Bold instance with JUCE.
    font.setTypefaceStyle("Bold");
    return font;
}

bool loadBooleanValue(const std::atomic<float>* value, bool fallback) noexcept
{
    return value != nullptr ? value->load(std::memory_order_relaxed) >= 0.5f : fallback;
}

void setBooleanParameter(juce::AudioProcessorValueTreeState& state,
                         const juce::String& id, bool value)
{
    if (auto* parameter = state.getParameter(id))
        parameter->setValueNotifyingHost(value ? 1.0f : 0.0f);
}

class SquareComboLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    juce::Font getComboBoxFont(juce::ComboBox& combo) override
    {
        return makeManropeFont(combo.getHeight() * 0.7f);
    }

    void drawComboBox(juce::Graphics& g, int width, int height, bool,
                      int buttonX, int buttonY, int buttonW, int buttonH,
                      juce::ComboBox& combo) override
    {
        const juce::Rectangle<float> bounds(0.0f, 0.0f, static_cast<float>(width), static_cast<float>(height));
        g.setColour(combo.findColour(juce::ComboBox::backgroundColourId));
        g.fillRect(bounds);
        g.setColour(combo.findColour(juce::ComboBox::outlineColourId));
        g.drawRect(bounds, 1.0f);

        const float centreX = static_cast<float>(buttonX) + static_cast<float>(buttonW) * 0.5f;
        const float centreY = static_cast<float>(buttonY) + static_cast<float>(buttonH) * 0.5f;
        juce::Path arrow;
        arrow.startNewSubPath(centreX - 3.5f, centreY - 1.5f);
        arrow.lineTo(centreX + 3.5f, centreY - 1.5f);
        arrow.lineTo(centreX, centreY + 2.5f);
        arrow.closeSubPath();
        g.setColour(combo.findColour(juce::ComboBox::arrowColourId));
        g.fillPath(arrow);
    }
};

class SquareTextButtonLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    juce::Font getTextButtonFont(juce::TextButton&, int buttonHeight) override
    {
        // Keep every button label at the shared Pulse size, enlarged by 1.5x.
        return makeManropeBoldFont(juce::jmax(9.0f, static_cast<float>(buttonHeight) * 0.78f));
    }

    void drawButtonBackground(juce::Graphics& g, juce::Button& button,
                              const juce::Colour& backgroundColour, bool, bool) override
    {
        const auto bounds = button.getLocalBounds().toFloat();
        g.setColour(backgroundColour);
        g.fillRect(bounds);
        if (!button.getToggleState())
        {
            g.setColour(button.findColour(juce::TextButton::textColourOffId).withAlpha(0.55f));
            g.drawRect(bounds, 1.0f);
        }
    }
};

void styleRoutingCombo(juce::ComboBox& combo, juce::LookAndFeel& lookAndFeel)
{
    combo.setLookAndFeel(&lookAndFeel);
    combo.setColour(juce::ComboBox::backgroundColourId, COLOR1);
    combo.setColour(juce::ComboBox::textColourId, COLOR2);
    combo.setColour(juce::ComboBox::outlineColourId, COLOR2.withAlpha(0.55f));
    combo.setColour(juce::ComboBox::arrowColourId, COLOR2);
}
}

class CineWindRoutingMatrix final : public juce::Component
{
    class Row final : public juce::Component
    {
    public:
        Row(CineWindAudioProcessor& processor, bool satellite, int index,
            juce::LookAndFeel& lookAndFeel)
            : processorRef(processor), isSatellite(satellite), slot(index)
        {
            name.setText((satellite ? "SAT " : "SUB ") + juce::String(index + 1).paddedLeft('0', 2),
                         juce::dontSendNotification);
            name.setColour(juce::Label::textColourId, COLOR2);
            name.setFont(makeManropeFont(12.0f));
            name.setJustificationType(juce::Justification::bottomLeft);
            name.setBorderSize({});
            addAndMakeVisible(name);

            styleRoutingCombo(output, lookAndFeel);
            output.setTextWhenNothingSelected("Not assigned");
            output.addItem("Not assigned", 1);
            for (int channel = 1; channel <= 24; ++channel)
                output.addItem("Output " + juce::String(channel), channel + 1);
            output.onChange = [this]
            {
                const int assignedOutput = juce::jmax(0, output.getSelectedId() - 1);
                processorRef.assignOutput(isSatellite, slot, assignedOutput);
            };
            addAndMakeVisible(output);

        }

        void refresh(const cinewind::spatial::Speaker& speaker, int available, bool custom)
        {
            name.setText(custom ? (isSatellite ? "SAT " : "SUB ") + juce::String(slot + 1).paddedLeft('0', 2)
                                : juce::String(speaker.id), juce::dontSendNotification);
            for (int channel = 1; channel <= 24; ++channel)
                output.setItemEnabled(channel + 1, channel <= available);
            output.setTooltip(custom ? "Choose an available host output"
                : juce::String(speaker.id) + ": azimuth " + juce::String(speaker.azimuth, 0)
                    + ", elevation " + juce::String(speaker.elevation, 0));
            const int assignedOutput = speaker.output;
            const int selectedId = juce::jlimit(1, 25, assignedOutput + 1);
            if (output.getSelectedId() != selectedId)
                output.setSelectedId(selectedId, juce::dontSendNotification);
        }

        void setNameFontHeight(float height)
        {
            name.setFont(makeManropeFont(height));
        }

        void setScale(float scale)
        {
            nameWidth = juce::roundToInt(72.0f * scale);
            outputX = juce::roundToInt(130.0f * scale);
            outputWidth = juce::roundToInt(180.0f * scale);
            resized();
        }

        void resized() override
        {
            const int rowHeight = getHeight();
            // The row text is larger than the combo text; lift it by half the
            // font-height difference so both visible baselines align.
            const int labelLift = juce::jmax(0, juce::roundToInt(
                (name.getFont().getHeight() - static_cast<float>(rowHeight) * 0.7f) * 0.5f));
            name.setBounds(0, -labelLift, nameWidth, rowHeight);
            output.setBounds(outputX, 0, outputWidth, rowHeight);
        }

    private:
        CineWindAudioProcessor& processorRef;
        const bool isSatellite;
        const int slot;
        juce::Label name;
        juce::ComboBox output;
        int nameWidth = 72, outputX = 130, outputWidth = 180;
    };

    class Rows final : public juce::Component
    {
    public:
        Rows(CineWindAudioProcessor& processor, juce::LookAndFeel& lookAndFeel)
        {
            for (int i = 0; i < 24; ++i)
            {
                satellites.push_back(std::make_unique<Row>(processor, true, i, lookAndFeel));
                subs.push_back(std::make_unique<Row>(processor, false, i, lookAndFeel));
                addAndMakeVisible(*satellites.back());
                addAndMakeVisible(*subs.back());
                satellites.back()->setVisible(false);
                subs.back()->setVisible(false);
            }
        }

        void update(int satelliteCount, int subwooferCount)
        {
            const int newSatellites = juce::jlimit(1, 24, satelliteCount);
            const int newSubs = juce::jlimit(0, 24 - newSatellites, subwooferCount);
            if (newSatellites != activeSatellites || newSubs != activeSubs)
            {
                activeSatellites = newSatellites;
                activeSubs = newSubs;
                resized();
            }
        }

        void refreshOutputs(const cinewind::spatial::Configuration& config)
        {
            const bool custom = config.layout.preset == cinewind::spatial::Preset::custom;
            for (int i = 0; i < config.layout.satellites; ++i)
                satellites[static_cast<size_t>(i)]->refresh(config.layout.speakers[static_cast<size_t>(i)], config.availableOutputs, custom);
            for (int i = 0; i < config.layout.subwoofers; ++i)
                subs[static_cast<size_t>(i)]->refresh(config.layout.speakers[static_cast<size_t>(config.layout.satellites + i)], config.availableOutputs, custom);
        }

        void setNameFontHeight(float height)
        {
            for (auto& row : satellites) row->setNameFontHeight(height);
            for (auto& row : subs) row->setNameFontHeight(height);
        }

        void configureRowMetrics(int height, int gap, float scale)
        {
            rowHeight = height;
            rowGap = gap;
            rowWidth = juce::roundToInt(665.0f * scale);
            for (auto& row : satellites) row->setScale(scale);
            for (auto& row : subs) row->setScale(scale);
            resized();
        }

        void resized() override
        {
            int y = 0;
            for (int i = 0; i < 24; ++i)
            {
                const bool active = i < activeSatellites;
                satellites[static_cast<size_t>(i)]->setVisible(active);
                if (active)
                {
                    satellites[static_cast<size_t>(i)]->setBounds(0, y, rowWidth, rowHeight);
                    y += rowHeight + rowGap;
                }
            }

            y += activeSubs > 0 ? 8 : 0;
            for (int i = 0; i < 24; ++i)
            {
                const bool active = i < activeSubs;
                subs[static_cast<size_t>(i)]->setVisible(active);
                if (active)
                {
                    subs[static_cast<size_t>(i)]->setBounds(0, y, rowWidth, rowHeight);
                    y += rowHeight + rowGap;
                }
            }
            setSize(rowWidth, y);
        }

    private:
        std::vector<std::unique_ptr<Row>> satellites, subs;
        int activeSatellites = 24, activeSubs = 0;
        int rowHeight = 20, rowGap = 2, rowWidth = 665;
    };

public:
    explicit CineWindRoutingMatrix(CineWindAudioProcessor& processor)
        : processorRef(processor), stateRef(processor.apvts), rows(processor, squareComboLookAndFeel)
    {
        auto& state = stateRef;
        audioEnabledValue = state.getRawParameterValue("audioEnabled");
        layerEnabledValues = { state.getRawParameterValue("nearEnabled"),
                               state.getRawParameterValue("midEnabled"),
                               state.getRawParameterValue("farEnabled") };
        for (int count = 1; count <= 24; ++count)
            satellites.addItem(juce::String(count), count);
        for (int count = 0; count <= 24; ++count)
            subs.addItem(juce::String(count), count + 1);
        styleRoutingCombo(satellites, squareComboLookAndFeel);
        styleRoutingCombo(subs, squareComboLookAndFeel);
        satellitesLabel.setText("SATELLITES", juce::dontSendNotification);
        subsLabel.setText("SUBWOOFERS", juce::dontSendNotification);
        for (auto* label : { &satellitesLabel, &subsLabel })
        {
            label->setColour(juce::Label::textColourId, COLOR2);
            label->setFont(makeManropeFont(12.0f));
            label->setBorderSize({});
            addAndMakeVisible(*label);
        }
        addAndMakeVisible(satellites);
        addAndMakeVisible(subs);
        styleRoutingCombo(presets, squareComboLookAndFeel);
        for (int i = 0; i < cinewind::spatial::presetCount; ++i)
            presets.addItem(cinewind::spatial::presetNames[static_cast<size_t>(i)], i + 1);
        presetLabel.setText("Output Preset", juce::dontSendNotification);
        presetLabel.setColour(juce::Label::textColourId, COLOR2);
        presetLabel.setBorderSize({});
        addAndMakeVisible(presetLabel);
        addAndMakeVisible(presets);
        presets.onChange = [this]
        {
            processorRef.selectOutputPreset(static_cast<cinewind::spatial::Preset>(presets.getSelectedId() - 1));
            refresh();
        };
        satellites.onChange = [this] { updateCounts(true); };
        subs.onChange = [this] { updateCounts(false); };

        for (auto* button : { &startButton, &stopButton })
        {
            button->setClickingTogglesState(true);
            button->setRadioGroupId(73);
            button->setLookAndFeel(&squareTextButtonLookAndFeel);
            button->setColour(juce::TextButton::buttonColourId, COLOR1);
            button->setColour(juce::TextButton::buttonOnColourId, COLOR2);
            button->setColour(juce::TextButton::textColourOffId, COLOR2);
            button->setColour(juce::TextButton::textColourOnId, COLOR1);
            addAndMakeVisible(*button);
        }
        startButton.onClick = [this] { setBooleanParameter(stateRef, "audioEnabled", true); refresh(); };
        stopButton.onClick = [this] { setBooleanParameter(stateRef, "audioEnabled", false); refresh(); };

        const std::array<juce::String, 3> layerPrefixes { "near", "mid", "far" };
        const std::array<juce::String, 3> layerNames { "N", "M", "F" };
        for (int layer = 0; layer < 3; ++layer)
        {
            const auto index = static_cast<std::size_t>(layer);
            auto configureLayerButton = [this](juce::TextButton& button,
                                               const juce::String& parameterID)
            {
                button.setClickingTogglesState(true);
                button.setLookAndFeel(&squareTextButtonLookAndFeel);
                button.setColour(juce::TextButton::buttonColourId, COLOR1);
                button.setColour(juce::TextButton::buttonOnColourId, COLOR2);
                button.setColour(juce::TextButton::textColourOffId, COLOR2);
                button.setColour(juce::TextButton::textColourOnId, COLOR1);
                button.onClick = [this, &button, parameterID]
                {
                    setBooleanParameter(stateRef, parameterID, button.getToggleState());
                    refresh();
                };
                addAndMakeVisible(button);
            };
            configureLayerButton(layerEnabledButtons[index], layerPrefixes[index] + "Enabled");
            layerEnabledButtons[index].setButtonText(layerNames[index] + " ON");
        }

        viewport.setViewedComponent(&rows, false);
        viewport.setScrollBarsShown(true, false);
        auto& verticalScrollBar = viewport.getVerticalScrollBar();
        verticalScrollBar.setColour(juce::ScrollBar::thumbColourId, COLOR2);
        verticalScrollBar.setColour(juce::ScrollBar::backgroundColourId, COLOR2);
        addAndMakeVisible(viewport);
        refresh();
    }

    ~CineWindRoutingMatrix() override { viewport.setViewedComponent(nullptr, false); }

    void refresh()
    {
        const auto config = processorRef.getOutputConfiguration();
        const int satCount = config.layout.satellites;
        const int subCount = config.layout.subwoofers;
        presets.setSelectedId(static_cast<int>(config.layout.preset) + 1, juce::dontSendNotification);
        presets.setTooltip(juce::String(config.availableOutputs) + " host outputs available; "
            + juce::String(config.layout.size()) + " logical channels. "
            + (config.automatic ? "Automatic host mapping." : "Manual output mapping."));
        if (satellites.getSelectedId() != satCount)
            satellites.setSelectedId(satCount, juce::dontSendNotification);
        if (subs.getSelectedId() != subCount + 1)
            subs.setSelectedId(subCount + 1, juce::dontSendNotification);
        rows.update(satCount, subCount);
        rows.refreshOutputs(config);
        const bool enabled = loadBooleanValue(audioEnabledValue, true);
        if (startButton.getToggleState() != enabled)
            startButton.setToggleState(enabled, juce::dontSendNotification);
        if (stopButton.getToggleState() != !enabled)
            stopButton.setToggleState(!enabled, juce::dontSendNotification);
        for (int layer = 0; layer < 3; ++layer)
        {
            const auto index = static_cast<std::size_t>(layer);
            const bool isEnabled = loadBooleanValue(layerEnabledValues[index], true);
            if (layerEnabledButtons[index].getToggleState() != isEnabled)
                layerEnabledButtons[index].setToggleState(isEnabled, juce::dontSendNotification);
            const auto expectedText = isEnabled ? juce::String("ON") : juce::String("OFF");
            if (layerEnabledButtons[index].getButtonText() != expectedText)
                layerEnabledButtons[index].setButtonText(expectedText);
        }
    }

    void configureLayout(int countStartX, int labelWidth, int selectorWidth, int rowHeight,
                         int buttonTop, int buttonWidth, int buttonGap, int listTop,
                         int countControlsTop, int layerButtonTop, int viewportWidth, float scale)
    {
        countStartXInLayout = countStartX;
        countLabelWidth = labelWidth;
        countSelectorWidth = selectorWidth;
        countRowHeight = rowHeight;
        buttonTopInLayout = buttonTop;
        buttonWidthInLayout = buttonWidth;
        buttonGapInLayout = buttonGap;
        listTopInLayout = listTop;
        countControlsTopInLayout = countControlsTop;
        layerButtonTopInLayout = layerButtonTop;
        viewportWidthInLayout = viewportWidth;
        uiScaleForMatrix = scale;
        // SAT/SUB row labels use the requested 18 px base size.
        rows.setNameFontHeight(18.0f * uiScaleForMatrix);
        rows.configureRowMetrics(countRowHeight, juce::roundToInt(2.0f * uiScaleForMatrix), uiScaleForMatrix);
        const juce::Font referenceFont(makeManropeFont(12.0f));
        const float subwooferTextWidth = juce::GlyphArrangement::getStringWidth(referenceFont, "SUBWOOFERS");
        const float labelFontHeight = subwooferTextWidth > 0.0f
            ? 1200.0f / subwooferTextWidth * uiScaleForMatrix
            : 12.0f * uiScaleForMatrix;
        for (auto* label : { &satellitesLabel, &subsLabel, &presetLabel })
        {
            label->setFont(makeManropeFont(labelFontHeight));
            label->setJustificationType(juce::Justification::bottomLeft);
        }
        resized();
    }

    void resized() override
    {
        const int secondCountY = countControlsTopInLayout + countRowHeight
                               + juce::roundToInt(2.0f * uiScaleForMatrix);
        const auto placeCountLabel = [this](juce::Label& label, int y)
        {
            const int labelHeight = juce::jlimit(1, countRowHeight,
                                                 juce::roundToInt(label.getFont().getHeight()));
            label.setBounds(countStartXInLayout, y + countRowHeight - labelHeight,
                            countLabelWidth, labelHeight);
        };
        placeCountLabel(satellitesLabel, countControlsTopInLayout);
        satellites.setBounds(countStartXInLayout + buttonWidthInLayout + buttonGapInLayout,
                              countControlsTopInLayout,
                              countSelectorWidth, countRowHeight);
        placeCountLabel(subsLabel, secondCountY);
        subs.setBounds(countStartXInLayout + buttonWidthInLayout + buttonGapInLayout, secondCountY,
                       countSelectorWidth, countRowHeight);
        const int presetY = secondCountY + countRowHeight + juce::roundToInt(8.0f * uiScaleForMatrix);
        placeCountLabel(presetLabel, presetY);
        presets.setBounds(countStartXInLayout + buttonWidthInLayout + buttonGapInLayout, presetY,
                          countSelectorWidth, countRowHeight);
        startButton.setBounds(countStartXInLayout, buttonTopInLayout, buttonWidthInLayout, countRowHeight);
        stopButton.setBounds(countStartXInLayout + buttonWidthInLayout + buttonGapInLayout,
                             buttonTopInLayout, buttonWidthInLayout, countRowHeight);
        for (int layer = 0; layer < 3; ++layer)
        {
            const int x = layer * (buttonWidthInLayout + buttonGapInLayout);
            layerEnabledButtons[static_cast<std::size_t>(layer)].setBounds(x, layerButtonTopInLayout,
                                                                            buttonWidthInLayout, countRowHeight);
        }
        viewport.setBounds(0, listTopInLayout + countRowHeight,
                           juce::jlimit(0, getWidth(), viewportWidthInLayout),
                           juce::jmax(0, getHeight() - listTopInLayout - countRowHeight));
    }

private:
    void updateCounts(bool satelliteChanged)
    {
        int satCount = juce::jlimit(1, 24, satellites.getSelectedId());
        int subCount = juce::jlimit(0, 24, subs.getSelectedId() - 1);
        if (satelliteChanged && satCount + subCount > 24)
        {
            subCount = 24 - satCount;
            subs.setSelectedId(subCount + 1, juce::dontSendNotification);
        }
        else if (!satelliteChanged && satCount + subCount > 24)
        {
            satCount = juce::jmax(1, 24 - subCount);
            satellites.setSelectedId(satCount, juce::dontSendNotification);
        }
        processorRef.setOutputCounts(satCount, subCount);
        refresh();
    }

    CineWindAudioProcessor& processorRef;
    juce::AudioProcessorValueTreeState& stateRef;
    SquareComboLookAndFeel squareComboLookAndFeel;
    SquareTextButtonLookAndFeel squareTextButtonLookAndFeel;
    juce::Label satellitesLabel, subsLabel, presetLabel;
    juce::ComboBox satellites, subs, presets;
    juce::TextButton startButton { "START" }, stopButton { "STOP" };
    std::array<juce::TextButton, 3> layerEnabledButtons;
    std::atomic<float>* audioEnabledValue = nullptr;
    std::array<std::atomic<float>*, 3> layerEnabledValues {};
    Rows rows;
    juce::Viewport viewport;
    float uiScaleForMatrix = 1.0f;
    int countStartXInLayout = 0, countLabelWidth = 102, countSelectorWidth = 62;
    int countRowHeight = 22, buttonTopInLayout = 100, buttonWidthInLayout = 100;
    int buttonGapInLayout = 30, listTopInLayout = 126, countControlsTopInLayout = 0;
    int layerButtonTopInLayout = 126, viewportWidthInLayout = 0;
};

CineWindAudioProcessorEditor::CineWindAudioProcessorEditor(CineWindAudioProcessor& p)
    : AudioProcessorEditor(&p),
      processorRef(p),
      customFont(makeManropeFont(15.0f))
{
    particles.reserve(2048);
    setResizable(true, true);
    if (auto* constrainer = getConstrainer())
    {
        constrainer->setFixedAspectRatio(static_cast<double>(pulseui::LayoutModel::baseWidth)
                                         / pulseui::LayoutModel::baseHeight);
        constrainer->setSizeLimits(juce::roundToInt(pulseui::LayoutModel::baseWidth * 0.6f),
                                   juce::roundToInt(pulseui::LayoutModel::baseHeight * 0.6f),
                                   pulseui::LayoutModel::baseWidth * 2,
                                   pulseui::LayoutModel::baseHeight * 2);
    }
    setSize(pulseui::LayoutModel::baseWidth, pulseui::LayoutModel::baseHeight);
    processorRef.addChangeListener(this);

    donationIconImage = juce::ImageCache::getFromMemory(BinaryData::buy_me_a_cappuccino_2_png,
                                                         BinaryData::buy_me_a_cappuccino_2_pngSize);
    smokeImage = juce::ImageCache::getFromMemory(BinaryData::buy_me_a_cappuccino_png,
                                                  BinaryData::buy_me_a_cappuccino_pngSize);
    // Keep the supplied high-resolution PNG as the authoritative artwork.
    // The full source image is retained and JUCE downsamples it only at draw time.
    logoImage = juce::ImageCache::getFromMemory(BinaryData::CineWind_logo_png,
                                                 BinaryData::CineWind_logo_pngSize);
    if (logoImage.isNull())
        logoImage = juce::ImageCache::getFromMemory(BinaryData::CineWind_Icon_png,
                                                     BinaryData::CineWind_Icon_pngSize);

    configureKnob(knob1); configureKnob(knob2); configureKnob(knob3);
    configureKnob(knob4); configureKnob(knob5); configureKnob(knob6); configureKnob(knob7);

    att1 = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(processorRef.apvts, "speed", knob1);
    att2 = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(processorRef.apvts, "randomSpeedFreq", knob2);
    att3 = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(processorRef.apvts, "randomSpeedAmp", knob3);
    att4 = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(processorRef.apvts, "turbulence", knob4);
    att5 = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(processorRef.apvts, "randomTurbulenceFreq", knob5);
    att6 = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(processorRef.apvts, "randomTurbulenceAmp", knob6);
    att7 = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(processorRef.apvts, "volume", knob7);

    auto addValueListener = [this](juce::Slider& s) { s.onValueChange = [this]() { repaint(); }; };
    addValueListener(knob1);
    addValueListener(knob2);
    addValueListener(knob3);
    addValueListener(knob4);
    addValueListener(knob5);
    addValueListener(knob6);
    addValueListener(knob7);

    addAndMakeVisible(knob1); addAndMakeVisible(knob2); addAndMakeVisible(knob3);
    addAndMakeVisible(knob4); addAndMakeVisible(knob5); addAndMakeVisible(knob6);
    addAndMakeVisible(knob7);

    const std::array<const char*, 3> mixParameterIds { "nearMix", "midMix", "farMix" };
    const std::array<const char*, 3> enabledParameterIds { "nearEnabled", "midEnabled", "farEnabled" };
    for (size_t i = 0; i < layerMixKnobs.size(); ++i)
    {
        configureKnob(layerMixKnobs[i]);
        layerMixAttachments[i] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
            processorRef.apvts, mixParameterIds[i], layerMixKnobs[i]);
        layerMixKnobs[i].onValueChange = [this] { repaint(); };
        addAndMakeVisible(layerMixKnobs[i]);
        layerMixParameterValues[i] = processorRef.apvts.getRawParameterValue(mixParameterIds[i]);
        layerEnabledParameterValues[i] = processorRef.apvts.getRawParameterValue(enabledParameterIds[i]);
    }

    routingMatrix = std::make_unique<CineWindRoutingMatrix>(processorRef);
    addAndMakeVisible(*routingMatrix);
    routingMatrix->toBack();

    pageShortcutButton.setColour(juce::TextButton::buttonColourId, COLOR1);
    buttonLookAndFeel = std::make_unique<SquareTextButtonLookAndFeel>();
    pageShortcutButton.setLookAndFeel(buttonLookAndFeel.get());
    pageShortcutButton.setColour(juce::TextButton::buttonOnColourId, COLOR1);
    pageShortcutButton.setColour(juce::TextButton::textColourOffId, COLOR2);
    pageShortcutButton.setColour(juce::TextButton::textColourOnId, COLOR1);
    pageShortcutButton.onClick = [this] { setPage(currentPage == 0 ? 1 : 0); };
    addAndMakeVisible(pageShortcutButton);

    donationHitTarget.onClick = []
    {
        juce::URL("https://www.paypal.com/ncp/payment/6MXKL776A3N6U").launchInDefaultBrowser();
    };
    addAndMakeVisible(donationHitTarget);
    websiteHitTarget.onClick = []
    {
        juce::URL("https://gianluigiantonelli.eu").launchInDefaultBrowser();
    };
    addAndMakeVisible(websiteHitTarget);

    // Visualisation noise setup (smooth flow field)
    visNoise.SetNoiseType(FastNoiseLite::NoiseType_Perlin);
    visNoise.SetFrequency(0.025f);
    visNoise.SetFractalType(FastNoiseLite::FractalType_FBm);
    visNoise.SetFractalOctaves(3);

    // Smoke modulation noise (for subtle alpha animation)
    visSmokeNoise.SetNoiseType(FastNoiseLite::NoiseType_Perlin);
    visSmokeNoise.SetFractalType(FastNoiseLite::FractalType_FBm);
    visSmokeNoise.SetFractalOctaves(2);
    visSmokeNoise.SetFrequency(0.35f);

    resetParticles();
    setPage(0);
    startTimerHz(25); // ~25 FPS
}

CineWindAudioProcessorEditor::~CineWindAudioProcessorEditor()
{
    processorRef.removeChangeListener(this);
    pageShortcutButton.setLookAndFeel(nullptr);
}

void CineWindAudioProcessorEditor::configureKnob(juce::Slider& knob)
{
    knob.setSliderStyle(juce::Slider::Rotary);
    knob.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
    knob.setRotaryParameters(juce::MathConstants<float>::pi * 1.25f,
                             juce::MathConstants<float>::pi * 2.75f,
                             false);
    knob.setColour(juce::Slider::rotarySliderFillColourId, juce::Colours::transparentBlack);
    knob.setColour(juce::Slider::rotarySliderOutlineColourId, juce::Colours::transparentBlack);
    knob.setColour(juce::Slider::thumbColourId, juce::Colours::transparentBlack);
}

void CineWindAudioProcessorEditor::changeListenerCallback(juce::ChangeBroadcaster*)
{
    if (routingMatrix != nullptr)
        routingMatrix->refresh();
    repaint();
}

void CineWindAudioProcessorEditor::setPage(int page)
{
    currentPage = juce::jlimit(0, 1, page);
    for (auto* dial : { &knob1, &knob2, &knob3, &knob4, &knob5, &knob6, &knob7 })
        dial->setVisible(currentPage == 1);
    for (auto& dial : layerMixKnobs)
        dial.setVisible(currentPage == 0);
    if (routingMatrix != nullptr)
        routingMatrix->setVisible(currentPage == 0);
    pageShortcutButton.setButtonText(currentPage == 0 ? "WIND" : "MAIN");
    resized();
    repaint();
}

void CineWindAudioProcessorEditor::resized()
{
    uiScale = pulseui::LayoutModel::scaleFor(getWidth(), getHeight());
    const auto metrics = pulseui::LayoutModel::metrics(uiScale);
    pageShortcutButton.setBounds(getWidth() - metrics.margin - metrics.knob,
                                 getHeight() - metrics.margin - metrics.comboHeight,
                                 metrics.knob, metrics.comboHeight);

    const auto layout = pulseui::LayoutModel::geometry(getWidth(), getHeight(), metrics,
                                                       juce::roundToInt(46.0f * uiScale));
    visualRect = layout.thumbnail.toFloat();

    knob1.setBounds(pulseui::LayoutModel::knobSlot(metrics, 0, 0));
    knob2.setBounds(pulseui::LayoutModel::knobSlot(metrics, 0, 1));
    knob3.setBounds(pulseui::LayoutModel::knobSlot(metrics, 0, 2));
    knob4.setBounds(pulseui::LayoutModel::knobSlot(metrics, 0, 3));
    knob5.setBounds(pulseui::LayoutModel::knobSlot(metrics, 0, 4));
    knob6.setBounds(pulseui::LayoutModel::knobSlot(metrics, 1, 0));
    knob7.setBounds(pulseui::LayoutModel::knobSlot(metrics, 1, 1));

    const auto mixerReferenceSlot = pulseui::LayoutModel::knobSlot(metrics, 0, 0);
    const int mixerStartX = metrics.margin;
    for (size_t i = 0; i < layerMixKnobs.size(); ++i)
        layerMixKnobs[i].setBounds(mixerStartX + static_cast<int>(i) * (metrics.knob + metrics.gap),
                                   mixerReferenceSlot.getY(), metrics.knob, metrics.knob);
    const int matrixY = mixerReferenceSlot.getBottom() + metrics.valueOffset + metrics.labelHeight + 4;
    if (routingMatrix != nullptr)
    {
        const int countStartX = 3 * metrics.knob + 3 * metrics.gap;
        const int listTop = matrixY - mixerReferenceSlot.getY();
        const int routingHeightReduction = juce::roundToInt(30.0f * uiScale);
        const int routingY = mixerReferenceSlot.getY();
        routingMatrix->setBounds(metrics.margin, routingY, getWidth() - 2 * metrics.margin,
                                 juce::jmax(0, getHeight() - routingY - metrics.margin));
        routingMatrix->configureLayout(countStartX, juce::roundToInt(100.0f * uiScale),
                                       metrics.knob, metrics.comboHeight,
                                       metrics.knob - metrics.comboHeight, metrics.knob,
                                       metrics.gap, listTop + routingHeightReduction,
                                       0,
                                       listTop,
                                       3 * metrics.knob + 2 * metrics.gap, uiScale);
    }
    // Keep the click target in sync with the natural-width donation label.
    const auto donationFont = makeManropeBoldFont(metrics.donationPointSize);
    const int naturalTextWidth = juce::jmax(1, juce::roundToInt(
        juce::GlyphArrangement::getStringWidth(donationFont, donationLabel)) + 2);
    const int minimumTextX = layout.donation.getX() + layout.donationIconAndGap;
    const int textX = juce::jmax(minimumTextX, layout.logo.getRight() - naturalTextWidth);
    donationTextBounds = { textX, layout.donation.getY(),
                           naturalTextWidth, layout.donation.getHeight() };
    donationLinkBounds = layout.donation.getUnion(donationTextBounds);
    donationHitTarget.setBounds(donationLinkBounds);
    const auto websiteFont = makeManropeFont(18.0f * uiScale);
    const int websiteWidth = juce::jmax(1, juce::roundToInt(
        juce::GlyphArrangement::getStringWidth(websiteFont, websiteLabel)) + 2);
    const int websiteHeight = juce::jmax(1, juce::roundToInt(22.0f * uiScale));
    const int websiteY = juce::jmax(0, pageShortcutButton.getBounds().getBottom() - websiteHeight);
    const int websiteX = layout.donation.getX();
    websiteHitTarget.setBounds(websiteX, websiteY, websiteWidth, websiteHeight);

    // Refresh particle region if size changes
    resetParticles();
}

void CineWindAudioProcessorEditor::paint(juce::Graphics& g)
{
    g.fillAll(COLOR1);

    const auto metrics = pulseui::LayoutModel::metrics(uiScale);
    const auto layout = pulseui::LayoutModel::geometry(getWidth(), getHeight(), metrics,
                                                       juce::roundToInt(46.0f * uiScale));

    g.setColour(COLOR2.withAlpha(1.0f));
    g.fillRect(layout.thumbnail);

    // Draw wind visualisation inside the rectangle
    g.saveState();
    g.reduceClipRegion(layout.thumbnail);
    drawParticles(g);
    g.restoreState();

    const auto donationBounds = layout.donation;

    g.setColour(COLOR1.withAlpha(1.0f));
    const int imageX = donationBounds.getX();
    const int imageY = donationBounds.getY();
    const int donationIconSize = metrics.donationIconWidth;

    if (!donationIconImage.isNull())
        g.drawImage(donationIconImage, imageX, imageY, donationIconSize, donationIconSize,
                    0, 0, donationIconImage.getWidth(), donationIconImage.getHeight());

    // Smoke alpha inversely proportional to final speed (0% speed -> 100% alpha),
    // refreshed every 250ms and faded over ~150ms
    if (!smokeImage.isNull())
    {
        g.saveState();
        g.setOpacity(smokeAlphaSmoothed);
        g.drawImage(smokeImage, imageX, imageY, donationIconSize, donationIconSize,
                    0, 0, smokeImage.getWidth(), smokeImage.getHeight());
        g.restoreState();
    }

    const auto websiteFont = makeManropeFont(18.0f * uiScale);
    g.setColour(COLOR2.withAlpha(0.9f));
    g.setFont(websiteFont);
    g.drawText(websiteLabel, websiteHitTarget.getBounds(), juce::Justification::centredLeft);

    g.setColour(COLOR2);
    g.setFont(makeManropeBoldFont(metrics.donationPointSize));
    // Painting and hit testing share the natural text bounds calculated in resized().
    g.drawText(donationLabel, donationTextBounds, juce::Justification::centredLeft);

    if (!logoImage.isNull())
    {
        g.drawImage(logoImage, layout.logo.getX(), layout.logo.getY(),
                    layout.logo.getWidth(), layout.logo.getHeight(), 0, 0,
                    logoImage.getWidth(), logoImage.getHeight());
    }

    g.setFont(customFont.withHeight(metrics.valuePointSize));
    g.setColour(COLOR2);
    const auto versionBounds = juce::Rectangle<int>(layout.logo.getX(),
                                                    layout.logo.getBottom() + metrics.valueOffset,
                                                    layout.logo.getWidth(), metrics.labelHeight);
    g.drawText("VER. 1.0", versionBounds, juce::Justification::centredRight);

    auto drawKnob = [&](juce::Slider& knob, const juce::String& label)
    {
        auto bounds = knob.getBounds();
        float cx = bounds.getCentreX();
        float cy = bounds.getCentreY();
        float radius = bounds.getWidth() * 0.5f;

        float normalized = static_cast<float>(knob.getValue() - knob.getMinimum()) /
                           static_cast<float>(knob.getMaximum() - knob.getMinimum());
        float angle = juce::jmap(normalized,
            1.25f * juce::MathConstants<float>::pi,
            2.75f * juce::MathConstants<float>::pi) - juce::MathConstants<float>::halfPi;

        g.setColour(COLOR2);
        g.fillEllipse(bounds.toFloat());

        g.setColour(COLOR1.withAlpha(0.6f));
        auto drawMarker = [&](float markerAngle)
        {
            float mx1 = cx;
            float my1 = cy;
            float mx2 = cx + std::cos(markerAngle) * radius;
            float my2 = cy + std::sin(markerAngle) * radius;
            g.drawLine(mx1, my1, mx2, my2, 2.0f * uiScale);
        };
        drawMarker(juce::MathConstants<float>::pi * 1.25f - juce::MathConstants<float>::halfPi);
        drawMarker(juce::MathConstants<float>::pi * 2.75f - juce::MathConstants<float>::halfPi);

        juce::Path arrow;
        float len = radius;
        float tipX = cx + std::cos(angle) * len;
        float tipY = cy + std::sin(angle) * len;
        float leftX = cx + std::cos(angle + 1.8f) * len * 0.4f;
        float leftY = cy + std::sin(angle + 1.8f) * len * 0.4f;
        float rightX = cx + std::cos(angle - 1.8f) * len * 0.4f;
        float rightY = cy + std::sin(angle - 1.8f) * len * 0.4f;
        arrow.startNewSubPath(tipX, tipY);
        arrow.lineTo(leftX, leftY);
        arrow.lineTo(rightX, rightY);
        arrow.closeSubPath();
        g.setColour(COLOR1);
        g.fillPath(arrow);

        const float knobWidth = static_cast<float>(bounds.getWidth());
        float valueDiameter = juce::jmap(normalized, knobWidth, knobWidth * 0.75f)
                           - knobWidth * 0.2f;
        g.setColour(COLOR2);
        g.fillEllipse(cx - valueDiameter * 0.5f, cy - valueDiameter * 0.5f, valueDiameter, valueDiameter);

        g.setColour(COLOR1);
        const bool isLayerMix = label == "N" || label == "M" || label == "F";
        // Every knob label uses the shared bold Manrope face at 30 px base size.
        auto knobFont = makeManropeBoldFont(metrics.knobPointSize * 1.5f);
        knobFont.setExtraKerningFactor(0.02f);
        g.setFont(knobFont);
        g.drawText(label, bounds, juce::Justification::centred);

        g.setColour(COLOR2);
        g.setFont(customFont.withHeight(metrics.valuePointSize));
        float val = knob.getValue();
        juce::String text = isLayerMix ? juce::String(juce::roundToInt(normalized * 100.0f)) + "%"
                           : (label == "VL" && val <= -99.0f) ? "-inf"
                           : juce::String(val, 1) + (label == "VL" ? " dB" : "");
        const auto valueBounds = juce::Rectangle<int>(bounds.getX(), bounds.getBottom() + metrics.valueOffset,
                                                       bounds.getWidth(), metrics.labelHeight);
        g.drawText(text, valueBounds, juce::Justification::centred);
    };

    if (currentPage == 0)
    {
        drawKnob(layerMixKnobs[0], "N");
        drawKnob(layerMixKnobs[1], "M");
        drawKnob(layerMixKnobs[2], "F");
    }
    else
    {
        drawKnob(knob1, "SP");
        drawKnob(knob2, "RF");
        drawKnob(knob3, "RA");
        drawKnob(knob4, "TB");
        drawKnob(knob5, "TF");
        drawKnob(knob6, "TA");
        drawKnob(knob7, "VL");
    }

    g.setColour(COLOR2.withAlpha(0.4f));
    g.drawLine(static_cast<float>(metrics.margin), static_cast<float>(30.0f * uiScale),
               static_cast<float>(getWidth() - metrics.margin), static_cast<float>(30.0f * uiScale),
               1.0f);
}

// ---- Visualisation helpers ----

juce::Rectangle<float> CineWindAudioProcessorEditor::getVisualRect() const
{
    return visualRect;
}

void CineWindAudioProcessorEditor::resetParticles()
{
    auto area = getVisualRect();
    if (area.getWidth() <= 0 || area.getHeight() <= 0)
        return;

    particles.clear();
    layerSpawnAccumulators.fill(0.0f);
}

void CineWindAudioProcessorEditor::timerCallback()
{
    if (currentPage == 0 && routingMatrix != nullptr && ++routingRefreshFrames >= 5)
    {
        routingRefreshFrames = 0;
        routingMatrix->refresh();
    }

    // Map UI parameters to visual behaviour (mirror of DSP mappings)
    // Read instantaneous result from DSP (not raw knobs)
    const float finalSpeedDSP = processorRef.getFinalSpeed();        // approx 0..10
    const float finalTurbDSP  = processorRef.getFinalTurbulence();   // approx 0..0.4
    for (size_t layer = 0; layer < visualLayerMix.size(); ++layer)
    {
        const auto* mixValue = layerMixParameterValues[layer];
        const auto* enabledValue = layerEnabledParameterValues[layer];
        visualLayerMix[layer] = mixValue != nullptr
            ? juce::jlimit(0.0f, 1.0f, mixValue->load(std::memory_order_relaxed))
            : static_cast<float>(layerMixKnobs[layer].getValue());
        visualLayerEnabled[layer] = enabledValue == nullptr
            || enabledValue->load(std::memory_order_relaxed) >= 0.5f;
    }
    // Use pre-fader level (before output volume) from processor
    const float preLevel = processorRef.getPreFaderLevel(); // 0..~1
    // Map to a perceptual factor 0..1 with stronger contrast and sensitivity
    const float preScaled = juce::jlimit(0.0f, 1.0f, preLevel * 2.0f);
    volumeVisualFactor = juce::jlimit(0.0f, 1.0f, std::pow(preScaled, 0.8f) * 1.2f);

    // Advance visual time at the timer's 25 Hz update rate.
    const float dt = 1.0f / 25.0f;
    visTime += dt;

    // Slightly modulate the field frequency by the final turbulence
    const float baseFreq = 0.02f + juce::jlimit(0.0f, 1.0f, finalTurbDSP * 2.0f) * 0.35f;
    visNoise.SetFrequency(baseFreq);

    // Update smoke flicker target every 250ms and smooth over 150ms
    {
        smokeFlickerTimer += dt;
        if (smokeFlickerTimer >= smokeFlickerInterval)
        {
            smokeFlickerTimer -= smokeFlickerInterval;
            const float speedNorm = juce::jlimit(0.0f, 1.0f, finalSpeedDSP / 10.0f);
            const float baseAlpha = 1.0f - speedNorm; // inverse to speed
            // Stronger flicker (±20%) sampled discretely
            const float flick = 0.8f + 0.4f * juce::jlimit(0.0f, 1.0f, (visSmokeNoise.GetNoise(0.0f, visTime * 0.35f) + 1.0f) * 0.5f);
            smokeTargetAlpha = juce::jlimit(0.0f, 1.0f, baseAlpha * flick);
        }
        const float a = std::exp(-dt / smokeFadeTau);
        smokeAlphaSmoothed = a * smokeAlphaSmoothed + (1.0f - a) * smokeTargetAlpha;
    }

    // Spawn three independent depth populations, scaled by each layer mix.
    {
        auto areaSpawn = getVisualRect();
        if (areaSpawn.getWidth() > 0 && areaSpawn.getHeight() > 0)
        {
            const float speedNormFinalForSpawn = juce::jlimit(0.0f, 1.0f, finalSpeedDSP / 10.0f);
            alphaSpeedFactor = juce::jmap(speedNormFinalForSpawn, 0.0f, 1.0f, 0.25f, 1.0f);

            for (int layer = 0; layer < 3; ++layer)
            {
                const auto index = static_cast<size_t>(layer);
                const float mix = visualLayerEnabled[index] ? visualLayerMix[index] : 0.0f;
                if (mix <= 0.0f)
                {
                    layerSpawnAccumulators[index] = 0.0f;
                    continue;
                }

                const float spawnAmount = layerSpawnRates[index] * mix * dt
                                          + layerSpawnAccumulators[index];
                const int toSpawn = static_cast<int>(std::floor(spawnAmount));
                layerSpawnAccumulators[index] = spawnAmount - static_cast<float>(toSpawn);

                for (int i = 0; i < toSpawn; ++i)
                {
                    Particle p;
                    p.layer = layer;
                    p.pos = { rng.nextFloat() * areaSpawn.getWidth() + areaSpawn.getX(),
                              rng.nextFloat() * areaSpawn.getHeight() + areaSpawn.getY() };
                    p.vel = { 0.0f, 0.0f };
                    p.maxLife = juce::jmap(speedNormFinalForSpawn, 0.0f, 1.0f, 0.10f, 1.00f);
                    p.life = 0.0f;
                    p.alphaMul = layer == 0 ? 1.0f : (layer == 1 ? 0.58f : 0.28f);
                    p.thicknessMul = layer == 0 ? 16.0f : (layer == 1 ? 8.0f : 4.0f);
                    p.speedMul = layer == 0 ? 1.08f : (layer == 1 ? 1.0f : 0.9f);
                    p.appendTrail(p.pos);
                    particles.push_back(std::move(p));
                }
            }
        }
    }

    // Update particles
    stepParticles(dt);

    // Repaint visual rect and donation/smoke area to reflect flicker
    repaint(getVisualRect().getSmallestIntegerContainer());
    repaint(donationLinkBounds);
}

void CineWindAudioProcessorEditor::stepParticles(float dt)
{
    const auto area = getVisualRect();
    if (area.getWidth() <= 0 || area.getHeight() <= 0)
        return;

    // Read instantaneous DSP results rather than raw knobs
    const float speedFinal = processorRef.getFinalSpeed();      // ~0..10
    const float turbFinal  = processorRef.getFinalTurbulence(); // ~0..0.4

    // Map to pixel-domain magnitudes: 0% -> 3 px/s, 100% -> 200 px/s
    const float speedNormFinal = juce::jlimit(0.0f, 1.0f, speedFinal / 10.0f);
    const float basePixelSpeed = juce::jmap(speedNormFinal, 0.0f, 1.0f, 3.0f, 200.0f) * uiScale;
    const float jitter = juce::jlimit(0.0f, 400.0f, turbFinal * 260.0f) * uiScale; // variability from final turbulence
    const float turbAmount = juce::jlimit(0.0f, 1.0f, turbFinal / 0.6f);
    const int targetTrailMax = juce::jlimit(4, 48, juce::roundToInt(juce::jmap(speedNormFinal, 0.0f, 1.0f, 4.0f, 48.0f)));

    // Keep particles flowing through a Perlin vector field
    const float invW = 1.0f / juce::jmax(1.0f, area.getWidth());
    const float invH = 1.0f / juce::jmax(1.0f, area.getHeight());

    std::size_t writeIndex = 0;
    for (std::size_t readIndex = 0; readIndex < particles.size(); ++readIndex)
    {
        auto& p = particles[readIndex];

        // Sample two offset noises to build a 2D vector field
        const float nx = (p.pos.x - area.getX()) * invW;
        const float ny = (p.pos.y - area.getY()) * invH;
        const float n1 = visNoise.GetNoise(nx + visTime * 0.25f, ny);
        const float n2 = visNoise.GetNoise(nx, ny + visTime * 0.2f);
        const float nDir = visNoise.GetNoise(nx + 37.1f, ny + 61.7f + visTime * 0.3f);

        // Convert noise into direction and speed
        float angle = (n1 * juce::MathConstants<float>::twoPi);
        // Make direction variability depend on final turbulence
        angle += nDir * juce::jmap(turbAmount, 0.0f, 1.0f, 0.0f, 2.2f);
        const float baseSpeedLocal = basePixelSpeed * p.speedMul;
        const float magnitude = baseSpeedLocal * (0.6f + 0.4f * (0.5f * (n2 + 1.0f))) + rng.nextFloat() * jitter;
        const juce::Point<float> accel { std::cos(angle) * magnitude, std::sin(angle) * magnitude };

        // Simple critically damped integration towards the field
        p.vel = p.vel * 0.85f + accel * 0.15f;
        p.pos += p.vel * dt;
        // Update trail for longer streaks
        p.appendTrail(p.pos);
        // Trail length depends mainly on final speed (more speed -> longer trail)
        p.trailMax = targetTrailMax;
        p.trimTrail(p.trailMax);
        p.life += dt;

        // Remove when out of bounds or life expired (spawn handled in timer)
        if (!area.contains(p.pos) || p.life >= p.maxLife)
            continue;

        if (writeIndex != readIndex)
            particles[writeIndex] = std::move(p);
        ++writeIndex;
    }
    particles.resize(writeIndex);
}

void CineWindAudioProcessorEditor::drawParticles(juce::Graphics& g)
{
    auto area = getVisualRect();
    if (area.getWidth() <= 0 || area.getHeight() <= 0)
        return;

    if (!g.getClipBounds().intersects(area.getSmallestIntegerContainer()))
        return;

    const auto& trailCurves = getTrailCurves();

    // Draw motion streaks for each particle (larger head, longer trail)
    for (const auto& p : particles)
    {
        const int n = p.trailSize;
        if (n < 2) continue;

        const auto layerIndex = static_cast<size_t>(p.layer);
        const float layerGain = visualLayerEnabled[layerIndex] ? visualLayerMix[layerIndex] : 0.0f;
        if (layerGain <= 0.0f)
            continue;

        const float speedMag = p.vel.getDistanceFrom(juce::Point<float>(0, 0));
        float baseAlpha = juce::jlimit(0.0f, 0.95f,
            volumeVisualFactor * alphaSpeedFactor * (0.28f + speedMag * 0.002f) * p.alphaMul * layerGain);
        const float thickHead = juce::jlimit(2.5f, 9.5f, (4.0f + speedMag * 0.004f) * p.thicknessMul);
        const float thinTail = 1.0f;

        // Fade and thin along the trail
        for (int k = 1; k < n; ++k)
        {
            const auto countIndex = static_cast<size_t>(n);
            const auto pointIndex = static_cast<size_t>(k);
            const float a = baseAlpha * juce::jlimit(0.05f, 1.0f, trailCurves.alpha[countIndex][pointIndex]);
            const float w = (thinTail + (thickHead - thinTail) * trailCurves.width[countIndex][pointIndex]) * p.thicknessMul * uiScale;
            g.setColour(COLOR1.withAlpha(a));
            const auto p0 = p.trailPoint(k - 1);
            const auto p1 = p.trailPoint(k);
            g.drawLine(p0.x, p0.y, p1.x, p1.y, w);
        }

    }
}
