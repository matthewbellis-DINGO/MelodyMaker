#include <TopLine.h>
#include <catch2/catch_test_macros.hpp>
#include <algorithm>

// Stage 7: the melody written over the chords (source/TopLine.*)

namespace
{
    bool has (const std::vector<int>& list, int value) { return std::find (list.begin(), list.end(), value) != list.end(); }
    int pitchClass (int pitch) { return ((pitch % 12) + 12) % 12; }

    int chordAt (const Chords::Progression& p, int step)
    {
        for (size_t i = 0; i < p.chords.size(); ++i)
            if (step >= p.chords[i].start && step < p.chords[i].start + p.chords[i].length)
                return (int) i;
        return (int) p.chords.size() - 1;
    }

    Chords::Chord chord (int root, Chords::Quality quality, int length = 16)
    {
        Chords::Chord c;
        c.root = root;
        c.quality = quality;
        c.length = length;
        return c;
    }

    Chords::Progression progression (int key, int scale, std::vector<Chords::Chord> chords)
    {
        Chords::Progression p;
        p.settings.key = key;
        p.scale = scale;
        p.chords = std::move (chords);
        Chords::relayout (p);
        Chords::revoice (p);
        return p;
    }

    // Lots of settings, chords and seeds: every scale, mood and style, busyness from
    // 0 to 100%, all keys, 2- and 4-chord loops, some copied to 8 bars
    template <typename Check>
    int countFailures (Check check)
    {
        int failures = 0;
        for (int seed = 1; seed <= 400; ++seed)
            for (int scaleChoice = 0; scaleChoice < Engine::numScaleChoices; ++scaleChoice)
            {
                Engine::Settings s;
                s.scaleChoice = scaleChoice;
                s.key = seed % 12;
                s.mood = seed % 3;
                s.style = (seed / 3) % 4;
                s.busyness = (float) (seed % 5) / 4.0f;
                s.loopLength = seed % 2 == 0 ? 4 : 2;
                s.soul = seed % 7 == 0;

                auto chords = Chords::generate (s, seed);
                if (seed % 3 == 0)
                    Chords::addLoop (chords);
                const auto melody = TopLine::write (s, chords, seed * 31 + 7);
                if (! check (chords, melody))
                    ++failures;
            }
        return failures;
    }
}

TEST_CASE ("The melody is as long as the chords", "[melody][topline]")
{
    CHECK (countFailures ([] (const Chords::Progression& chords, const Engine::Melody& melody) {
        if (melody.totalSteps() != chords.totalSteps() || melody.notes.empty())
            return false;

        for (size_t i = 0; i < melody.notes.size(); ++i)
        {
            const auto& n = melody.notes[i];
            if (n.start < 0 || n.length < 1 || n.start + n.length > melody.totalSteps() || n.pitch < 55 || n.pitch > 79)
                return false;
            if (i + 1 < melody.notes.size() && n.start + n.length > melody.notes[i + 1].start)
                return false; // one note at a time
        }

        for (int bar = 0; bar < melody.totalSteps() / Engine::stepsPerBar; ++bar)
        {
            bool sounding = false;
            for (const auto& n : melody.notes)
                sounding = sounding || (n.start < (bar + 1) * Engine::stepsPerBar && n.start + n.length > bar * Engine::stepsPerBar);
            if (! sounding)
                return false; // no empty bars
        }
        return true;
    }) == 0);

    // An odd number of bars (5) still works: the last phrase is one bar
    const auto five = progression (0, 1, { chord (0, Chords::Quality::major), chord (9, Chords::Quality::minor), chord (5, Chords::Quality::major),
                                           chord (7, Chords::Quality::major), chord (0, Chords::Quality::major) });
    const auto melody = TopLine::write ({}, five, 3);
    CHECK (melody.totalSteps() == 5 * Engine::stepsPerBar);
    CHECK (melody.notes.back().start >= 4 * Engine::stepsPerBar);
}

TEST_CASE ("Beats 1 and 3 land on chord notes, everything fits the chord", "[melody][topline]")
{
    CHECK (countFailures ([] (const Chords::Progression& chords, const Engine::Melody& melody) {
        for (const auto& n : melody.notes)
        {
            const auto& c = chords.chords[(size_t) chordAt (chords, n.start)];
            const int position = n.start % Engine::stepsPerBar;
            if ((position == 0 || position == 8) && ! has (TopLine::chordTones (c), pitchClass (n.pitch)))
                return false;
            if (! has (TopLine::palette (c, chords.settings.key, chords.scale), pitchClass (n.pitch)))
                return false;
        }
        return true;
    }) == 0);
}

