# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Melody Maker

A VST3 instrument plugin that writes a short starter melody, previews it with one simple tone, and lets you drag it into the DAW as a MIDI clip. The full plan (controls, melody engine, 8 build stages) is the "Melody Idea Maker plugin plan" doc: https://claude.ai/artifact/Vo4RSrUtMA4oPxxz83xKSL

- Owner: Matthew Bellis. Develops on Windows, tests in Waveform Free.
- Names and IDs: PROJECT_NAME `MelodyMaker`, PRODUCT_NAME `Melody Maker`, COMPANY_NAME `Matthew Bellis`, manufacturer code `Mbel`, plugin code `Mmk1`. Don't change the codes: hosts use them to recognise the plugin in saved projects.
- Plugin type: instrument (IS_SYNTH, MIDI in, no MIDI out). Formats: VST3 and Standalone. AU, AUv3 and CLAP are off. Intel IPP is off.
- CI: GitHub Actions on a public repo (github.com/matthewbellis-DINGO/MelodyMaker). Windows only, no code signing yet.
- Settings live in `source/Params.h` (IDs, choice lists, defaults) and in the processor's `apvts`. Projects save choices by list position, so never rename an ID or reorder a list: add new choices at the end.
- Work one stage at a time, and let Matthew test each stage in Waveform before starting the next.
- Done: stage 1 (empty plugin), stage 2 (controls that save with the project), stage 3 (first engine and mini piano roll), stage 4 (drag out as a MIDI clip, melody name), stage 5 (chord progressions, Drag chords / melody / bass). Stage 6: lanes and the chord editor (click a chord; `source/ChordPanel.*`). Stage 6b part 1 (smarter chords: the named progression library, Style, Loop, Soul colour) part 2 (Swap menu with twists, star markers) and part 3 (Copy loop) are built. Stage 7 (melody over the chords, `source/TopLine.*`) stage 8 (preview sound, `source/Preview.*`), stage 9 (lock and reroll) and stage 10 (undo/redo, favourites, resizable window and zoom) are built: v1.0.0. The look (custom images in assets/images, colours, a font) was put off by Matthew for later.
- `source/PianoRoll.*` draws three stacked lanes (chords, melody, bass), each with its own pitch range, chord names above. Show/hide toggles are saved in the plugin state (`showChords`, `showMelody`, `showBass`). Dragging a lane drags that part out, the same as its Drag button.
- Chord editing goes through `PluginProcessor::chordsEdited`, which runs `Chords::relayout` (chords back to back) and `Chords::revoice` (smooth voicing, honouring each chord's inversion; octave and spread affect only that chord) and sets `edited`. Progression length = last chord's end rounded up to a bar, so it can grow past the Bars setting. Edited progressions don't trigger the settings-changed hint.
- `source/ChordEngine.*`: suggestions come from a named library of real progressions (`entries()`, from the plan's Chord research tab), written as numerals relative to the key ("vi IV I V", b = flat, "7"/"maj7" ask for a 7th). An entry fits a scale if every chord is in the scale, or (plain Major / Natural minor only) is a common borrowed chord: bVII, bVI, iv, bIII, III, VI in major, V in minor. Modes never borrow. Picks are weighted by Mood x Style. Then, to keep it fresh but predictable: Dark borrows iv for IV or bVI for V in a major key (50%), otherwise one safe swap (30%: I/vi, IV/ii, V/bVII; minor i/bIII, iv/bVI, bVII/v), weighted by `moveWeight` (how often songs make that move). Loop (1, 2, 4, 8 chords): 8 = the 4-chord loop twice, second time round ending IV-V, V-IV or bVII-IV when it starts on the home chord, else a swap. Colour (`colourFor`) comes from Style (Pop triads + odd add9/sus, House add9s, Deep house m7/m9/maj7, Trance sus + spread), then Mood, then Soul colour (7ths and 9ths on everything); colour notes are only ever from the scale, sus never on the home chord. "Chord memory" entries (`sameShape`) copy the first chord's shape to every chord and revoice in parallel. Each progression saves its `patternName`, `feel` and `variation`; `describe()` gives the chord strip's "vi-IV-I-V | Minor start" (numerals only once edited). Voice leading picks each chord's inversion to move as little as possible. Saved as a `Chords` child tree, voicings included. A new melody uses the chords' resolved scale. Seeds go through `Engine::mixSeed` so nearby seeds aren't correlated. Swap menu (`swapOptions`, opened by Swap in `ChordPanel`): safe swaps = the key's own chords sharing two notes with the chord (no dim/aug); twists = the common borrowed chords (`twistsFor`: major bVII, iv, bVI, VI, III, II, bIII, i; minor V, IV, bII, I) that are out of key, each with a feel and a fixed surprise 1-3 (least surprising first, then those sharing two notes = same job). A swap keeps length/inversion/octave/spread; `carryColour` keeps the 7th and 9th only from the scale the new chord comes from (the key's own, else the first parallel scale holding it). Borrowed chords (`isBorrowed`) get a star in the chord strip and a note in the panel title. Copy loop (button next to Start blank, `PluginEditor::showCopyLoopMenu`): `addLoop` repeats the first `copiedLoop` chords (set on the first copy, saved, kept in step by add/duplicate/delete inside it), `doubleEverything` copies everything, twists included; both stop at `maxBars` (32) and don't mark the progression edited, so it keeps its name. Processor tests use random seeds: never assume a generated chord's colour (House adds 9ths to about half).
- `source/MidiExport.*` writes the melody as a type 1 MIDI file (960 ticks per quarter, track name, the project tempo, 4/4, end of track on the last bar line) into the temp folder, then `performExternalDragDropOfFiles` drags it. The Drag to DAW button and the piano roll both start the drag. The melody's name (default `Melody Maker <key> <scale> <seed>`) names the file and clip and saves with the project.
- `source/TopLine.*` (stage 7): `TopLine::write (settings, chords, seed)` is what New melody uses when there are chords. As long as the chords (`Melody::steps`), in their key and scale, with `overChords` = `Chords::fingerprint` so the window says "Chords changed: press New melody". Two-bar phrases: question (the hook) / answer, alternating; one opening-bar rhythm shared by every phrase, a second bar each for the question and two answers (which take turns); the last phrase is the ending. Later phrases reuse the hook's and each answer's pitches, bent to the chords under them (`bend`: nearest allowed, an octave nearer if it would leap past one). Strong notes (beats 1 and 3, held a beat+, first over a new chord, phrase ends) are chord tones (`chordTones`: triad, 7th, 9th); everything is in `palette` (the scale; over chords with outside notes those replace the clashing scale notes). Pitch picks are weighted (squared) by interval size, a contour per role (questions stay up, answers come down), gap-fill after leaps, and ending pulls (question away from home, answer and last towards it, last forced home when the last chord has it). Mood sets register and height, Style the rhythm weights, busyness the density. Harness stats: 0 strong-beat non-chord tones, 66% steps, no leaps past an octave.
- Stage 10. Undo/redo: `PluginProcessor::remember()` snapshots melody + progression + name (cap 100) before every change: generateChords, chordsEdited (only when the chords really changed), generateMelody, toggleMelodyBarLock, loadFavourite; typing the name isn't a step. Undo/Redo buttons in the header, Ctrl+Z / Ctrl+Shift+Z / Ctrl+Y (`PluginEditor::keyPressed`); a reopened project starts a fresh list. Favourites: XML files (`MelodyMakerIdea` with the Chords and Melody trees) named `<idea name>.mmidea` in Documents\Melody Maker\Favourites (`useFavouritesFolder` for tests); the Favourites menu saves/replaces, loads (undoable, and `applySettings` sets the controls to the idea's so there's no hint), deletes to the Recycle Bin, opens the folder. Window: resizable 880x720 to 3200x2000, size saved (`editorWidth`/`editorHeight`). Piano roll zoom 1-16x (never under one bar across): -/+ buttons, Ctrl+wheel around the mouse, wheel scrolls, scrollbar under the lanes, turns the page to follow the play line; everything maps through `xForStep`/`stepForX` and the strip and lanes are clipped to the grid.
- Lock and reroll (stage 9): `Chord::locked` (Lock in the chord panel, padlock in the strip; `setChordLocked` doesn't mark the progression edited) and `Melody::lockedBars` (click a bar in the melody lane; `toggleMelodyBarLock`). New chords with locks = `Chords::reroll`: same chords count and lengths, locked kept, the rest picked per slot by `moveWeight` from the chord before into the next locked one (diatonic, plus common borrowed at 0.3 in plain major/minor; home x3 at the start; the old chord x0.3), coloured by Style; a copied loop's first loop is rerolled and copies follow it (their own locked chords stay). Locked chords keep harmony and overrides; their exact inversion can still follow the neighbours. New melody with locks: `TopLine::write (..., &previous)`: every bar has a kind (opening / questionEnd / answerEnd1 / answerEnd2 / ending / shortEnding); locked bars are kept note for note and the first locked bar of a kind gives that kind's rhythm and pitches everywhere it repeats (lock the hook and every phrase opens with it). No-chords melodies use `Engine::keepLockedBars`. Both save (`locked` on each Chord, `lockedBars` on Melody).
- `source/Preview.*` (stage 8): `makeSequence` turns the idea into note-ons/offs per 16th step (chords x0.6, melody x1, bass x0.8 velocity; each lane its own MIDI channel), rebuilt by `PluginProcessor::rebuildPreview()` before every `ideaChanged` message and swapped to the audio thread under a SpinLock. `Player` = `juce::Synthesiser` with 24 `ToneVoice`s (sine + a little 2nd and 3rd harmonic, ADSR 5ms/200ms/0.6/120ms). `processBlock`: With DAW on and the host playing -> position = ppq x 4; else Play -> its own position from 0 at the host BPM; otherwise only tails. Jumps, new sequences, lane toggles and Octave changes send all-notes-off (no stuck notes). Hidden lanes are muted; `laneVisible` is atomic. `getPreviewStep()` drives the editor's moving line (timer at 30 Hz). With DAW is saved as the root property `playWithDaw`. MIDI out (NEEDS_MIDI_OUTPUT): the preview's notes also go out on channel 1 (`Player::midiOut()`, added to `midiMessages`; incoming MIDI passes through), so a synth after the plugin on the same track (4OSC) plays it. `held[lane][pitch]` + `sounding[pitch]` mean a shared pitch starts with the first lane and ends with the last, and every reset (stop, jump, new idea, lane, Octave) sends note-offs for everything still sounding. Tone switch (`previewTone`, saved) turns the built-in sound off. Tests in tests/PreviewTests.cpp need juce_audio_basics, so they run in CI, not in tools/engine-tests.sh.
- `source/MelodyEngine.*` is plain code (no UI): `Engine::generate (settings, seed)` always gives the same melody for the same input (now only used when there are no chords). Notes are in 16th-note steps. The melody is saved in the plugin state as a `Melody` child tree, outside the parameters. The Octave setting shifts it when shown or exported, without rewriting it.

## About This Project

This project is derived from the [Pamplejuce](https://github.com/sudara/pamplejuce) template — a JUCE audio plugin template using CMake, C++23, and modern CI/CD. It builds cross-platform (macOS, Windows, Linux) with support for multiple plugin formats (VST3, AU, AUv3, CLAP, Standalone).

The template provides the build system, CI/CD, and project structure. The plugin-specific logic lives in `source/`.

## Build Commands

Windows, from the repo folder in PowerShell. `build.cmd` runs `build.ps1`, which finds Visual Studio 2026 with vswhere and uses its bundled CMake (CMake isn't on PATH):

```powershell
.\build.cmd            # Debug build of the VST3 and Standalone targets
.\build.cmd -Release   # Release build
.\build.cmd -Clean     # delete Builds/ first
```

- Local builds copy `Melody Maker.vst3` into `..\VST3` (D:\Plugin\VST3). A junction, `C:\Program Files\Common Files\VST3\MelodyMaker-dev`, points at that folder, so Waveform finds the plugin without admin rights on every build.
- Quit Waveform before rebuilding: it keeps the plugin file open while a project uses it, so the copy step fails.
- Tests: build the `Tests` target, then `ctest --test-dir Builds -C Debug --output-on-failure`. CI runs tests and pluginval on every push. In Claude's Linux sandbox, `bash tools/engine-tests.sh` builds and runs the engine tests (ChordTests, EngineTests) with g++ in about a minute.

## Project Structure

- `source/` - Plugin source code (PluginProcessor, PluginEditor)
- `tests/` - Catch2 test files
- `benchmarks/` - Catch2 benchmark files
- `cmake/` - CMake modules (Tests.cmake, Benchmarks.cmake, Assets.cmake, etc.)
- `modules/` - Git submodules: clap-juce-extensions, melatonin_inspector
- `JUCE/` - JUCE framework (git submodule)
- `assets/` - Binary resources (auto-included via juce_add_binary_data)
- `packaging/` - Installer resources and scripts

## Architecture

**SharedCode Library**: The `SharedCode` INTERFACE library links plugin source code to both the main plugin target and the Tests target, avoiding ODR violations.

**CMake Modules**:
- `PamplejuceVersion.cmake` - Reads VERSION file, optional auto-bump patch level
- `PamplejuceFunctions.cmake` - One include that defines the `pamplejuce_*` functions below (and turns off their legacy include-time behavior)
- `PamplejuceIPP.cmake` - Intel IPP integration (optional)

Target setup happens via explicit function calls in `CMakeLists.txt`, not at include time:
- `pamplejuce_add_assets()` - Includes all files in assets/ as binary data (from `Assets.cmake`)
- `pamplejuce_add_tests()` - Configures the Catch2 test target (from `Tests.cmake`)
- `pamplejuce_add_benchmarks()` - Configures the Catch2 benchmark target (from `Benchmarks.cmake`)
- `pamplejuce_shared_code_defaults()` - C++23, fast math (from `SharedCodeDefaults.cmake`)
- `pamplejuce_xcode_prettify()` - Xcode folder/scheme cleanup (from `XcodePrettify.cmake`)

Note: after `include(PamplejuceFunctions)`, a plain `include(Tests)` (or Assets, etc.) is a no-op - call the function instead.

**Test Discovery**: Uses `catch_discover_tests()` with `PRE_TEST` discovery mode for Xcode compatibility.

## Key Configuration

Edit `CMakeLists.txt` to customize:
- `PROJECT_NAME` - Internal name (no spaces)
- `PRODUCT_NAME` - Display name in DAWs (can have spaces)
- `COMPANY_NAME` - Used for bundle name
- `BUNDLE_ID` - macOS bundle identifier
- `FORMATS` - Plugin formats to build (Standalone AU VST3 AUv3)
- `PLUGIN_MANUFACTURER_CODE` / `PLUGIN_CODE` - 4-character plugin IDs

Version is read from the `VERSION` file in project root.

## Code Quality

Always resolve any compile warnings encountered during builds. Warnings should be treated as errors and fixed before considering a task complete.

Note: LSP/clangd often reports false positive diagnostic errors (like "undeclared identifier", "file not found") because it doesn't have full context of the JUCE module system. Ignore these unless the actual build fails.

## Includes

JUCE modules include common standard library headers (`<vector>`, `<algorithm>`, `<string>`, `<memory>`, etc.) so you don't need to add those explicitly in JUCE code. Adding them is harmless but redundant.

## Threading Model

JUCE plugins have two main threads:

- **Audio thread**: Runs `processBlock` — must be realtime-safe (see below). Never block, allocate, or lock.
- **Message thread**: Runs UI callbacks, parameter listeners, and timer callbacks. Owns the `MessageManager`.

To communicate between them:
- **Simple values**: Use `std::atomic` or JUCE's `AudioParameterFloat`/`AudioParameterBool` (which are atomic under the hood)
- **Larger data**: Use a lock-free queue (e.g. `moodycamel::ReaderWriterQueue`) to pass data from message → audio thread
- **Audio → UI updates**: Use `juce::AsyncUpdater` or `juce::Timer` on the message thread to poll state — never call UI code from the audio thread

## Realtime Safety

For anything in the audio thread / hot DSP path (e.g. `processBlock`):
- Allocate in constructors or `prepareToPlay`, not while rendering audio
- Avoid dynamic allocations and container growth (`std::vector::push_back`, map insertion, string building)
- Prefer fixed-size storage (`std::array`, preallocated buffers, fixed-capacity queues)
- Keep operations deterministic and lock-free where possible

## Adding Dependencies

**JUCE Modules** live in `modules/` as git submodules. Add with `git submodule add`, then `add_subdirectory` and link to `SharedCode` in `CMakeLists.txt`. Some useful ones:

- [melatonin_inspector](https://github.com/sudara/melatonin_inspector) — runtime component debugger (already included)
- [melatonin_blur](https://github.com/sudara/melatonin_blur) — fast cross-platform blurs for C++ UI (shadows, glows, frosted glass)
- [melatonin_perfetto](https://github.com/sudara/melatonin_perfetto) — performance tracing with Perfetto, great for profiling `processBlock` and paint calls
- [gin](https://github.com/FigBug/gin) — large collection of utilities (DSP, UI components, LookAndFeel, etc.)

**Non-JUCE C++ libraries** should be added via [CPM.cmake](https://github.com/cpm-cmake/CPM.cmake) which is already configured. CPM downloads and caches dependencies at configure time — no submodule needed:

```cmake
CPMAddPackage("gh:nlohmann/json@3.11.3")
target_link_libraries(SharedCode INTERFACE nlohmann_json::nlohmann_json)
```

Some useful CPM libraries:
- [nlohmann/json](https://github.com/nlohmann/json) — JSON parsing/serialization
- [cameron314/readerwriterqueue](https://github.com/cameron314/readerwriterqueue) — lock-free single-producer/single-consumer queue, ideal for audio↔message thread communication

## Code Style

Uses `.clang-format` with Allman-style braces, 4-space indentation, no column limit.
