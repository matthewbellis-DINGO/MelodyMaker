#include "ChordPanel.h"

namespace
{
    const juce::Colour chordColour { 0xffb48ce8 };
    const juce::Colour panelColour { 0xff272934 };
    const juce::Colour twistColour { 0xffffc857 }; // borrowed chords, here and in the chord strip
    const char* noteNames[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    const char* typeNames[] = { "Major", "Minor", "Diminished", "Augmented", "Sus2", "Sus4" };
    const int lengthSteps[] = { 4, 8, 12, 16, 32, 64 };
    const char* lengthNames[] = { "1 beat", "2 beats", "3 beats", "1 bar", "2 bars", "4 bars" };
}

ChordPanel::ChordPanel()
{
    setUpBox (inKeyBox, inKeyLabel, "In key");
    setUpBox (rootBox, rootLabel, "Root");
    setUpBox (typeBox, typeLabel, "Type");
    setUpBox (seventhBox, seventhLabel, "7th");
    setUpBox (extensionBox, extensionLabel, "Extension");
    setUpBox (lengthBox, lengthLabel, "Length");
    setUpBox (voicingBox, voicingLabel, "Lowest note");
    setUpBox (octaveBox, octaveLabel, "Octave");

    for (int i = 0; i < 12; ++i)
        rootBox.addItem (noteNames[i], i + 1);
    for (int i = 0; i < 6; ++i)
        typeBox.addItem (typeNames[i], i + 1);
    seventhBox.addItemList ({ "None", "7", "maj7" }, 1);
    extensionBox.addItemList ({ "None", "9", "11", "13" }, 1);
    for (int i = 0; i < 6; ++i)
        lengthBox.addItem (lengthNames[i], i + 1);
    octaveBox.addItemList ({ "-2", "-1", "0", "+1", "+2" }, 1);

    inKeyBox.setTooltip ("Pick one of the chords that belong to the key");
    voicingBox.setTooltip ("Smooth picks the notes that move least from the chord before. Or choose which note sits at the bottom");
    octaveBox.setTooltip ("Moves just this chord up or down");
    spreadToggle.setTooltip ("Opens the chord out: the second-lowest note goes up an octave");

    // The In key menu sets root and type together
    inKeyBox.onChange = [this] {
        if (updating)
            return;
        const int i = inKeyBox.getSelectedItemIndex();
        if (juce::isPositiveAndBelow (i, (int) inKey.size()))
        {
            chord.root = inKey[(size_t) i].root;
            chord.quality = inKey[(size_t) i].quality;
            showChord();
            readControls();
        }
    };

    for (auto* box : { &rootBox, &typeBox, &seventhBox, &extensionBox, &lengthBox, &voicingBox, &octaveBox })
        box->onChange = [this] { readControls(); };

    spreadToggle.setColour (juce::ToggleButton::textColourId, juce::Colours::white.withAlpha (0.8f));
    spreadToggle.onClick = [this] { readControls(); };
    addAndMakeVisible (spreadToggle);

    for (auto* button : { &addButton, &duplicateButton, &deleteButton, &closeButton })
    {
        button->setColour (juce::TextButton::buttonColourId, panelColour.brighter (0.15f));
        addAndMakeVisible (*button);
    }
    closeButton.setColour (juce::TextButton::buttonColourId, chordColour.darker (0.4f));

    swapButton.setButtonText (juce::String::fromUTF8 ("Swap\xe2\x80\xa6"));
    swapButton.setColour (juce::TextButton::buttonColourId, chordColour.darker (0.55f));
    swapButton.setTooltip ("Swap this chord: safe swaps that do the same job, or twists borrowed from outside the key");
    swapButton.onClick = [this] { showSwapMenu(); };
    addAndMakeVisible (swapButton);

    lockButton.setClickingTogglesState (true);
    lockButton.setColour (juce::TextButton::buttonColourId, panelColour.brighter (0.15f));
    lockButton.setColour (juce::TextButton::buttonOnColourId, chordColour.darker (0.2f));
    lockButton.setColour (juce::TextButton::textColourOffId, juce::Colours::white.withAlpha (0.7f));
    lockButton.setColour (juce::TextButton::textColourOnId, juce::Colours::white);
    lockButton.setTooltip ("Lock this chord: New chords keeps it and picks new chords around it");
    lockButton.onClick = [this] {
        chord.locked = lockButton.getToggleState();
        lockButton.setButtonText (chord.locked ? "Locked" : "Lock");
        if (onLockChanged)
            onLockChanged (chord.locked);
    };
    addAndMakeVisible (lockButton);

    addButton.setTooltip ("Add the key's home chord after this one");
    duplicateButton.setTooltip ("Copy this chord, right after it");
    deleteButton.setTooltip ("Remove this chord");
    closeButton.setTooltip ("Close the editor (or click the chord again)");

    addButton.onClick = [this] { if (onAddAfter) onAddAfter(); };
    duplicateButton.onClick = [this] { if (onDuplicate) onDuplicate(); };
    deleteButton.onClick = [this] { if (onDelete) onDelete(); };
    closeButton.onClick = [this] { if (onClose) onClose(); };
}

void ChordPanel::setUpBox (juce::ComboBox& box, juce::Label& label, const juce::String& labelText)
{
    label.setText (labelText, juce::dontSendNotification);
    label.setFont (juce::Font (juce::FontOptions (12.0f)));
    label.setColour (juce::Label::textColourId, juce::Colours::white.withAlpha (0.6f));
    label.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (label);
    addAndMakeVisible (box);
}

void ChordPanel::setChord (const Chords::Chord& newChord, int newIndex, int newCount, int newKey, int newScale)
{
    chord = newChord;
    index = newIndex;
    count = newCount;
    key = newKey;
    scale = newScale;
    inKey = Chords::diatonicChords (key, scale);
    showChord();
}

void ChordPanel::showChord()
{
    const juce::ScopedValueSetter<bool> guard (updating, true);

    // In key: rebuilt for the key, with this chord ticked if it's one of them
    inKeyBox.clear (juce::dontSendNotification);
    int match = 0;
    for (size_t i = 0; i < inKey.size(); ++i)
    {
        Chords::Chord option;
        option.root = inKey[i].root;
        option.quality = inKey[i].quality;
        inKeyBox.addItem (inKey[i].numeral + "   " + Chords::name (option), (int) i + 1);
        if (inKey[i].root == chord.root && inKey[i].quality == chord.quality)
            match = (int) i + 1;
    }
    inKeyBox.setSelectedId (match, juce::dontSendNotification);
    inKeyBox.setTextWhenNothingSelected ("Out of key");

    rootBox.setSelectedId (((chord.root % 12) + 12) % 12 + 1, juce::dontSendNotification);
    typeBox.setSelectedId ((int) chord.quality + 1, juce::dontSendNotification);
    seventhBox.setSelectedId ((int) chord.seventh + 1, juce::dontSendNotification);
    extensionBox.setSelectedId ((int) chord.upper + 1, juce::dontSendNotification);
    octaveBox.setSelectedId (juce::jlimit (-2, 2, chord.octave) + 3, juce::dontSendNotification);
    spreadToggle.setToggleState (chord.spread, juce::dontSendNotification);
    lockButton.setToggleState (chord.locked, juce::dontSendNotification);
    lockButton.setButtonText (chord.locked ? "Locked" : "Lock");

    int lengthId = 0;
    for (int i = 0; i < 6; ++i)
        if (lengthSteps[i] == chord.length)
            lengthId = i + 1;
    lengthBox.setSelectedId (lengthId, juce::dontSendNotification);
    lengthBox.setTextWhenNothingSelected (juce::String (chord.length) + " steps");

    // Lowest note: Smooth, or one of the chord's own notes
    voicingBox.clear (juce::dontSendNotification);
    voicingBox.addItem ("Smooth", 1);
    const auto order = Chords::inversionOrder (chord);
    for (size_t i = 0; i < order.size(); ++i)
        voicingBox.addItem (juce::String (noteNames[(chord.root + order[i]) % 12]) + " at the bottom", (int) i + 2);
    voicingBox.setSelectedId (chord.inversion < 0 ? 1 : (chord.inversion % (int) order.size()) + 2, juce::dontSendNotification);

    deleteButton.setEnabled (count > 0);
    repaint();
}

void ChordPanel::readControls()
{
    if (updating)
        return;

    chord.root = rootBox.getSelectedId() - 1;
    chord.quality = (Chords::Quality) (typeBox.getSelectedId() - 1);
    chord.seventh = (Chords::Seventh) (seventhBox.getSelectedId() - 1);
    chord.upper = (Chords::Upper) (extensionBox.getSelectedId() - 1);
    chord.octave = octaveBox.getSelectedId() - 3;
    chord.spread = spreadToggle.getToggleState();

    if (lengthBox.getSelectedId() > 0)
        chord.length = lengthSteps[lengthBox.getSelectedId() - 1];

    chord.inversion = voicingBox.getSelectedId() <= 1 ? -1 : voicingBox.getSelectedId() - 2;

    showChord(); // the name, the In key tick and the Lowest note list can all change
    if (onChange)
        onChange (chord);
}

void ChordPanel::showSwapMenu()
{
    const auto options = Chords::swapOptions (chord, key, scale);
    const auto dot = juce::String::fromUTF8 ("\xc2\xb7");

    juce::PopupMenu menu;
    menu.addSectionHeader ("Safe swaps: same job, in key");
    bool anySafe = false, twistsStarted = false;

    for (size_t i = 0; i < options.size(); ++i)
    {
        const auto& option = options[i];
        if (option.twist && ! twistsStarted)
        {
            if (! anySafe)
                menu.addItem (juce::PopupMenu::Item ("None for this chord").setEnabled (false));
            menu.addSeparator();
            menu.addSectionHeader ("Twists: borrowed from outside the key");
            twistsStarted = true;
        }
        anySafe = anySafe || ! option.twist;

        auto text = option.numeral + "   " + Chords::name (option.chord) + "   " + dot + "   " + option.feel;
        if (option.twist && option.sameJob)
            text << ", same job";
        text << "   " << Chords::surpriseDots (option.surprise);
        menu.addItem ((int) i + 1, text);
    }

    if (! anySafe && ! twistsStarted)
        menu.addItem (juce::PopupMenu::Item ("None for this chord").setEnabled (false));

    menu.addSeparator();
    menu.addItem (juce::PopupMenu::Item (juce::String::fromUTF8 ("\xe2\x97\x8f\xe2\x97\x8b\xe2\x97\x8b") + " barely noticed  to  "
                                         + juce::String::fromUTF8 ("\xe2\x97\x8f\xe2\x97\x8f\xe2\x97\x8f") + " a real twist")
                      .setEnabled (false));

    juce::Component::SafePointer<ChordPanel> safe (this);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&swapButton), [safe, options] (int result) {
        if (safe == nullptr || ! juce::isPositiveAndBelow (result - 1, (int) options.size()))
            return;

        safe->chord = options[(size_t) (result - 1)].chord;
        safe->showChord();
        if (safe->onChange)
            safe->onChange (safe->chord);
    });
}