TEST_CASE ("Mostly steps, never a leap past an octave", "[melody][topline]")
{
    int moves = 0, steps = 0;
    CHECK (countFailures ([&] (const Chords::Progression&, const Engine::Melody& melody) {
        for (size_t i = 1; i < melody.notes.size(); ++i)
        {
            const int move = std::abs (melody.notes[i].pitch - melody.notes[i - 1].pitch);
            if (move > 12)
                return false;
            ++moves;
            steps += move <= 2 ? 1 : 0;
        }
        return true;
    }) == 0);
    CHECK ((float) steps / (float) moves > 0.55f);
}

TEST_CASE ("The hook comes back, and each answer starts like it", "[melody][topline]")
{
    // C major, vi-IV-I-V, copied to 8 bars: bars 5-6 are bars 1-2 again
    auto chords = progression (0, 1, { chord (9, Chords::Quality::minor), chord (5, Chords::Quality::major), chord (0, Chords::Quality::major), chord (7, Chords::Quality::major) });
    REQUIRE (Chords::addLoop (chords));

    for (juce::int64 seed = 1; seed <= 50; ++seed)
    {
        Engine::Settings s;
        s.busyness = (float) (seed % 5) / 4.0f;
        const auto melody = TopLine::write (s, chords, seed);

        std::vector<Engine::Note> hook, again;
        std::vector<int> firstBar, answerBar;
        for (const auto& n : melody.notes)
        {
            if (n.start < 32)
                hook.push_back (n);
            if (n.start >= 64 && n.start < 96)
                again.push_back ({ n.start - 64, n.length, n.pitch, n.velocity });
            if (n.start < 16)
                firstBar.push_back (n.start);
            if (n.start >= 32 && n.start < 48)
                answerBar.push_back (n.start - 32);
        }
        CHECK ((hook == again));
        CHECK (firstBar == answerBar); // the answer opens with the hook's rhythm
    }
}

TEST_CASE ("It ends on the home note when the last chord has it", "[melody][topline]")
{
    CHECK (countFailures ([] (const Chords::Progression& chords, const Engine::Melody& melody) {
        const auto tones = TopLine::chordTones (chords.chords.back());
        const int home = pitchClass (chords.settings.key);
        return ! has (tones, home) || pitchClass (melody.notes.back().pitch) == home;
    }) == 0);
}

TEST_CASE ("Over a twist, the melody uses the twist's notes", "[melody][topline]")
{
    // C major with the minor iv (Fm: F, Ab, C) in place of IV: no A natural over it
    const auto chords = progression (0, 1, { chord (0, Chords::Quality::major), chord (5, Chords::Quality::minor), chord (7, Chords::Quality::major), chord (0, Chords::Quality::major) });
    const auto palette = TopLine::palette (chords.chords[1], 0, 1);
    CHECK (has (palette, 8));
    CHECK (! has (palette, 9));

    int overTwist = 0;
    for (juce::int64 seed = 1; seed <= 200; ++seed)
        for (const auto& n : TopLine::write ({}, chords, seed).notes)
            if (chordAt (chords, n.start) == 1)
            {
                ++overTwist;
                CHECK (pitchClass (n.pitch) != 9);
            }
    CHECK (overTwist > 0);

    // In-key chords keep the whole scale
    CHECK (TopLine::palette (chords.chords[0], 0, 1).size() == 7);
}

TEST_CASE ("Busyness sets how many notes", "[melody][topline]")
{
    const auto chords = progression (0, 1, { chord (0, Chords::Quality::major), chord (9, Chords::Quality::minor), chord (5, Chords::Quality::major), chord (7, Chords::Quality::major) });
    size_t sparse = 0, busy = 0;
    for (juce::int64 seed = 1; seed <= 100; ++seed)
    {
        Engine::Settings s;
        s.busyness = 0.0f;
        sparse += TopLine::write (s, chords, seed).notes.size();
        s.busyness = 1.0f;
        busy += TopLine::write (s, chords, seed).notes.size();
    }
    CHECK (busy > 3 * sparse);
}

TEST_CASE ("Same chords and seed, same melody", "[melody][topline]")
{
    Engine::Settings s;
    const auto chords = Chords::generate (s, 12);
    const auto a = TopLine::write (s, chords, 99);
    const auto b = TopLine::write (s, chords, 99);
    const auto c = TopLine::write (s, chords, 100);
    CHECK ((a.notes == b.notes));
    CHECK (! (a.notes == c.notes));
    CHECK (a.scale == chords.scale);
    CHECK (a.overChords == Chords::fingerprint (chords));
}

