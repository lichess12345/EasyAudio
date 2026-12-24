// Input and output level meters.
#include "MeterStrip.h"
#include <cmath>

using namespace ClarityColours;
using namespace ui;

static float toDb (float g) { return g > 1e-6f ? 20.0f * std::log10 (g) : -120.0f; }

void MeterStrip::timerCallback()
{
    const std::array<float, 2> pk[2] = { proc.inMeter.takePeak(), proc.outMeter.takePeak() };
    const std::array<float, 2> rm[2] = { proc.inMeter.takeRms(),  proc.outMeter.takeRms() };
    for (int g = 0; g < 2; ++g)
        for (int c = 0; c < 2; ++c)
        {
            auto& ch = m[(size_t) g][(size_t) c];
            const float p = toDb (pk[g][(size_t) c]), r = toDb (rm[g][(size_t) c]);
            ch.peakDb = p > ch.peakDb ? p : ch.peakDb - 1.2f;        // ~36 dB/s fall
            ch.rmsDb  = r > ch.rmsDb  ? ch.rmsDb + 0.5f * (r - ch.rmsDb) : ch.rmsDb - 0.8f;
            if (p >= ch.holdDb) { ch.holdDb = p; ch.holdAge = 0; }
            else if (++ch.holdAge > 45) ch.holdDb -= 0.6f;           // hold ~1.5 s, then fall
            holdDb[(size_t) g] = std::max (holdDb[(size_t) g], p);
            if (p > -0.01f) clip[(size_t) g] = true;
        }
    repaint();
}

void MeterStrip::paint (juce::Graphics& g)
{
    using namespace ClarityColours;
    auto area = getLocalBounds().toFloat();
    g.setColour (panel); g.fillRoundedRectangle (area, 8.0f);
    g.setColour (panelLine); g.drawRoundedRectangle (area.reduced (0.5f), 8.0f, 1.0f);

    const float top = area.getY() + 44.0f, bottom = area.getBottom() - 22.0f;
    const float minDb = -60.0f, maxDb = 6.0f;
    auto yFor = [&] (float db) { return bottom - (std::clamp (db, minDb, maxDb) - minDb) / (maxDb - minDb) * (bottom - top); };

    // scale
    g.setFont (plainFont (8.5f));
    for (float db : { 6.0f, 0.0f, -6.0f, -12.0f, -18.0f, -24.0f, -36.0f, -48.0f, -60.0f })
    {
        const float y = yFor (db);
        g.setColour (db == 0.0f ? panelLine.brighter (0.6f) : grid);
        g.drawHorizontalLine ((int) y, area.getX() + 4, area.getRight() - 4);
    }

    const char* names[2] = { "IN", "OUT" };
    const float groupW = (area.getWidth() - 12.0f) / 2.0f;
    for (int gi = 0; gi < 2; ++gi)
    {
        const float gx = area.getX() + 6.0f + gi * groupW;
        // label + numeric peak hold + clip LED
        g.setFont (boldFont (9.5f));
        g.setColour (textDim); g.drawText (names[gi], juce::Rectangle<float> (gx, area.getY() + 4, groupW, 12), juce::Justification::centred);
        const float h = holdDb[(size_t) gi];
        g.setColour (clip[(size_t) gi] ? warn : (h > -6.0f ? juce::Colour (0xffffc857) : text));
        g.setFont (plainFont (9.0f));
        g.drawText (h < -99 ? juce::String ("-inf") : juce::String (h, 1), juce::Rectangle<float> (gx, area.getY() + 16, groupW, 12), juce::Justification::centred);
        g.setColour (clip[(size_t) gi] ? warn : panelLine);
        g.fillRoundedRectangle (gx + 4, area.getY() + 31, groupW - 8, 5, 2.0f);

        const float barW = (groupW - 6.0f) / 2.0f;
        for (int c = 0; c < 2; ++c)
        {
            const auto& ch = m[(size_t) gi][(size_t) c];
            const float bx = gx + 2.0f + c * (barW + 2.0f);
            g.setColour (bg); g.fillRect (bx, top, barW, bottom - top);
            // RMS bar with colour zones
            const float yr = yFor (ch.rmsDb);
            juce::ColourGradient grad (accent, 0, bottom, warn, 0, yFor (maxDb), false);
            grad.addColour ((yFor (-12.0f) - yFor (maxDb)) > 0 ? 1.0 - (double) ((yFor (-12.0f) - yFor (maxDb)) / (bottom - yFor (maxDb))) : 0.6, accent);
            grad.addColour (1.0 - (double) ((yFor (-3.0f) - yFor (maxDb)) / (bottom - yFor (maxDb))), juce::Colour (0xffffc857));
            g.setGradientFill (grad);
            g.fillRect (bx, yr, barW, bottom - yr);
            // peak line + hold marker
            g.setColour (text.withAlpha (0.9f));
            g.fillRect (bx, yFor (ch.peakDb) - 1.0f, barW, 2.0f);
            g.setColour (ch.holdDb > -0.01f ? warn : text.withAlpha (0.6f));
            g.fillRect (bx, yFor (ch.holdDb) - 0.5f, barW, 1.0f);
        }
        g.setColour (textDim); g.setFont (plainFont (8.5f));
        g.drawText ("L  R", juce::Rectangle<float> (gx, bottom + 3, groupW, 12), juce::Justification::centred);
    }
}
