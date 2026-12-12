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
    CHECK ((reopened.getMelody().notes == original.getMelody().notes));
    CHECK (reopened.getMelodyName() == original.getMelodyName());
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
