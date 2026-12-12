#include "PluginEditor.h"
#include "MidiExport.h"

namespace
{
    const juce::Colour background { 0xff1e1f26 };
    const juce::Colour accent { 0xff4fb3e0 };
    const juce::Colour chordAccent { 0xffb48ce8 };
    const juce::Colour panel { 0xff272934 };
    const juce::Colour bassAccent { 0xff6fcf97 };

    void styleButton (juce::TextButton& button, juce::Colour colour)
    {
        button.setColour (juce::TextButton::buttonColourId, colour.darker (0.35f));
        button.setColour (juce::TextButton::textColourOffId, juce::Colours::white);
    }
}

PluginEditor::PluginEditor (PluginProcessor& p)
    : AudioProcessorEditor (&p), processorRef (p)
{
    setUpLabel (barsLabel, "Bars");
    setUpLabel (keyLabel, "Key");
    setUpLabel (scaleLabel, "Scale");
    setUpLabel (moodLabel, "Mood");
    setUpLabel (styleLabel, "Style");
    setUpLabel (loopLabel, "Loop");
    setUpLabel (octaveLabel, "Octave");
    setUpLabel (busynessLabel, "Busyness");

    setUpChoice (barsBox, Params::bars, barsAttachment);
    setUpChoice (keyBox, Params::key, keyAttachment);
    setUpChoice (scaleBox, Params::scale, scaleAttachment);
    setUpChoice (moodBox, Params::mood, moodAttachment);
    setUpChoice (styleBox, Params::style, styleAttachment);
    setUpChoice (loopBox, Params::loopLength, loopAttachment);
    setUpChoice (octaveBox, Params::octave, octaveAttachment);

    busynessSlider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 48, 24);
    busynessSlider.setTooltip ("How many notes the melody has");
    addAndMakeVisible (busynessSlider);
    busynessAttachment = std::make_unique<SliderAttachment> (processorRef.apvts, Params::busyness, busynessSlider);
    octaveBox.setTooltip ("Moves the melody up or down without rewriting it");
    styleBox.setTooltip ("Which progressions are likely, and how the chords sound");
    loopBox.setTooltip ("How many chords play before the progression repeats");

    styleButton (newChordsButton, chordAccent);
    newChordsButton.setTooltip ("Write a new chord progression with the settings above. Locked chords stay as they are");
    newChordsButton.onClick = [this] {
        selectChord (-1);
        processorRef.generateChords();
    };
    addAndMakeVisible (newChordsButton);

    styleButton (startBlankButton, chordAccent.darker (0.3f));
    startBlankButton.setTooltip ("Start a new progression from just the key's home chord, and build it yourself");
    startBlankButton.onClick = [this] {
        processorRef.startBlankChords();
        selectChord (0);
    };
    addAndMakeVisible (startBlankButton);

    styleButton (copyLoopButton, chordAccent.darker (0.3f));
    copyLoopButton.setButtonText (juce::String::fromUTF8 ("Copy loop\xe2\x80\xa6"));
    copyLoopButton.setTooltip ("Repeat the progression so it runs longer, then twist a chord near the end");
    copyLoopButton.onClick = [this] { showCopyLoopMenu(); };
    addAndMakeVisible (copyLoopButton);

    // Soul colour: a switch, saved with the project like the other settings
    soulButton.setClickingTogglesState (true);
    soulButton.setColour (juce::TextButton::buttonColourId, panel);
    soulButton.setColour (juce::TextButton::buttonOnColourId, chordAccent.darker (0.4f));
    soulButton.setColour (juce::TextButton::textColourOffId, juce::Colours::white.withAlpha (0.6f));
    soulButton.setColour (juce::TextButton::textColourOnId, juce::Colours::white);
    soulButton.setTooltip ("Turns chords into major 7ths and minor 7ths with 9ths, the R&B trick for richer chords. Press New chords to hear it");
    addAndMakeVisible (soulButton);
    soulAttachment = std::make_unique<ButtonAttachment> (processorRef.apvts, Params::soul, soulButton);

    styleButton (newMelodyButton, accent);
    newMelodyButton.setTooltip ("Write a new melody with the settings above. Locked bars stay as they are (click a bar of the melody to lock it)");
    newMelodyButton.onClick = [this] { processorRef.generateMelody(); };
    addAndMakeVisible (newMelodyButton);

    // The idea's name, which names the clips you drag into Waveform
    nameEditor.setTextToShowWhenEmpty ("Name this idea", juce::Colours::white.withAlpha (0.35f));
    nameEditor.setColour (juce::TextEditor::backgroundColourId, panel);
    nameEditor.setColour (juce::TextEditor::outlineColourId, juce::Colours::white.withAlpha (0.15f));
    nameEditor.setFont (juce::Font (juce::FontOptions (15.0f)));
    nameEditor.setIndents (8, 6);
    nameEditor.setTooltip ("Names the clips you drag in: \"<name> chords\", \"<name> melody\", \"<name> bass\"");
    nameEditor.onTextChange = [this] { processorRef.setMelodyName (nameEditor.getText()); };
    nameEditor.onReturnKey = [this] { unfocusAllComponents(); };
    addAndMakeVisible (nameEditor);

    dragChords.onDrag = [this] { startDrag (DragKind::chords); };
    dragMelody.onDrag = [this] { startDrag (DragKind::melody); };
    dragBass.onDrag = [this] { startDrag (DragKind::bass); };
    addAndMakeVisible (dragChords);
    addAndMakeVisible (dragMelody);
    addAndMakeVisible (dragBass);

    infoLabel.setColour (juce::Label::textColourId, juce::Colours::white.withAlpha (0.7f));
    addAndMakeVisible (infoLabel);

    hintLabel.setJustificationType (juce::Justification::centredRight);
    hintLabel.setColour (juce::Label::textColourId, juce::Colour (0xffe8b34f));
    addChildComponent (hintLabel);

    // Lane toggles: hide a lane and the others grow to fill the space
    showLabel.setText ("Show", juce::dontSendNotification);
    showLabel.setJustificationType (juce::Justification::centredRight);
    showLabel.setColour (juce::Label::textColourId, juce::Colours::white.withAlpha (0.5f));
    addAndMakeVisible (showLabel);

    // Preview: Play loops the idea; With DAW plays it in time whenever the DAW plays
    styleButton (playButton, accent);
    playButton.setTooltip ("Hear the idea with a simple tone, looped at the song's tempo. Hidden lanes stay quiet");
    playButton.onClick = [this] {
        processorRef.setPreviewPlaying (! processorRef.isPreviewPlaying());
        updatePlayButton();
    };
    addAndMakeVisible (playButton);
    updatePlayButton();

    withDawButton.setClickingTogglesState (true);
    withDawButton.setColour (juce::TextButton::buttonColourId, panel);
    withDawButton.setColour (juce::TextButton::buttonOnColourId, accent.darker (0.5f));
    withDawButton.setColour (juce::TextButton::textColourOffId, juce::Colours::white.withAlpha (0.6f));
    withDawButton.setColour (juce::TextButton::textColourOnId, juce::Colours::white);
    withDawButton.setToggleState (processorRef.isPlayWithDaw(), juce::dontSendNotification);
    withDawButton.setTooltip ("Also play the idea in time whenever Waveform plays. Turn it off once your clips are on their own tracks, so they don't double up");
    withDawButton.onClick = [this] { processorRef.setPlayWithDaw (withDawButton.getToggleState()); };
    addAndMakeVisible (withDawButton);

    toneButton.setClickingTogglesState (true);
    toneButton.setColour (juce::TextButton::buttonColourId, panel);
    toneButton.setColour (juce::TextButton::buttonOnColourId, accent.darker (0.5f));
    toneButton.setColour (juce::TextButton::textColourOffId, juce::Colours::white.withAlpha (0.6f));
    toneButton.setColour (juce::TextButton::textColourOnId, juce::Colours::white);
    toneButton.setToggleState (processorRef.isPreviewTone(), juce::dontSendNotification);
    toneButton.setTooltip ("The built-in tone. The preview also goes out as MIDI: put 4OSC (or any synth) right after Melody Maker on this track to hear it play the idea, and switch Tone off");
    toneButton.onClick = [this] { processorRef.setPreviewTone (toneButton.getToggleState()); };
    addAndMakeVisible (toneButton);

    const juce::Colour laneColours[] = { chordAccent, accent, bassAccent };
    for (int lane = 0; lane < 3; ++lane)
    {
        auto* toggle = laneToggle (lane);
        toggle->setClickingTogglesState (true);
        toggle->setColour (juce::TextButton::buttonColourId, panel);
        toggle->setColour (juce::TextButton::buttonOnColourId, laneColours[lane].darker (0.4f));
        toggle->setColour (juce::TextButton::textColourOffId, juce::Colours::white.withAlpha (0.4f));
        toggle->setColour (juce::TextButton::textColourOnId, juce::Colours::white);
        toggle->setTooltip ("Show or hide this lane");
        toggle->onClick = [this, lane, toggle] {
            processorRef.setLaneVisible (lane, toggle->getToggleState());
            pianoRoll.setLaneVisible (lane, toggle->getToggleState());
        };
        addAndMakeVisible (*toggle);
    }

    // Click a chord to edit it; click it again (or Done) to close the editor
    pianoRoll.onChordClicked = [this] (int index) { selectChord (index == selectedChord ? -1 : index); };

    chordPanel.onChange = [this] (const Chords::Chord& chord) { processorRef.setChord (selectedChord, chord); };
    chordPanel.onAddAfter = [this] {
        processorRef.addChordAfter (selectedChord);
        selectChord (selectedChord + 1);
    };
    chordPanel.onDuplicate = [this] {
        processorRef.duplicateChord (selectedChord);
        selectChord (selectedChord + 1);
    };
    chordPanel.onDelete = [this] {
        const int count = (int) processorRef.getProgression().chords.size();
        processorRef.deleteChord (selectedChord);
        selectChord (count <= 1 ? -1 : juce::jmin (selectedChord, count - 2));
    };
    chordPanel.onClose = [this] { selectChord (-1); };
    chordPanel.onLockChanged = [this] (bool locked) { processorRef.setChordLocked (selectedChord, locked); };
    addChildComponent (chordPanel);

    pianoRoll.onMelodyBarClicked = [this] (int bar) { processorRef.toggleMelodyBarLock (bar); };
    pianoRoll.onDragLane = [this] (int lane) {
        startDrag (lane == PianoRoll::chordsLane ? DragKind::chords : lane == PianoRoll::melodyLane ? DragKind::melody : DragKind::bass);
    };
    addAndMakeVisible (pianoRoll);

    // Show whatever idea the plugin already has (from the saved project, say)
    processorRef.ideaChanged.addChangeListener (this);
    changeListenerCallback (nullptr);
    startTimerHz (30); // smooth enough for the moving play line

    // Undo, Redo and Favourites, top right
    for (auto* button : { &undoButton, &redoButton, &favouritesButton })
    {
        styleButton (*button, panel.brighter (0.25f));
        addAndMakeVisible (*button);
    }
    undoButton.setTooltip ("Undo the last change to the idea (Ctrl+Z)");
    redoButton.setTooltip ("Redo it (Ctrl+Shift+Z)");
    undoButton.onClick = [this] { processorRef.undo(); };
    redoButton.onClick = [this] { processorRef.redo(); };
    favouritesButton.setButtonText (juce::String::fromUTF8 ("Favourites\xe2\x80\xa6"));
    favouritesButton.setTooltip ("Save this idea, or load one you saved, in any project. They live in Documents\\Melody Maker\\Favourites");
    favouritesButton.onClick = [this] { showFavouritesMenu(); };
    undoButton.setEnabled (processorRef.canUndo());
    redoButton.setEnabled (processorRef.canRedo());
    setWantsKeyboardFocus (true);

    // Resizable, at the size it had last time
    setResizable (true, true);
    setResizeLimits (880, 720, 3200, 2000);
    const auto size = processorRef.getEditorSize();
    setSize (juce::jlimit (880, 3200, size.x), juce::jlimit (720, 2000, size.y));
}

