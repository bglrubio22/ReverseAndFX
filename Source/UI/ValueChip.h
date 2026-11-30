#pragma once

#include <JuceHeader.h>
#include "../PluginProcessor.h"
#include "Palette.h"
#include "JeyBLookAndFeel.h"

namespace jeyb
{
/*  White chip for "BPM" and "TIME SIG".
    - By default follows the DAW (shows "HOST").
    - BPM: drag up/down to set a manual tempo, click for a menu (sync with DAW / type a value),
      double-click to go back to the DAW tempo.
    - TIME SIG: click for a menu (sync with DAW / 4/4 / 3/4 / 6/8).
*/
class ValueChip : public juce::Component
{
public:
    enum class Kind
    {
        Bpm,
        TimeSig
    };

    ValueChip(ReverseAndFXProcessor& p, JeyBLookAndFeel& lnf, Kind k)
        : processor(p), lookAndFeel(lnf), kind(k)
    {
        setMouseCursor(kind == Kind::Bpm ? juce::MouseCursor::UpDownResizeCursor
                                         : juce::MouseCursor::PointingHandCursor);

        editLabel.setJustificationType(juce::Justification::centred);
        editLabel.setFont(lookAndFeel.makeFont(13.0f));
        editLabel.setInterceptsMouseClicks(false, true);
        editLabel.setVisible(false);
        editLabel.onEditorShow = [this]
        {
            if (auto* ed = editLabel.getCurrentTextEditor())
            {
                ed->setInputRestrictions(6, "0123456789.,");
                ed->setJustification(juce::Justification::centred);
                ed->selectAll();
            }
        };
        editLabel.onEditorHide = [this]
        {
            const double value = editLabel.getText().replaceCharacter(',', '.').getDoubleValue();
            if (value >= 40.0 && value <= 240.0)
                processor.setManualBpm(value);

            editLabel.setVisible(false);
            refresh();
        };
        addChildComponent(editLabel);

        refresh();
    }

    // Called by the editor's timer
    void refresh()
    {
        juce::String newText;
        bool newHost = true;

        if (kind == Kind::Bpm)
        {
            const double bpm = processor.getEffectiveBpm();
            newText = (std::abs(bpm - std::round(bpm)) < 0.05) ? juce::String(juce::roundToInt(bpm))
                                                                : juce::String(bpm, 1);
            newHost = processor.isUsingHostBpm();
        }
        else
        {
            newText = processor.getEffectiveTimeSigString();
            newHost = processor.isUsingHostTimeSig();
        }

        if (newText != valueText || newHost != usingHost)
        {
            valueText = newText;
            usingHost = newHost;
            repaint();
        }
    }

    void resized() override
    {
        editLabel.setBounds(getPillBounds().toNearestInt());
    }

    void paint(juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat();

        // Caption: "BPM · HOST" / "BPM · MANUAL"
        g.setColour(Palette::darkPurple.withAlpha(0.7f));
        g.setFont(lookAndFeel.makeFont(7.5f, false, 0.18f));
        const juce::String caption = juce::String(kind == Kind::Bpm ? "BPM" : "TIME SIG")
                                     + utf8(" \xc2\xb7 ") + (usingHost ? "HOST" : "MANUAL");
        g.drawText(caption, b.withHeight(11.0f), juce::Justification::centred, false);

        // White pill
        const auto pill = getPillBounds();
        g.setColour(Palette::white.withAlpha(isMouseOver() ? 1.0f : 0.92f));
        g.fillRoundedRectangle(pill, pill.getHeight() * 0.5f);
        g.setColour(Palette::mainPurple.withAlpha(usingHost ? 0.18f : 0.6f));
        g.drawRoundedRectangle(pill.reduced(0.5f), pill.getHeight() * 0.5f, 1.1f);

        if (! editLabel.isVisible())
        {
            g.setColour(Palette::darkPurple);
            g.setFont(lookAndFeel.makeFont(13.0f, false, 0.04f));
            g.drawText(valueText, pill, juce::Justification::centred, false);
        }
    }

    void mouseEnter(const juce::MouseEvent&) override { repaint(); }
    void mouseExit(const juce::MouseEvent&) override  { repaint(); }

    void mouseDown(const juce::MouseEvent&) override
    {
        dragStartBpm = processor.getEffectiveBpm();
        isDraggingValue = false;
    }

    void mouseDrag(const juce::MouseEvent& e) override
    {
        if (kind != Kind::Bpm)
            return;

        const int dy = e.getDistanceFromDragStartY();
        if (! isDraggingValue && std::abs(dy) < 3)
            return;

        isDraggingValue = true;
        const double fine = e.mods.isShiftDown() ? 0.05 : 0.25;
        const double newBpm = juce::jlimit(40.0, 240.0, std::round(dragStartBpm - static_cast<double>(dy) * fine));
        processor.setManualBpm(newBpm);
        refresh();
    }

    void mouseUp(const juce::MouseEvent& e) override
    {
        if (isDraggingValue || e.mouseWasDraggedSinceMouseDown() || ! getLocalBounds().contains(e.getPosition()))
            return;

        showMenu();
    }

    void mouseDoubleClick(const juce::MouseEvent&) override
    {
        if (kind == Kind::Bpm)
            processor.setUseHostBpm(true);
        else
            processor.setUseHostTimeSig(true);
        refresh();
    }

private:
    juce::Rectangle<float> getPillBounds() const
    {
        return getLocalBounds().toFloat().withTrimmedTop(13.0f).reduced(1.0f, 0.0f);
    }

    void showMenu()
    {
        juce::PopupMenu menu;
        menu.setLookAndFeel(&lookAndFeel);

        if (kind == Kind::Bpm)
        {
            menu.addItem(1, utf8("Sincronizar con el DAW"), true, processor.isUsingHostBpm());
            menu.addItem(2, utf8("Escribir BPM\xe2\x80\xa6"));
        }
        else
        {
            const bool host = processor.isUsingHostTimeSig();
            const int current = processor.getEffectiveTimeSigIndex();
            menu.addItem(1, utf8("Sincronizar con el DAW"), true, host);
            menu.addSeparator();
            menu.addItem(10, "4/4", true, ! host && current == 0);
            menu.addItem(11, "3/4", true, ! host && current == 1);
            menu.addItem(12, "6/8", true, ! host && current == 2);
        }

        juce::Component::SafePointer<ValueChip> safeThis(this);
        menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this),
                           [safeThis] (int result)
                           {
                               if (safeThis != nullptr)
                                   safeThis->handleMenuResult(result);
                           });
    }

    void handleMenuResult(int result)
    {
        if (result == 0)
            return;

        if (kind == Kind::Bpm)
        {
            if (result == 1)
            {
                processor.setUseHostBpm(true);
            }
            else if (result == 2)
            {
                editLabel.setText(valueText, juce::dontSendNotification);
                editLabel.setVisible(true);
                editLabel.showEditor();
            }
        }
        else
        {
            if (result == 1)
                processor.setUseHostTimeSig(true);
            else if (result >= 10 && result <= 12)
                processor.setManualTimeSigIndex(result - 10);
        }

        refresh();
    }

    ReverseAndFXProcessor& processor;
    JeyBLookAndFeel& lookAndFeel;
    Kind kind;

    juce::Label editLabel;
    juce::String valueText;
    bool usingHost = true;

    double dragStartBpm = 97.0;
    bool isDraggingValue = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ValueChip)
};
} // namespace jeyb
