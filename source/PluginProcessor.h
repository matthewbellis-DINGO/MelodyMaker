#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "Params.h"
#include "MelodyEngine.h"
#include "ChordEngine.h"
#include "TopLine.h"
#include "Preview.h"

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
    void setChordLocked (int index, bool locked); // New chords keeps locked chords (stage 9)
    bool copyLoop (bool everything);          // Copy loop: the loop once more, or everything again

    void generateMelody();                    // a new seed: over the chords when there are some (stage 7), else on its own; locked bars stay
    void toggleMelodyBarLock (int bar);       // New melody keeps locked bars note for note (stage 9)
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

    // Preview sound (stage 8). Play loops the idea on its own at the song's tempo;
    // With DAW (saved with the project) plays it in time whenever the DAW plays.
    void setPreviewPlaying (bool shouldPlay);
    bool isPreviewPlaying() const { return previewPlaying.load(); }
    void setPlayWithDaw (bool shouldFollow) { playWithDaw.store (shouldFollow); }
    bool isPlayWithDaw() const { return playWithDaw.load(); }
    double getPreviewStep() const { return previewStep.load(); } // where it's playing in the idea, -1 = silent

    // The built-in tone (saved). The preview always goes out as MIDI too, so a synth after
    // the plugin on the same track (4OSC, say) can play it: then the tone can go off.
    void setPreviewTone (bool on) { previewTone.store (on); }
    bool isPreviewTone() const { return previewTone.load(); }

    // Undo and redo (stage 10): every change to the idea (New chords / melody, chord edits,
    // swaps, locks, Copy loop, loading a favourite). The settings have the DAW's own undo.
    bool canUndo() const;
    bool canRedo() const;
    void undo();
    void redo();

    // Favourites (stage 10): ideas saved as files in Documents\Melody Maker\Favourites, so
    // any project can load them. Saved under the idea's name, replacing one with that name.
    static juce::File favouritesFolder();
    static void useFavouritesFolder (const juce::File& folder); // tests: somewhere else (an empty File = the usual place)
    static juce::Array<juce::File> getFavourites();            // sorted by name
    static juce::File favouriteFile (const juce::String& name); // where that name saves to
    bool saveFavourite();
    bool loadFavourite (const juce::File&);                     // undoable; the settings follow the idea

    // The window's size, saved with the project (stage 10)
    juce::Point<int> getEditorSize() const { return { editorWidth.load(), editorHeight.load() }; }
    void setEditorSize (int width, int height) { editorWidth.store (width); editorHeight.store (height); }

    juce::ChangeBroadcaster ideaChanged;      // tells the window to redraw

private:
    static juce::ValueTree melodyToTree (const Engine::Melody&);
    static Engine::Melody treeToMelody (const juce::ValueTree&);
    // Applies an edit, revoices, tells the window and the DAW. Copies don't count as edits,
    // so the progression keeps its name.
    void chordsEdited (std::function<void (Chords::Progression&)> edit, bool marksEdited = true);
    static juce::ValueTree chordsToTree (const Chords::Progression&);
    void rebuildPreview(); // after any change to the idea

    struct Snapshot
    {
        Engine::Melody melody;
        Chords::Progression progression;
        juce::String name;
    };
    void remember (Snapshot before);             // a change is coming: keep this for Undo (melodyLock held)
    void remember() { remember ({ melody, progression, melodyName }); }
    void ideaUpdated();                          // after a change: the preview, the window and the DAW
    void applySettings (const Engine::Settings&); // the settings controls follow a loaded idea
    std::vector<Snapshot> undoStack, redoStack;  // guarded by melodyLock
    std::atomic<int> editorWidth { 880 }, editorHeight { 720 };
    static Chords::Progression treeToChords (const juce::ValueTree&);

    Engine::Melody melody;
    Chords::Progression progression;
    juce::String melodyName;
    juce::CriticalSection melodyLock;
    std::atomic<double> hostBpm { 120.0 };
    std::array<std::atomic<bool>, 3> laneVisible { true, true, true }; // read by the preview, on the audio thread

    Preview::Player player;
    std::atomic<bool> previewPlaying { false }, playWithDaw { true }, restartPreview { false }, previewTone { true };
    std::atomic<double> previewStep { -1.0 };
    double freeStep = 0.0; // Play's own position, in 16th steps (audio thread)
    int lastMode = 0;      // 0 silent, 1 Play, 2 with the DAW (audio thread)

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PluginProcessor)
};