PluginEditor::~PluginEditor()
{
    stopTimer();
    processorRef.ideaChanged.removeChangeListener (this);
}

void PluginEditor::setUpLabel (juce::Label& label, const juce::String& text)
{
    label.setText (text, juce::dontSendNotification);
    label.setJustificationType (juce::Justification::centredLeft);
    label.setColour (juce::Label::textColourId, juce::Colours::white.withAlpha (0.7f));
    addAndMakeVisible (label);
}

void PluginEditor::setUpChoice (juce::ComboBox& box, const juce::String& paramID, std::unique_ptr<ComboAttachment>& attachment)
{
    // Fill the menu from the parameter's own list, so the two can't drift apart.
    // The items must exist before the attachment is made.
    auto* param = dynamic_cast<juce::AudioParameterChoice*> (processorRef.apvts.getParameter (paramID));
    jassert (param != nullptr);

    for (int i = 0; i < param->choices.size(); ++i)
    {
        box.addItem (param->choices[i], i + 1);

        // Separate "From mood" from the hand-picked scales
        if (paramID == Params::scale && i == 0)
            box.addSeparator();
    }

    addAndMakeVisible (box);
    attachment = std::make_unique<ComboAttachment> (processorRef.apvts, paramID, box);
}

juce::TextButton* PluginEditor::laneToggle (int lane)
{
    return lane == 0 ? &showChords : lane == 1 ? &showMelody : &showBass;
}

