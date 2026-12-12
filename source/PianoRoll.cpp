#include "PianoRoll.h"

namespace
{
    const juce::Colour panel { 0xff272934 };
    const juce::Colour laneBackground { 0xff2d303c };
    const juce::Colour melodyColour { 0xff4fb3e0 };
    const juce::Colour chordColour { 0xffb48ce8 };
    const juce::Colour bassColour { 0xff6fcf97 };
    const juce::Colour twistColour { 0xffffc857 }; // borrowed chords: a small star in the strip

    // A small padlock: locked chords and melody bars (stage 9)
    void drawPadlock (juce::Graphics& g, juce::Point<float> topLeft, juce::Colour colour)
    {
        juce::Path shackle;
        shackle.addCentredArc (topLeft.x + 4.0f, topLeft.y + 4.5f, 2.6f, 2.8f, 0.0f, -juce::MathConstants<float>::halfPi, juce::MathConstants<float>::halfPi, true);
        g.setColour (colour);
        g.strokePath (shackle, juce::PathStrokeType (1.3f));
        g.fillRoundedRectangle (topLeft.x, topLeft.y + 4.5f, 8.0f, 6.0f, 1.2f);
    }
    const char* noteNames[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    const char* laneNames[] = { "Chords", "Melody", "Bass" };
    constexpr int gutterWidth = 58;
    constexpr int laneGap = 6;

    juce::Colour laneColour (int lane)
    {
        return lane == PianoRoll::chordsLane ? chordColour : lane == PianoRoll::melodyLane ? melodyColour : bassColour;
    }
}

PianoRoll::PianoRoll()
{
    zoomOutButton.setButtonText ("-");
    for (auto* button : { &zoomOutButton, &zoomInButton })
    {
        button->setColour (juce::TextButton::buttonColourId, laneBackground.brighter (0.15f));
        button->setColour (juce::TextButton::textColourOffId, juce::Colours::white.withAlpha (0.8f));
        addAndMakeVisible (*button);
    }
    zoomOutButton.setTooltip ("Zoom out (or Ctrl + mouse wheel)");
    zoomInButton.setTooltip ("Zoom in (or Ctrl + mouse wheel). Scroll with the mouse wheel");
    zoomOutButton.onClick = [this] { setZoom (zoom / 2); };
    zoomInButton.onClick = [this] { setZoom (zoom * 2); };

    scrollBar.setAutoHide (false);
    scrollBar.addListener (this);
    addChildComponent (scrollBar);
    updateZoomControls();
}

int PianoRoll::maxZoom() const
{
    int most = 1;
    while (most < 16 && totalSteps / (most * 2) >= Engine::stepsPerBar)
        most *= 2; // never closer than one bar across
    return most;
}

double PianoRoll::visibleSteps() const
{
    return (double) totalSteps / (double) juce::jmax (1, zoom);
}

float PianoRoll::xForStep (double step) const
{
    return (float) chordStripArea.getX() + (float) ((step - viewStart) * chordStripArea.getWidth() / visibleSteps());
}

double PianoRoll::stepForX (float x) const
{
    return viewStart + (double) (x - (float) chordStripArea.getX()) * visibleSteps() / juce::jmax (1, chordStripArea.getWidth());
}

void PianoRoll::setZoom (int newZoom, double aroundStep)
{
    newZoom = juce::jlimit (1, maxZoom(), newZoom);
    if (newZoom == zoom)
        return;

    // Keep the step under the mouse (or the middle) where it is
    const double anchor = aroundStep >= 0.0 ? aroundStep : viewStart + visibleSteps() / 2.0;
    const double fraction = (anchor - viewStart) / visibleSteps();
    zoom = newZoom;
    viewStart = anchor - fraction * visibleSteps();
    updateLayout();
    repaint();
}

void PianoRoll::setViewStart (double step)
{
    step = juce::jlimit (0.0, juce::jmax (0.0, (double) totalSteps - visibleSteps()), step);
    if (std::abs (step - viewStart) < 1.0e-6)
        return;
    viewStart = step;
    scrollBar.setCurrentRange (viewStart, visibleSteps(), juce::dontSendNotification);
    repaint();
}

void PianoRoll::scrollBarMoved (juce::ScrollBar*, double newRangeStart)
{
    setViewStart (newRangeStart);
}

void PianoRoll::updateZoomControls()
{
    zoomOutButton.setEnabled (zoom > 1);
    zoomInButton.setEnabled (zoom < maxZoom());
    scrollBar.setVisible (zoom > 1);
    scrollBar.setRangeLimits (0.0, (double) juce::jmax (1, totalSteps), juce::dontSendNotification);
    scrollBar.setCurrentRange (viewStart, visibleSteps(), juce::dontSendNotification);
}

void PianoRoll::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    if (e.mods.isCommandDown())
    {
        wheelZoom += wheel.deltaY;
        if (std::abs (wheelZoom) >= 0.2f)
        {
            setZoom (wheelZoom > 0.0f ? zoom * 2 : zoom / 2, stepForX ((float) e.position.x));
            wheelZoom = 0.0f;
        }
        return;
    }

