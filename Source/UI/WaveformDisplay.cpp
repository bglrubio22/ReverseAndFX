#include "WaveformDisplay.h"
#include <cmath>

namespace jeyb
{
namespace
{
    constexpr float kCorner = 20.0f;
    constexpr float kPadX = 18.0f;
    constexpr float kWaveTop = 46.0f;
    constexpr float kWaveBottomPad = 30.0f;
}

WaveformDisplay::WaveformDisplay(ReverseAndFXProcessor& proc, JeyBLookAndFeel& lnf)
    : processor(proc), lookAndFeel(lnf)
{
    snapshot = processor.getWaveformSnapshot();
    lastRevision = snapshot.revision;
    startTimerHz(60);
}

WaveformDisplay::~WaveformDisplay()
{
    stopTimer();
}

void WaveformDisplay::resized() {}

//==============================================================================
void WaveformDisplay::timerCallback()
{
    const auto capState = processor.getCaptureState();
    const bool capturing = capState == CaptureBuffer::State::Armed || capState == CaptureBuffer::State::Recording;

    breathPhase += (capState == CaptureBuffer::State::Armed) ? 0.11f : 0.045f;
    if (breathPhase > juce::MathConstants<float>::twoPi * 1000.0f)
        breathPhase = 0.0f;

    const float targetRms = juce::jlimit(0.0f, 1.0f, processor.getInputRms());
    smoothedRms += (targetRms - smoothedRms) * (targetRms > smoothedRms ? 0.45f : 0.12f);

    // A brand-new capture (or a cleared one) gets the left-to-right reveal animation
    if (capturing || ! processor.hasCapture())
        pendingReveal = true;
    wasCapturing = capturing;

    auto latest = processor.getWaveformSnapshot();
    if (latest.revision != lastRevision)
    {
        snapshot = std::move(latest);
        lastRevision = snapshot.revision;

        if (pendingReveal && ! snapshot.effectPeaks.empty())
        {
            revealProgress = 0.0f;
            pendingReveal = false;
        }
    }

    if (revealProgress < 1.0f)
        revealProgress = juce::jmin(1.0f, revealProgress + 1.0f / 26.0f);

    repaint();
}

//==============================================================================
juce::Rectangle<float> WaveformDisplay::getWaveArea() const
{
    auto b = getLocalBounds().toFloat();
    return { b.getX() + kPadX, b.getY() + kWaveTop, b.getWidth() - kPadX * 2.0f,
             b.getHeight() - kWaveTop - kWaveBottomPad };
}

float WaveformDisplay::getDryFraction() const
{
    const float total = snapshot.effectDurationSec + snapshot.dryDurationSec;
    const float frac = total > 0.0001f ? snapshot.dryDurationSec / total : 0.33f;
    return juce::jlimit(0.25f, 0.42f, frac);
}

juce::Rectangle<float> WaveformDisplay::getEffectRegionBounds() const
{
    const auto wave = getWaveArea();
    return wave.withWidth(wave.getWidth() * (1.0f - getDryFraction()));
}

juce::Rectangle<float> WaveformDisplay::getDryRegionBounds() const
{
    const auto wave = getWaveArea();
    const auto eff = getEffectRegionBounds();
    return wave.withTrimmedLeft(eff.getWidth());
}

//==============================================================================
float WaveformDisplay::drawChip(juce::Graphics& g, float x, float y, const juce::String& text,
                                bool dotFilled, float dotAlpha) const
{
    const auto font = lookAndFeel.makeFont(8.5f, false, 0.18f);
    const float textW = juce::GlyphArrangement::getStringWidth(font, text);
    const float h = 22.0f;
    const float w = textW + 34.0f;
    const juce::Rectangle<float> chip(x, y, w, h);

    g.setColour(Palette::white.withAlpha(0.07f));
    g.fillRoundedRectangle(chip, h * 0.5f);

    const float dotR = 3.2f;
    const float dotX = x + 13.0f;
    const float dotY = y + h * 0.5f;

    if (dotFilled)
    {
        g.setColour(Palette::neonPurple.withAlpha(0.35f * dotAlpha));
        g.fillEllipse(dotX - dotR * 2.0f, dotY - dotR * 2.0f, dotR * 4.0f, dotR * 4.0f);
        g.setColour(Palette::white.withAlpha(dotAlpha));
        g.fillEllipse(dotX - dotR, dotY - dotR, dotR * 2.0f, dotR * 2.0f);
    }
    else
    {
        g.setColour(Palette::white.withAlpha(0.55f));
        g.drawEllipse(dotX - dotR, dotY - dotR, dotR * 2.0f, dotR * 2.0f, 1.1f);
    }

    g.setColour(Palette::white.withAlpha(0.85f));
    g.setFont(font);
    g.drawText(text, juce::Rectangle<float>(x + 22.0f, y, textW + 8.0f, h), juce::Justification::centredLeft, false);

    return w;
}

void WaveformDisplay::drawGlowRing(juce::Graphics& g, juce::Point<float> centre, float baseRadius,
                                   float wobble, float glowStrength) const
{
    juce::Path ring;
    constexpr int numPoints = 120;
    const float ph = breathPhase;

    for (int i = 0; i <= numPoints; ++i)
    {
        const float theta = juce::MathConstants<float>::twoPi * static_cast<float>(i) / static_cast<float>(numPoints);
        const float deform = 0.55f * std::sin(3.0f * theta + ph * 1.3f)
                           + 0.30f * std::sin(5.0f * theta - ph * 0.9f)
                           + 0.15f * std::sin(7.0f * theta + ph * 2.1f);
        const float r = baseRadius * (1.0f + wobble * deform);
        const float px = centre.x + r * std::cos(theta);
        const float py = centre.y + r * std::sin(theta);

        if (i == 0)
            ring.startNewSubPath(px, py);
        else
            ring.lineTo(px, py);
    }
    ring.closeSubPath();

    // Neon glow layers
    for (int k = 6; k >= 1; --k)
    {
        g.setColour(Palette::neonPurple.withAlpha(0.055f * glowStrength));
        g.strokePath(ring, juce::PathStrokeType(2.0f + static_cast<float>(k) * 3.4f));
    }

    g.setColour(Palette::neonPurple.withAlpha(juce::jmin(1.0f, 0.75f + 0.25f * glowStrength)));
    g.strokePath(ring, juce::PathStrokeType(2.6f));
    g.setColour(Palette::white.withAlpha(0.85f));
    g.strokePath(ring, juce::PathStrokeType(1.0f));
}

void WaveformDisplay::drawPeaks(juce::Graphics& g, const std::vector<float>& peaks, juce::Rectangle<float> area,
                                juce::Colour colour, bool withGlow, int maxBinsToDraw) const
{
    const int n = static_cast<int>(peaks.size());
    if (n <= 0 || maxBinsToDraw <= 0 || area.getWidth() <= 1.0f)
        return;

    const int count = juce::jmin(n, maxBinsToDraw);
    const float binW = area.getWidth() / static_cast<float>(n);
    const float barW = juce::jmax(1.0f, binW * 0.62f);
    const float cy = area.getCentreY();
    const float halfH = area.getHeight() * 0.5f;

    for (int pass = withGlow ? 0 : 1; pass < 2; ++pass)
    {
        const bool glowPass = (pass == 0);
        g.setColour(glowPass ? colour.withMultipliedAlpha(0.22f) : colour);

        for (int i = 0; i < count; ++i)
        {
            const float v = std::pow(juce::jlimit(0.0f, 1.0f, peaks[static_cast<size_t>(i)]), 0.75f);
            const float h = juce::jmax(1.2f, v * halfH * 0.96f);
            const float x = area.getX() + (static_cast<float>(i) + 0.5f) * binW;
            const float w = glowPass ? barW + 3.0f : barW;
            const float hh = glowPass ? h + 2.0f : h;
            g.fillRoundedRectangle(x - w * 0.5f, cy - hh, w, hh * 2.0f, w * 0.5f);
        }
    }
}

//==============================================================================
void WaveformDisplay::paint(juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();

    // Screen background
    g.setColour(Palette::nightPurple);
    g.fillRoundedRectangle(b, kCorner);

    {
        juce::ColourGradient glow(Palette::mainPurple.withAlpha(0.20f), b.getCentreX(), b.getCentreY(),
                                  Palette::nightPurple.withAlpha(0.0f), b.getCentreX(), b.getBottom() + 60.0f, true);
        g.setGradientFill(glow);
        g.fillRoundedRectangle(b, kCorner);
    }

    // Subtle grid
    {
        juce::Graphics::ScopedSaveState save(g);
        juce::Path clip;
        clip.addRoundedRectangle(b, kCorner);
        g.reduceClipRegion(clip);

        g.setColour(Palette::white.withAlpha(0.035f));
        for (int i = 1; i < 16; ++i)
        {
            const float x = b.getX() + b.getWidth() * static_cast<float>(i) / 16.0f;
            g.drawVerticalLine(juce::roundToInt(x), b.getY(), b.getBottom());
        }
        g.drawHorizontalLine(juce::roundToInt(getWaveArea().getCentreY()), b.getX(), b.getRight());
    }

    const auto capState = processor.getCaptureState();
    const bool armed = capState == CaptureBuffer::State::Armed;
    const bool recording = capState == CaptureBuffer::State::Recording;

    clearButtonArea = {};

    if (! armed && ! recording && processor.hasCapture())
        drawCapturedState(g);
    else
        drawEmptyOrRecordingState(g, armed, recording);

    if (fileDragHover)
    {
        g.setColour(Palette::nightPurple.withAlpha(0.75f));
        g.fillRoundedRectangle(b, kCorner);
        g.setColour(Palette::neonPurple);
        g.drawRoundedRectangle(b.reduced(1.5f), kCorner, 2.0f);
        g.setColour(Palette::white);
        g.setFont(lookAndFeel.makeFont(13.0f, false, 0.12f));
        g.drawText(utf8("Suelta el audio aqu\xc3\xad"), b, juce::Justification::centred, false);
    }
}

void WaveformDisplay::drawEmptyOrRecordingState(juce::Graphics& g, bool armed, bool recording)
{
    const auto b = getLocalBounds().toFloat();
    const float blink = 0.5f + 0.5f * std::sin(breathPhase * 3.0f);

    if (recording)
        drawChip(g, 16.0f, 14.0f, "RECORDING", true, 0.35f + 0.65f * blink);
    else if (armed)
        drawChip(g, 16.0f, 14.0f, "ARMED", true, 0.35f + 0.65f * blink);
    else
        drawChip(g, 16.0f, 14.0f, "NO CAPTURE", false, 1.0f);

    if (armed || recording)
    {
        g.setColour(Palette::white.withAlpha(0.8f));
        g.setFont(lookAndFeel.makeFont(9.0f, false, 0.12f));
        g.drawText(juce::String(processor.getRecordingSeconds(), 1) + " s",
                   juce::Rectangle<float>(b.getRight() - 96.0f, 14.0f, 80.0f, 22.0f),
                   juce::Justification::centredRight, false);
    }

    const juce::Point<float> centre(b.getCentreX(), b.getY() + 74.0f);
    const float breath = std::sin(breathPhase);

    if (recording)
    {
        const float level = juce::jlimit(0.0f, 1.0f, std::sqrt(smoothedRms) * 1.6f);
        drawGlowRing(g, centre, 29.0f + level * 12.0f, 0.04f + level * 0.32f, 0.8f + level * 0.6f);
    }
    else if (armed)
    {
        drawGlowRing(g, centre, 29.0f + 2.5f * breath, 0.035f, 0.85f + 0.3f * breath);
    }
    else
    {
        drawGlowRing(g, centre, 29.0f + 2.0f * breath, 0.0f, 0.65f + 0.3f * breath);
    }

    // Help text under the ring
    const auto textArea = juce::Rectangle<float>(b.getX() + 20.0f, b.getBottom() - 38.0f, b.getWidth() - 40.0f, 18.0f);
    const auto font = lookAndFeel.makeFont(10.0f, false, 0.03f);

    if (armed)
    {
        g.setColour(Palette::white.withAlpha(0.65f));
        g.setFont(font);
        g.drawText(utf8("Esperando audio\xe2\x80\xa6 dale al play en tu DAW"), textArea, juce::Justification::centred, false);
    }
    else if (! recording)
    {
        juce::AttributedString as;
        as.append(utf8("Pulsa "), font, Palette::white.withAlpha(0.6f));
        as.append("CAPTURE", lookAndFeel.makeFont(10.0f, false, 0.1f), Palette::neonPurple);
        as.append(utf8(" y dale al play en tu DAW, o arrastra aqu\xc3\xad un audio"), font, Palette::white.withAlpha(0.6f));
        as.setJustification(juce::Justification::centred);
        as.draw(g, textArea);
    }
}

void WaveformDisplay::drawCapturedState(juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    const bool fx = processor.isFxModeActive();
    auto& apvts = processor.getAPVTS();

    // Chip + clear button
    const float chipW = drawChip(g, 16.0f, 14.0f,
                                 "CAPTURED  " + juce::String(processor.getCapturedDurationSeconds(), 1) + " s",
                                 true, 1.0f);

    clearButtonArea = juce::Rectangle<float>(16.0f + chipW + 6.0f, 14.0f, 22.0f, 22.0f);
    {
        const bool hover = clearButtonArea.contains(getMouseXYRelative().toFloat()) && isMouseOver();
        g.setColour(Palette::white.withAlpha(hover ? 0.18f : 0.07f));
        g.fillEllipse(clearButtonArea);
        const auto x = clearButtonArea.reduced(7.5f);
        g.setColour(Palette::white.withAlpha(0.85f));
        g.drawLine(x.getX(), x.getY(), x.getRight(), x.getBottom(), 1.4f);
        g.drawLine(x.getRight(), x.getY(), x.getX(), x.getBottom(), 1.4f);
    }

    // Top-right label
    juce::String rightLabel;
    if (fx)
    {
        const int reps = juce::roundToInt(apvts.getRawParameterValue("stRepeats")->load());
        rightLabel = "STUTTER  " + juce::String(reps) + utf8(" \xc3\x97 ") + apvts.getParameter("stRate")->getCurrentValueAsText();
    }
    else
    {
        rightLabel = utf8("SWELL \xc2\xb7 ") + apvts.getParameter("revLength")->getCurrentValueAsText();
    }

    g.setColour(Palette::neonPurple);
    g.setFont(lookAndFeel.makeFont(8.5f, false, 0.18f));
    g.drawText(rightLabel, juce::Rectangle<float>(b.getRight() - 236.0f, 14.0f, 220.0f, 22.0f),
               juce::Justification::centredRight, false);

    if (snapshot.effectPeaks.empty())
    {
        g.setColour(Palette::white.withAlpha(0.6f));
        g.setFont(lookAndFeel.makeFont(10.0f, false, 0.1f));
        g.drawText(utf8("Procesando\xe2\x80\xa6"), getWaveArea(), juce::Justification::centred, false);
        return;
    }

    const auto effArea = getEffectRegionBounds();
    const auto dryArea = getDryRegionBounds();
    const auto wave = getWaveArea();

    const int effBins = static_cast<int>(snapshot.effectPeaks.size());
    const int dryBins = static_cast<int>(snapshot.dryPeaks.size());
    const int totalBins = effBins + dryBins;
    const int binsToDraw = juce::roundToInt(revealProgress * static_cast<float>(totalBins));

    // Effect (swell / stutter) in neon with glow, DRY in translucent white
    drawPeaks(g, snapshot.effectPeaks, effArea, Palette::neonPurple, true, binsToDraw);
    drawPeaks(g, snapshot.dryPeaks, dryArea, Palette::white.withAlpha(0.4f), false, binsToDraw - effBins);

    // Attack marker
    g.setColour(Palette::white.withAlpha(0.55f));
    g.drawLine(dryArea.getX(), wave.getY() - 4.0f, dryArea.getX(), wave.getBottom() + 4.0f, 1.2f);

    const auto smallFont = lookAndFeel.makeFont(7.5f, false, 0.2f);

    if (fx)
    {
        // CHOP box
        const float chopX = dryArea.getX() + snapshot.chopStartNormInDry * dryArea.getWidth();
        const float chopW = juce::jlimit(10.0f, dryArea.getRight() - chopX, snapshot.chopWidthNormInDry * dryArea.getWidth());
        const auto box = juce::Rectangle<float>(chopX, wave.getY() - 4.0f, chopW, wave.getHeight() + 14.0f);

        g.setColour(Palette::neonPurple.withAlpha(0.16f));
        g.fillRect(box);
        g.setColour(Palette::neonPurple);
        g.drawRect(box, 1.2f);

        const juce::String chopText = snapshot.manualChop ? "CHOP MANUAL" : "CHOP AUTO";
        const auto pillFont = lookAndFeel.makeFont(7.5f, false, 0.18f);
        const float pillW = juce::GlyphArrangement::getStringWidth(pillFont, chopText) + 16.0f;
        auto pill = juce::Rectangle<float>(box.getCentreX() - pillW * 0.5f, box.getY() - 15.0f, pillW, 14.0f);
        pill.setX(juce::jlimit(b.getX() + 8.0f, b.getRight() - 8.0f - pillW, pill.getX()));
        g.setColour(Palette::mainPurple);
        g.fillRoundedRectangle(pill, 7.0f);
        g.setColour(Palette::white);
        g.setFont(pillFont);
        g.drawText(chopText, pill, juce::Justification::centred, false);

        g.setColour(Palette::white.withAlpha(0.6f));
        g.setFont(smallFont);
        g.drawText("DRY", juce::Rectangle<float>(box.getX(), box.getBottom() - 12.0f, box.getWidth(), 10.0f),
                   juce::Justification::centred, false);

        g.setColour(Palette::white.withAlpha(0.45f));
        g.setFont(lookAndFeel.makeFont(7.5f, false, 0.04f));
        g.drawText(utf8("Pincha para elegir qu\xc3\xa9 trocear \xc2\xb7 doble clic: AUTO"),
                   juce::Rectangle<float>(b.getRight() - 296.0f, b.getBottom() - 20.0f, 280.0f, 12.0f),
                   juce::Justification::centredRight, false);
    }
    else
    {
        g.setColour(Palette::white.withAlpha(0.55f));
        g.setFont(smallFont);
        g.drawText("DRY", juce::Rectangle<float>(dryArea.getX() + 6.0f, wave.getBottom() + 4.0f, 60.0f, 10.0f),
                   juce::Justification::centredLeft, false);

        // End marker
        g.setColour(Palette::white.withAlpha(0.8f));
        g.drawLine(dryArea.getRight(), wave.getY(), dryArea.getRight(), wave.getBottom(), 1.4f);
    }

    // Preview playhead
    if (processor.isPreviewPlaying())
    {
        const float pos = processor.getPreviewNormalizedPosition();
        const float total = snapshot.effectDurationSec + snapshot.dryDurationSec;
        const float t = pos * total;
        float x;

        if (t < snapshot.effectDurationSec && snapshot.effectDurationSec > 0.0f)
            x = effArea.getX() + (t / snapshot.effectDurationSec) * effArea.getWidth();
        else
            x = dryArea.getX() + ((t - snapshot.effectDurationSec) / juce::jmax(0.001f, snapshot.dryDurationSec)) * dryArea.getWidth();

        g.setColour(Palette::white.withAlpha(0.25f));
        g.fillRect(x - 2.0f, wave.getY() - 6.0f, 4.0f, wave.getHeight() + 12.0f);
        g.setColour(Palette::white);
        g.drawLine(x, wave.getY() - 6.0f, x, wave.getBottom() + 6.0f, 1.4f);
    }
}

//==============================================================================
void WaveformDisplay::mouseMove(const juce::MouseEvent& e)
{
    const bool captured = processor.hasCapture()
                          && processor.getCaptureState() == CaptureBuffer::State::Idle;
    const bool overClear = captured && clearButtonArea.contains(e.position);
    const bool overChop = captured && processor.isFxModeActive()
                          && getDryRegionBounds().expanded(0.0f, 12.0f).contains(e.position);

    setMouseCursor(overClear || overChop ? juce::MouseCursor::PointingHandCursor
                                         : juce::MouseCursor::NormalCursor);
}

void WaveformDisplay::mouseDown(const juce::MouseEvent& e)
{
    if (! processor.hasCapture() || processor.getCaptureState() != CaptureBuffer::State::Idle)
        return;

    if (clearButtonArea.contains(e.position))
    {
        processor.clearCapture();
        snapshot = {};
        lastRevision = 0;
        repaint();
        return;
    }

    if (processor.isFxModeActive())
    {
        const auto dry = getDryRegionBounds();
        if (dry.expanded(0.0f, 12.0f).contains(e.position) && dry.getWidth() > 0.0f)
            processor.setManualChopNormalized((e.position.x - dry.getX()) / dry.getWidth());
    }
}

void WaveformDisplay::mouseDoubleClick(const juce::MouseEvent& e)
{
    if (! processor.hasCapture() || ! processor.isFxModeActive())
        return;

    if (getDryRegionBounds().expanded(0.0f, 12.0f).contains(e.position))
        processor.resetChopToAuto();
}

//==============================================================================
bool WaveformDisplay::isAudioFile(const juce::String& path)
{
    const auto ext = juce::File(path).getFileExtension().toLowerCase();
    return ext == ".wav" || ext == ".aif" || ext == ".aiff" || ext == ".flac"
        || ext == ".mp3" || ext == ".ogg" || ext == ".m4a";
}

bool WaveformDisplay::isInterestedInFileDrag(const juce::StringArray& files)
{
    for (const auto& f : files)
        if (isAudioFile(f))
            return true;
    return false;
}

void WaveformDisplay::fileDragEnter(const juce::StringArray&, int, int)
{
    fileDragHover = true;
    repaint();
}

void WaveformDisplay::fileDragExit(const juce::StringArray&)
{
    fileDragHover = false;
    repaint();
}

void WaveformDisplay::filesDropped(const juce::StringArray& files, int, int)
{
    fileDragHover = false;

    for (const auto& f : files)
    {
        if (isAudioFile(f))
        {
            pendingReveal = true;
            processor.loadAudioFile(juce::File(f));
            break;
        }
    }

    repaint();
}
} // namespace jeyb
