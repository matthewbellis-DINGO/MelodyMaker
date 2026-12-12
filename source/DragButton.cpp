#include "DragButton.h"

namespace
{
    const juce::Colour accent { 0xff4fb3e0 };
}

DragButton::DragButton (const juce::String& labelText, const juce::String& tooltip)
    : label (labelText)
{
    setMouseCursor (juce::MouseCursor::DraggingHandCursor);
    setTooltip (tooltip);
}

void DragButton::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat().reduced (1.0f);
    const float alpha = isEnabled() ? 1.0f : 0.35f;
    const bool hover = isEnabled() && isMouseOver();

    g.setColour (accent.withAlpha ((hover ? 0.35f : 0.18f) * alpha));
    g.fillRoundedRectangle (bounds, 6.0f);
    g.setColour (accent.withAlpha (alpha));
    g.drawRoundedRectangle (bounds, 6.0f, 1.5f);

    g.setColour (juce::Colours::white.withAlpha (alpha));
    g.setFont (juce::Font (juce::FontOptions (15.0f, juce::Font::bold)));
    g.drawText (label, getLocalBounds(), juce::Justification::centred, false);
}

void DragButton::mouseDrag (const juce::MouseEvent& e)
{
    if (isEnabled() && e.getDistanceFromDragStart() > 6 && onDrag != nullptr)
        onDrag();
}
