#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include "ChordEngine.h"

// The preview sound (stage 8): plays the idea with one simple tone, looped. Either on
// its own at the song's tempo (Play), or in time with the DAW when it plays (With DAW).
// Hidden lanes are muted.
namespace Preview
{
    enum Lane { chordsLane = 0, melodyLane = 1, bassLane = 2 };

    // The idea as note-ons and note-offs by 16th step. Built on the message thread
    // whenever the idea changes; only read on the audio thread.
    struct Sequence
    {
        struct Event
        {
            int pitch = 60;
            int lane = 0;
            float velocity = 0.0f; // 0 to 1, already balanced between the lanes
        };

        int totalSteps = 0; // the loop: the longer of the chords and the melody
        std::vector<std::vector<Event>> ons, offs;
    };

    std::shared_ptr<const Sequence> makeSequence (const Engine::Melody&, const Chords::Progression&);

    class Player
    {
    public:
        Player();

        void prepare (double sampleRate, int maxBlockSize);

        // Message thread: what to play from now on
        void setSequence (std::shared_ptr<const Sequence>);

        // Audio thread. Adds the preview for this block into the buffer, starting at
        // startStep (16th steps since the start of the song or of Play; the idea loops).
        // A jump (a restart, a DAW locate) silences what was playing first.
        // Returns where in the idea the block started, for the moving line.
        double render (juce::AudioBuffer<float>&, double startStep, double stepsPerSample,
                       const std::array<bool, 3>& lanesOn, int melodyShift);

        // Audio thread: let everything ring out (stop, or a different mode)
        void stop();

        // Audio thread, while not playing: the last notes' tails, nothing new
        void renderTail (juce::AudioBuffer<float>&);

    private:
        juce::Synthesiser synth;
        juce::MidiBuffer midi;

        juce::SpinLock lock;
        std::shared_ptr<const Sequence> pending, current;

        double expectedStep = -1.0; // where the last block ended; -1 = not playing
        juce::int64 lastFired = -1; // the last step whose notes were sent
        std::array<bool, 3> lastLanes { true, true, true };
        int lastShift = 0;
    };
}
