#include <ChordEngine.h>
#include <Params.h>
#include <catch2/catch_test_macros.hpp>
#include <set>

namespace
{
    Engine::Settings makeSettings (int bars, int key, int scaleChoice, int mood)
    {
        Engine::Settings s;
        s.bars = bars;
        s.key = key;
        s.scaleChoice = scaleChoice;
        s.mood = mood;
        return s;
    }

    Chords::Chord makeChord (int root, Chords::Quality q, Chords::Seventh s = Chords::Seventh::none, Chords::Upper u = Chords::Upper::none)
    {
        Chords::Chord c;
        c.root = root;
        c.quality = q;
        c.seventh = s;
        c.upper = u;
        return c;
    }

    // Runs a check over lots of settings and seeds. Returns how many progressions failed it.
    template <typename Check>
    int countFailures (Check check)
    {
        int failures = 0;
        for (int scaleChoice = 0; scaleChoice < Engine::numScaleChoices; ++scaleChoice)
            for (int key = 0; key < 12; ++key)
                for (int mood = 0; mood < 3; ++mood)
                    for (int bars : { 2, 4, 16 })
                        for (juce::int64 seed : { 1, 2, 3, 4 })
                            if (! check (Chords::generate (makeSettings (bars, key, scaleChoice, mood), seed)))
                                ++failures;
        return failures;
    }
}

TEST_CASE ("Chord names", "[chords]")
{
    using Q = Chords::Quality;
    using S = Chords::Seventh;
    using U = Chords::Upper;

    CHECK (Chords::name (makeChord (9, Q::minor)) == "Am");
    CHECK (Chords::name (makeChord (0, Q::major)) == "C");
    CHECK (Chords::name (makeChord (5, Q::major, S::major7)) == "Fmaj7");
    CHECK (Chords::name (makeChord (7, Q::major, S::minor7)) == "G7");
    CHECK (Chords::name (makeChord (0, Q::major, S::none, U::ninth)) == "Cadd9");
    CHECK (Chords::name (makeChord (2, Q::minor, S::minor7, U::ninth)) == "Dm9");
    CHECK (Chords::name (makeChord (5, Q::major, S::major7, U::ninth)) == "Fmaj9");
    CHECK (Chords::name (makeChord (11, Q::diminished)) == "Bdim");
    CHECK (Chords::name (makeChord (11, Q::diminished, S::minor7)) == "Bm7b5");
    CHECK (Chords::name (makeChord (4, Q::sus4)) == "Esus4");
    CHECK (Chords::name (makeChord (1, Q::minor, S::minor7)) == "C#m7");
}

TEST_CASE ("Chord notes", "[chords]")
{
    using Q = Chords::Quality;
    CHECK ((Chords::intervals (makeChord (0, Q::major)) == std::vector<int> { 0, 4, 7 }));
    CHECK ((Chords::intervals (makeChord (0, Q::minor, Chords::Seventh::minor7)) == std::vector<int> { 0, 3, 7, 10 }));
    CHECK ((Chords::intervals (makeChord (0, Q::major, Chords::Seventh::major7, Chords::Upper::ninth)) == std::vector<int> { 0, 4, 7, 11, 14 }));
}

TEST_CASE ("Every chord note is in the key's scale", "[chords]")
{
    const int failures = countFailures ([] (const Chords::Progression& p) {
        const auto& scale = Chords::parentScale (p.scale);
        for (const auto& chord : p.chords)
            for (int pitch : chord.voicing)
            {
                const int degree = ((pitch - p.settings.key) % 12 + 12) % 12;
                if (std::find (scale.begin(), scale.end(), degree) == scale.end())
                    return false;
            }
        return true;
    });

    CHECK (failures == 0);
}

TEST_CASE ("Suggestions use major and minor chords, filling the bars", "[chords]")
{
    const int failures = countFailures ([] (const Chords::Progression& p) {
        int end = 0;
        for (const auto& chord : p.chords)
        {
            if (chord.quality == Chords::Quality::diminished || chord.quality == Chords::Quality::augmented)
                return false;
            if (chord.start != end || chord.length <= 0 || chord.voicing.empty())
                return false;
            end = chord.start + chord.length;
        }
        return ! p.chords.empty() && end == p.totalSteps();
    });

    CHECK (failures == 0);
}

TEST_CASE ("One held chord per bar, a 4-chord loop repeating", "[chords]")
{
    const auto sixteen = Chords::generate (makeSettings (16, 9, 0, 1), 77);
    REQUIRE (sixteen.chords.size() == 16);
    for (size_t i = 0; i < sixteen.chords.size(); ++i)
    {
        CHECK (sixteen.chords[i].length == Engine::stepsPerBar);
        if (i >= 4)
            CHECK (sixteen.chords[i].sameHarmony (sixteen.chords[i - 4]));
    }

    // At 2 bars the whole loop still fits, two chords per bar
    const auto two = Chords::generate (makeSettings (2, 9, 0, 1), 77);
    REQUIRE (two.chords.size() == 4);
    CHECK (two.chords[0].length == Engine::stepsPerBar / 2);
}

TEST_CASE ("Voices move smoothly and stay in range", "[chords]")
{
    const int failures = countFailures ([] (const Chords::Progression& p) {
        for (size_t i = 0; i < p.chords.size(); ++i)
        {
            const auto& notes = p.chords[i].voicing;
            if (notes.front() < 43 || notes.back() > 79 || notes.back() - notes.front() > 16)
                return false;

            if (i == 0)
                continue;

            for (int note : notes)
            {
                int nearest = 127;
                for (int previous : p.chords[i - 1].voicing)
                    nearest = juce::jmin (nearest, std::abs (note - previous));
                if (nearest > 7)
                    return false;
            }
        }
        return true;
    });

    CHECK (failures == 0);
}

