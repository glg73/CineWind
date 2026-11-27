/*
    Created by Gianluigi Antonelli.

    Free software for creative, educational and research purposes,
    developed for audio, cinema and multimedia applications.

    Distributed under the GNU Affero General Public License.

    Copyright (C) 2026 Gianluigi Antonelli.
*/

#pragma once

#include <JuceHeader.h>

// Shared, plugin-agnostic geometry for the Pulse series.
// Keep this file identical in every Pulse repository; plugin-specific labels,
// parameters, colours and images belong to the editor that consumes it.
namespace pulseui
{
struct LayoutModel final
{
    static constexpr int baseWidth  = 810;
    static constexpr int baseHeight = 670;
    static constexpr float baseUiPointSize    = 20.0f;
    static constexpr float baseValuePointSize = 14.0f;
    static constexpr float baseKnobPointSize  = 20.0f;

    struct Metrics
    {
        int margin, gap, knob, labelHeight, comboHeight, thumbnailHeight;
        int zoomHeight, resetWidth, zoomLabelWidth;
        int donationWidth, donationIconWidth, donationTextGap, donationTextWidth;
        int leftComboWidth, rightComboWidth, bottomGap;
        int verticalLift, secondRowLift, valueOffset, logoSpacing;
        int comboBorderCorrection, comboVisualLift;
        float uiPointSize, donationPointSize, valuePointSize, knobPointSize;
    };

    struct Geometry
    {
        juce::Rectangle<int> thumbnail;
        juce::Rectangle<int> zoomLabel;
        juce::Rectangle<int> zoomSlider;
        juce::Rectangle<int> logo;
        juce::Rectangle<int> donation;
        juce::Rectangle<int> tuning;
        juce::Rectangle<int> impulse;
        juce::Rectangle<int> reset;
        int donationIconAndGap = 0;
        int donationTextWidth = 0;
    };

    static float scaleFor (int width, int height) noexcept
    {
        const float sx = width  > 0 ? width  / (float) baseWidth  : 1.0f;
        const float sy = height > 0 ? height / (float) baseHeight : 1.0f;
        return juce::jlimit (0.6f, 2.0f, juce::jmin (sx, sy));
    }

    static Metrics metrics (float scale) noexcept
    {
        const auto px = [scale] (float value) { return juce::roundToInt (value * scale); };
        Metrics m;
        m.margin = px (30.0f);             m.gap = px (30.0f);
        m.knob = px (100.0f);              m.labelHeight = px (20.0f);
        m.comboHeight = px (20.0f);        m.thumbnailHeight = px (300.0f);
        m.zoomHeight = px (18.0f);         m.resetWidth = px (60.0f);
        m.zoomLabelWidth = px (60.0f);     m.donationWidth = px (360.0f);
        m.donationIconWidth = px (44.0f);  m.donationTextGap = px (6.0f);
        m.donationTextWidth = juce::jmax (0, m.donationWidth - m.donationIconWidth - m.donationTextGap);
        m.leftComboWidth = px (120.0f);    m.rightComboWidth = px (125.0f);
        m.bottomGap = px (30.0f);          m.verticalLift = px (10.0f);
        m.secondRowLift = px (10.0f);      m.valueOffset = px (2.0f);
        m.logoSpacing = px (30.0f);        m.comboBorderCorrection = juce::jmax (1, px (1.0f));
        m.comboVisualLift = px (5.0f);
        m.uiPointSize = baseUiPointSize * scale;
        m.donationPointSize = 22.0f * scale;
        m.valuePointSize = baseValuePointSize * scale;
        m.knobPointSize = baseKnobPointSize * scale;
        return m;
    }

    static int columnX (const Metrics& m, int column) noexcept
    {
        return m.margin + column * (m.knob + m.gap);
    }

    static int firstRowTop (const Metrics& m) noexcept
    {
        return m.margin + m.thumbnailHeight + m.gap / 2 + m.zoomHeight + m.gap - m.verticalLift;
    }

    static int secondRowTop (const Metrics& m) noexcept
    {
        return m.margin + m.thumbnailHeight + m.gap / 2 + m.zoomHeight + m.gap
             + m.knob + m.labelHeight + m.gap - m.secondRowLift - m.verticalLift;
    }

    static juce::Rectangle<int> knobSlot (const Metrics& m, int row, int column) noexcept
    {
        return { columnX (m, column), row == 0 ? firstRowTop (m) : secondRowTop (m), m.knob, m.knob };
    }

    static juce::Rectangle<int> valueSlot (const Metrics& m, int row, int column) noexcept
    {
        const auto knob = knobSlot (m, row, column);
        return { knob.getX(), knob.getBottom() + m.valueOffset, m.knob, m.labelHeight };
    }

    static Geometry geometry (int width, int height, const Metrics& m,
                              int donationHeight) noexcept
    {
        juce::ignoreUnused (height);
        Geometry g;
        const int contentWidth = width - 2 * m.margin;
        const int zoomY = m.margin + m.thumbnailHeight + m.gap / 2;
        g.thumbnail = { m.margin, m.margin, contentWidth, m.thumbnailHeight };
        g.zoomLabel = { m.margin, zoomY, m.zoomLabelWidth, m.zoomHeight };
        g.zoomSlider = { m.margin + m.zoomLabelWidth, zoomY,
                         contentWidth - m.zoomLabelWidth, m.zoomHeight };

        const int logoX = juce::jlimit (m.margin, width - m.margin - m.knob,
                                        columnX (m, 4) + m.knob + m.logoSpacing);
        g.logo = { logoX, firstRowTop (m), m.knob, m.knob };

        g.donationIconAndGap = m.donationIconWidth + m.donationTextGap;
        const int donationX = columnX (m, 3);
        const int donationRight = juce::jmin (g.logo.getRight(), width - m.margin);
        g.donationTextWidth = juce::jmax (1, donationRight - donationX - g.donationIconAndGap);
        const int donationY = secondRowTop (m) + m.knob / 2 - donationHeight / 2;
        g.donation = { donationX, donationY,
                       g.donationIconAndGap + g.donationTextWidth, donationHeight };

        const int valueBottom = valueSlot (m, 1, 0).getBottom();
        const int controlsY = valueBottom - m.comboHeight - m.comboBorderCorrection;
        const int tuningCenter = columnX (m, 3) + m.knob / 2;
        const int impulseCenter = columnX (m, 4) + m.knob / 2;
        g.tuning = { tuningCenter - m.leftComboWidth / 2,
                     controlsY - m.comboVisualLift, m.leftComboWidth, m.comboHeight };
        g.impulse = { impulseCenter - m.rightComboWidth / 2,
                      controlsY - m.comboVisualLift, m.rightComboWidth, m.comboHeight };
        const int minimumResetX = juce::jmax (m.margin,
                                              g.impulse.getRight() + m.gap);
        const int resetX = juce::jmax (minimumResetX, g.logo.getRight() - m.resetWidth);
        g.reset = { resetX, controlsY, m.resetWidth, m.comboHeight };
        return g;
    }
};
} // namespace pulseui
