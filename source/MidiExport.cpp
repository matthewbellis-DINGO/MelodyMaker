#include "MidiExport.h"

namespace MidiExport
{
    juce::MidiFile createMidiFile (const std::vector<Engine::Note>& notes, int totalSteps, int octaveShift, double bpm, const juce::String& name)
    {
        juce::MidiMessageSequence track;

        // Header events at the very start. The tempo matches the project, so the clip lines
        // up whether the DAW places it by beats or by seconds.
        const double safeBpm = juce::jlimit (20.0, 400.0, bpm);
        track.addEvent (juce::MidiMessage::textMetaEvent (3, name), 0.0); // 3 = track name
        track.addEvent (juce::MidiMessage::tempoMetaEvent (juce::roundToInt (60000000.0 / safeBpm)), 0.0);
        track.addEvent (juce::MidiMessage::timeSignatureMetaEvent (4, 4), 0.0);

        for (const auto& note : notes)
        {
            const int pitch = juce::jlimit (0, 127, note.pitch + 12 * octaveShift);
            const auto velocity = (juce::uint8) juce::jlimit (1, 127, note.velocity);
            const double start = (double) (note.start * ticksPerStep);
            const double end = (double) ((note.start + note.length) * ticksPerStep);

            track.addEvent (juce::MidiMessage::noteOn (1, pitch, velocity), start);
            track.addEvent (juce::MidiMessage::noteOff (1, pitch), end);
        }

        track.updateMatchedPairs();
        track.addEvent (juce::MidiMessage::endOfTrack(), (double) (totalSteps * ticksPerStep));

        juce::MidiFile file;
        file.setTicksPerQuarterNote (ticksPerQuarterNote);
        file.addTrack (track);
        return file;
    }

    juce::MidiFile createMidiFile (const Engine::Melody& melody, int octaveShift, double bpm, const juce::String& name)
    {
        return createMidiFile (melody.notes, melody.totalSteps(), octaveShift, bpm, name);
    }

    juce::File writeToFolder (const Engine::Melody& melody, int octaveShift, double bpm, const juce::String& name, const juce::File& folder)
    {
        return writeToFolder (melody.notes, melody.totalSteps(), octaveShift, bpm, name, folder);
    }

    juce::File writeToFolder (const std::vector<Engine::Note>& notes, int totalSteps, int octaveShift, double bpm, const juce::String& name, const juce::File& folder)
    {
        if (! folder.createDirectory())
            return {};

        auto fileName = juce::File::createLegalFileName (name.trim());
        if (fileName.isEmpty())
            fileName = "Melody Maker";

        auto file = folder.getChildFile (fileName + ".mid");
        file.deleteFile();

        juce::FileOutputStream stream (file);
        if (! stream.openedOk() || ! createMidiFile (notes, totalSteps, octaveShift, bpm, name).writeTo (stream))
            return {};

        stream.flush();
        return file;
    }

    juce::File dragFolder()
    {
        return juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("Melody Maker");
    }
}