void PluginEditor::selectChord (int index)
{
    const auto progression = processorRef.getProgression();
    if (! juce::isPositiveAndBelow (index, (int) progression.chords.size()))
        index = -1;

    selectedChord = index;
    pianoRoll.setSelectedChord (index);

    if (index >= 0)
        chordPanel.setChord (progression.chords[(size_t) index], index, (int) progression.chords.size(), progression.settings.key, progression.scale);

    if (chordPanel.isVisible() != (index >= 0))
    {
        chordPanel.setVisible (index >= 0);
        resized();
    }
}

void PluginEditor::changeListenerCallback (juce::ChangeBroadcaster*)
{
    undoButton.setEnabled (processorRef.canUndo());
    redoButton.setEnabled (processorRef.canRedo());

    // Lane toggles follow the plugin (they're saved with the project)
    for (int lane = 0; lane < 3; ++lane)
    {
        laneToggle (lane)->setToggleState (processorRef.isLaneVisible (lane), juce::dontSendNotification);
        pianoRoll.setLaneVisible (lane, processorRef.isLaneVisible (lane));
    }

    shownMelody = processorRef.getMelody();
    shownChords = processorRef.getProgression();
    pianoRoll.setIdea (shownMelody, shownChords);

    const bool hasMelody = ! shownMelody.isEmpty();
    const bool hasChords = ! shownChords.isEmpty();
    nameEditor.setText (processorRef.getMelodyName(), false);
    nameEditor.setEnabled (hasMelody || hasChords);
    dragMelody.setEnabled (hasMelody);
    dragChords.setEnabled (hasChords);
    dragBass.setEnabled (hasChords);
    copyLoopButton.setEnabled (hasChords);

    // Keep the chord editor in step (an edit, an undo by the DAW, a reopened project...)
    selectChord (selectedChord);

    updateInfo();
    timerCallback();
}

