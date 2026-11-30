#include "TransportBar.h"
#include <cmath>

namespace jeyb
{
namespace
{
    enum IconType
    {
        iconMic = 0,
        iconStop,
        iconPlay,
        iconDownload
    };
}

TransportBar::TransportBar(ReverseAndFXProcessor& proc, JeyBLookAndFeel& lnf)
    : processor(proc), lookAndFeel(lnf)
{
    startTimerHz(30);
}

TransportBar::~TransportBar()
{
    stopTimer();
}

void TransportBar::timerCallback()
{
    pulsePhase += 0.16f;
    if (pulsePhase > juce::MathConstants<float>::twoPi * 100.0f)
        pulsePhase = 0.0f;

    repaint();
}

juce::Rectangle<float> TransportBar::getSlotBounds(int slot) const
{
    const auto inner = getLocalBounds().toFloat().reduced(6.0f);
    const float w = inner.getWidth() / 3.0f;
    return { inner.getX() + w * static_cast<float>(slot), inner.getY(), w, inner.getHeight() };
}

int TransportBar::slotAt(juce::Point<float> pos) const
{
    for (int i = 0; i < 3; ++i)
        if (getSlotBounds(i).contains(pos))
            return i;
    return noSlot;
}

void TransportBar::paint(juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();

    // Bar
    juce::Path barPath;
    barPath.addRoundedRectangle(bounds, bounds.getHeight() * 0.5f);
    juce::DropShadow(Palette::darkPurple.withAlpha(0.25f), 12, { 0, 4 }).drawForPath(g, barPath);
    g.setColour(Palette::nightPurple);
    g.fillPath(barPath);

    const auto capState = processor.getCaptureState();
    const bool capturing = capState == CaptureBuffer::State::Armed || capState == CaptureBuffer::State::Recording;
    const bool hasCapture = processor.hasCapture();
    const bool previewing = processor.isPreviewPlaying();

    // ── CAPTURE / STOP ──
    {
        auto slot = getSlotBounds(captureSlot).reduced(2.0f);
        const float corner = slot.getHeight() * 0.5f;

        if (capturing)
        {
            const float pulse = 0.5f + 0.5f * std::sin(pulsePhase);
            // Soft heartbeat glow
            g.setColour(Palette::neonPurple.withAlpha(0.18f + 0.22f * pulse));
            g.fillRoundedRectangle(slot.expanded(2.0f + 2.0f * pulse), corner + 2.0f);
            g.setColour(Palette::white);
            g.fillRoundedRectangle(slot, corner);
            drawSlotContent(g, slot, "STOP", iconStop, Palette::mainPurple);
        }
        else
        {
            const bool hover = hoverSlot == captureSlot;
            g.setColour(hover ? Palette::mainPurple.interpolatedWith(Palette::neonPurple, 0.35f) : Palette::mainPurple);
            g.fillRoundedRectangle(slot, corner);
            drawSlotContent(g, slot, "CAPTURE", iconMic, Palette::white);
        }
    }

    // ── PREVIEW ──
    {
        auto slot = getSlotBounds(previewSlot).reduced(2.0f);
        const float alpha = hasCapture ? 1.0f : Palette::disabledAlphaVal;

        if (hasCapture && (hoverSlot == previewSlot || previewing))
        {
            g.setColour(Palette::white.withAlpha(previewing ? 0.12f : 0.07f));
            g.fillRoundedRectangle(slot, slot.getHeight() * 0.5f);
        }

        drawSlotContent(g, slot, previewing ? "STOP" : "PREVIEW",
                        previewing ? iconStop : iconPlay, Palette::white.withAlpha(alpha));
    }

    // ── DRAG TO DAW ──
    {
        auto slot = getSlotBounds(dragSlot).reduced(2.0f);
        const float alpha = hasCapture ? 1.0f : Palette::disabledAlphaVal;
        const float corner = slot.getHeight() * 0.5f;

        if (hasCapture && hoverSlot == dragSlot)
        {
            g.setColour(Palette::neonPurple.withAlpha(0.14f));
            g.fillRoundedRectangle(slot, corner);
        }

        g.setColour(Palette::neonPurple.withAlpha(alpha));
        g.drawRoundedRectangle(slot.reduced(0.7f), corner, 1.4f);
        drawSlotContent(g, slot, "DRAG TO DAW", iconDownload, Palette::white.withAlpha(alpha));
    }
}

void TransportBar::drawSlotContent(juce::Graphics& g, juce::Rectangle<float> slot, const juce::String& text,
                                   int iconType, juce::Colour colour)
{
    const auto font = lookAndFeel.makeFont(11.0f, false, 0.16f);
    const float textW = juce::GlyphArrangement::getStringWidth(font, text) + 4.0f;
    const float iconSize = 14.0f;
    const float gap = 9.0f;
    const float totalW = iconSize + gap + textW;

    const float startX = slot.getCentreX() - totalW * 0.5f;
    const auto iconArea = juce::Rectangle<float>(startX, slot.getCentreY() - iconSize * 0.5f, iconSize, iconSize);
    const auto textArea = juce::Rectangle<float>(startX + iconSize + gap, slot.getY(), textW, slot.getHeight());

    switch (iconType)
    {
        case iconMic:      drawMicIcon(g, iconArea, colour); break;
        case iconStop:     drawStopIcon(g, iconArea, colour); break;
        case iconPlay:     drawPlayIcon(g, iconArea, colour); break;
        case iconDownload: drawDownloadIcon(g, iconArea, colour); break;
        default: break;
    }

    g.setColour(colour);
    g.setFont(font);
    g.drawText(text, textArea, juce::Justification::centredLeft, false);
}

//==============================================================================
void TransportBar::drawMicIcon(juce::Graphics& g, juce::Rectangle<float> a, juce::Colour colour)
{
    g.setColour(colour);
    const float cx = a.getCentreX();
    const auto capsule = juce::Rectangle<float>(cx - a.getWidth() * 0.2f, a.getY(), a.getWidth() * 0.4f, a.getHeight() * 0.6f);
    g.fillRoundedRectangle(capsule, capsule.getWidth() * 0.5f);

    juce::Path cup;
    cup.addCentredArc(cx, a.getY() + a.getHeight() * 0.38f, a.getWidth() * 0.34f, a.getHeight() * 0.34f,
                      0.0f, juce::MathConstants<float>::halfPi, juce::MathConstants<float>::halfPi * 3.0f, true);
    g.strokePath(cup, juce::PathStrokeType(1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.drawLine(cx, a.getY() + a.getHeight() * 0.72f, cx, a.getBottom(), 1.5f);
    g.drawLine(cx - a.getWidth() * 0.2f, a.getBottom(), cx + a.getWidth() * 0.2f, a.getBottom(), 1.5f);
}

void TransportBar::drawStopIcon(juce::Graphics& g, juce::Rectangle<float> a, juce::Colour colour)
{
    g.setColour(colour);
    g.fillRoundedRectangle(a.reduced(a.getWidth() * 0.18f), 2.0f);
}

void TransportBar::drawPlayIcon(juce::Graphics& g, juce::Rectangle<float> a, juce::Colour colour)
{
    const auto r = a.reduced(a.getWidth() * 0.12f);
    juce::Path tri;
    tri.addTriangle(r.getX() + r.getWidth() * 0.15f, r.getY(),
                    r.getX() + r.getWidth() * 0.15f, r.getBottom(),
                    r.getRight(), r.getCentreY());
    g.setColour(colour);
    g.fillPath(tri);
}

void TransportBar::drawDownloadIcon(juce::Graphics& g, juce::Rectangle<float> a, juce::Colour colour)
{
    g.setColour(colour);
    const float cx = a.getCentreX();
    const juce::PathStrokeType stroke(1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);

    juce::Path arrow;
    arrow.startNewSubPath(cx, a.getY());
    arrow.lineTo(cx, a.getY() + a.getHeight() * 0.68f);
    arrow.startNewSubPath(cx - a.getWidth() * 0.28f, a.getY() + a.getHeight() * 0.42f);
    arrow.lineTo(cx, a.getY() + a.getHeight() * 0.7f);
    arrow.lineTo(cx + a.getWidth() * 0.28f, a.getY() + a.getHeight() * 0.42f);
    g.strokePath(arrow, stroke);

    juce::Path tray;
    tray.startNewSubPath(a.getX() + 1.0f, a.getBottom() - a.getHeight() * 0.2f);
    tray.lineTo(a.getX() + 1.0f, a.getBottom());
    tray.lineTo(a.getRight() - 1.0f, a.getBottom());
    tray.lineTo(a.getRight() - 1.0f, a.getBottom() - a.getHeight() * 0.2f);
    g.strokePath(tray, stroke);
}

//==============================================================================
void TransportBar::mouseMove(const juce::MouseEvent& e)
{
    const int slot = slotAt(e.position);
    if (slot != hoverSlot)
    {
        hoverSlot = slot;
        const bool clickable = slot == captureSlot || processor.hasCapture();
        setMouseCursor(slot != noSlot && clickable ? juce::MouseCursor::PointingHandCursor
                                                   : juce::MouseCursor::NormalCursor);
        repaint();
    }
}

void TransportBar::mouseExit(const juce::MouseEvent&)
{
    hoverSlot = noSlot;
    repaint();
}

void TransportBar::mouseDown(const juce::MouseEvent& e)
{
    pressedSlot = slotAt(e.position);
    externalDragStarted = false;
}

void TransportBar::mouseDrag(const juce::MouseEvent& e)
{
    if (pressedSlot != dragSlot || externalDragStarted || ! processor.hasCapture())
        return;

    if (e.getDistanceFromDragStart() < 6)
        return;

    externalDragStarted = true;

    const auto file = processor.exportTempWavForDrag();
    if (file.existsAsFile())
        juce::DragAndDropContainer::performExternalDragDropOfFiles({ file.getFullPathName() }, false, this);
}

void TransportBar::mouseUp(const juce::MouseEvent& e)
{
    const int released = slotAt(e.position);
    const int pressed = pressedSlot;
    pressedSlot = noSlot;

    if (externalDragStarted || released != pressed)
        return;

    switch (released)
    {
        case captureSlot:
            processor.toggleCapture();
            break;

        case previewSlot:
            if (processor.hasCapture())
                processor.togglePreview();
            break;

        case dragSlot:
            if (processor.hasCapture())
                launchSaveDialog();
            break;

        default:
            break;
    }

    repaint();
}

void TransportBar::launchSaveDialog()
{
    const auto initial = juce::File::getSpecialLocation(juce::File::userDesktopDirectory)
                             .getChildFile(processor.getNextExportFilenamePreview());

    chooser = std::make_unique<juce::FileChooser>(utf8("Guardar el efecto como WAV"), initial, "*.wav");

    juce::Component::SafePointer<TransportBar> safeThis(this);
    chooser->launchAsync(juce::FileBrowserComponent::saveMode
                             | juce::FileBrowserComponent::canSelectFiles
                             | juce::FileBrowserComponent::warnAboutOverwriting,
                         [safeThis] (const juce::FileChooser& fc)
                         {
                             if (safeThis == nullptr)
                                 return;

                             const auto result = fc.getResult();
                             if (result != juce::File())
                                 safeThis->processor.exportWavToFile(result.withFileExtension("wav"));
                         });
}
} // namespace jeyb
