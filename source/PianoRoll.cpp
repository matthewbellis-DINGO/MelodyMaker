#include "PianoRoll.h"

namespace
{
    const juce::Colour panel { 0xff272934 };
    const juce::Colour noteColour { 0xff4fb3e0 };
    const char* noteNames[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    constexpr int gutterWidth = 26;
}

void PianoRoll::setMelody (const Engine::Melody& newMelody)
{
    melody = newMelody;
    setMouseCursor (melody.isEmpty() ? juce::MouseCursor::NormalCursor : juce::MouseCursor::DraggingHandCursor);
    repaint();
}

void PianoRoll::mouseDrag (const juce::MouseEvent& e)
{
    if (! melody.isEmpty() && e.getDistanceFromDragStart() > 6 && onDrag != nullptr)
        onDrag();
}

void PianoRoll::paint (juce::Graphics& g)
{
    g.setColour (panel);
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 8.0f);

    if (melody.isEmpty())
    {
        g.setColour (juce::Colours::white.withAlpha (0.35f));
        g.setFont (juce::Font (juce::FontOptions (15.0f)));
        g.drawText ("Press Generate to write a melody", getLocalBounds(), juce::Justification::centred, false);
        return;
    }

    auto area = getLocalBounds().reduced (10);
    auto barNumbers = area.removeFromTop (16).withTrimmedLeft (gutterWidth);
    auto gutter = area.removeFromLeft (gutterWidth);
    juce::ignoreUnused (gutter);

    const int low = melody.lowestPitch;
    const int rows = melody.highestPitch - low + 1;
    const float rowHeight = (float) area.getHeight() / (float) rows;
    const int totalSteps = melody.totalSteps();
    const float stepWidth = (float) area.getWidth() / (float) totalSteps;
    const int key = melody.settings.key;

    auto rowTop = [&] (int pitch) { return (float) area.getBottom() - (float) (pitch - low + 1) * rowHeight; };

    // Rows: in-scale notes lightly shaded, roots more, with their name in the gutter
    g.setFont (juce::Font (juce::FontOptions (11.0f)));
    for (int pitch = low; pitch <= melody.highestPitch; ++pitch)
    {
        const bool isRoot = ((pitch - key) % 12 + 12) % 12 == 0;
        if (! isRoot && ! Engine::isInScale (pitch, key, melody.scale))
            continue;

        juce::Rectangle<float> row ((float) area.getX(), rowTop (pitch), (float) area.getWidth(), rowHeight);
        g.setColour (juce::Colours::white.withAlpha (isRoot ? 0.10f : 0.04f));
        g.fillRect (row.reduced (0.0f, 0.5f));

        if (isRoot)
        {
            g.setColour (juce::Colours::white.withAlpha (0.55f));
            g.drawText (noteNames[(pitch % 12 + 12) % 12],
                juce::Rectangle<float> ((float) getLocalBounds().getX() + 10.0f, row.getCentreY() - 7.0f, (float) gutterWidth - 4.0f, 14.0f),
                juce::Justification::centredLeft,
                false);
        }
    }

    // Beat lines, with stronger bar lines and bar numbers along the top
    for (int step = 0; step <= totalSteps; step += 4)
    {
        const bool isBar = step % Engine::stepsPerBar == 0;
        const float x = (float) area.getX() + (float) step * stepWidth;

        g.setColour (juce::Colours::white.withAlpha (isBar ? 0.22f : 0.06f));
        g.drawVerticalLine (juce::roundToInt (x), (float) area.getY(), (float) area.getBottom());

        if (isBar && step < totalSteps)
        {
            g.setColour (juce::Colours::white.withAlpha (0.45f));
            g.drawText (juce::String (step / Engine::stepsPerBar + 1),
                juce::Rectangle<float> (x + 3.0f, (float) barNumbers.getY(), 30.0f, (float) barNumbers.getHeight()),
                juce::Justification::centredLeft,
                false);
        }
    }

    // The notes, a little brighter when they're louder
    for (const auto& note : melody.notes)
    {
        juce::Rectangle<float> r ((float) area.getX() + (float) note.start * stepWidth,
            rowTop (note.pitch),
            (float) note.length * stepWidth,
            rowHeight);

        g.setColour (noteColour.withAlpha (0.55f + 0.45f * (float) note.velocity / 127.0f));
        g.fillRoundedRectangle (r.reduced (1.0f, 0.5f), 2.5f);
    }
}
