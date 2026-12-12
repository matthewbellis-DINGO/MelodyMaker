#include "helpers/test_helpers.h"
#include <PluginProcessor.h>
#include <catch2/catch_test_macros.hpp>

// Stage 8: the preview sound (source/Preview.*)

namespace
{
    // Runs the plugin for a number of blocks (no DAW: like the standalone app) and
    // returns the loudest sample, or -1 if anything wasn't a number
    float runBlocks (PluginProcessor& plugin, int blocks)
    {
        juce::AudioBuffer<float> buffer (2, 512);
        juce::MidiBuffer midi;
        float peak = 0.0f;
        for (int i = 0; i < blocks; ++i)
        {
            plugin.processBlock (buffer, midi);
            for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
                for (int s = 0; s < buffer.getNumSamples(); ++s)
                {
                    const float v = buffer.getSample (channel, s);
                    if (! std::isfinite (v))
                        return -1.0f;
                    peak = juce::jmax (peak, std::abs (v));
                }
        }
        return peak;
    }
}

TEST_CASE ("Play makes sound; Stop and hidden lanes are quiet", "[preview]")
{
    PluginProcessor plugin;
    plugin.prepareToPlay (48000.0, 512);
    plugin.generateChords();
    plugin.generateMelody();

    CHECK (runBlocks (plugin, 20) == 0.0f); // silent until Play

    plugin.setPreviewPlaying (true);
    const float playing = runBlocks (plugin, 100);
    CHECK (playing > 0.01f);
    CHECK (playing < 1.0f);
    CHECK (plugin.getPreviewStep() >= 0.0);

    plugin.setPreviewPlaying (false);
    runBlocks (plugin, 40); // let the last notes ring out
    CHECK (runBlocks (plugin, 10) == 0.0f);
    CHECK (plugin.getPreviewStep() < 0.0);

    for (int lane = 0; lane < 3; ++lane)
        plugin.setLaneVisible (lane, false);
    plugin.setPreviewPlaying (true);
    CHECK (runBlocks (plugin, 100) == 0.0f);
}

TEST_CASE ("Each part plays on its own lane", "[preview]")
{
    PluginProcessor plugin;
    plugin.prepareToPlay (44100.0, 512);
    plugin.generateChords();
    plugin.generateMelody();

    for (int only = 0; only < 3; ++only)
    {
        for (int lane = 0; lane < 3; ++lane)
            plugin.setLaneVisible (lane, lane == only);
        plugin.setPreviewPlaying (true);
        CHECK (runBlocks (plugin, 200) > 0.005f);
        plugin.setPreviewPlaying (false);
        runBlocks (plugin, 40);
    }
}

TEST_CASE ("A new idea while playing leaves no notes stuck", "[preview]")
{
    PluginProcessor plugin;
    plugin.prepareToPlay (48000.0, 256);
    plugin.generateChords();
    plugin.generateMelody();
    plugin.setPreviewPlaying (true);

    for (int i = 0; i < 5; ++i)
    {
        runBlocks (plugin, 37);
        plugin.generateChords();
        runBlocks (plugin, 23);
        plugin.generateMelody();
    }

    plugin.setPreviewPlaying (false);
    runBlocks (plugin, 80);
    CHECK (runBlocks (plugin, 10) == 0.0f);
}

TEST_CASE ("The preview's sequence follows the idea", "[preview]")
{
    Engine::Settings s;
    auto chords = Chords::generate (s, 4);
    Chords::addLoop (chords);
    const auto melody = TopLine::write (s, chords, 8);
    const auto sequence = Preview::makeSequence (melody, chords);

    CHECK (sequence->totalSteps == chords.totalSteps());
    size_t ons = 0, offs = 0;
    for (const auto& step : sequence->ons)
        ons += step.size();
    for (const auto& step : sequence->offs)
        offs += step.size();
    CHECK (ons == melody.notes.size() + Chords::chordNotes (chords).size() + Chords::bassNotes (chords).size());
    CHECK (offs == ons);

    CHECK (Preview::makeSequence ({}, {})->totalSteps == 0); // nothing to play
}

TEST_CASE ("With DAW is saved with the project", "[preview][state]")
{
    PluginProcessor original;
    CHECK (original.isPlayWithDaw()); // on by default
    original.setPlayWithDaw (false);

    juce::MemoryBlock saved;
    original.getStateInformation (saved);

    PluginProcessor reopened;
    reopened.setStateInformation (saved.getData(), (int) saved.getSize());
    CHECK (! reopened.isPlayWithDaw());
}

TEST_CASE ("The preview goes out as MIDI, and every note it starts it ends", "[preview][midi]")
{
    PluginProcessor plugin;
    CHECK (plugin.producesMidi());
    plugin.prepareToPlay (48000.0, 512);
    plugin.generateChords();
    plugin.generateMelody();
    plugin.setPreviewTone (false); // MIDI only: for a synth after the plugin
    plugin.setPreviewPlaying (true);

    juce::AudioBuffer<float> buffer (2, 512);
    std::array<int, 128> held {};
    int noteOns = 0, problems = 0;
    float peak = 0.0f;
    const auto run = [&] (int blocks) {
        for (int i = 0; i < blocks; ++i)
        {
            juce::MidiBuffer midi;
            plugin.processBlock (buffer, midi);
            peak = juce::jmax (peak, buffer.getMagnitude (0, buffer.getNumSamples()));
            for (const auto meta : midi)
            {
                const auto message = meta.getMessage();
                const auto note = (size_t) message.getNoteNumber();
                if (message.isNoteOn())
                {
                    ++noteOns;
                    problems += held[note]++ > 0 ? 1 : 0; // started twice
                }
                else if (message.isNoteOff())
                {
                    problems += held[note]-- <= 0 ? 1 : 0; // ended but never started
                }
            }
        }
    };

    run (200);
    plugin.generateMelody(); // a new idea mid-play
    run (100);
    plugin.setLaneVisible (0, false);
    run (100);
    plugin.setPreviewPlaying (false);
    run (5);

    CHECK (noteOns > 0);
    CHECK (problems == 0);
    CHECK (peak == 0.0f); // Tone off: no sound of its own
    for (int count : held)
        CHECK (count == 0); // nothing left hanging
}

TEST_CASE ("The Tone switch is saved with the project", "[preview][state]")
{
    PluginProcessor original;
    CHECK (original.isPreviewTone()); // on by default
    original.setPreviewTone (false);

    juce::MemoryBlock saved;
    original.getStateInformation (saved);
    PluginProcessor reopened;
    reopened.setStateInformation (saved.getData(), (int) saved.getSize());
    CHECK (! reopened.isPreviewTone());
}
