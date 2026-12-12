#include "PianoRoll.h"

namespace
{
    const juce::Colour panel { 0xff272934 };
    const juce::Colour noteColour { 0xff4fb3e0 };
    const juce::Colour chordColour { 0xffb48ce8 };
    const char* noteNames[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    constexpr int gutterWidth = 26;
}

void PianoRoll::setIdea (const Engine::Melody& newMelody, const Chords::Progression& newChords)
{
    melody = newMelody;
    chords = newChords;
    repaint();
}

void PianoRoll::paint (juce::Graphics& g)
{
    g.setColour (panel);
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 8.0f);

    if (melody.isEmpty() && chords.isEmpty())
    {
        g.setColour (juce::Colours::white.withAlpha (0.35f));
        g.setFont (juce::Font (juce::FontOptions (15.0f)));
        g.drawText ("Press New chords or New melody", getLocalBounds(), juce::Justification::centred, false);
        return;
    }

    // The pitch range covers both the chords and the melody
    int low = 127, high = 0;
    if (! melody.isEmpty())
    {
        low = melody.lowestPitch;
        high = melody.highestPitch;
    }
    for (const auto& chord : chords.chords)
        for (int pitch : chord.voicing)
        {
            low = juce::jmin (low, pitch);
            high = juce::jmax (high, pitch);
        }

    const int totalSteps = juce::jmax (melody.isEmpty() ? 0 : melody.totalSteps(), chords.isEmpty() ? 0 : chords.totalSteps());
    const int key = chords.isEmpty() ? melody.settings.key : chords.settings.key;
    const int scale = chords.isEmpty() ? melody.scale : chords.scale;

    auto area = getLocalBounds().reduced (10);
    auto barNumbers = area.removeFromTop (16).withTrimmedLeft (gutterWidth);
    auto chordStrip = area.removeFromTop (24).withTrimmedLeft (gutterWidth);
    area.removeFromTop (4);
    area.removeFromLeft (gutterWidth);

    const int rows = high - low + 1;
    const float rowHeight = (float) area.getHeight() / (float) rows;
    const float stepWidth = (float) area.getWidth() / (float) totalSteps;
    auto rowTop = [&] (int pitch) { return (float) area.getBottom() - (float) (pitch - low + 1) * rowHeight; };
    auto stepX = [&] (int step) { return (float) area.getX() + (float) step * stepWidth; };

    // Rows: in-scale notes lightly shaded, roots more, with their name in the gutter
    g.setFont (juce::Font (juce::FontOptions (11.0f)));
    for (int pitch = low; pitch <= high; ++pitch)
    {
        const bool isRoot = ((pitch - key) % 12 + 12) % 12 == 0;
        if (! isRoot && ! Engine::isInScale (pitch, key, scale))
            continue;

        juce::Rectangle<float> row ((float) area.getX(), rowTop (pitch), (float) area.getWidth(), rowHeight);
        g.setColour (juce::Colours::white.withAlpha (isRoot ? 0.09f : 0.035f));
        g.fillRect (row.reduced (0.0f, 0.5f));

        if (isRoot && rowHeight >= 6.0f)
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
        const float x = stepX (step);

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

    // The chord strip: each chord's name in a box over its bars
    g.setFont (juce::Font (juce::FontOptions (13.0f, juce::Font::bold)));
    for (const auto& chord : chords.chords)
    {
        juce::Rectangle<float> box (stepX (chord.start), (float) chordStrip.getY(), (float) chord.length * stepWidth, (float) chordStrip.getHeight());
        box = box.reduced (1.5f, 1.0f);
        g.setColour (chordColour.withAlpha (0.22f));
        g.fillRoundedRectangle (box, 4.0f);
        g.setColour (juce::Colours::white.withAlpha (0.9f));
        g.drawFittedText (Chords::name (chord), box.toNearestInt().reduced (4, 0), juce::Justification::centred, 1, 0.7f);
    }

    // Chord notes: soft blocks behind the melody
    for (const auto& chord : chords.chords)
        for (int pitch : chord.voicing)
        {
            juce::Rectangle<float> r (stepX (chord.start), rowTop (pitch), (float) chord.length * stepWidth, rowHeight);
            g.setColour (chordColour.withAlpha (0.30f));
            g.fillRoundedRectangle (r.reduced (1.0f, 0.5f), 2.0f);
        }

    // The melody, a little brighter when louder
    for (const auto& note : melody.notes)
    {
        juce::Rectangle<float> r (stepX (note.start), rowTop (note.pitch), (float) note.length * stepWidth, rowHeight);
        g.setColour (noteColour.withAlpha (0.55f + 0.45f * (float) note.velocity / 127.0f));
        g.fillRoundedRectangle (r.reduced (1.0f, 0.5f), 2.5f);
    }
}
