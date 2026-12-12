#include "helpers/test_helpers.h"
#include <PluginProcessor.h>
#include <catch2/catch_test_macros.hpp>

namespace
{
    // Plain value of a setting: the list position for choices, 0-100 for busyness
    float get (PluginProcessor& plugin, const juce::String& id)
    {
        return plugin.apvts.getRawParameterValue (id)->load();
    }

    void set (PluginProcessor& plugin, const juce::String& id, float plainValue)
    {
        auto* param = plugin.apvts.getParameter (id);
        REQUIRE (param != nullptr);
        param->setValueNotifyingHost (param->convertTo0to1 (plainValue));
    }
}

TEST_CASE ("Settings start at the planned defaults", "[state]")
{
    PluginProcessor plugin;

    CHECK (Params::barChoices[(int) get (plugin, Params::bars)] == "4");
    CHECK (Params::keyChoices[(int) get (plugin, Params::key)] == "C");
    CHECK (Params::scaleChoices[(int) get (plugin, Params::scale)] == "From mood");
    CHECK (Params::moodChoices[(int) get (plugin, Params::mood)] == "Euphoric");
    CHECK (get (plugin, Params::busyness) == 50.0f);
    CHECK (Params::octaveChoices[(int) get (plugin, Params::octave)] == "0");
    CHECK (Params::styleChoices[(int) get (plugin, Params::style)] == "House");
    CHECK (Params::loopChoices[(int) get (plugin, Params::loopLength)] == "4");
    CHECK (get (plugin, Params::soul) == 0.0f);
    CHECK (plugin.getMelody().isEmpty());
}

TEST_CASE ("Settings survive saving and reopening", "[state]")
{
    PluginProcessor original;
    set (original, Params::bars, 3.0f);      // 16 bars
    set (original, Params::key, 9.0f);       // A
    set (original, Params::scale, 7.0f);     // Harmonic minor
    set (original, Params::mood, 1.0f);      // Dark
    set (original, Params::busyness, 80.0f); // 80%
    set (original, Params::octave, 5.0f);    // +2
    set (original, Params::style, 2.0f);     // Deep house
    set (original, Params::loopLength, 3.0f); // 8 chords
    set (original, Params::soul, 1.0f);      // Soul colour on

    // What the DAW does when it saves the project...
    juce::MemoryBlock saved;
    original.getStateInformation (saved);
    REQUIRE (saved.getSize() > 0);

    // ...and when it reopens it, into a fresh copy of the plugin
    PluginProcessor reopened;
    reopened.setStateInformation (saved.getData(), (int) saved.getSize());

    CHECK (Params::barChoices[(int) get (reopened, Params::bars)] == "16");
    CHECK (Params::keyChoices[(int) get (reopened, Params::key)] == "A");
    CHECK (Params::scaleChoices[(int) get (reopened, Params::scale)] == "Harmonic minor");
    CHECK (Params::moodChoices[(int) get (reopened, Params::mood)] == "Dark");
    CHECK (get (reopened, Params::busyness) == 80.0f);
    CHECK (Params::octaveChoices[(int) get (reopened, Params::octave)] == "+2");
    CHECK (Params::styleChoices[(int) get (reopened, Params::style)] == "Deep house");
    CHECK (Params::loopChoices[(int) get (reopened, Params::loopLength)] == "8");
    CHECK (get (reopened, Params::soul) == 1.0f);

    const auto settings = reopened.currentSettings();
    CHECK (settings.style == 2);
    CHECK (settings.loopLength == 8);
    CHECK (settings.soul);
}

TEST_CASE ("Style, Loop and Soul colour change the chords, not the melody", "[state][chords][melody]")
{
    PluginProcessor plugin;
    plugin.generateMelody();
    const auto melody = plugin.getMelody();

    set (plugin, Params::style, 3.0f);      // Trance
    set (plugin, Params::loopLength, 0.0f); // 1 chord
    set (plugin, Params::soul, 1.0f);

    // No "press New melody" hint for chord-only settings
    CHECK (plugin.currentSettings().sameForMelody (melody.settings));
    CHECK (! (plugin.currentSettings() == melody.settings));

    plugin.generateChords();
    const auto p = plugin.getProgression();
    CHECK (p.settings.style == 3);
    CHECK (Chords::loopLength (p) == 1);
    for (const auto& chord : p.chords)
        CHECK (chord.spread); // Trance spreads its chords wide
}

