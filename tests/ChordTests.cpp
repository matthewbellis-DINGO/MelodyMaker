#include <ChordEngine.h>
#include <Params.h>
#include <catch2/catch_test_macros.hpp>
#include <map>
#include <set>

namespace
{
    Engine::Settings makeSettings (int bars, int key, int scaleChoice, int mood, int style = 1, int loopLength = 4, bool soul = false)
    {
        Engine::Settings s;
        s.bars = bars;
        s.key = key;
        s.scaleChoice = scaleChoice;
        s.mood = mood;
        s.style = style;
        s.loopLength = loopLength;
        s.soul = soul;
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

    juce::String utf8 (const char* text) { return juce::String::fromUTF8 (text); }

    // Runs a check over lots of settings and seeds: every scale, mood, style, loop
    // length and Soul colour. Returns how many progressions failed it.
    template <typename Check>
    int countFailures (Check check)
    {
        int failures = 0;
        for (int scaleChoice = 0; scaleChoice < Engine::numScaleChoices; ++scaleChoice)
            for (int key : { 0, 9 })
                for (int mood = 0; mood < 3; ++mood)
                    for (int style = 0; style < 4; ++style)
                        for (int loop : { 1, 2, 4, 8 })
                            for (bool soul : { false, true })
                                for (int bars : { 2, 16 })
                                    for (juce::int64 seed : { 1, 2 })
                                        if (! check (Chords::generate (makeSettings (bars, key, scaleChoice, mood, style, loop, soul), seed)))
                                            ++failures;
        return failures;
    }

    bool isMajorKeyScale (int scale) { return Chords::parentScale (scale)[2] == 4; }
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

TEST_CASE ("Numerals name each chord's job in the key", "[chords][strip]")
{
    using Q = Chords::Quality;

    // C major
    CHECK (Chords::numeral (makeChord (0, Q::major), 0) == "I");
    CHECK (Chords::numeral (makeChord (9, Q::minor), 0) == "vi");
    CHECK (Chords::numeral (makeChord (10, Q::major), 0) == utf8 ("\xe2\x99\xadVII"));
    CHECK (Chords::numeral (makeChord (5, Q::minor), 0) == "iv");
    CHECK (Chords::numeral (makeChord (11, Q::diminished), 0) == utf8 ("vii\xc2\xb0"));
    CHECK (Chords::numeral (makeChord (7, Q::sus4), 0) == "Vsus");

    // A minor: same chords, different jobs
    CHECK (Chords::numeral (makeChord (9, Q::minor), 9) == "i");
    CHECK (Chords::numeral (makeChord (5, Q::major), 9) == utf8 ("\xe2\x99\xadVI"));
    CHECK (Chords::numeral (makeChord (4, Q::major), 9) == "V");
}

TEST_CASE ("Every suggestion is a named progression from the library", "[chords][strip]")
{
    const int failures = countFailures ([] (const Chords::Progression& p) {
        const auto text = Chords::describe (p);
        return p.patternName.isNotEmpty() && p.feel.isNotEmpty() && text.contains (p.patternName) && text.startsWith (Chords::numerals (p));
    });
    CHECK (failures == 0);

    // The strip reads like "vi-IV-I-V | Minor start"
    auto p = Chords::generate (makeSettings (4, 0, 1, 0), 1);
    p.patternName = "Minor start";
    p.variation = {};
    p.chords.clear();
    for (auto [root, quality] : std::initializer_list<std::pair<int, Chords::Quality>> { { 9, Chords::Quality::minor }, { 5, Chords::Quality::major }, { 0, Chords::Quality::major }, { 7, Chords::Quality::major } })
        p.chords.push_back (makeChord (root, quality));
    CHECK (Chords::describe (p) == utf8 ("vi\xe2\x80\x93IV\xe2\x80\x93I\xe2\x80\x93V \xc2\xb7 Minor start"));

    // Once edited, only the numerals: the name may not fit any more
    p.edited = true;
    CHECK (Chords::describe (p) == utf8 ("vi\xe2\x80\x93IV\xe2\x80\x93I\xe2\x80\x93V"));

    // Every library entry has a name, a feel and chords
    for (const auto& entry : Chords::library())
    {
        CHECK (entry.name.isNotEmpty());
        CHECK (entry.feel.isNotEmpty());
        CHECK ((entry.length == 1 || entry.length == 2 || entry.length == 4));
    }
}

TEST_CASE ("Chords stay in the scale, apart from the borrowed chords songs use", "[chords]")
{
    const juce::StringArray majorBorrows { utf8 ("\xe2\x99\xadVII"), utf8 ("\xe2\x99\xadVI"), "iv", utf8 ("\xe2\x99\xadIII"), "III", "VI" };
    const juce::StringArray minorBorrows { "V" };

    const int failures = countFailures ([&] (const Chords::Progression& p) {
        if (p.sameShape)
            return true; // chord memory moves one shape around: checked separately

        const auto& scale = Chords::parentScale (p.scale);
        const bool plainScale = Chords::parentScale (p.scale) == Engine::scaleIntervals (1) || Chords::parentScale (p.scale) == Engine::scaleIntervals (5);
        int borrowed = 0;

        for (const auto& chord : p.chords)
        {
            auto inScale = [&] (int pitch) {
                const int degree = ((pitch - p.settings.key) % 12 + 12) % 12;
                return std::find (scale.begin(), scale.end(), degree) != scale.end();
            };

            if (Chords::isBorrowed (chord, p.settings.key, p.scale))
            {
                // Only the plain major and minor scales borrow, and only the usual chords
                const auto numeral = Chords::numeral (chord, p.settings.key).replace ("sus", ""); // a sus does the same job
                const auto& allowed = isMajorKeyScale (p.scale) ? majorBorrows : minorBorrows;
                if (! plainScale || ! allowed.contains (numeral))
                    return false;
                ++borrowed;

                // Colour notes still come from the scale
                const auto tones = Chords::intervals (chord);
                for (int tone : tones)
                    if (tone > 7 && ! inScale (chord.root + tone))
                        return false;
            }
            else
            {
                for (int pitch : chord.voicing)
                    if (! inScale (pitch))
                        return false;
            }
        }

        // Borrowed chords are the spice, not the meal: at most half the chords
        return borrowed * 2 <= (int) p.chords.size();
    });

    CHECK (failures == 0);
}

TEST_CASE ("Suggestions use major, minor and sus chords, filling the bars", "[chords]")
{
    const int failures = countFailures ([] (const Chords::Progression& p) {
        int end = 0;
        for (const auto& chord : p.chords)
        {
            if (chord.quality == Chords::Quality::diminished || chord.quality == Chords::Quality::augmented)
                return false;
            if (chord.start != end || chord.length < Engine::stepsPerBar / 2 || chord.voicing.empty())
                return false;
            end = chord.start + chord.length;
        }
        return ! p.chords.empty() && end == p.totalSteps() && p.totalSteps() >= p.settings.bars * Engine::stepsPerBar;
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

TEST_CASE ("Loop sets how many chords play before the progression repeats", "[chords]")
{
    std::map<int, int> eightChordLoops;
    for (int loop : { 1, 2, 4, 8 })
        for (int scaleChoice = 0; scaleChoice < Engine::numScaleChoices; ++scaleChoice)
            for (int mood = 0; mood < 3; ++mood)
                for (int style = 0; style < 4; ++style)
                    for (juce::int64 seed = 1; seed <= 3; ++seed)
                    {
                        const auto p = Chords::generate (makeSettings (16, 2, scaleChoice, mood, style, loop), seed);
                        REQUIRE (p.chords.size() == 16);
                        const int period = Chords::loopLength (p);

                        if (loop == 8)
                        {
                            CHECK ((period == 8 || period == 4)); // 4 if nothing could change second time round
                            eightChordLoops[period]++;
                        }
                        else
                        {
                            CHECK (period == loop);
                        }
                    }

    // Nearly every 8-chord loop changes second time round
    CHECK (eightChordLoops[8] > 9 * eightChordLoops[4]);

    // 8 chords in 4 bars: two per bar. In 2 bars they don't fit, so the progression grows to 4
    CHECK (Chords::generate (makeSettings (4, 0, 1, 0, 1, 8), 3).chords.size() == 8);
    const auto tight = Chords::generate (makeSettings (2, 0, 1, 0, 1, 8), 3);
    CHECK (tight.chords.size() == 8);
    CHECK (tight.totalSteps() == 4 * Engine::stepsPerBar);
}

TEST_CASE ("Eight-chord loops come home with an ending songs use most", "[chords]")
{
    const juce::StringArray endings { utf8 ("IV\xe2\x80\x93V"), utf8 ("V\xe2\x80\x93IV"), utf8 ("\xe2\x99\xadVII\xe2\x80\x93IV") };
    int checked = 0;

    for (juce::int64 seed = 1; seed <= 60; ++seed)
    {
        const auto p = Chords::generate (makeSettings (8, 0, 1, 0, 1, 8), seed);
        if (Chords::numeral (p.chords[0], 0) != "I" || ! p.variation.contains ("ends"))
            continue;

        juce::String last = Chords::numeral (p.chords[6], 0) + utf8 ("\xe2\x80\x93") + Chords::numeral (p.chords[7], 0);
        last = last.replace ("sus", ""); // a sus is still the same chord's job
        CHECK (endings.contains (last));
        ++checked;
    }
    CHECK (checked >= 10);
}

TEST_CASE ("Swaps keep each chord's job", "[chords]")
{
    // Safe swaps and Dark's borrowed chords, both ways round
    const std::set<std::pair<juce::String, juce::String>> jobs {
        { "I", "vi" }, { "IV", "ii" }, { "V", utf8 ("\xe2\x99\xadVII") },                                  // major
        { "IV", "iv" }, { "V", utf8 ("\xe2\x99\xadVI") },                                                  // Dark
        { "i", utf8 ("\xe2\x99\xadIII") }, { "iv", utf8 ("\xe2\x99\xadVI") }, { utf8 ("\xe2\x99\xadVII"), "v" }, // minor
    };

    int swaps = 0;
    const int failures = countFailures ([&] (const Chords::Progression& p) {
        for (auto change : juce::StringArray::fromTokens (p.variation, ";", {}))
        {
            if (! change.contains ("swapped for"))
                continue;
            change = change.fromLastOccurrenceOf (",", false, false).trim();
            const auto from = change.upToFirstOccurrenceOf (" swapped for ", false, false).trim();
            const auto to = change.fromFirstOccurrenceOf (" swapped for ", false, false).trim();
            ++swaps;
            if (jobs.count ({ from, to }) == 0 && jobs.count ({ to, from }) == 0)
                return false;
        }
        return true;
    });

    CHECK (failures == 0);
    CHECK (swaps > 100);
}

TEST_CASE ("Voices move smoothly and stay in range", "[chords]")
{
    const int failures = countFailures ([] (const Chords::Progression& p) {
        for (size_t i = 0; i < p.chords.size(); ++i)
        {
            const auto& notes = p.chords[i].voicing;
            const int widest = p.chords[i].spread ? 24 : 16;
            if (notes.front() < 40 || notes.back() > 84 || notes.back() - notes.front() > widest)
                return false;

            if (i == 0 || p.sameShape)
                continue; // chord memory moves in parallel instead: tested below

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

TEST_CASE ("Chord memory moves one shape around", "[chords]")
{
    int found = 0;
    for (juce::int64 seed = 1; seed <= 200 && found < 5; ++seed)
    {
        const auto p = Chords::generate (makeSettings (8, 0, 5, 2, 2), seed); // C minor, Dreamy, Deep house
        if (! p.sameShape)
            continue;
        ++found;

        const auto shape = Chords::intervals (p.chords[0]);
        for (size_t i = 1; i < p.chords.size(); ++i)
        {
            CHECK ((Chords::intervals (p.chords[i]) == shape));

            // Every note moves the same distance
            const auto& a = p.chords[i - 1].voicing;
            const auto& b = p.chords[i].voicing;
            REQUIRE (a.size() == b.size());
            for (size_t n = 1; n < a.size(); ++n)
                CHECK (b[n] - a[n] == b[0] - a[0]);
        }
    }
    CHECK (found >= 3);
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

TEST_CASE ("Dark leans on minor chords, even in a major key", "[chords]")
{
    int darkMinor = 0, euphoricMinor = 0, total = 0, startsOnVi = 0, borrows = 0;
    for (juce::int64 seed = 1; seed <= 60; ++seed)
    {
        const auto dark = Chords::generate (makeSettings (4, 0, 1, 1, 0), seed); // C major, Dark, Pop
        const auto euphoric = Chords::generate (makeSettings (4, 0, 1, 0, 0), seed);

        for (size_t i = 0; i < 4; ++i)
        {
            darkMinor += dark.chords[i].quality == Chords::Quality::minor ? 1 : 0;
            euphoricMinor += euphoric.chords[i].quality == Chords::Quality::minor ? 1 : 0;
            const auto n = Chords::numeral (dark.chords[i], 0);
            borrows += (n == "iv" || n == utf8 ("\xe2\x99\xadVI")) ? 1 : 0;
        }
        startsOnVi += Chords::numeral (dark.chords[0], 0) == "vi" ? 1 : 0;
        total += 4;
    }

    CHECK (darkMinor > euphoricMinor + total / 10);
    CHECK (startsOnVi >= 10);
    CHECK (borrows >= 10);
}

TEST_CASE ("Style changes the progressions and the sound", "[chords]")
{
    auto countOver = [] (int style, int scaleChoice, auto test) {
        int yes = 0, total = 0;
        for (juce::int64 seed = 1; seed <= 40; ++seed)
            for (int mood = 0; mood < 3; ++mood)
                for (const auto& chord : Chords::generate (makeSettings (4, 0, scaleChoice, mood, style), seed).chords)
                {
                    yes += test (chord) ? 1 : 0;
                    ++total;
                }
        return (float) yes / (float) total;
    };

    const auto hasSeventh = [] (const Chords::Chord& c) { return c.seventh != Chords::Seventh::none; };
    const auto isSus = [] (const Chords::Chord& c) { return c.quality == Chords::Quality::sus2 || c.quality == Chords::Quality::sus4; };
    const auto isAdd9 = [] (const Chords::Chord& c) { return c.seventh == Chords::Seventh::none && c.upper == Chords::Upper::ninth; };

    CHECK (countOver (2, 1, hasSeventh) > 0.8f); // Deep house: m7, m9 and maj7
    CHECK (countOver (0, 1, hasSeventh) < 0.5f); // Pop: mostly triads (Dreamy still adds 7ths)
    CHECK (countOver (1, 1, isAdd9) > 0.15f);    // House: add9s
    CHECK (countOver (3, 5, isSus) > 0.08f);     // Trance: sus chords
    CHECK (countOver (3, 5, [] (const Chords::Chord& c) { return c.spread; }) == 1.0f); // and spread wide

    // Each style favours its own progressions
    std::map<int, std::set<juce::String>> names;
    std::map<int, int> chordMemory;
    for (int style = 0; style < 4; ++style)
        for (juce::int64 seed = 1; seed <= 60; ++seed)
        {
            const auto p = Chords::generate (makeSettings (4, 0, 5, 2, style), seed); // C minor, Dreamy
            names[style].insert (p.patternName);
            chordMemory[style] += p.sameShape ? 1 : 0;
        }

    CHECK (chordMemory[2] >= 5); // deep house's chord memory
    CHECK (chordMemory[0] == 0);
    CHECK (chordMemory[3] == 0);
    CHECK (names[0] != names[2]);
}

TEST_CASE ("Soul colour puts 7ths and 9ths on every chord", "[chords]")
{
    int chords = 0, sevenths = 0, ninths = 0, canHaveSeventh = 0;
    for (int scaleChoice = 1; scaleChoice < Engine::numScaleChoices; ++scaleChoice)
        for (int style = 0; style < 4; ++style)
            for (juce::int64 seed = 1; seed <= 6; ++seed)
            {
                const auto p = Chords::generate (makeSettings (4, 0, scaleChoice, 0, style, 4, true), seed);
                for (const auto& chord : p.chords)
                {
                    if (Chords::isBorrowed (chord, 0, p.scale))
                        continue; // borrowed chords only take colour notes from the scale
                    ++chords;
                    sevenths += chord.seventh != Chords::Seventh::none ? 1 : 0;

                    // The scale has a 7th for nearly every chord (not for i in harmonic minor)
                    const auto& scale = Chords::parentScale (p.scale);
                    auto inScale = [&] (int semitones) { return std::find (scale.begin(), scale.end(), ((chord.root + semitones) % 12 + 12) % 12) != scale.end(); };
                    const bool major = chord.quality == Chords::Quality::major;
                    canHaveSeventh += (major && (inScale (11) || inScale (10))) || (! major && inScale (10)) ? 1 : 0;
                    ninths += chord.upper == Chords::Upper::ninth ? 1 : 0;
                    CHECK (chord.quality != Chords::Quality::sus2);
                    CHECK (chord.quality != Chords::Quality::sus4);
                }
            }

    CHECK (sevenths == canHaveSeventh);
    CHECK (sevenths > chords * 9 / 10);
    CHECK (ninths > chords * 6 / 10);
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
    for (int style = 0; style < 4; ++style)
    {
        auto settings = makeSettings (8, 5, 5, 2, style);
        for (juce::int64 seed : { 99, 100, 101 })
        {
            auto p = Chords::generate (settings, seed);
            const auto original = p;
            Chords::relayout (p);
            Chords::revoice (p);
            CHECK ((p.chords == original.chords));
        }
    }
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

//==============================================================================
// The Swap menu

namespace
{
    std::set<juce::String> swapNames (const std::vector<Chords::SwapOption>& options, bool twists)
    {
        std::set<juce::String> names;
        for (const auto& o : options)
            if (o.twist == twists)
                names.insert (Chords::name (o.chord));
        return names;
    }
}

TEST_CASE ("Swap menu: safe swaps share two notes and stay in key", "[chords][swap]")
{
    using Q = Chords::Quality;

    // C major: the I chord swaps for vi or iii, IV for ii or vi
    CHECK ((swapNames (Chords::swapOptions (makeChord (0, Q::major), 0, 1), false) == std::set<juce::String> { "Am", "Em" }));
    CHECK ((swapNames (Chords::swapOptions (makeChord (5, Q::major), 0, 1), false) == std::set<juce::String> { "Dm", "Am" }));

    // A natural minor: i swaps for bIII (C) or bVI (F)
    CHECK ((swapNames (Chords::swapOptions (makeChord (9, Q::minor), 9, 5), false) == std::set<juce::String> { "C", "F" }));

    // An out-of-key chord swaps back into the key: Bb in C major -> Dm
    CHECK ((swapNames (Chords::swapOptions (makeChord (10, Q::major), 0, 1), false) == std::set<juce::String> { "Dm" }));
}

TEST_CASE ("Swap menu: twists are borrowed, least surprising first", "[chords][swap]")
{
    using Q = Chords::Quality;

    // C major, the I chord: all eight common borrowed chords
    const auto options = Chords::swapOptions (makeChord (0, Q::major), 0, 1);
    CHECK ((swapNames (options, true) == std::set<juce::String> { "A#", "Fm", "G#", "A", "E", "D", "D#", "Cm" }));

    int lastSurprise = 0;
    for (const auto& o : options)
        if (o.twist)
        {
            CHECK (o.surprise >= lastSurprise);
            lastSurprise = o.surprise;
        }

    const auto& first = *std::find_if (options.begin(), options.end(), [] (const auto& o) { return o.twist; });
    CHECK (Chords::name (first.chord) == "A#");
    CHECK (first.numeral == utf8 ("\xe2\x99\xad" "VII"));
    CHECK (first.feel == "Rock swagger");
    CHECK (first.surprise == 1);

    // A minor, the v chord: the major V pulls home, and does the same job
    const auto minor = Chords::swapOptions (makeChord (4, Q::minor), 9, 5);
    const auto& pull = *std::find_if (minor.begin(), minor.end(), [] (const auto& o) { return o.twist; });
    CHECK (Chords::name (pull.chord) == "E");
    CHECK (pull.feel == "Strong pull home");
    CHECK (pull.sameJob);

    // C Mixolydian already has Bb, so it isn't a twist there
    CHECK (swapNames (Chords::swapOptions (makeChord (0, Q::major), 0, 4), true).count ("A#") == 0);

    CHECK (Chords::surpriseDots (2) == utf8 ("\xe2\x97\x8f\xe2\x97\x8f\xe2\x97\x8b"));
}

TEST_CASE ("Swap menu: colour carries over only where it fits", "[chords][swap]")
{
    using Q = Chords::Quality;
    using S = Chords::Seventh;
    using U = Chords::Upper;

    // C major, Fmaj7: ii and vi keep a 7th, the minor iv gets its own (Fm7),
    // and bVII takes the flat 7th from the minor scale it's borrowed from
    const auto options = Chords::swapOptions (makeChord (5, Q::major, S::major7), 0, 1);
    const auto names = [&] (bool twists) { return swapNames (options, twists); };
    CHECK ((names (false) == std::set<juce::String> { "Dm7", "Am7" }));
    CHECK (names (true).count ("Fm7") == 1);
    CHECK (names (true).count ("A#7") == 1);

    // Plain triads stay plain
    for (const auto& o : Chords::swapOptions (makeChord (0, Q::major), 0, 1))
    {
        CHECK (o.chord.seventh == S::none);
        CHECK (o.chord.upper == U::none);
    }

    // Length, lowest note, octave and spread stay with the slot
    auto chord = makeChord (7, Q::major, S::minor7, U::ninth);
    chord.length = 32;
    chord.inversion = 1;
    chord.octave = -1;
    chord.spread = true;
    for (const auto& o : Chords::swapOptions (chord, 0, 1))
    {
        CHECK (o.chord.length == 32);
        CHECK (o.chord.inversion == 1);
        CHECK (o.chord.octave == -1);
        CHECK (o.chord.spread);
    }
}

TEST_CASE ("Swap menu works in every key and scale", "[chords][swap]")
{
    int failures = 0;
    for (int scale = 1; scale < Engine::numScaleChoices; ++scale)
        for (int key = 0; key < 12; ++key)
            for (const auto& home : Chords::diatonicChords (key, scale))
                for (auto seventh : { Chords::Seventh::none, Chords::Seventh::minor7, Chords::Seventh::major7 })
                {
                    const auto chord = makeChord (home.root, home.quality, seventh, Chords::Upper::ninth);
                    const auto options = Chords::swapOptions (chord, key, scale);
                    const auto& parent = Chords::parentScale (scale);

                    for (const auto& o : options)
                    {
                        bool ok = o.surprise >= 1 && o.surprise <= 3 && o.numeral.isNotEmpty() && o.feel.isNotEmpty();
                        ok = ok && ! (o.chord.root == chord.root && o.chord.quality == chord.quality);
                        ok = ok && o.twist == Chords::isBorrowed (o.chord, key, scale);

                        // Safe swaps: every note, colour included, is in the key
                        if (! o.twist)
                            for (int interval : Chords::intervals (o.chord))
                                ok = ok && std::find (parent.begin(), parent.end(), ((o.chord.root - key + interval) % 12 + 12) % 12) != parent.end();

                        if (! ok)
                            ++failures;
                    }
                }
    CHECK (failures == 0);
}

//==============================================================================
// Copy loop

TEST_CASE ("Copy loop adds the loop again, or doubles everything", "[chords][copy]")
{
    auto p = Chords::generate (makeSettings (4, 0, 1, 0), 42);
    REQUIRE (p.chords.size() == 4);
    const auto original = p.chords;

    // Once more: 4 -> 8 bars, the same four chords again
    REQUIRE (Chords::addLoop (p));
    REQUIRE (p.chords.size() == 8);
    CHECK (p.copiedLoop == 4);
    CHECK (p.totalSteps() == 8 * Engine::stepsPerBar);
    CHECK (p.chords[4].start == 4 * Engine::stepsPerBar);
    for (size_t i = 0; i < 8; ++i)
        CHECK (p.chords[i].sameHarmony (original[i % 4]));
    CHECK (Chords::loopLength (p) == Chords::loopLength ([&] { auto q = p; q.chords = original; return q; }()));

    // A twist in the second loop stays where it is: the next copy is the first loop
    p.chords[7].root = (p.chords[7].root + 1) % 12;
    REQUIRE (Chords::addLoop (p));
    REQUIRE (p.chords.size() == 12);
    for (size_t i = 8; i < 12; ++i)
        CHECK (p.chords[i].sameHarmony (original[i - 8]));
    CHECK (! p.chords[11].sameHarmony (p.chords[7]));

    // Double everything copies the twist too, and the loop is still the first four
    REQUIRE (Chords::doubleEverything (p));
    REQUIRE (p.chords.size() == 24);
    CHECK (p.chords[19].sameHarmony (p.chords[7]));
    CHECK (p.copiedLoop == 4);
    CHECK (p.totalSteps() == 24 * Engine::stepsPerBar);

    // Never past 32 bars
    CHECK (! Chords::doubleEverything (p));
    CHECK (p.chords.size() == 24);
    CHECK (Chords::addLoop (p));
    CHECK (Chords::addLoop (p));
    CHECK (p.totalSteps() == Chords::maxBars * Engine::stepsPerBar);
    CHECK (! Chords::addLoop (p));
    CHECK (p.chords.size() == 32);
}

//==============================================================================
// Lock and reroll

TEST_CASE ("New chords keeps locked chords and rerolls the rest", "[chords][lock]")
{
    int changedSomewhere = 0, runs = 0;
    for (juce::int64 seed = 1; seed <= 300; ++seed)
    {
        const auto settings = makeSettings (4, (int) seed % 12, (int) seed % Engine::numScaleChoices, (int) seed % 3, (int) seed % 4);
        auto p = Chords::generate (settings, seed);
        const int lockAt = (int) (seed % (juce::int64) p.chords.size());
        p.chords[(size_t) lockAt].locked = true;
        p.chords[(size_t) lockAt].octave = 1; // an override that must survive too

        const auto rerolled = Chords::reroll (p, settings, seed + 1000);
        ++runs;

        REQUIRE (rerolled.chords.size() == p.chords.size());
        const auto& kept = rerolled.chords[(size_t) lockAt];
        CHECK (kept.locked);
        CHECK (kept.sameHarmony (p.chords[(size_t) lockAt]));
        CHECK (kept.octave == 1);

        bool changed = false;
        for (size_t i = 0; i < p.chords.size(); ++i)
        {
            CHECK (rerolled.chords[i].start == p.chords[i].start);
            CHECK (rerolled.chords[i].length == p.chords[i].length);
            changed = changed || ! rerolled.chords[i].sameHarmony (p.chords[i]);
        }
        changedSomewhere += changed ? 1 : 0;
        CHECK (rerolled.edited);
        CHECK (Chords::fingerprint (rerolled) != 0);
    }
    CHECK (changedSomewhere > runs * 9 / 10); // a reroll nearly always changes something
}

TEST_CASE ("A reroll stays a loop, and copies keep their own locked twists", "[chords][lock]")
{
    const auto settings = makeSettings (4, 0, 1, 0);
    auto p = Chords::generate (settings, 21);
    REQUIRE (Chords::addLoop (p)); // 8 chords: the loop twice
    p.chords[1].locked = true;                                   // in the loop
    p.chords[7].root = 10;                                       // a twist (Bb) near the end...
    p.chords[7].quality = Chords::Quality::major;
    p.chords[7].locked = true;                                   // ...locked

    for (juce::int64 seed = 1; seed <= 50; ++seed)
    {
        const auto r = Chords::reroll (p, settings, seed);
        REQUIRE (r.chords.size() == 8);
        CHECK (r.chords[1].sameHarmony (p.chords[1]));
        CHECK (r.chords[7].sameHarmony (p.chords[7]));
        for (size_t i = 4; i < 7; ++i)
            CHECK (r.chords[i].sameHarmony (r.chords[i - 4])); // the copy follows the new loop
        CHECK (r.copiedLoop == 4);
    }
}

TEST_CASE ("Rerolled chords fit the key", "[chords][lock]")
{
    CHECK (countFailures ([] (const Chords::Progression& generated) {
        auto p = generated;
        p.chords[0].locked = true;
        const auto r = Chords::reroll (p, p.settings, p.seed + 1);
        for (size_t i = 1; i < r.chords.size(); ++i)
        {
            const auto& c = r.chords[i];
            if (c.quality == Chords::Quality::diminished || c.quality == Chords::Quality::augmented)
                return false;
            // In the scale, or one of the common borrowed chords in plain major/minor
            if (Chords::isBorrowed (c, r.settings.key, r.scale) && r.scale != 1 && r.scale != 5 && r.scale != 2 && r.scale != 6 && r.scale != 10)
                return false;
        }
        return true;
    }) == 0);
}
