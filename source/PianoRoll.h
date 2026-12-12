#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "ChordEngine.h"

// Draws the idea as three stacked lanes, so the parts never overlap:
// chords on top, the melody in the middle, the bass at the bottom. Above them, the chord
// strip: the progression's numerals and name, then each chord's name and numeral.
// Hidden lanes give their space to the others. Dragging a lane drags that part out.
class PianoRoll : public juce::Component,
                  public juce::TooltipClient,
                  private juce::ScrollBar::Listener
{
public:
    enum Lane { chordsLane = 0, melodyLane = 1, bassLane = 2, numLanes = 3 };

    PianoRoll();

    void setIdea (const Engine::Melody& newMelody, const Chords::Progression& newChords);
    void setLaneVisible (int lane, bool visible);

    std::function<void (int lane)> onDragLane;
    std::function<void (int chordIndex)> onChordClicked; // -1 = clicked away from the chords
    std::function<void (int bar)> onMelodyBarClicked;    // a click on the melody lane: lock or unlock that bar

    void setSelectedChord (int index);
    void setPlayhead (double step); // where the preview is playing, in 16th steps; -1 = not playing

    void paint (juce::Graphics&) override;
    void resized() override { updateLayout(); }
    void mouseMove (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    juce::String getTooltip() override; // the progression's feel, over its name
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

    // Zoom (stage 10): 1 shows the whole idea; 2, 4, 8, 16 show less of it, larger, with a
    // scrollbar. The - and + buttons, or Ctrl + mouse wheel. While playing it follows the line.
    void setZoom (int newZoom, double aroundStep = -1.0);
    int getZoom() const { return zoom; }

private:
    struct LaneArea
    {
        int lane = 0;
        juce::Rectangle<int> bounds; // the whole lane, gutter included
        int low = 0, high = 0;       // the pitch range it shows
    };

    void updateLayout();
    bool laneHasNotes (int lane) const;
    int laneAt (juce::Point<int> position) const;
    int chordAt (juce::Point<int> position) const; // in the chord strip or the chords lane
    int melodyBarAt (juce::Point<int> position) const; // in the melody lane, -1 elsewhere
    void paintLane (juce::Graphics&, const LaneArea&) const;

    Engine::Melody melody;
    Chords::Progression chords;
    std::vector<Engine::Note> bass;
    bool visible[numLanes] { true, true, true };

    std::vector<LaneArea> lanes;
    juce::Rectangle<int> titleArea, barNumberArea, chordStripArea;
    int totalSteps = 64;
    int selectedChord = -1;
    double playhead = -1.0;
    float playheadX (double step) const;

    // Zoom: which steps are on screen, and where each step is drawn
    void scrollBarMoved (juce::ScrollBar*, double newRangeStart) override;
    void setViewStart (double step);
    void updateZoomControls();
    int maxZoom() const;
    double visibleSteps() const;
    float xForStep (double step) const;
    double stepForX (float x) const;

    juce::TextButton zoomOutButton, zoomInButton { "+" };
    juce::ScrollBar scrollBar { false };
    int zoom = 1;
    double viewStart = 0.0;
    float wheelZoom = 0.0f; // Ctrl + wheel adds up small trackpad moves before zooming

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PianoRoll)
};