    if (zoom > 1)
    {
        const float delta = std::abs (wheel.deltaX) > std::abs (wheel.deltaY) ? wheel.deltaX : wheel.deltaY;
        setViewStart (viewStart - (double) delta * visibleSteps() * 0.5);
        return;
    }

    Component::mouseWheelMove (e, wheel);
}

void PianoRoll::setIdea (const Engine::Melody& newMelody, const Chords::Progression& newChords)
{
    const int lengthBefore = totalSteps;
    melody = newMelody;
    chords = newChords;
    bass = Chords::bassNotes (chords);
    updateLayout();

    // A longer or shorter idea (Copy loop, new chords): show all of it again
    if (totalSteps != lengthBefore && zoom != 1)
    {
        zoom = 1;
        viewStart = 0.0;
        updateLayout();
    }
    repaint();
}

void PianoRoll::setLaneVisible (int lane, bool shouldShow)
{
    if (lane < 0 || lane >= numLanes || visible[lane] == shouldShow)
        return;

    visible[lane] = shouldShow;
    updateLayout();
    repaint();
}

bool PianoRoll::laneHasNotes (int lane) const
{
    switch (lane)
    {
        case chordsLane: return ! chords.isEmpty();
        case melodyLane: return ! melody.isEmpty();
        default: return ! bass.empty();
    }
}

void PianoRoll::updateLayout()
{
    lanes.clear();

    totalSteps = juce::jmax (melody.isEmpty() ? 0 : melody.totalSteps(), chords.isEmpty() ? 0 : chords.totalSteps());
    if (totalSteps <= 0)
        totalSteps = 4 * Engine::stepsPerBar;

    zoom = juce::jlimit (1, maxZoom(), zoom);
    viewStart = juce::jlimit (0.0, juce::jmax (0.0, (double) totalSteps - visibleSteps()), viewStart);

    auto area = getLocalBounds().reduced (10);
    auto top = area.removeFromTop (20);
    zoomInButton.setBounds (top.removeFromRight (22));
    top.removeFromRight (3);
    zoomOutButton.setBounds (top.removeFromRight (22));
    titleArea = top.withTrimmedLeft (8).withTrimmedRight (8);
    barNumberArea = area.removeFromTop (16).withTrimmedLeft (gutterWidth);
    chordStripArea = area.removeFromTop (34).withTrimmedLeft (gutterWidth);
    area.removeFromTop (6);

    if (zoom > 1)
    {
        scrollBar.setBounds (area.removeFromBottom (12).withTrimmedLeft (gutterWidth));
        area.removeFromBottom (4);
    }
    updateZoomControls();

    // Share the height between the visible lanes: the melody gets the most room
    const float weights[numLanes] = { 3.0f, 4.0f, 2.0f };
    float totalWeight = 0.0f;
    int shown = 0;
    for (int lane = 0; lane < numLanes; ++lane)
        if (visible[lane])
        {
            totalWeight += weights[lane];
            ++shown;
        }

    if (shown == 0)
        return;

    const int available = area.getHeight() - laneGap * (shown - 1);
    int y = area.getY();

    for (int lane = 0; lane < numLanes; ++lane)
    {
        if (! visible[lane])
            continue;

        LaneArea l;
        l.lane = lane;
        const int height = juce::roundToInt ((float) available * weights[lane] / totalWeight);
        l.bounds = { area.getX(), y, area.getWidth(), height };
        y += height + laneGap;

        // Each lane shows just the pitches its part uses, with a little room around them
        if (lane == chordsLane)
        {
            l.low = 127;
            l.high = 0;
            for (const auto& chord : chords.chords)
                for (int pitch : chord.voicing)
                {
                    l.low = juce::jmin (l.low, pitch);
                    l.high = juce::jmax (l.high, pitch);
                }
            if (chords.isEmpty())
            {
                l.low = 48;
                l.high = 72;
            }
            l.low -= 1;
            l.high += 1;
        }
        else if (lane == melodyLane)
        {
            l.low = melody.isEmpty() ? 55 : melody.lowestPitch;
            l.high = melody.isEmpty() ? 79 : melody.highestPitch;
        }
        else
        {
            l.low = 36;
            l.high = 47;
        }

        lanes.push_back (l);
    }
}