void PluginEditor::showCopyLoopMenu()
{
    const auto progression = processorRef.getProgression();
    if (progression.isEmpty())
        return;

    auto once = progression, doubled = progression;
    const bool canAdd = Chords::addLoop (once);
    const bool canDouble = Chords::doubleEverything (doubled);

    const auto arrow = juce::String::fromUTF8 ("\xe2\x86\x92"), dash = juce::String::fromUTF8 ("\xe2\x80\x93");
    const auto bars = [] (const Chords::Progression& p) { return juce::String (p.totalSteps() / Engine::stepsPerBar); };
    const auto from = bars (progression);
    const int loop = Chords::loopToCopy (progression);
    const auto loopChords = loop == 1 ? juce::String ("chord 1") : "chords 1" + dash + juce::String (loop);

    juce::PopupMenu menu;
    menu.addSectionHeader ("Repeat it, then twist a chord near the end");
    menu.addItem (juce::PopupMenu::Item ("Add the loop once more (" + loopChords + "):   " + from + " " + arrow + " " + (canAdd ? bars (once) : juce::String ("too long")) + " bars")
                      .setID (1)
                      .setEnabled (canAdd));
    menu.addItem (juce::PopupMenu::Item ("Double everything, twists included:   " + from + " " + arrow + " " + (canDouble ? bars (doubled) : juce::String ("too long")) + " bars")
                      .setID (2)
                      .setEnabled (canDouble));
    if (! canAdd || ! canDouble)
        menu.addItem (juce::PopupMenu::Item ("Up to " + juce::String (Chords::maxBars) + " bars").setEnabled (false));

    juce::Component::SafePointer<PluginEditor> safe (this);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&copyLoopButton), [safe] (int result) {
        if (safe != nullptr && (result == 1 || result == 2))
            safe->processorRef.copyLoop (result == 2);
    });
}