TEST_CASE ("The chords' fingerprint changes with the chords, not their voicing", "[chords][topline]")
{
    Engine::Settings s;
    auto chords = Chords::generate (s, 5);
    const auto print = Chords::fingerprint (chords);
    CHECK (print != 0);

    auto revoiced = chords;
    revoiced.chords[0].voicing = { 1, 2, 3 };
    revoiced.chords[0].octave = 1;
    CHECK (Chords::fingerprint (revoiced) == print);

    auto changed = chords;
    changed.chords[1].root = (changed.chords[1].root + 2) % 12;
    CHECK (Chords::fingerprint (changed) != print);

    auto longer = chords;
    Chords::addLoop (longer);
    CHECK (Chords::fingerprint (longer) != print);
}

//==============================================================================
// Lock and reroll

TEST_CASE ("New melody keeps locked bars note for note", "[melody][topline][lock]")
{
    auto chords = progression (0, 1, { chord (9, Chords::Quality::minor), chord (5, Chords::Quality::major), chord (0, Chords::Quality::major), chord (7, Chords::Quality::major) });
    REQUIRE (Chords::addLoop (chords)); // 8 bars

    for (juce::int64 seed = 1; seed <= 60; ++seed)
    {
        Engine::Settings s;
        s.busyness = (float) (seed % 5) / 4.0f;
        auto first = TopLine::write (s, chords, seed);
        first.lockedBars = { 1, 6 };

        const auto second = TopLine::write (s, chords, seed + 500, &first);
        CHECK (second.lockedBars == first.lockedBars);

        const auto inBar = [] (const Engine::Melody& m, int bar) {
            std::vector<std::pair<int, int>> notes;
            for (const auto& n : m.notes)
                if (n.start / Engine::stepsPerBar == bar)
                    notes.push_back ({ n.start, n.pitch });
            return notes;
        };
        CHECK (inBar (second, 1) == inBar (first, 1));
        CHECK (inBar (second, 6) == inBar (first, 6));

        // Bar 1 is the question's ending: bar 5, the question's ending again, follows its rhythm
        std::vector<int> rhythm1, rhythm5;
        for (const auto& n : second.notes)
        {
            if (n.start / 16 == 1)
                rhythm1.push_back (n.start % 16);
            if (n.start / 16 == 5)
                rhythm5.push_back (n.start % 16);
        }
        CHECK (rhythm1 == rhythm5);

        for (size_t i = 0; i + 1 < second.notes.size(); ++i)
            CHECK (second.notes[i].start + second.notes[i].length <= second.notes[i + 1].start); // no overlaps
    }
}

TEST_CASE ("Locking the hook's opening bar: every phrase opens with it", "[melody][topline][lock]")
{
    auto chords = progression (0, 1, { chord (0, Chords::Quality::major), chord (0, Chords::Quality::major), chord (9, Chords::Quality::minor), chord (9, Chords::Quality::minor) });
    REQUIRE (Chords::addLoop (chords)); // C C Am Am, twice
    Engine::Settings s;

    auto first = TopLine::write (s, chords, 3);
    // Lock the second phrase's opening bar (index 2, over Am): every other phrase now opens with it
    first.lockedBars = { 2 };
    const auto second = TopLine::write (s, chords, 77, &first);

    const auto starts = [&] (int bar) {
        std::vector<int> result;
        for (const auto& n : second.notes)
            if (n.start / 16 == bar)
                result.push_back (n.start % 16);
        return result;
    };
    CHECK (starts (0) == starts (2));
    CHECK (starts (4) == starts (2));
    CHECK (starts (6) == starts (2));
}

TEST_CASE ("Without chords, locked bars are kept too", "[melody][lock]")
{
    Engine::Settings s;
    s.bars = 4;
    auto old = Engine::generate (s, 1);
    old.lockedBars = { 2 };
    auto fresh = Engine::generate (s, 2);
    Engine::keepLockedBars (fresh, old);

    CHECK (fresh.lockedBars == std::vector<int> { 2 });
    std::vector<Engine::Note> a, b;
    for (const auto& n : old.notes)
        if (n.start / 16 == 2)
            a.push_back ({ n.start, 0, n.pitch, n.velocity });
    for (const auto& n : fresh.notes)
        if (n.start / 16 == 2)
            b.push_back ({ n.start, 0, n.pitch, n.velocity });
    CHECK ((a == b));
    for (size_t i = 0; i + 1 < fresh.notes.size(); ++i)
        CHECK (fresh.notes[i].start + fresh.notes[i].length <= fresh.notes[i + 1].start);
}
