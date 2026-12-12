#include <MelodyEngine.h>
#include <Params.h>
#include <catch2/catch_test_macros.hpp>

namespace
{
    Engine::Settings makeSettings (int bars, int key, int scaleChoice, int mood, float busyness)
    {
        Engine::Settings s;
        s.bars = bars;
        s.key = key;
        s.scaleChoice = scaleChoice;
        s.mood = mood;
        s.busyness = busyness;
        return s;
    }

    // Runs a check over lots of settings and seeds. Returns how many melodies failed it.
    template <typename Check>
    int countFailures (Check check)
    {
        int failures = 0;
        for (int scaleChoice = 0; scaleChoice < Engine::numScaleChoices; ++scaleChoice)
            for (int key = 0; key < 12; ++key)
                for (int mood = 0; mood < 3; ++mood)
                    for (int bars : { 2, 16 })
                        for (float busyness : { 0.0f, 0.5f, 1.0f })
                            for (juce::int64 seed : { 1, 2, 3 })
                                if (! check (Engine::generate (makeSettings (bars, key, scaleChoice, mood, busyness), seed)))
                                    ++failures;
        return failures;
    }
}

TEST_CASE ("The scale list matches the menu", "[engine]")
{
    REQUIRE (Params::scaleChoices.size() == Engine::numScaleChoices);

    for (int i = 1; i < Engine::numScaleChoices; ++i)
    {
        const auto& intervals = Engine::scaleIntervals (i);
        CHECK (intervals.front() == 0);
        CHECK (std::is_sorted (intervals.begin(), intervals.end()));
        CHECK (intervals.back() < 12);
    }
}

TEST_CASE ("Every note is in the scale", "[engine]")
{
    const int failures = countFailures ([] (const Engine::Melody& m) {
        for (const auto& note : m.notes)
            if (! Engine::isInScale (note.pitch, m.settings.key, m.scale))
                return false;
        return true;
    });

    CHECK (failures == 0);
}

TEST_CASE ("Notes fit the bars and never overlap", "[engine]")
{
    const int failures = countFailures ([] (const Engine::Melody& m) {
        int previousEnd = 0;
        for (const auto& note : m.notes)
        {
            if (note.start < previousEnd || note.length < 1 || note.start + note.length > m.totalSteps())
                return false;
            if (note.pitch < m.lowestPitch || note.pitch > m.highestPitch)
                return false;
            if (note.velocity < 1 || note.velocity > 127)
                return false;
            previousEnd = note.start + note.length;
        }
        return ! m.notes.empty() && m.notes.front().start == 0;
    });

    CHECK (failures == 0);
}

TEST_CASE ("Every bar has at least one note", "[engine]")
{
    const int failures = countFailures ([] (const Engine::Melody& m) {
        for (int bar = 0; bar < m.settings.bars; ++bar)
        {
            const bool hasNote = std::any_of (m.notes.begin(), m.notes.end(), [bar] (const Engine::Note& n) {
                return n.start / Engine::stepsPerBar == bar;
            });
            if (! hasNote)
                return false;
        }
        return true;
    });

    CHECK (failures == 0);
}

TEST_CASE ("The same settings and seed give the same melody", "[engine]")
{
    const auto settings = makeSettings (8, 9, 0, 1, 0.6f);
    const auto a = Engine::generate (settings, 4242);
    const auto b = Engine::generate (settings, 4242);
    CHECK ((a.notes == b.notes));
    CHECK (a.scale == b.scale);

    bool anyDifferent = false;
    for (juce::int64 seed = 1; seed <= 10; ++seed)
        anyDifferent = anyDifferent || ! (Engine::generate (settings, seed).notes == a.notes);
    CHECK (anyDifferent);
}

TEST_CASE ("More busyness means more notes", "[engine]")
{
    auto averageNotes = [] (float busyness) {
        int total = 0;
        for (juce::int64 seed = 1; seed <= 30; ++seed)
            total += (int) Engine::generate (makeSettings (8, 0, 1, 0, busyness), seed).notes.size();
        return (float) total / 30.0f;
    };

    const float quiet = averageNotes (0.0f);
    const float middle = averageNotes (0.5f);
    const float busy = averageNotes (1.0f);

    CHECK (quiet < middle);
    CHECK (middle < busy);
    CHECK (quiet <= 8.0f * 3.0f); // a few notes a bar at 0%
    CHECK (busy >= 8.0f * 8.0f);  // lots at 100%
}

TEST_CASE ("From mood picks the mood's scales", "[engine]")
{
    for (juce::int64 seed = 1; seed <= 20; ++seed)
    {
        const auto euphoric = Engine::generate (makeSettings (4, 0, 0, 0, 0.5f), seed).scale;
        const auto dark = Engine::generate (makeSettings (4, 0, 0, 1, 0.5f), seed).scale;
        const auto dreamy = Engine::generate (makeSettings (4, 0, 0, 2, 0.5f), seed).scale;

        CHECK ((Params::scaleChoices[euphoric] == "Major" || Params::scaleChoices[euphoric] == "Major pentatonic"));
        CHECK ((Params::scaleChoices[dark] == "Natural minor" || Params::scaleChoices[dark] == "Phrygian"));
        CHECK ((Params::scaleChoices[dreamy] == "Dorian" || Params::scaleChoices[dreamy] == "Lydian"));
    }
}

TEST_CASE ("A chosen scale overrides the mood", "[engine]")
{
    const auto melody = Engine::generate (makeSettings (4, 2, 10, 0, 0.5f), 7); // D Blues, Euphoric
    CHECK (Params::scaleChoices[melody.scale] == "Blues");
}