TEST_CASE ("The melody survives saving and reopening", "[state][melody]")
{
    PluginProcessor original;
    set (original, Params::bars, 2.0f); // 8 bars
    original.generateMelody();
    const auto before = original.getMelody();
    REQUIRE (! before.isEmpty());

    juce::MemoryBlock saved;
    original.getStateInformation (saved);

    PluginProcessor reopened;
    reopened.setStateInformation (saved.getData(), (int) saved.getSize());
    const auto after = reopened.getMelody();

    CHECK (after.seed == before.seed);
    CHECK (after.scale == before.scale);
    CHECK ((after.settings == before.settings));
    CHECK ((after.notes == before.notes));

    // ...and the settings still match it, so no "settings changed" hint after reopening
    CHECK ((reopened.currentSettings() == after.settings));
}

TEST_CASE ("Generate tells the DAW there's something new to save", "[state][melody]")
{
    struct ChangeSpy : juce::AudioProcessorListener
    {
        bool toldToSave = false;
        void audioProcessorParameterChanged (juce::AudioProcessor*, int, float) override {}
        void audioProcessorChanged (juce::AudioProcessor*, const ChangeDetails& details) override
        {
            toldToSave = toldToSave || details.nonParameterStateChanged;
        }
    };

    PluginProcessor plugin;
    ChangeSpy spy;
    plugin.addListener (&spy);
    plugin.generateMelody();
    plugin.removeListener (&spy);

    CHECK (spy.toldToSave);
}

TEST_CASE ("A new melody is named after its key, scale and seed", "[melody]")
{
    PluginProcessor plugin;
    set (plugin, Params::key, 9.0f);   // A
    set (plugin, Params::scale, 9.0f); // Phrygian
    plugin.generateMelody();
    const auto melody = plugin.getMelody();

    CHECK (plugin.getMelodyName() == "Melody Maker A Phrygian " + juce::String (melody.seed));
}

TEST_CASE ("A renamed melody keeps its name after reopening", "[state][melody]")
{
    PluginProcessor original;
    original.generateMelody();
    original.setMelodyName ("Verse hook");

    juce::MemoryBlock saved;
    original.getStateInformation (saved);

    PluginProcessor reopened;
    reopened.setStateInformation (saved.getData(), (int) saved.getSize());
    CHECK (reopened.getMelodyName() == "Verse hook");

    // A fresh Generate goes back to the automatic name
    reopened.generateMelody();
    CHECK (reopened.getMelodyName().startsWith ("Melody Maker "));
}

TEST_CASE ("Chords survive saving and reopening", "[state][chords]")
{
    PluginProcessor original;
    set (original, Params::bars, 3.0f); // 16 bars
    set (original, Params::mood, 2.0f); // Dreamy
    original.generateChords();
    original.generateMelody();
    const auto before = original.getProgression();
    REQUIRE (before.chords.size() == 16);

    juce::MemoryBlock saved;
    original.getStateInformation (saved);

    PluginProcessor reopened;
    reopened.setStateInformation (saved.getData(), (int) saved.getSize());
    const auto after = reopened.getProgression();

    CHECK (after.seed == before.seed);
    CHECK (after.scale == before.scale);
    CHECK ((after.settings == before.settings));
    CHECK ((after.chords == before.chords));
    CHECK (after.patternName.isNotEmpty());
    CHECK (after.patternName == before.patternName);
    CHECK (after.feel == before.feel);
    CHECK (after.variation == before.variation);
    CHECK (after.sameShape == before.sameShape);
    CHECK (Chords::describe (after) == Chords::describe (before));
    CHECK ((reopened.getMelody().notes == original.getMelody().notes));
    CHECK (reopened.getMelodyName() == original.getMelodyName());
}

