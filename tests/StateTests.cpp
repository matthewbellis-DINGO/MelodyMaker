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
}

TEST_CASE ("Settings survive saving and reopening", "[state]")
{
    PluginProcessor original;
    set (original, Params::bars, 3.0f);      // 16 bars
    set (original, Params::key, 9.0f);       // A
    set (original, Params::scale, 7.0f);     // Harmonic minor
    set (original, Params::mood, 1.0f);      // Dark
    set (original, Params::busyness, 80.0f); // 80%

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