bool PluginEditor::keyPressed (const juce::KeyPress& key)
{
    const auto command = juce::ModifierKeys::commandModifier;
    if (key == juce::KeyPress ('z', command, 0))
    {
        processorRef.undo();
        return true;
    }
    if (key == juce::KeyPress ('z', command | juce::ModifierKeys::shiftModifier, 0) || key == juce::KeyPress ('y', command, 0))
    {
        processorRef.redo();
        return true;
    }
    return false;
}

void PluginEditor::showFavouritesMenu()
{
    const auto favourites = PluginProcessor::getFavourites();
    const bool hasIdea = ! shownMelody.isEmpty() || ! shownChords.isEmpty();
    auto name = processorRef.getMelodyName().trim();
    if (name.isEmpty())
        name = "Untitled idea";
    const bool replaces = PluginProcessor::favouriteFile (name).existsAsFile();

    juce::PopupMenu menu;
    menu.addItem (juce::PopupMenu::Item ((replaces ? "Replace saved \"" : "Save \"") + name + "\"")
                      .setID (1)
                      .setEnabled (hasIdea));
    menu.addSeparator();
    menu.addSectionHeader ("Load");
    if (favourites.isEmpty())
        menu.addItem (juce::PopupMenu::Item ("Nothing saved yet").setEnabled (false));
    for (int i = 0; i < favourites.size(); ++i)
        menu.addItem (100 + i, favourites[i].getFileNameWithoutExtension());

    if (! favourites.isEmpty())
    {
        juce::PopupMenu remove;
        for (int i = 0; i < favourites.size(); ++i)
            remove.addItem (1000 + i, favourites[i].getFileNameWithoutExtension());
        menu.addSeparator();
        menu.addSubMenu ("Delete (to the Recycle Bin)", remove);
    }
    menu.addItem (2, "Open the Favourites folder");

    juce::Component::SafePointer<PluginEditor> safe (this);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&favouritesButton), [safe, favourites] (int result) {
        if (safe == nullptr || result == 0)
            return;

        if (result == 1)
        {
            safe->flashFavourites (safe->processorRef.saveFavourite() ? juce::String::fromUTF8 ("Saved \xe2\x9c\x93") : "Couldn't save");
        }
        else if (result == 2)
        {
            const auto folder = PluginProcessor::favouritesFolder();
            if (folder.createDirectory())
                folder.startAsProcess();
        }
        else if (result >= 1000 && result - 1000 < favourites.size())
        {
            favourites[result - 1000].moveToTrash();
        }
        else if (result >= 100 && result - 100 < favourites.size())
        {
            safe->selectChord (-1);
            if (! safe->processorRef.loadFavourite (favourites[result - 100]))
                safe->flashFavourites ("Couldn't load");
        }
    });
}

void PluginEditor::flashFavourites (const juce::String& message)
{
    favouritesButton.setButtonText (message);
    juce::Component::SafePointer<PluginEditor> safe (this);
    juce::Timer::callAfterDelay (1500, [safe] {
        if (safe != nullptr)
            safe->favouritesButton.setButtonText (juce::String::fromUTF8 ("Favourites\xe2\x80\xa6"));
    });
}

void PluginEditor::startDrag (DragKind kind)
{
    if (isDragging)
        return;

    std::vector<Engine::Note> notes;
    int totalSteps = 0, octave = 0;
    juce::String suffix;

    if (kind == DragKind::melody)
    {
        const auto melody = processorRef.getMelody();
        notes = melody.notes;
        totalSteps = melody.totalSteps();
        octave = processorRef.octaveShift();
        suffix = " melody";
    }
    else
    {
        const auto progression = processorRef.getProgression();
        notes = kind == DragKind::chords ? Chords::chordNotes (progression) : Chords::bassNotes (progression);
        totalSteps = progression.totalSteps();
        suffix = kind == DragKind::chords ? " chords" : " bass";
    }

    if (notes.empty())
        return;

    auto name = nameEditor.getText().trim();
    if (name.isEmpty())
        name = "Melody Maker";

    const auto file = MidiExport::writeToFolder (notes, totalSteps, octave, processorRef.getHostBpm(), name + suffix, MidiExport::dragFolder());
    if (! file.existsAsFile())
    {
        infoLabel.setText ("Couldn't create the MIDI file to drag. Try again?", juce::dontSendNotification);
        return;
    }

    isDragging = true;
    juce::Component::SafePointer<PluginEditor> safeThis (this);

    juce::DragAndDropContainer::performExternalDragDropOfFiles ({ file.getFullPathName() }, false, this, [safeThis] {
        if (safeThis != nullptr)
            safeThis->isDragging = false;
    });
}