TEST_CASE ("Editing chords: change, add, duplicate, delete", "[chords][editor]")
{
    PluginProcessor plugin;
    plugin.generateChords();
    REQUIRE (plugin.getProgression().chords.size() == 4);

    // Change chord 2 to an F major 7th, held 2 bars
    auto chord = plugin.getProgression().chords[1];
    chord.root = 5;
    chord.quality = Chords::Quality::major;
    chord.seventh = Chords::Seventh::major7;
    chord.upper = Chords::Upper::none; // House often adds a 9th: clear it, or this is Fmaj9
    chord.length = 32;
    plugin.setChord (1, chord);

    auto p = plugin.getProgression();
    CHECK (Chords::name (p.chords[1]) == "Fmaj7");
    CHECK (p.chords[2].start == p.chords[1].start + 32); // the rest move along
    CHECK (p.totalSteps() == 5 * Engine::stepsPerBar);
    CHECK (p.edited);

    plugin.addChordAfter (3);
    plugin.duplicateChord (0);
    p = plugin.getProgression();
    REQUIRE (p.chords.size() == 6);
    CHECK (p.chords[1].sameHarmony (p.chords[0]));

    plugin.deleteChord (0);
    CHECK (plugin.getProgression().chords.size() == 5);
}

TEST_CASE ("Copy loop keeps the name, and remembers the loop", "[state][chords][copy]")
{
    PluginProcessor original;
    original.generateChords();
    const auto before = original.getProgression();

    REQUIRE (original.copyLoop (false));
    auto p = original.getProgression();
    CHECK (p.chords.size() == 8);
    CHECK (! p.edited); // a copy isn't an edit, so the strip keeps the name
    CHECK (Chords::describe (p) == Chords::describe (before));

    // Chords removed from or added to the first loop change what Copy loop repeats
    original.deleteChord (0);
    CHECK (original.getProgression().copiedLoop == 3);
    original.duplicateChord (0);
    CHECK (original.getProgression().copiedLoop == 4);
    original.addChordAfter (6); // after the loop: no change
    CHECK (original.getProgression().copiedLoop == 4);

    juce::MemoryBlock saved;
    original.getStateInformation (saved);

    PluginProcessor reopened;
    reopened.setStateInformation (saved.getData(), (int) saved.getSize());
    CHECK (reopened.getProgression().copiedLoop == 4);
    CHECK ((reopened.getProgression().chords == original.getProgression().chords));
}

TEST_CASE ("A new melody is written over the chords, as long as them, and saves", "[state][melody][topline]")
{
    PluginProcessor original;
    original.generateChords();
    REQUIRE (original.copyLoop (false)); // 4 -> 8 bars
    original.generateMelody();

    const auto melody = original.getMelody();
    const auto chords = original.getProgression();
    CHECK (melody.totalSteps() == chords.totalSteps());
    CHECK (melody.totalSteps() == 8 * Engine::stepsPerBar);
    CHECK (melody.scale == chords.scale);
    CHECK (melody.overChords == Chords::fingerprint (chords));

    juce::MemoryBlock saved;
    original.getStateInformation (saved);

    PluginProcessor reopened;
    reopened.setStateInformation (saved.getData(), (int) saved.getSize());
    const auto after = reopened.getMelody();
    CHECK (after.steps == melody.steps);
    CHECK (after.overChords == melody.overChords);
    CHECK ((after.notes == melody.notes));

    // Without chords, Bars still sets the length
    PluginProcessor solo;
    solo.generateMelody();
    CHECK (solo.getMelody().totalSteps() == 4 * Engine::stepsPerBar);
    CHECK (solo.getMelody().overChords == 0);
}

TEST_CASE ("Locked chords and melody bars stay through New chords, New melody and saving", "[state][lock]")
{
    PluginProcessor original;
    original.generateChords();
    original.generateMelody();

    original.setChordLocked (2, true);
    CHECK (original.getProgression().chords[2].locked);
    CHECK (! original.getProgression().edited); // locking isn't an edit: the name stays

    original.toggleMelodyBarLock (1);
    CHECK (original.getMelody().lockedBars == std::vector<int> { 1 });

    const auto lockedChord = original.getProgression().chords[2];
    const auto barNotes = [] (const Engine::Melody& m, int bar) {
        std::vector<std::pair<int, int>> notes;
        for (const auto& n : m.notes)
            if (n.start / Engine::stepsPerBar == bar)
                notes.push_back ({ n.start, n.pitch });
        return notes;
    };
    const auto lockedBar = barNotes (original.getMelody(), 1);

    original.generateChords();
    CHECK (original.getProgression().chords[2].sameHarmony (lockedChord));
    CHECK (original.getProgression().chords[2].locked);

    original.generateMelody();
    CHECK (barNotes (original.getMelody(), 1) == lockedBar);

    juce::MemoryBlock saved;
    original.getStateInformation (saved);
    PluginProcessor reopened;
    reopened.setStateInformation (saved.getData(), (int) saved.getSize());
    CHECK (reopened.getProgression().chords[2].locked);
    CHECK (reopened.getMelody().lockedBars == std::vector<int> { 1 });

    reopened.toggleMelodyBarLock (1);
    CHECK (reopened.getMelody().lockedBars.empty());
    reopened.toggleMelodyBarLock (99); // past the end: ignored
    CHECK (reopened.getMelody().lockedBars.empty());
}

