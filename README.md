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

v1.0.0: all ten stages. Stage 10: Undo and Redo for every change (Ctrl+Z), Favourites you can load in any project (saved in Documents\Melody Maker\Favourites), a resizable window, and piano roll zoom. Stage 9: lock and reroll. Lock a chord (in the chord editor) or a melody bar (click it), and New chords / New melody keep it while rewriting the rest around it. The preview also goes out as MIDI: put 4OSC (or any synth) right after Melody Maker on the same track to hear it play the idea, and switch Tone off. Stage 8: hear the idea in the plugin. Play loops it with a simple tone at the song's tempo, and With DAW plays it in time when Waveform plays; hidden lanes stay quiet. Stage 7: the melody is written over the chords, as long as they are: a hook that comes back every loop, answered by a phrase that lands home, with chord notes on the strong beats. Stage 6b: smarter chords, and twist tools. Click a chord, press Swap, and pick a safe swap (same job, in key) or a twist (a borrowed chord, rated for surprise); twists get a star in the chord strip. Copy loop repeats the progression (the loop once more, or everything doubled) so you can twist a chord near the end. Suggestions come from a library of named progressions (shown with their numerals, like "vi-IV-I-V | Minor start"), with a Style setting (Pop, House, Deep house, Trance), a Loop length (1, 2, 4 or 8 chords) and a Soul colour switch. Stage 6: separate lanes, and a chord editor (click any chord to change it, add or remove chords). Stage 5: chord progressions from real pop and dance patterns, plus a melody, each dragged into the DAW as its own MIDI clip (with a separate bass clip).