void ChordPanel::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    g.setColour (panelColour);
    g.fillRoundedRectangle (bounds, 8.0f);
    g.setColour (chordColour.withAlpha (0.6f));
    g.drawRoundedRectangle (bounds.reduced (0.5f), 8.0f, 1.0f);

    g.setColour (juce::Colours::white);
    g.setFont (juce::Font (juce::FontOptions (15.0f, juce::Font::bold)));
    g.drawText ("Chord " + juce::String (index + 1) + " of " + juce::String (count) + ":  " + Chords::name (chord),
        titleArea, juce::Justification::centredLeft, false);

    // Borrowed chords are the twists: say so, in the same colour as the strip's star
    if (Chords::isBorrowed (chord, key, scale))
    {
        g.setColour (twistColour);
        g.setFont (juce::Font (juce::FontOptions (12.0f)));
        g.drawText (juce::String::fromUTF8 ("\xe2\x98\x85") + " Twist: borrowed from outside the key",
            titleArea.withTrimmedRight (10), juce::Justification::centredRight, false);
    }
}

void ChordPanel::resized()
{
    auto area = getLocalBounds().reduced (12, 8);

    auto top = area.removeFromTop (24);
    closeButton.setBounds (top.removeFromRight (70));
    titleArea = top;
    area.removeFromTop (4);

    auto place = [] (juce::Rectangle<int>& row, juce::Label& label, juce::Component& control, int width) {
        auto column = row.removeFromLeft (width);
        label.setBounds (column.removeFromTop (16));
        control.setBounds (column.removeFromTop (26));
        row.removeFromLeft (10);
    };

    auto row1 = area.removeFromTop (42);
    place (row1, inKeyLabel, inKeyBox, 130);
    place (row1, rootLabel, rootBox, 70);
    place (row1, typeLabel, typeBox, 120);
    place (row1, seventhLabel, seventhBox, 80);
    place (row1, extensionLabel, extensionBox, 90);
    place (row1, lengthLabel, lengthBox, 100);
    swapButton.setBounds (row1.removeFromLeft (90).withTrimmedTop (16).withHeight (26));

    area.removeFromTop (6);
    auto row2 = area.removeFromTop (42);
    place (row2, voicingLabel, voicingBox, 160);
    place (row2, octaveLabel, octaveBox, 70);
    spreadToggle.setBounds (row2.removeFromLeft (90).withTrimmedTop (16).withHeight (26));
    lockButton.setBounds (row2.removeFromLeft (80).withTrimmedTop (16).withHeight (26));

    auto buttons = row2.withTrimmedTop (16).withHeight (26);
    deleteButton.setBounds (buttons.removeFromRight (80));
    buttons.removeFromRight (8);
    duplicateButton.setBounds (buttons.removeFromRight (90));
    buttons.removeFromRight (8);
    addButton.setBounds (buttons.removeFromRight (90));
}