float PianoRoll::playheadX (double step) const
{
    return xForStep (step);
}

void PianoRoll::setPlayhead (double step)
{
    if (std::abs (step - playhead) < 0.01)
        return;

    // Zoomed in: turn the page when the line runs off the edge
    if (zoom > 1 && step >= 0.0 && (step < viewStart || step >= viewStart + visibleSteps()))
    {
        playhead = step;
        setViewStart (std::floor (step / visibleSteps()) * visibleSteps());
        repaint();
        return;
    }

    // Repaint just the thin strips where the line was and where it is now
    const auto strip = [this] (double s) {
        return juce::Rectangle<float> (playheadX (s) - 2.0f, 0.0f, 4.0f, (float) getHeight()).getSmallestIntegerContainer();
    };
    if (playhead >= 0.0)
        repaint (strip (playhead));
    playhead = step;
    if (playhead >= 0.0)
        repaint (strip (playhead));
}

void PianoRoll::setSelectedChord (int index)
{
    if (selectedChord != index)
    {
        selectedChord = index;
        repaint();
    }
}

int PianoRoll::chordAt (juce::Point<int> position) const
{
    bool inChords = chordStripArea.withTop (barNumberArea.getY()).contains (position);
    for (const auto& l : lanes)
        if (l.lane == chordsLane && l.bounds.withTrimmedLeft (gutterWidth).contains (position))
            inChords = true;

    if (! inChords || chordStripArea.getWidth() <= 0)
        return -1;

    if (position.x < chordStripArea.getX())
        return -1;
    const int step = (int) stepForX ((float) position.x);
    for (size_t i = 0; i < chords.chords.size(); ++i)
        if (step >= chords.chords[i].start && step < chords.chords[i].start + chords.chords[i].length)
            return (int) i;
    return -1;
}

juce::String PianoRoll::getTooltip()
{
    const auto mouse = getMouseXYRelative();

    const int bar = melodyBarAt (mouse);
    if (bar >= 0)
        return melody.isBarLocked (bar) ? "Bar " + juce::String (bar + 1) + " is locked: New melody keeps it. Click to unlock"
                                        : "Click to lock bar " + juce::String (bar + 1) + ": New melody keeps it. Drag to drop the melody into your DAW";

    if (chordStripArea.contains (mouse))
    {
        const int index = chordAt (mouse);
        if (index >= 0 && Chords::isBorrowed (chords.chords[(size_t) index], chords.settings.key, chords.scale))
            return "Twist: " + Chords::name (chords.chords[(size_t) index]) + " is borrowed from outside the key";
        return {};
    }

    if (chords.isEmpty() || chords.edited || chords.feel.isEmpty() || ! titleArea.contains (mouse))
        return {};
    return chords.patternName + ": " + chords.feel.toLowerCase();
}

