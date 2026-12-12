#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

// A drag handle, e.g. "Drag chords". Dragging it (not clicking) calls onDrag.
class DragButton : public juce::Component, public juce::SettableTooltipClient
{
public:
    DragButton (const juce::String& label, const juce::String& tooltip);

    std::function<void()> onDrag;

    void paint (juce::Graphics&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    void enablementChanged() override { repaint(); }

private:
    juce::String label;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DragButton)
};
