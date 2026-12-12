#include "Preview.h"

namespace Preview
{
    namespace
    {
        // The one simple tone: a sine with a touch of its 2nd and 3rd harmonics, so the
        // bass still comes through on laptop speakers. Short attack, gentle release.
        struct ToneSound : juce::SynthesiserSound
        {
            bool appliesToNote (int) override { return true; }
            bool appliesToChannel (int) override { return true; }
        };

        class ToneVoice : public juce::SynthesiserVoice
        {
        public:
            bool canPlaySound (juce::SynthesiserSound* sound) override { return dynamic_cast<ToneSound*> (sound) != nullptr; }

            void startNote (int note, float velocity, juce::SynthesiserSound*, int) override
            {
                phase = 0.0;
                delta = juce::MathConstants<double>::twoPi * juce::MidiMessage::getMidiNoteInHertz (note) / getSampleRate();
                level = 0.15f * velocity;
                envelope.setSampleRate (getSampleRate());
                envelope.setParameters ({ 0.005f, 0.2f, 0.6f, 0.12f });
                envelope.noteOn();
            }

            void stopNote (float, bool allowTailOff) override
            {
                if (allowTailOff)
                {
                    envelope.noteOff();
                }
                else
                {
                    envelope.reset();
                    clearCurrentNote();
                }
            }

            void pitchWheelMoved (int) override {}
            void controllerMoved (int, int) override {}

            void renderNextBlock (juce::AudioBuffer<float>& output, int startSample, int numSamples) override
            {
                if (getCurrentlyPlayingNote() < 0)
                    return;

                for (int i = 0; i < numSamples; ++i)
                {
                    const auto p = (float) phase;
                    const float sample = (std::sin (p) + 0.25f * std::sin (2.0f * p) + 0.1f * std::sin (3.0f * p)) * level * envelope.getNextSample();
                    phase += delta;
                    if (phase >= juce::MathConstants<double>::twoPi)
                        phase -= juce::MathConstants<double>::twoPi;

                    for (int channel = 0; channel < output.getNumChannels(); ++channel)
                        output.addSample (channel, startSample + i, sample);

                    if (! envelope.isActive())
                    {
                        clearCurrentNote();
                        break;
                    }
                }
            }

        private:
            juce::ADSR envelope;
            double phase = 0.0, delta = 0.0;
            float level = 0.0f;
        };

        // Each lane on its own MIDI channel, so the same note in two lanes never cuts itself off
        int channelFor (int lane) { return lane + 1; }
    }

    std::shared_ptr<const Sequence> makeSequence (const Engine::Melody& melody, const Chords::Progression& chords)
    {
        auto sequence = std::make_shared<Sequence>();
        const int total = juce::jmax (melody.isEmpty() ? 0 : melody.totalSteps(), chords.isEmpty() ? 0 : chords.totalSteps());
        sequence->totalSteps = total;
        if (total <= 0)
            return sequence;

        sequence->ons.resize ((size_t) total);
        sequence->offs.resize ((size_t) total);

        // Chords sit back, the melody leads, the bass a little under it
        const auto add = [&] (const std::vector<Engine::Note>& notes, int lane, float gain) {
            for (const auto& note : notes)
            {
                if (note.start < 0 || note.start >= total)
                    continue;
                const float velocity = juce::jlimit (0.05f, 1.0f, (float) note.velocity / 127.0f * gain);
                sequence->ons[(size_t) note.start].push_back ({ note.pitch, lane, velocity });
                sequence->offs[(size_t) ((note.start + juce::jmax (1, note.length)) % total)].push_back ({ note.pitch, lane, 0.0f });
            }
        };
        add (Chords::chordNotes (chords), Lane::chordsLane, 0.6f);
        add (melody.notes, Lane::melodyLane, 1.0f);
        add (Chords::bassNotes (chords), Lane::bassLane, 0.8f);
        return sequence;
    }

    Player::Player()
    {
        for (int i = 0; i < 24; ++i)
            synth.addVoice (new ToneVoice());
        synth.addSound (new ToneSound());
    }

    void Player::prepare (double sampleRate, int maxBlockSize)
    {
        synth.setCurrentPlaybackSampleRate (sampleRate);
        midi.ensureSize ((size_t) juce::jmax (4096, maxBlockSize * 4));
        outgoing.ensureSize ((size_t) juce::jmax (4096, maxBlockSize * 4));
        stop();
    }

    // The MIDI out is one channel, so two lanes can share a pitch: it starts when the first
    // one does and ends when the last one does
    void Player::sendOn (int lane, int pitch, float velocity, int sample)
    {
        auto& isHeld = held[(size_t) lane][(size_t) pitch];
        if (isHeld)
            return;
        isHeld = true;
        if (sounding[(size_t) pitch]++ == 0)
            outgoing.addEvent (juce::MidiMessage::noteOn (1, pitch, velocity), sample);
    }