int PianoRoll::melodyBarAt (juce::Point<int> position) const
{
    if (melody.isEmpty() || laneAt (position) != melodyLane || position.x < chordStripArea.getX() || chordStripArea.getWidth() <= 0)
        return -1;
    const int step = (int) stepForX ((float) position.x);
    const int bar = step / Engine::stepsPerBar;
    return bar < melody.totalSteps() / Engine::stepsPerBar ? bar : -1;
}

void PianoRoll::mouseUp (const juce::MouseEvent& e)
{
    if (e.mouseWasDraggedSinceMouseDown())
        return;

    const int bar = melodyBarAt (e.getPosition());
    if (bar >= 0)
    {
        if (onMelodyBarClicked != nullptr)
            onMelodyBarClicked (bar);
        return;
    }

    if (onChordClicked != nullptr)
        onChordClicked (chordAt (e.getPosition()));
}

int PianoRoll::laneAt (juce::Point<int> position) const
{
    for (const auto& l : lanes)
        if (l.bounds.contains (position))
            return l.lane;
    return -1;
}

void PianoRoll::mouseMove (const juce::MouseEvent& e)
{
    if (chordStripArea.withTop (barNumberArea.getY()).contains (e.getPosition()) && chordAt (e.getPosition()) >= 0)
    {
        setMouseCursor (juce::MouseCursor::PointingHandCursor); // click a chord name to edit it
        return;
    }

    const int lane = laneAt (e.getPosition());
    setMouseCursor (lane >= 0 && laneHasNotes (lane) ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::NormalCursor);
}

void PianoRoll::mouseDrag (const juce::MouseEvent& e)
{
    if (e.getDistanceFromDragStart() <= 6 || onDragLane == nullptr)
        return;

    const int lane = laneAt (e.getMouseDownPosition());
    if (lane >= 0 && laneHasNotes (lane))
        onDragLane (lane);
}