TEST_CASE ("Start blank gives just the home chord", "[chords][editor]")
{
    PluginProcessor plugin;
    set (plugin, Params::key, 9.0f);   // A
    set (plugin, Params::scale, 5.0f); // Natural minor
    plugin.startBlankChords();

    const auto p = plugin.getProgression();
    REQUIRE (p.chords.size() == 1);
    CHECK (Chords::name (p.chords[0]) == "Am");
    CHECK (p.totalSteps() == Engine::stepsPerBar);
}

TEST_CASE ("Chord edits survive saving and reopening", "[state][chords][editor]")
{
    PluginProcessor original;
    original.generateChords();
    auto chord = original.getProgression().chords[0];
    chord.inversion = 1;
    chord.octave = -1;
    chord.spread = true;
    chord.upper = Chords::Upper::ninth;
    original.setChord (0, chord);

    juce::MemoryBlock saved;
    original.getStateInformation (saved);

    PluginProcessor reopened;
    reopened.setStateInformation (saved.getData(), (int) saved.getSize());

    const auto before = original.getProgression();
    const auto after = reopened.getProgression();
    CHECK ((after.chords == before.chords));
    CHECK (after.edited);
    CHECK (after.chords[0].inversion == 1);
    CHECK (after.chords[0].octave == -1);
    CHECK (after.chords[0].spread);
}

TEST_CASE ("Hidden lanes stay hidden after reopening", "[state]")
{
    PluginProcessor original;
    CHECK (original.isLaneVisible (0));
    CHECK (original.isLaneVisible (1));
    CHECK (original.isLaneVisible (2));

    original.setLaneVisible (2, false); // hide the bass lane

    juce::MemoryBlock saved;
    original.getStateInformation (saved);

    PluginProcessor reopened;
    reopened.setStateInformation (saved.getData(), (int) saved.getSize());
    CHECK (reopened.isLaneVisible (0));
    CHECK (reopened.isLaneVisible (1));
    CHECK (! reopened.isLaneVisible (2));

    // ...and the toggles don't leak into the settings
    CHECK (Params::barChoices[(int) get (reopened, Params::bars)] == "4");
}

TEST_CASE ("A new melody uses the chords' scale", "[chords][melody]")
{
    // With "From mood", chords and melody could each pick a different scale.
    // The melody follows the chords so they always agree.
    for (int attempt = 0; attempt < 10; ++attempt)
    {
        PluginProcessor plugin;
        set (plugin, Params::mood, 2.0f); // Dreamy: Dorian or Lydian
        plugin.generateChords();
        plugin.generateMelody();
        CHECK (plugin.getMelody().scale == plugin.getProgression().scale);
        CHECK ((plugin.getMelody().settings == plugin.currentSettings())); // no false "settings changed"
    }
}

TEST_CASE ("Generate uses the current settings and a new seed each time", "[melody]")
{
    PluginProcessor plugin;
    set (plugin, Params::scale, 6.0f); // Minor pentatonic
    plugin.generateMelody();
    const auto first = plugin.getMelody();
    plugin.generateMelody();
    const auto second = plugin.getMelody();

    CHECK (Params::scaleChoices[first.scale] == "Minor pentatonic");
    CHECK ((first.settings == plugin.currentSettings()));
    CHECK (first.seed != second.seed);
}

TEST_CASE ("Bad saved data is ignored", "[state]")
{
    PluginProcessor plugin;
    const char junk[] = "not a saved state";
    plugin.setStateInformation (junk, (int) sizeof (junk));

    CHECK (Params::barChoices[(int) get (plugin, Params::bars)] == "4");
}

TEST_CASE ("Scale menu keeps From mood first and the six mood scales", "[state]")
{
    CHECK (Params::scaleChoices[0] == "From mood");
    for (auto name : { "Major", "Major pentatonic", "Natural minor", "Phrygian", "Dorian", "Lydian" })
        CHECK (Params::scaleChoices.contains (name));
}