void PluginEditor::updatePlayButton()
{
    shownPlaying = processorRef.isPreviewPlaying();
    playButton.setButtonText (juce::String::fromUTF8 (shownPlaying ? "\xe2\x96\xa0  Stop" : "\xe2\x96\xb6  Play"));
}

void PluginEditor::timerCallback()
{
    // The preview: the Play button, the With DAW switch (a reopened project can change it)
    // and the moving line
    if (processorRef.isPreviewPlaying() != shownPlaying)
        updatePlayButton();
    if (withDawButton.getToggleState() != processorRef.isPlayWithDaw())
        withDawButton.setToggleState (processorRef.isPlayWithDaw(), juce::dontSendNotification);
    if (toneButton.getToggleState() != processorRef.isPreviewTone())
        toneButton.setToggleState (processorRef.isPreviewTone(), juce::dontSendNotification);
    pianoRoll.setPlayhead (processorRef.getPreviewStep());

    const int octave = processorRef.octaveShift();
    if (octave != shownOctave)
    {
        shownOctave = octave;
        updateInfo();
    }

    // Chords and melody stay until you ask for new ones. Say so when the settings
    // no longer match them.
    const auto current = processorRef.currentSettings();
    const auto& cs = shownChords.settings;
    const bool chordsChanged = ! shownChords.isEmpty() && ! shownChords.edited
                            && (cs.bars != current.bars || cs.key != current.key || cs.scaleChoice != current.scaleChoice || cs.mood != current.mood
                                || cs.style != current.style || cs.loopLength != current.loopLength || cs.soul != current.soul);
    const bool melodyChanged = ! shownMelody.isEmpty() && ! current.sameForMelody (shownMelody.settings);

    // The melody fits the chords it was written over. Say so when they've changed since
    // (new chords, an edit, Copy loop), or when it was written before there were any.
    const bool melodyOffChords = ! shownMelody.isEmpty() && ! shownChords.isEmpty() && shownMelody.overChords != Chords::fingerprint (shownChords);

    juce::String hint;
    if (chordsChanged && (melodyChanged || melodyOffChords))
        hint = "Settings changed: press New chords and New melody";
    else if (chordsChanged)
        hint = "Settings changed: press New chords";
    else if (melodyChanged)
        hint = "Settings changed: press New melody";
    else if (melodyOffChords)
        hint = "Chords changed: press New melody to fit them";

    if (hint != hintLabel.getText())
        hintLabel.setText (hint, juce::dontSendNotification);
    hintLabel.setVisible (hint.isNotEmpty());
}

void PluginEditor::updateInfo()
{
    if (shownMelody.isEmpty() && shownChords.isEmpty())
    {
        infoLabel.setText ({}, juce::dontSendNotification);
        return;
    }

    const auto& s = shownChords.isEmpty() ? shownMelody.settings : shownChords.settings;
    const int scale = shownChords.isEmpty() ? shownMelody.scale : shownChords.scale;

    juce::String text = Params::keyChoices[s.key] + " " + Params::scaleChoices[scale];
    if (s.scaleChoice == 0)
        text << " (from mood)";

    const int bars = (shownChords.isEmpty() ? shownMelody.totalSteps() : shownChords.totalSteps()) / Engine::stepsPerBar;
    text << "  |  " << bars << " bars";

    if (! shownChords.isEmpty())
        text << "  |  " << (int) shownChords.chords.size() << (shownChords.edited ? " chords (edited)" : " chords");

    if (! shownMelody.isEmpty())
    {
        text << "  |  melody: " << (int) shownMelody.notes.size() << " notes";
        if (shownOctave != 0)
            text << ", octave " << Params::octaveChoices[shownOctave + Params::defaultOctaveIndex];
    }

    infoLabel.setText (text, juce::dontSendNotification);
}

