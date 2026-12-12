# Melody Maker

A VST3 instrument plugin that writes a short starter melody, so a song never starts from an empty piano roll. Pick bars, key, scale, mood and busyness, lock the notes you like, reroll the rest, then drag the melody into your DAW as a MIDI clip.

Built with [JUCE](https://juce.com) and CMake, starting from the [Pamplejuce](https://github.com/sudara/pamplejuce) template.

## Building on Windows

Needs Visual Studio 2026 (Community is fine) with the "Desktop development with C++" workload, and Git.

```powershell
git clone --recurse-submodules https://github.com/matthewbellis-DINGO/MelodyMaker.git
cd MelodyMaker
.\build.cmd
```

The built plugin is copied to `..\VST3\Melody Maker.vst3`.

## Status

Stage 6 of 10: separate lanes, and a chord editor (click any chord to change it, add or remove chords). Stage 5: chord progressions from real pop and dance patterns, plus a melody, each dragged into the DAW as its own MIDI clip (with a separate bass clip).
