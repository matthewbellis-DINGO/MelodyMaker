#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include "ChordEngine.h"

// The preview sound (stage 8): plays the idea with one simple tone, looped. Either on
// its own at the song's tempo (Play), or in time with the DAW when it plays (With DAW).
// Hidden lanes are muted. The same notes also go out as MIDI on channel 1, so a synth
// after the plugin on the same track (4OSC, say) can play them; every note sent is also
// ended, even on a stop or a jump, so nothing hangs.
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
        // tone = false: no sound of its own, MIDI only.
        double render (juce::AudioBuffer<float>&, double startStep, double stepsPerSample,
                       const std::array<bool, 3>& lanesOn, int melodyShift, bool tone = true);

        // Audio thread: let everything ring out (stop, or a different mode)
        void stop();

        // Audio thread, while not playing: the last notes' tails, nothing new
        void renderTail (juce::AudioBuffer<float>&, bool tone = true);

        // Audio thread: this block's MIDI for the next plugin (after render or renderTail)
        const juce::MidiBuffer& midiOut() const { return outgoing; }

    private:
        void sendOn (int lane, int pitch, float velocity, int sample);
        void sendOff (int lane, int pitch, int sample);
        void endAllSent (int sample); // a note-off for everything still sounding outside

        juce::Synthesiser synth;
        juce::MidiBuffer midi, outgoing;
        std::array<std::array<bool, 128>, 3> held {}; // which lane holds which pitch on the MIDI out
        std::array<int, 128> sounding {};             // how many lanes hold each pitch
        bool endSentNext = false;          // stop() asked: end the MIDI out's notes next block

        juce::SpinLock lock;
        std::shared_ptr<const Sequence> pending, current;

        double expectedStep = -1.0; // where the last block ended; -1 = not playing
        juce::int64 lastFired = -1; // the last step whose notes were sent
        std::array<bool, 3> lastLanes { true, true, true };
        int lastShift = 0;
    };
}