void PianoRoll::paint (juce::Graphics& g)
{
    g.setColour (panel);
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 8.0f);

    const float stepWidth = (float) (chordStripArea.getWidth() / visibleSteps());
    auto stepX = [&] (int step) { return xForStep (step); };

    // Bar numbers (only what's on screen when zoomed in)
    {
        juce::Graphics::ScopedSaveState clip (g);
        g.reduceClipRegion (barNumberArea);
        g.setFont (juce::Font (juce::FontOptions (11.0f)));
        g.setColour (juce::Colours::white.withAlpha (0.45f));
        for (int bar = 0; bar * Engine::stepsPerBar < totalSteps; ++bar)
            g.drawText (juce::String (bar + 1),
                juce::Rectangle<float> (stepX (bar * Engine::stepsPerBar) + 3.0f, (float) barNumberArea.getY(), 30.0f, (float) barNumberArea.getHeight()),
                juce::Justification::centredLeft,
                false);
    }

    // What the progression is: its numerals and name, e.g. "vi-IV-I-V | Minor start"
    if (! chords.isEmpty())
    {
        g.setColour (chordColour.brighter (0.35f));
        g.setFont (juce::Font (juce::FontOptions (14.0f)));
        g.drawFittedText (Chords::describe (chords), titleArea, juce::Justification::centredLeft, 1, 0.75f);
    }

    // Chord names along the top, each with its numeral underneath when there's room
    // (clipped to what's on screen when zoomed in)
    {
        juce::Graphics::ScopedSaveState clip (g);
        g.reduceClipRegion (chordStripArea);

        for (size_t i = 0; i < chords.chords.size(); ++i)
        {
            const auto& chord = chords.chords[i];
            const bool isSelected = (int) i == selectedChord;
            juce::Rectangle<float> box (stepX (chord.start), (float) chordStripArea.getY(), (float) chord.length * stepWidth, (float) chordStripArea.getHeight());
            box = box.reduced (1.5f, 1.0f);
            g.setColour (chordColour.withAlpha (isSelected ? 0.6f : 0.22f));
            g.fillRoundedRectangle (box, 4.0f);
            if (isSelected)
            {
                g.setColour (juce::Colours::white);
                g.drawRoundedRectangle (box, 4.0f, 1.5f);
            }
            auto text = box.toNearestInt().reduced (4, 1);
            if (box.getWidth() >= 30.0f)
            {
                g.setColour (juce::Colours::white.withAlpha (0.55f));
                g.setFont (juce::Font (juce::FontOptions (11.0f)));
                g.drawFittedText (Chords::numeral (chord, chords.settings.key), text.removeFromBottom (13), juce::Justification::centred, 1, 0.7f);
            }
            g.setColour (juce::Colours::white.withAlpha (0.9f));
            g.setFont (juce::Font (juce::FontOptions (13.0f, juce::Font::bold)));
            g.drawFittedText (Chords::name (chord), text, juce::Justification::centred, 1, 0.7f);

            // Locked: New chords keeps it
            if (chord.locked && box.getWidth() >= 18.0f)
                drawPadlock (g, { box.getX() + 4.0f, box.getY() + 3.0f }, juce::Colours::white.withAlpha (0.85f));

            // A twist: a chord borrowed from outside the key
            if (box.getWidth() >= 18.0f && Chords::isBorrowed (chord, chords.settings.key, chords.scale))
            {
                juce::Path star;
                star.addStar ({ box.getRight() - 6.5f, box.getY() + 6.5f }, 5, 2.0f, 4.5f);
                g.setColour (twistColour);
                g.fillPath (star);
            }
        }
    }

    if (lanes.empty())
    {
        g.setColour (juce::Colours::white.withAlpha (0.35f));
        g.setFont (juce::Font (juce::FontOptions (15.0f)));
        g.drawText ("All lanes are hidden: switch one back on above", getLocalBounds(), juce::Justification::centred, false);
        return;
    }

    for (const auto& l : lanes)
        paintLane (g, l);

    // Where the preview is playing
    if (playhead >= 0.0 && playhead < (double) totalSteps
        && playheadX (playhead) >= (float) chordStripArea.getX() && playheadX (playhead) <= (float) chordStripArea.getRight())
    {
        const float x = playheadX (playhead);
        const float bottom = (float) lanes.back().bounds.getBottom();
        g.setColour (juce::Colours::white.withAlpha (0.8f));
        g.drawLine (x, (float) chordStripArea.getY(), x, bottom, 1.5f);
    }
}