void PluginEditor::paint (juce::Graphics& g)
{
    // (Our component is opaque, so we must completely fill the background with a solid colour)
    g.fillAll (background);

    auto header = headerArea;
    g.setColour (juce::Colours::white);
    g.setFont (juce::Font (juce::FontOptions (32.0f, juce::Font::bold)));
    g.drawText (PRODUCT_NAME_WITHOUT_VERSION, header.removeFromTop (44), juce::Justification::centredLeft, false);

    g.setColour (juce::Colours::white.withAlpha (0.6f));
    g.setFont (juce::Font (juce::FontOptions (15.0f)));
    g.drawText (juce::String ("v") + VERSION, header, juce::Justification::centredLeft, false);
}

void PluginEditor::resized()
{
    processorRef.setEditorSize (getWidth(), getHeight());
    auto area = getLocalBounds().reduced (24);

    headerArea = area.removeFromTop (68);
    {
        auto buttons = headerArea.withTrimmedTop (8).withHeight (30);
        favouritesButton.setBounds (buttons.removeFromRight (110));
        buttons.removeFromRight (12);
        redoButton.setBounds (buttons.removeFromRight (64));
        buttons.removeFromRight (4);
        undoButton.setBounds (buttons.removeFromRight (64));
    }
    area.removeFromTop (12);

    // One row of settings: a label above each one
    auto row = area.removeFromTop (52);
    const int gap = 10;
    const int widths[] = { 64, 64, 150, 100, 116, 60, 64 };
    juce::Label* labels[] = { &barsLabel, &keyLabel, &scaleLabel, &moodLabel, &styleLabel, &loopLabel, &octaveLabel };
    juce::ComboBox* boxes[] = { &barsBox, &keyBox, &scaleBox, &moodBox, &styleBox, &loopBox, &octaveBox };

    for (int i = 0; i < 7; ++i)
    {
        auto column = row.removeFromLeft (widths[i]);
        labels[i]->setBounds (column.removeFromTop (22));
        boxes[i]->setBounds (column.removeFromTop (28));
        row.removeFromLeft (gap);
    }

    busynessLabel.setBounds (row.removeFromTop (22));
    busynessSlider.setBounds (row.removeFromTop (28));

    // New chords, New melody and the idea's name
    area.removeFromTop (16);
    auto actions = area.removeFromTop (34);
    newChordsButton.setBounds (actions.removeFromLeft (110));
    actions.removeFromLeft (6);
    startBlankButton.setBounds (actions.removeFromLeft (100));
    actions.removeFromLeft (6);
    copyLoopButton.setBounds (actions.removeFromLeft (100));
    actions.removeFromLeft (6);
    soulButton.setBounds (actions.removeFromLeft (104));
    actions.removeFromLeft (12);
    newMelodyButton.setBounds (actions.removeFromLeft (110));
    actions.removeFromLeft (12);
    nameEditor.setBounds (actions);

    // The drag handles, and the settings-changed hint
    area.removeFromTop (8);
    auto drags = area.removeFromTop (34);
    dragChords.setBounds (drags.removeFromLeft (140));
    drags.removeFromLeft (8);
    dragMelody.setBounds (drags.removeFromLeft (140));
    drags.removeFromLeft (8);
    dragBass.setBounds (drags.removeFromLeft (120));
    drags.removeFromLeft (12);
    hintLabel.setBounds (drags);

    // What the idea is, and the lane toggles
    area.removeFromTop (6);
    auto info = area.removeFromTop (26);
    playButton.setBounds (info.removeFromLeft (76));
    info.removeFromLeft (4);
    withDawButton.setBounds (info.removeFromLeft (80));
    info.removeFromLeft (4);
    toneButton.setBounds (info.removeFromLeft (56));
    info.removeFromLeft (10);
    showBass.setBounds (info.removeFromRight (64));
    info.removeFromRight (4);
    showMelody.setBounds (info.removeFromRight (70));
    info.removeFromRight (4);
    showChords.setBounds (info.removeFromRight (70));
    showLabel.setBounds (info.removeFromRight (50));
    infoLabel.setBounds (info);

    // The chord editor opens below the lanes when a chord is selected
    if (chordPanel.isVisible())
    {
        chordPanel.setBounds (area.removeFromBottom (ChordPanel::preferredHeight));
        area.removeFromBottom (8);
    }

    area.removeFromTop (6);
    pianoRoll.setBounds (area);
}
