#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "Params.h"
#include "MelodyEngine.h"
#include "ChordEngine.h"
#include "TopLine.h"

class PluginProcessor : public juce::AudioProcessor
{
public:
    PluginProcessor();
    ~PluginProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;

    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override;

    const juce::String getName() const override;

    bool acceptsMidi() const override;
    bool producesMidi() const override;
    bool isMidiEffect() const override;
    double getTailLengthSeconds() const override;

    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int index, const juce::String& newName) override;

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // All of the plugin's settings (see Params.h). Saved with the DAW project.
    juce::AudioProcessorValueTreeState apvts { *this, nullptr, "MelodyMakerState", Params::createLayout() };

    //==============================================================================
    // The idea: a chord progression and a melody. Both are saved with the DAW project.
    void generateChords();                    // a new progression with the current settings
    Chords::Progression getProgression() const;

    // Chord editor. Each keeps the chords back to back and revoices them smoothly.
    void startBlankChords();                  // just the key's home chord, to build on
    void setChord (int index, const Chords::Chord& chord);
    void addChordAfter (int index);           // the home chord, as long as the chord before it
    void duplicateChord (int index);
    void deleteChord (int index);
    bool copyLoop (bool everything);          // Copy loop: the loop once more, or everything again

    void generateMelody();                    // a new seed: over the chords when there are some (stage 7), else on its own
    Engine::Melody getMelody() const;         // a copy, safe to call from any thread
    Engine::Settings currentSettings() const; // what Generate would use right now
    int octaveShift() const;                  // the Octave setting, -3 to +3

    // The idea's name: used for the dragged clips. New chords or New melody resets it to autoName().
    juce::String getMelodyName() const;
    void setMelodyName (const juce::String& newName);
    static juce::String autoName (const Engine::Settings&, int scale, juce::int64 seed); // e.g. "Melody Maker A Phrygian 48213"
    static juce::String autoName (const Engine::Melody&);

    // Which lanes (0 chords, 1 melody, 2 bass) the window shows. Saved with the project.
    bool isLaneVisible (int lane) const { return lane >= 0 && lane < 3 && laneVisible[(size_t) lane]; }
    void setLaneVisible (int lane, bool visible);

    // The project's tempo, as last reported by the DAW (120 until it says otherwise)
    double getHostBpm() const { return hostBpm.load(); }

    juce::ChangeBroadcaster ideaChanged;      // tells the window to redraw

private:
    static juce::ValueTree melodyToTree (const Engine::Melody&);
    static Engine::Melody treeToMelody (const juce::ValueTree&);
    // Applies an edit, revoices, tells the window and the DAW. Copies don't count as edits,
    // so the progression keeps its name.
    void chordsEdited (std::function<void (Chords::Progression&)> edit, bool marksEdited = true);
    static juce::ValueTree chordsToTree (const Chords::Progression&);
    static Chords::Progression treeToChords (const juce::ValueTree&);

    Engine::Melody melody;
    Chords::Progression progression;
    juce::String melodyName;
    juce::CriticalSection melodyLock;
    std::atomic<double> hostBpm { 120.0 };
    std::array<bool, 3> laneVisible { true, true, true };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PluginProcessor)
};