void PianoRoll::paintLane (juce::Graphics& g, const LaneArea& l) const
{
    const auto colour = laneColour (l.lane);
    auto grid = l.bounds.withTrimmedLeft (gutterWidth);
    const float stepWidth = (float) (grid.getWidth() / visibleSteps());
    const int rows = l.high - l.low + 1;
    const float rowHeight = (float) grid.getHeight() / (float) rows;
    auto rowTop = [&] (int pitch) { return (float) grid.getBottom() - (float) (pitch - l.low + 1) * rowHeight; };
    auto stepX = [&] (int step) { return xForStep (step); }; // grid and chord strip line up

    g.setColour (laneBackground);
    g.fillRoundedRectangle (l.bounds.toFloat(), 6.0f);

    // Lane name, in its colour
    g.setColour (colour);
    g.setFont (juce::Font (juce::FontOptions (12.0f, juce::Font::bold)));
    g.drawText (laneNames[l.lane], l.bounds.withWidth (gutterWidth).reduced (8, 4).removeFromTop (16), juce::Justification::topLeft, false);

    // Rows: in-scale notes shaded, roots more, with root names in the gutter
    const int key = chords.isEmpty() ? melody.settings.key : chords.settings.key;
    const int scale = chords.isEmpty() ? melody.scale : chords.scale;
    const bool hasIdea = ! chords.isEmpty() || ! melody.isEmpty();

    g.setFont (juce::Font (juce::FontOptions (10.0f)));
    for (int pitch = l.low; pitch <= l.high && hasIdea; ++pitch)
    {
        const bool isRoot = ((pitch - key) % 12 + 12) % 12 == 0;
        if (! isRoot && ! Engine::isInScale (pitch, key, scale))
            continue;

        juce::Rectangle<float> row ((float) grid.getX(), rowTop (pitch), (float) grid.getWidth(), rowHeight);
        g.setColour (juce::Colours::white.withAlpha (isRoot ? 0.08f : 0.03f));
        g.fillRect (row.reduced (0.0f, 0.5f));

        if (isRoot && rowHeight >= 7.0f && row.getCentreY() > (float) l.bounds.getY() + 22.0f)
        {
            g.setColour (juce::Colours::white.withAlpha (0.5f));
            g.drawText (noteNames[(pitch % 12 + 12) % 12],
                juce::Rectangle<float> ((float) l.bounds.getX() + 8.0f, row.getCentreY() - 6.0f, (float) gutterWidth - 12.0f, 12.0f),
                juce::Justification::centredRight,
                false);
        }
    }

    // Everything from here is clipped to the grid, so zoomed-in notes don't run into the gutter
    juce::Graphics::ScopedSaveState clip (g);
    g.reduceClipRegion (grid);

    // Beat and bar lines
    for (int step = 0; step <= totalSteps; step += 4)
    {
        const bool isBar = step % Engine::stepsPerBar == 0;
        g.setColour (juce::Colours::white.withAlpha (isBar ? 0.20f : 0.05f));
        g.drawVerticalLine (juce::roundToInt (stepX (step)), (float) grid.getY(), (float) grid.getBottom());
    }

    // The notes
    auto drawNote = [&] (int start, int length, int pitch, float alpha) {
        if (pitch < l.low || pitch > l.high)
            return;
        juce::Rectangle<float> r (stepX (start), rowTop (pitch), (float) length * stepWidth, rowHeight);
        g.setColour (colour.withAlpha (alpha));
        g.fillRoundedRectangle (r.reduced (1.0f, 0.5f), 2.5f);
    };

    if (l.lane == chordsLane)
    {
        for (size_t i = 0; i < chords.chords.size(); ++i)
            for (int pitch : chords.chords[i].voicing)
                drawNote (chords.chords[i].start, chords.chords[i].length, pitch, selectedChord < 0 || (int) i == selectedChord ? 0.8f : 0.4f);
    }
    else if (l.lane == melodyLane)
    {
        // Locked bars: shaded, with a padlock
        for (int bar : melody.lockedBars)
        {
            const float x = stepX (bar * Engine::stepsPerBar);
            g.setColour (juce::Colours::white.withAlpha (0.07f));
            g.fillRect (juce::Rectangle<float> (x, (float) grid.getY(), stepX ((bar + 1) * Engine::stepsPerBar) - x, (float) grid.getHeight()));
            drawPadlock (g, { x + 4.0f, (float) grid.getY() + 3.0f }, colour.brighter (0.3f));
        }

        for (const auto& note : melody.notes)
            drawNote (note.start, note.length, note.pitch, 0.55f + 0.45f * (float) note.velocity / 127.0f);
    }
    else
    {
        for (const auto& note : bass)
            drawNote (note.start, note.length, note.pitch, 0.8f);
    }

    // An empty lane says how to fill it
    if (! laneHasNotes (l.lane))
    {
        const char* message = l.lane == chordsLane ? "Press New chords" : l.lane == melodyLane ? "Press New melody" : "The bass comes from the chords";
        g.setColour (juce::Colours::white.withAlpha (0.3f));
        g.setFont (juce::Font (juce::FontOptions (13.0f)));
        g.drawText (message, grid, juce::Justification::centred, false);
    }
}
