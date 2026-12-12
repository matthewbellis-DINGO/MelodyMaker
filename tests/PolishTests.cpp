#include "helpers/test_helpers.h"
#include <PluginProcessor.h>
#include <catch2/catch_test_macros.hpp>

// Stage 10: undo and redo, favourites, the window's size

namespace
{
    std::vector<int> roots (const PluginProcessor& plugin)
    {
        std::vector<int> result;
        for (const auto& chord : plugin.getProgression().chords)
            result.push_back (chord.root * 10 + (int) chord.quality);
        return result;
    }
}

TEST_CASE ("Undo and redo step through every change to the idea", "[undo]")
{
    PluginProcessor plugin;
    CHECK (! plugin.canUndo());
    CHECK (! plugin.canRedo());

    plugin.generateChords();
    const auto first = roots (plugin);
    plugin.generateChords();
    const auto second = roots (plugin);
    plugin.generateMelody();
    const auto melody = plugin.getMelody().notes;

    plugin.undo(); // the melody goes
    CHECK (plugin.getMelody().isEmpty());
    CHECK (roots (plugin) == second);

    plugin.undo(); // back to the first chords
    CHECK (roots (plugin) == first);
    CHECK (plugin.canRedo());

    plugin.redo();
    plugin.redo();
    CHECK (roots (plugin) == second);
    CHECK ((plugin.getMelody().notes == melody));
    CHECK (! plugin.canRedo());

    // Chord edits, locks and melody bar locks are steps too
    auto chord = plugin.getProgression().chords[0];
    const int oldRoot = chord.root;
    chord.root = (chord.root + 5) % 12;
    plugin.setChord (0, chord);
    plugin.setChordLocked (1, true);
    plugin.toggleMelodyBarLock (0);

    plugin.undo();
    CHECK (plugin.getMelody().lockedBars.empty());
    plugin.undo();
    CHECK (! plugin.getProgression().chords[1].locked);
    plugin.undo();
    CHECK (plugin.getProgression().chords[0].root == oldRoot);

    // A new change after an undo clears the redo list
    plugin.generateChords();
    CHECK (! plugin.canRedo());
}

TEST_CASE ("Favourites save to a folder and load into any project", "[favourites]")
{
    const auto folder = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("MelodyMakerTestFavourites").getNonexistentSibling();
    PluginProcessor::useFavouritesFolder (folder);

    PluginProcessor original;
    if (auto* key = original.apvts.getParameter (Params::key))
        key->setValueNotifyingHost (key->convertTo0to1 (9.0f)); // A
    original.generateChords();
    original.generateMelody();
    original.setMelodyName ("Late night hook");
    REQUIRE (original.saveFavourite());

    const auto favourites = PluginProcessor::getFavourites();
    REQUIRE (favourites.size() == 1);
    CHECK (favourites[0].getFileNameWithoutExtension() == "Late night hook");

    PluginProcessor other; // another project, other settings
    REQUIRE (other.loadFavourite (favourites[0]));
    CHECK ((other.getProgression().chords == original.getProgression().chords));
    CHECK ((other.getMelody().notes == original.getMelody().notes));
    CHECK (other.getMelodyName() == "Late night hook");
    CHECK (other.currentSettings().key == 9); // the settings follow the idea

    other.undo(); // loading is undoable
    CHECK (other.getProgression().isEmpty());

    // Saving again under the same name replaces it
    original.generateMelody();
    original.setMelodyName ("Late night hook");
    REQUIRE (original.saveFavourite());
    CHECK (PluginProcessor::getFavourites().size() == 1);

    CHECK (! other.loadFavourite (folder.getChildFile ("missing.mmidea")));

    folder.deleteRecursively();
    PluginProcessor::useFavouritesFolder ({});
}

TEST_CASE ("The window's size is saved with the project", "[state]")
{
    PluginProcessor original;
    original.setEditorSize (1200, 900);

    juce::MemoryBlock saved;
    original.getStateInformation (saved);
    PluginProcessor reopened;
    reopened.setStateInformation (saved.getData(), (int) saved.getSize());
    CHECK (reopened.getEditorSize() == juce::Point<int> (1200, 900));
}
