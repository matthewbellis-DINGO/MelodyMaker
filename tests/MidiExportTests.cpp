#include <MidiExport.h>
#include <ChordEngine.h>
#include <catch2/catch_test_macros.hpp>
#include <catch2/catch_approx.hpp>

namespace
{
    Engine::Melody sampleMelody()
    {
        Engine::Settings settings;
        settings.bars = 2;
        settings.key = 9;         // A
        settings.scaleChoice = 0; // From mood
        settings.mood = 1;        // Dark
        settings.busyness = 0.5f;
        return Engine::generate (settings, 48213);
    }

    // The notes in a MIDI file, back in the engine's 16th-note steps
    std::vector<Engine::Note> notesIn (const juce::MidiFile& file)
    {
        REQUIRE (file.getNumTracks() >= 1);
        juce::MidiMessageSequence track (*file.getTrack (file.getNumTracks() - 1));
        track.updateMatchedPairs();

        std::vector<Engine::Note> notes;
        for (int i = 0; i < track.getNumEvents(); ++i)
        {
            auto* event = track.getEventPointer (i);
            if (! event->message.isNoteOn())
                continue;

            REQUIRE (event->noteOffObject != nullptr);
            const int startTick = juce::roundToInt (event->message.getTimeStamp());
            const int endTick = juce::roundToInt (event->noteOffObject->message.getTimeStamp());

            Engine::Note note;
            note.start = startTick / MidiExport::ticksPerStep;
            note.length = (endTick - startTick) / MidiExport::ticksPerStep;
            note.pitch = event->message.getNoteNumber();
            note.velocity = event->message.getVelocity();
            notes.push_back (note);
        }
        return notes;
    }
}

TEST_CASE ("The MIDI file has the melody's notes, timing and velocity", "[midi]")
{
    const auto melody = sampleMelody();
    const auto notes = notesIn (MidiExport::createMidiFile (melody, 0, 120.0, "Test"));

    REQUIRE (notes.size() == melody.notes.size());
    CHECK ((notes == melody.notes));
}

TEST_CASE ("Octave moves every note by 12 semitones", "[midi]")
{
    const auto melody = sampleMelody();
    const auto notes = notesIn (MidiExport::createMidiFile (melody, 2, 120.0, "Test"));

    REQUIRE (notes.size() == melody.notes.size());
    for (size_t i = 0; i < notes.size(); ++i)
        CHECK (notes[i].pitch == melody.notes[i].pitch + 24);
}

TEST_CASE ("Pitches stay inside MIDI's range at extreme octaves", "[midi]")
{
    Engine::Melody melody;
    melody.settings.bars = 2;
    melody.notes = { { 0, 4, 126, 100 }, { 4, 4, 2, 100 } };

    CHECK (notesIn (MidiExport::createMidiFile (melody, 3, 120.0, "Test"))[0].pitch == 127);
    CHECK (notesIn (MidiExport::createMidiFile (melody, -3, 120.0, "Test"))[1].pitch == 0);
}

TEST_CASE ("The MIDI file carries the name, the project tempo and whole bars", "[midi]")
{
    const auto melody = sampleMelody();
    const auto file = MidiExport::createMidiFile (melody, 0, 128.0, "My melody");
    const auto& track = *file.getTrack (0);

    bool foundName = false, foundTempo = false;
    double endOfTrack = -1.0;

    for (int i = 0; i < track.getNumEvents(); ++i)
    {
        const auto& message = track.getEventPointer (i)->message;

        if (message.isTextMetaEvent() && message.getMetaEventType() == 3)
            foundName = message.getTextFromTextMetaEvent() == "My melody";

        if (message.isTempoMetaEvent())
            foundTempo = message.getTempoSecondsPerQuarterNote() == Catch::Approx (60.0 / 128.0).epsilon (0.001);

        if (message.isEndOfTrackMetaEvent())
            endOfTrack = message.getTimeStamp();
    }

    CHECK (file.getTimeFormat() == MidiExport::ticksPerQuarterNote);
    CHECK (foundName);
    CHECK (foundTempo);
    CHECK (endOfTrack == (double) (melody.totalSteps() * MidiExport::ticksPerStep)); // 2 bars
}

TEST_CASE ("A written file reads back with the same notes", "[midi]")
{
    const auto folder = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("MelodyMakerTests");
    const auto melody = sampleMelody();

    const auto written = MidiExport::writeToFolder (melody, 1, 124.0, "A Phrygian test", folder);
    REQUIRE (written.existsAsFile());
    CHECK (written.getFileName() == "A Phrygian test.mid");

    juce::MidiFile readBack;
    juce::FileInputStream stream (written);
    REQUIRE (stream.openedOk());
    REQUIRE (readBack.readFrom (stream));

    const auto notes = notesIn (readBack);
    REQUIRE (notes.size() == melody.notes.size());
    for (size_t i = 0; i < notes.size(); ++i)
    {
        CHECK (notes[i].start == melody.notes[i].start);
        CHECK (notes[i].length == melody.notes[i].length);
        CHECK (notes[i].pitch == melody.notes[i].pitch + 12);
    }

    // A name that isn't a valid file name still gives a usable file
    const auto awkward = MidiExport::writeToFolder (melody, 0, 120.0, "C#: one/two?", folder);
    CHECK (awkward.existsAsFile());
    CHECK (awkward.hasFileExtension (".mid"));

    folder.deleteRecursively();
}

TEST_CASE ("A chord clip has every chord note, held for the chord's length", "[midi][chords]")
{
    Engine::Settings settings;
    settings.bars = 4;
    settings.key = 9;
    settings.mood = 2; // Dreamy: 7ths and 9ths, so lots of notes
    const auto progression = Chords::generate (settings, 31);
    const auto expected = Chords::chordNotes (progression);

    auto notes = notesIn (MidiExport::createMidiFile (expected, progression.totalSteps(), 0, 120.0, "Chords"));
    auto sorted = expected;
    auto byTimeThenPitch = [] (const Engine::Note& a, const Engine::Note& b) { return std::tie (a.start, a.pitch) < std::tie (b.start, b.pitch); };
    std::sort (notes.begin(), notes.end(), byTimeThenPitch);
    std::sort (sorted.begin(), sorted.end(), byTimeThenPitch);

    REQUIRE (notes.size() == sorted.size());
    CHECK ((notes == sorted));
}