    void Player::sendOff (int lane, int pitch, int sample)
    {
        auto& isHeld = held[(size_t) lane][(size_t) pitch];
        if (! isHeld)
            return; // never sent (playback started part-way through it)
        isHeld = false;
        if (--sounding[(size_t) pitch] == 0)
            outgoing.addEvent (juce::MidiMessage::noteOff (1, pitch), sample);
    }

    void Player::endAllSent (int sample)
    {
        for (auto& lane : held)
            lane.fill (false);
        for (int pitch = 0; pitch < 128; ++pitch)
            if (sounding[(size_t) pitch] > 0)
            {
                sounding[(size_t) pitch] = 0;
                outgoing.addEvent (juce::MidiMessage::noteOff (1, pitch), sample);
            }
    }

    void Player::setSequence (std::shared_ptr<const Sequence> sequence)
    {
        const juce::SpinLock::ScopedLockType scoped (lock);
        pending = std::move (sequence);
    }

    void Player::stop()
    {
        synth.allNotesOff (0, true);
        expectedStep = -1.0;
        lastFired = -1;
        endSentNext = true;
    }

    void Player::renderTail (juce::AudioBuffer<float>& buffer, bool tone)
    {
        outgoing.clear();
        if (endSentNext)
        {
            endAllSent (0);
            endSentNext = false;
        }

        midi.clear();
        synth.renderNextBlock (buffer, midi, 0, buffer.getNumSamples());
        if (! tone)
            buffer.clear();
    }

    double Player::render (juce::AudioBuffer<float>& buffer, double startStep, double stepsPerSample,
                           const std::array<bool, 3>& lanesOn, int melodyShift, bool tone)
    {
        outgoing.clear();
        if (endSentNext)
        {
            endAllSent (0);
            endSentNext = false;
        }

        // A new idea: let the old one's notes ring out, carry on from here with the new one
        {
            const juce::SpinLock::ScopedTryLockType scoped (lock);
            if (scoped.isLocked() && pending != current)
            {
                current = pending;
                synth.allNotesOff (0, true);
                endAllSent (0);
            }
        }

        // A jump (start, restart, the DAW moved): silence, and start from here
        if (expectedStep < 0.0 || std::abs (startStep - expectedStep) > 0.5)
        {
            synth.allNotesOff (0, true);
            endAllSent (0);
            lastFired = (juce::int64) std::ceil (startStep) - 1;
        }

        // A lane switched off, or the Octave changed: stop those notes now
        // (the MIDI out can't tell lanes apart, so it ends everything; the next notes carry on)
        bool endSent = false;
        for (int lane = 0; lane < 3; ++lane)
            if (lastLanes[(size_t) lane] != lanesOn[(size_t) lane])
            {
                synth.allNotesOff (channelFor (lane), true);
                endSent = true;
            }
        if (melodyShift != lastShift)
        {
            synth.allNotesOff (channelFor (Lane::melodyLane), true);
            endSent = true;
        }
        if (endSent)
            endAllSent (0);
        lastLanes = lanesOn;
        lastShift = melodyShift;

        const int numSamples = buffer.getNumSamples();
        const double endStep = startStep + numSamples * stepsPerSample;
        expectedStep = endStep;
        midi.clear();

        const int total = current != nullptr ? current->totalSteps : 0;
        if (total > 0 && stepsPerSample > 0.0)
        {
            for (auto step = juce::jmax (lastFired + 1, (juce::int64) std::ceil (startStep)); (double) step < endStep; ++step)
            {
                const int sample = juce::jlimit (0, numSamples - 1, (int) (((double) step - startStep) / stepsPerSample));
                const auto local = (size_t) (((step % total) + total) % total);

                const auto pitchOf = [melodyShift] (const Sequence::Event& e) {
                    return juce::jlimit (0, 127, e.pitch + (e.lane == Lane::melodyLane ? 12 * melodyShift : 0));
                };

                for (const auto& e : current->offs[local])
                {
                    midi.addEvent (juce::MidiMessage::noteOff (channelFor (e.lane), pitchOf (e)), sample);
                    sendOff (e.lane, pitchOf (e), sample);
                }
                for (const auto& e : current->ons[local])
                    if (lanesOn[(size_t) e.lane])
                    {
                        midi.addEvent (juce::MidiMessage::noteOn (channelFor (e.lane), pitchOf (e), e.velocity), sample);
                        sendOn (e.lane, pitchOf (e), e.velocity, sample);
                    }
                lastFired = step;
            }
        }

        synth.renderNextBlock (buffer, midi, 0, numSamples);
        if (! tone)
            buffer.clear();

        if (total <= 0)
            return -1.0;
        return std::fmod (std::fmod (startStep, (double) total) + (double) total, (double) total);
    }
}