TEST_CASE ("Same seed, same chords. Different seeds, different chords", "[chords]")
{
    const auto settings = makeSettings (4, 9, 0, 0);
    CHECK ((Chords::generate (settings, 500).chords == Chords::generate (settings, 500).chords));

    std::set<juce::String> progressions;
    for (juce::int64 seed = 1; seed <= 20; ++seed)
    {
        juce::String names;
        for (const auto& chord : Chords::generate (settings, seed).chords)
            names << Chords::name (chord) << " ";
        progressions.insert (names);
    }
    CHECK (progressions.size() >= 6);
}

TEST_CASE ("Moods colour the chords", "[chords]")
{
    int dreamySevenths = 0, darkSevenths = 0, total = 0;
    for (juce::int64 seed = 1; seed <= 30; ++seed)
    {
        for (const auto& chord : Chords::generate (makeSettings (4, 0, 0, 2), seed).chords)
            dreamySevenths += chord.seventh != Chords::Seventh::none ? 1 : 0;
        for (const auto& chord : Chords::generate (makeSettings (4, 0, 0, 1), seed).chords)
            darkSevenths += chord.seventh != Chords::Seventh::none ? 1 : 0;
        total += 4;
    }

    CHECK (dreamySevenths > total * 3 / 4); // Dreamy: nearly always 7ths
    CHECK (darkSevenths < total / 2);       // Dark: mostly plain
}

TEST_CASE ("Bass notes are each chord's root, low", "[chords]")
{
    const auto p = Chords::generate (makeSettings (4, 9, 0, 0), 12);
    const auto bass = Chords::bassNotes (p);
    REQUIRE (bass.size() == p.chords.size());

    for (size_t i = 0; i < bass.size(); ++i)
    {
        CHECK (bass[i].pitch >= 36);
        CHECK (bass[i].pitch <= 47);
        CHECK (bass[i].pitch % 12 == p.chords[i].root);
        CHECK (bass[i].start == p.chords[i].start);
        CHECK (bass[i].length == p.chords[i].length);
    }
}

TEST_CASE ("The In key menu lists the scale's chords", "[chords][editor]")
{
    const auto options = Chords::diatonicChords (0, 1); // C major
    REQUIRE (options.size() == 7);

    juce::StringArray names;
    for (const auto& option : options)
        names.add (option.numeral + " " + Chords::name (makeChord (option.root, option.quality)));

    CHECK (names[0] == "I C");
    CHECK (names[1] == "ii Dm");
    CHECK (names[3] == "IV F");
    CHECK (names[4] == "V G");
    CHECK (names[5] == "vi Am");
    CHECK (names[6].endsWith ("Bdim"));

    const auto home = Chords::homeChord (9, 5); // A natural minor
    CHECK (Chords::name (home) == "Am");
    CHECK (home.length == Engine::stepsPerBar);
}

TEST_CASE ("Chosen lowest note goes at the bottom", "[chords][editor]")
{
    auto chord = makeChord (0, Chords::Quality::major, Chords::Seventh::minor7); // C7
    const auto order = Chords::inversionOrder (chord);                          // C E G Bb

    for (int inversion = 0; inversion < (int) order.size(); ++inversion)
    {
        chord.inversion = inversion;
        const auto notes = Chords::voice (chord, {});
        CHECK (notes.front() % 12 == (chord.root + order[(size_t) inversion]) % 12);
    }
}

TEST_CASE ("Octave and spread change only that chord", "[chords][editor]")
{
    Engine::Settings settings;
    settings.bars = 4;
    settings.key = 0;
    auto p = Chords::generate (settings, 21);
    const auto original = p;

    p.chords[1].octave = 1;
    p.chords[2].spread = true;
    Chords::revoice (p);

    // Chord 2 is the same chord an octave up
    REQUIRE (p.chords[1].voicing.size() == original.chords[1].voicing.size());
    for (size_t i = 0; i < p.chords[1].voicing.size(); ++i)
        CHECK (p.chords[1].voicing[i] == original.chords[1].voicing[i] + 12);

    // Chord 3 keeps its notes' names but spreads wider
    const auto span = [] (const std::vector<int>& v) { return v.back() - v.front(); };
    CHECK (span (p.chords[2].voicing) > span (original.chords[2].voicing));
    std::set<int> before, after;
    for (int n : original.chords[2].voicing) before.insert (n % 12);
    for (int n : p.chords[2].voicing) after.insert (n % 12);
    CHECK (before == after);

    // Chord 4 doesn't move
    CHECK ((p.chords[3].voicing == original.chords[3].voicing));
}

TEST_CASE ("Revoicing an untouched progression changes nothing", "[chords][editor]")
{
    Engine::Settings settings;
    settings.bars = 8;
    settings.key = 5;
    settings.mood = 2;
    auto p = Chords::generate (settings, 99);
    const auto original = p;
    Chords::relayout (p);
    Chords::revoice (p);
    CHECK ((p.chords == original.chords));
}

TEST_CASE ("Adding chords makes the progression longer, in whole bars", "[chords][editor]")
{
    Engine::Settings settings;
    settings.bars = 4;
    auto p = Chords::generate (settings, 5);
    CHECK (p.totalSteps() == 4 * Engine::stepsPerBar);

    auto extra = Chords::homeChord (0, 1);
    extra.length = 8; // 2 beats
    p.chords.push_back (extra);
    Chords::relayout (p);

    CHECK (p.chords.back().start == 4 * Engine::stepsPerBar);
    CHECK (p.totalSteps() == 5 * Engine::stepsPerBar); // 4 bars and 2 beats -> 5 bars
}
