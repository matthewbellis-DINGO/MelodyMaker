#include "PluginProcessor.h"
#include "PluginEditor.h"

//==============================================================================
PluginProcessor::PluginProcessor()
     : AudioProcessor (BusesProperties()
                     #if ! JucePlugin_IsMidiEffect
                      #if ! JucePlugin_IsSynth
                       .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                      #endif
                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)
                     #endif
                       )
{
}

PluginProcessor::~PluginProcessor()
{
}

//==============================================================================
const juce::String PluginProcessor::getName() const
{
    return JucePlugin_Name;
}

bool PluginProcessor::acceptsMidi() const
{
   #if JucePlugin_WantsMidiInput
    return true;
   #else
    return false;
   #endif
}

bool PluginProcessor::producesMidi() const
{
   #if JucePlugin_ProducesMidiOutput
    return true;
   #else
    return false;
   #endif
}

bool PluginProcessor::isMidiEffect() const
{
   #if JucePlugin_IsMidiEffect
    return true;
   #else
    return false;
   #endif
}

double PluginProcessor::getTailLengthSeconds() const
{
    return 0.0;
}

int PluginProcessor::getNumPrograms()
{
    return 1;   // NB: some hosts don't cope very well if you tell them there are 0 programs,
                // so this should be at least 1, even if you're not really implementing programs.
}

int PluginProcessor::getCurrentProgram()
{
    return 0;
}

void PluginProcessor::setCurrentProgram (int index)
{
    juce::ignoreUnused (index);
}

const juce::String PluginProcessor::getProgramName (int index)
{
    juce::ignoreUnused (index);
    // Steinberg's VST3 validator fails plugins whose single default program has no name
    return "Default";
}

void PluginProcessor::changeProgramName (int index, const juce::String& newName)
{
    juce::ignoreUnused (index, newName);
}

//==============================================================================
void PluginProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    player.prepare (sampleRate, samplesPerBlock);
    lastMode = 0;
}

void PluginProcessor::releaseResources()
{
    // When playback stops, you can use this as an opportunity to free up any
    // spare memory, etc.
}

bool PluginProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
  #if JucePlugin_IsMidiEffect
    juce::ignoreUnused (layouts);
    return true;
  #else
    // This is the place where you check if the layout is supported.
    // In this template code we only support mono or stereo.
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::mono()
     && layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
        return false;

    // This checks if the input layout matches the output layout
   #if ! JucePlugin_IsSynth
    if (layouts.getMainOutputChannelSet() != layouts.getMainInputChannelSet())
        return false;
   #endif

    return true;
  #endif
}

void PluginProcessor::processBlock (juce::AudioBuffer<float>& buffer,
                                              juce::MidiBuffer& midiMessages)
{
    juce::ScopedNoDenormals noDenormals;
    buffer.clear(); // an instrument: the only sound is the preview

    // Keep track of the project's tempo (for the dragged MIDI clip and the preview),
    // and whether it's playing
    bool hostPlaying = false;
    juce::Optional<double> hostPpq;
    if (auto* hostPlayHead = getPlayHead())
        if (auto position = hostPlayHead->getPosition())
        {
            if (auto bpm = position->getBpm())
                hostBpm.store (*bpm);
            hostPlaying = position->getIsPlaying();
            hostPpq = position->getPpqPosition();
        }

    // The preview: in time with the DAW while it plays (With DAW), otherwise on its own (Play)
    const double sampleRate = getSampleRate() > 0.0 ? getSampleRate() : 44100.0;
    const double stepsPerSample = juce::jlimit (20.0, 400.0, hostBpm.load()) / 60.0 * 4.0 / sampleRate;

    int mode = 0;
    double startStep = 0.0;
    if (hostPlaying && hostPpq.hasValue() && playWithDaw.load())
    {
        mode = 2;
        startStep = *hostPpq * 4.0; // quarter notes to 16ths
    }
    else if (previewPlaying.load())
    {
        mode = 1;
        if (restartPreview.exchange (false) || lastMode != 1)
            freeStep = 0.0;
        startStep = freeStep;
        freeStep += buffer.getNumSamples() * stepsPerSample;
    }

    if (mode != lastMode)
        player.stop();
    lastMode = mode;

    const bool tone = previewTone.load();
    if (mode == 0)
    {
        player.renderTail (buffer, tone);
        previewStep.store (-1.0);
    }
    else
    {
        const std::array<bool, 3> lanes { laneVisible[0].load(), laneVisible[1].load(), laneVisible[2].load() };
        previewStep.store (player.render (buffer, startStep, stepsPerSample, lanes, octaveShift(), tone));
    }

    // The preview as MIDI, for a synth after this plugin. Incoming MIDI passes through too.
    midiMessages.addEvents (player.midiOut(), 0, buffer.getNumSamples(), 0);
}

void PluginProcessor::setPreviewPlaying (bool shouldPlay)
{
    if (shouldPlay)
        restartPreview.store (true); // Play always starts from the top
    previewPlaying.store (shouldPlay);
}

//==============================================================================
// Undo and redo
void PluginProcessor::remember (Snapshot before)
{
    undoStack.push_back (std::move (before));
    if (undoStack.size() > 100)
        undoStack.erase (undoStack.begin());
    redoStack.clear();
}

bool PluginProcessor::canUndo() const
{
    const juce::ScopedLock lock (melodyLock);
    return ! undoStack.empty();
}

bool PluginProcessor::canRedo() const
{
    const juce::ScopedLock lock (melodyLock);
    return ! redoStack.empty();
}

void PluginProcessor::undo()
{
    {
        const juce::ScopedLock lock (melodyLock);
        if (undoStack.empty())
            return;
        redoStack.push_back ({ melody, progression, melodyName });
        auto& s = undoStack.back();
        melody = std::move (s.melody);
        progression = std::move (s.progression);
        melodyName = s.name;
        undoStack.pop_back();
    }
    ideaUpdated();
}

void PluginProcessor::redo()
{
    {
        const juce::ScopedLock lock (melodyLock);
        if (redoStack.empty())
            return;
        undoStack.push_back ({ melody, progression, melodyName });
        auto& s = redoStack.back();
        melody = std::move (s.melody);
        progression = std::move (s.progression);
        melodyName = s.name;
        redoStack.pop_back();
    }
    ideaUpdated();
}

void PluginProcessor::ideaUpdated()
{
    rebuildPreview();
    ideaChanged.sendChangeMessage();
    updateHostDisplay (juce::AudioProcessorListener::ChangeDetails().withNonParameterStateChanged (true));
}

//==============================================================================
// Favourites
namespace
{
    juce::File& customFavouritesFolder()
    {
        static juce::File folder;
        return folder;
    }
}

void PluginProcessor::useFavouritesFolder (const juce::File& folder)
{
    customFavouritesFolder() = folder;
}

juce::File PluginProcessor::favouritesFolder()
{
    if (customFavouritesFolder() != juce::File())
        return customFavouritesFolder();
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Melody Maker").getChildFile ("Favourites");
}

juce::Array<juce::File> PluginProcessor::getFavourites()
{
    auto files = favouritesFolder().findChildFiles (juce::File::findFiles, false, "*.mmidea");
    std::sort (files.begin(), files.end(), [] (const juce::File& a, const juce::File& b) {
        return a.getFileNameWithoutExtension().compareNatural (b.getFileNameWithoutExtension()) < 0;
    });
    return files;
}

juce::File PluginProcessor::favouriteFile (const juce::String& name)
{
    auto safe = juce::File::createLegalFileName (name.trim());
    if (safe.isEmpty())
        safe = "Untitled idea";
    return favouritesFolder().getChildFile (safe + ".mmidea");
}

bool PluginProcessor::saveFavourite()
{
    juce::ValueTree idea ("MelodyMakerIdea");
    juce::String name;
    {
        const juce::ScopedLock lock (melodyLock);
        if (melody.isEmpty() && progression.isEmpty())
            return false;

        name = melodyName;
        idea.setProperty ("name", melodyName, nullptr);
        idea.setProperty ("version", VERSION, nullptr);
        if (! progression.isEmpty())
            idea.appendChild (chordsToTree (progression), nullptr);
        if (! melody.isEmpty())
            idea.appendChild (melodyToTree (melody), nullptr);
    }

    const auto file = favouriteFile (name);
    if (! file.getParentDirectory().createDirectory())
        return false;
    const auto xml = idea.createXml();
    return xml != nullptr && xml->writeTo (file);
}

bool PluginProcessor::loadFavourite (const juce::File& file)
{
    const auto xml = juce::XmlDocument::parse (file);
    if (xml == nullptr || ! xml->hasTagName ("MelodyMakerIdea"))
        return false;

    const auto idea = juce::ValueTree::fromXml (*xml);
    const auto savedMelody = idea.getChildWithName ("Melody");
    const auto savedChords = idea.getChildWithName ("Chords");
    if (! savedMelody.isValid() && ! savedChords.isValid())
        return false;

    Engine::Settings settings;
    {
        const juce::ScopedLock lock (melodyLock);
        remember();
        melody = savedMelody.isValid() ? treeToMelody (savedMelody) : Engine::Melody {};
        progression = savedChords.isValid() ? treeToChords (savedChords) : Chords::Progression {};
        melodyName = idea.getProperty ("name", file.getFileNameWithoutExtension()).toString();

        settings = ! progression.isEmpty() ? progression.settings : melody.settings;
        if (! melody.isEmpty())
            settings.busyness = melody.settings.busyness;
    }

    applySettings (settings); // so there's no "settings changed" hint straight away
    ideaUpdated();
    return true;
}

void PluginProcessor::applySettings (const Engine::Settings& s)
{
    const auto set = [this] (const juce::String& id, float value) {
        if (auto* parameter = apvts.getParameter (id))
            parameter->setValueNotifyingHost (parameter->convertTo0to1 (value));
    };

    if (const int bars = Params::barChoices.indexOf (juce::String (s.bars)); bars >= 0)
        set (Params::bars, (float) bars);
    set (Params::key, (float) s.key);
    set (Params::scale, (float) s.scaleChoice);
    set (Params::mood, (float) s.mood);
    set (Params::busyness, s.busyness * 100.0f);
    set (Params::style, (float) s.style);
    if (const int loop = Params::loopChoices.indexOf (juce::String (s.loopLength)); loop >= 0)
        set (Params::loopLength, (float) loop);
    set (Params::soul, s.soul ? 1.0f : 0.0f);
}

void PluginProcessor::rebuildPreview()
{
    std::shared_ptr<const Preview::Sequence> sequence;
    {
        const juce::ScopedLock lock (melodyLock);
        sequence = Preview::makeSequence (melody, progression);
    }
    player.setSequence (std::move (sequence));
}

//==============================================================================
bool PluginProcessor::hasEditor() const
{
    return true; // (change this to false if you choose to not supply an editor)
}

juce::AudioProcessorEditor* PluginProcessor::createEditor()
{
    return new PluginEditor (*this);
}

//==============================================================================
// The DAW calls this when it saves the project: hand over every setting
// and the current melody as XML.
void PluginProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();

    {
        const juce::ScopedLock lock (melodyLock);
        if (! melody.isEmpty())
            state.appendChild (melodyToTree (melody), nullptr);

        if (! progression.isEmpty())
            state.appendChild (chordsToTree (progression), nullptr);

        state.setProperty ("ideaName", melodyName, nullptr);
        state.setProperty ("showChords", laneVisible[0].load(), nullptr);
        state.setProperty ("showMelody", laneVisible[1].load(), nullptr);
        state.setProperty ("showBass", laneVisible[2].load(), nullptr);
        state.setProperty ("playWithDaw", playWithDaw.load(), nullptr);
        state.setProperty ("previewTone", previewTone.load(), nullptr);
        state.setProperty ("editorWidth", editorWidth.load(), nullptr);
        state.setProperty ("editorHeight", editorHeight.load(), nullptr);
    }

    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

// The DAW calls this when it reopens the project, with whatever we handed it above.
void PluginProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    auto xml = getXmlFromBinary (data, sizeInBytes);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType()))
        return;

    auto state = juce::ValueTree::fromXml (*xml);
    auto savedMelody = state.getChildWithName ("Melody");
    auto savedChords = state.getChildWithName ("Chords");

    {
        const juce::ScopedLock lock (melodyLock);
        melody = savedMelody.isValid() ? treeToMelody (savedMelody) : Engine::Melody {};
        progression = savedChords.isValid() ? treeToChords (savedChords) : Chords::Progression {};

        undoStack.clear();
        redoStack.clear();

        // The name moved from the melody to the whole idea in v0.0.6; read either
        melodyName = state.getProperty ("ideaName", savedMelody.getProperty ("name")).toString();
        if (melodyName.isEmpty() && ! melody.isEmpty())
            melodyName = autoName (melody);
    }

    laneVisible[0].store ((bool) state.getProperty ("showChords", true));
    laneVisible[1].store ((bool) state.getProperty ("showMelody", true));
    laneVisible[2].store ((bool) state.getProperty ("showBass", true));
    playWithDaw.store ((bool) state.getProperty ("playWithDaw", true)); // from v0.0.13
    previewTone.store ((bool) state.getProperty ("previewTone", true));  // from v0.0.14
    editorWidth.store ((int) state.getProperty ("editorWidth", 880));    // from v1.0.0
    editorHeight.store ((int) state.getProperty ("editorHeight", 720));

    // The idea lives outside the parameters, so take it out before handing the rest back
    if (savedMelody.isValid())
        state.removeChild (savedMelody, nullptr);
    if (savedChords.isValid())
        state.removeChild (savedChords, nullptr);
    for (auto property : { "ideaName", "showChords", "showMelody", "showBass", "playWithDaw", "previewTone", "editorWidth", "editorHeight" })
        state.removeProperty (property, nullptr);

    apvts.replaceState (state);
    rebuildPreview();
    ideaChanged.sendChangeMessage();
}

//==============================================================================
void PluginProcessor::generateChords()
{
    const auto settings = currentSettings();

    {
        const juce::ScopedLock lock (melodyLock);

        juce::int64 seed;
        do
            seed = 1 + juce::Random::getSystemRandom().nextInt (99999);
        while (seed == progression.seed);

        remember();

        // Locked chords stay; the rest are rerolled around them (stage 9)
        progression = Chords::hasLockedChords (progression) ? Chords::reroll (progression, settings, seed)
                                                            : Chords::generate (settings, seed);
        melodyName = autoName (settings, progression.scale, seed);
    }

    rebuildPreview();
    ideaChanged.sendChangeMessage();
    updateHostDisplay (juce::AudioProcessorListener::ChangeDetails().withNonParameterStateChanged (true));
}

Chords::Progression PluginProcessor::getProgression() const
{
    const juce::ScopedLock lock (melodyLock);
    return progression;
}

void PluginProcessor::chordsEdited (std::function<void (Chords::Progression&)> edit, bool marksEdited)
{
    {
        const juce::ScopedLock lock (melodyLock);
        Snapshot before { melody, progression, melodyName };
        edit (progression);
        Chords::relayout (progression);
        Chords::revoice (progression);
        if (marksEdited)
            progression.edited = true;

        // Only real changes go on the undo list (a Copy loop that's too long changes nothing)
        const auto& was = before.progression;
        if (! (progression.chords == was.chords && progression.copiedLoop == was.copiedLoop && progression.edited == was.edited))
            remember (std::move (before));
    }

    rebuildPreview();
    ideaChanged.sendChangeMessage();
    updateHostDisplay (juce::AudioProcessorListener::ChangeDetails().withNonParameterStateChanged (true));
}

void PluginProcessor::startBlankChords()
{
    const auto settings = currentSettings();
    const auto seed = (juce::int64) (1 + juce::Random::getSystemRandom().nextInt (99999));

    chordsEdited ([&] (Chords::Progression& p) {
        p = {};
        p.settings = settings;
        p.seed = seed;
        p.scale = settings.scaleChoice == 0 ? Engine::scaleForMood (settings.mood, seed) : settings.scaleChoice;
        p.chords.push_back (Chords::homeChord (settings.key, p.scale));
    });

    const juce::ScopedLock lock (melodyLock);
    melodyName = autoName (settings, progression.scale, seed);
}

void PluginProcessor::setChord (int index, const Chords::Chord& chord)
{
    chordsEdited ([&] (Chords::Progression& p) {
        if (juce::isPositiveAndBelow (index, (int) p.chords.size()))
            p.chords[(size_t) index] = chord;
    });
}

void PluginProcessor::addChordAfter (int index)
{
    chordsEdited ([&] (Chords::Progression& p) {
        auto chord = Chords::homeChord (p.settings.key, p.scale);
        if (juce::isPositiveAndBelow (index, (int) p.chords.size()))
            chord.length = p.chords[(size_t) index].length;

        const auto position = juce::jlimit (0, (int) p.chords.size(), index + 1);
        p.chords.insert (p.chords.begin() + position, chord);
        if (position < p.copiedLoop)
            ++p.copiedLoop; // added inside the loop Copy loop repeats
    });
}

void PluginProcessor::duplicateChord (int index)
{
    chordsEdited ([&] (Chords::Progression& p) {
        if (juce::isPositiveAndBelow (index, (int) p.chords.size()))
        {
            const auto copy = p.chords[(size_t) index];
            p.chords.insert (p.chords.begin() + index + 1, copy);
            if (index + 1 < p.copiedLoop)
                ++p.copiedLoop;
        }
    });
}

void PluginProcessor::deleteChord (int index)
{
    chordsEdited ([&] (Chords::Progression& p) {
        if (juce::isPositiveAndBelow (index, (int) p.chords.size()))
        {
            p.chords.erase (p.chords.begin() + index);
            if (index < p.copiedLoop)
                p.copiedLoop = juce::jmax (1, p.copiedLoop - 1);
        }
    });
}

void PluginProcessor::setChordLocked (int index, bool locked)
{
    chordsEdited ([&] (Chords::Progression& p) {
        if (juce::isPositiveAndBelow (index, (int) p.chords.size()))
            p.chords[(size_t) index].locked = locked;
    }, false); // locking isn't an edit: the progression keeps its name
}

void PluginProcessor::toggleMelodyBarLock (int bar)
{
    {
        const juce::ScopedLock lock (melodyLock);
        if (melody.isEmpty() || bar < 0 || bar >= melody.totalSteps() / Engine::stepsPerBar)
            return;

        remember();
        auto& bars = melody.lockedBars;
        if (melody.isBarLocked (bar))
            bars.erase (std::remove (bars.begin(), bars.end(), bar), bars.end());
        else
            bars.insert (std::upper_bound (bars.begin(), bars.end(), bar), bar);
    }

    rebuildPreview();
    ideaChanged.sendChangeMessage();
    updateHostDisplay (juce::AudioProcessorListener::ChangeDetails().withNonParameterStateChanged (true));
}

bool PluginProcessor::copyLoop (bool everything)
{
    bool copied = false;
    chordsEdited ([&] (Chords::Progression& p) {
        copied = everything ? Chords::doubleEverything (p) : Chords::addLoop (p);
    }, false);
    return copied;
}

void PluginProcessor::generateMelody()
{
    const auto settings = currentSettings();

    {
        const juce::ScopedLock lock (melodyLock);

        juce::int64 seed;
        do
            seed = 1 + juce::Random::getSystemRandom().nextInt (99999);
        while (seed == melody.seed);

        remember();

        // Locked bars stay note for note (stage 9)
        const auto previous = melody;
        if (! progression.isEmpty())
        {
            // Over the chords: as long as they are, in their key and scale, fitted to each chord
            melody = TopLine::write (settings, progression, seed, previous.lockedBars.empty() ? nullptr : &previous);
        }
        else
        {
            melody = Engine::generate (settings, seed);
            Engine::keepLockedBars (melody, previous);
        }
        melody.settings = settings;
        melodyName = autoName (melody);
    }

    rebuildPreview();
    ideaChanged.sendChangeMessage();

    // Tell the DAW there's something new to save. Without this, a new melody isn't a
    // "change" as far as the DAW knows, so it may close the project without saving it.
    updateHostDisplay (juce::AudioProcessorListener::ChangeDetails().withNonParameterStateChanged (true));
}

Engine::Melody PluginProcessor::getMelody() const
{
    const juce::ScopedLock lock (melodyLock);
    return melody;
}

void PluginProcessor::setLaneVisible (int lane, bool visible)
{
    if (lane >= 0 && lane < 3)
        laneVisible[(size_t) lane].store (visible);
}

juce::String PluginProcessor::getMelodyName() const
{
    const juce::ScopedLock lock (melodyLock);
    return melodyName;
}

void PluginProcessor::setMelodyName (const juce::String& newName)
{
    {
        const juce::ScopedLock lock (melodyLock);
        if (newName == melodyName)
            return;
        melodyName = newName;
    }

    updateHostDisplay (juce::AudioProcessorListener::ChangeDetails().withNonParameterStateChanged (true));
}

juce::String PluginProcessor::autoName (const Engine::Settings& settings, int scale, juce::int64 seed)
{
    return juce::String ("Melody Maker ") + Params::keyChoices[settings.key] + " "
         + Params::scaleChoices[scale] + " " + juce::String (seed);
}

juce::String PluginProcessor::autoName (const Engine::Melody& m)
{
    return autoName (m.settings, m.scale, m.seed);
}

Engine::Settings PluginProcessor::currentSettings() const
{
    auto value = [this] (const juce::String& id) { return apvts.getRawParameterValue (id)->load(); };

    Engine::Settings settings;
    settings.bars = Params::barChoices[(int) value (Params::bars)].getIntValue();
    settings.key = (int) value (Params::key);
    settings.scaleChoice = (int) value (Params::scale);
    settings.mood = (int) value (Params::mood);
    settings.busyness = (float) juce::roundToInt (value (Params::busyness)) / 100.0f;
    settings.style = (int) value (Params::style);
    settings.loopLength = Params::loopChoices[(int) value (Params::loopLength)].getIntValue();
    settings.soul = value (Params::soul) > 0.5f;
    return settings;
}

int PluginProcessor::octaveShift() const
{
    return (int) apvts.getRawParameterValue (Params::octave)->load() - Params::defaultOctaveIndex;
}

juce::ValueTree PluginProcessor::melodyToTree (const Engine::Melody& m)
{
    juce::ValueTree tree ("Melody");
    tree.setProperty ("bars", m.settings.bars, nullptr);
    tree.setProperty ("key", m.settings.key, nullptr);
    tree.setProperty ("scaleChoice", m.settings.scaleChoice, nullptr);
    tree.setProperty ("mood", m.settings.mood, nullptr);
    tree.setProperty ("busyness", juce::roundToInt (m.settings.busyness * 100.0f), nullptr); // whole %
    tree.setProperty ("style", m.settings.style, nullptr);
    tree.setProperty ("loopLength", m.settings.loopLength, nullptr);
    tree.setProperty ("soul", m.settings.soul, nullptr);
    tree.setProperty ("scale", m.scale, nullptr);
    tree.setProperty ("seed", m.seed, nullptr);
    tree.setProperty ("lowestPitch", m.lowestPitch, nullptr);
    tree.setProperty ("highestPitch", m.highestPitch, nullptr);
    tree.setProperty ("steps", m.steps, nullptr);
    {
        juce::StringArray bars;
        for (int bar : m.lockedBars)
            bars.add (juce::String (bar));
        tree.setProperty ("lockedBars", bars.joinIntoString (" "), nullptr);
    }
    tree.setProperty ("overChords", m.overChords, nullptr);

    for (const auto& note : m.notes)
    {
        juce::ValueTree child ("Note");
        child.setProperty ("start", note.start, nullptr);
        child.setProperty ("length", note.length, nullptr);
        child.setProperty ("pitch", note.pitch, nullptr);
        child.setProperty ("velocity", note.velocity, nullptr);
        tree.appendChild (child, nullptr);
    }

    return tree;
}

juce::ValueTree PluginProcessor::chordsToTree (const Chords::Progression& p)
{
    juce::ValueTree tree ("Chords");
    tree.setProperty ("bars", p.settings.bars, nullptr);
    tree.setProperty ("key", p.settings.key, nullptr);
    tree.setProperty ("scaleChoice", p.settings.scaleChoice, nullptr);
    tree.setProperty ("mood", p.settings.mood, nullptr);
    tree.setProperty ("busyness", juce::roundToInt (p.settings.busyness * 100.0f), nullptr);
    tree.setProperty ("scale", p.scale, nullptr);
    tree.setProperty ("seed", p.seed, nullptr);
    tree.setProperty ("edited", p.edited, nullptr);
    tree.setProperty ("style", p.settings.style, nullptr);
    tree.setProperty ("loopLength", p.settings.loopLength, nullptr);
    tree.setProperty ("soul", p.settings.soul, nullptr);
    tree.setProperty ("pattern", p.patternName, nullptr);
    tree.setProperty ("feel", p.feel, nullptr);
    tree.setProperty ("variation", p.variation, nullptr);
    tree.setProperty ("sameShape", p.sameShape, nullptr);
    tree.setProperty ("copiedLoop", p.copiedLoop, nullptr);

    for (const auto& chord : p.chords)
    {
        juce::StringArray voicing;
        for (int pitch : chord.voicing)
            voicing.add (juce::String (pitch));

        juce::ValueTree child ("Chord");
        child.setProperty ("root", chord.root, nullptr);
        child.setProperty ("quality", (int) chord.quality, nullptr);
        child.setProperty ("seventh", (int) chord.seventh, nullptr);
        child.setProperty ("upper", (int) chord.upper, nullptr);
        child.setProperty ("start", chord.start, nullptr);
        child.setProperty ("length", chord.length, nullptr);
        child.setProperty ("inversion", chord.inversion, nullptr);
        child.setProperty ("octave", chord.octave, nullptr);
        child.setProperty ("spread", chord.spread, nullptr);
        child.setProperty ("locked", chord.locked, nullptr);
        child.setProperty ("voicing", voicing.joinIntoString (" "), nullptr);
        tree.appendChild (child, nullptr);
    }

    return tree;
}

Chords::Progression PluginProcessor::treeToChords (const juce::ValueTree& tree)
{
    Chords::Progression p;
    p.settings.bars = tree.getProperty ("bars", 4);
    p.settings.key = tree.getProperty ("key", 0);
    p.settings.scaleChoice = tree.getProperty ("scaleChoice", 0);
    p.settings.mood = tree.getProperty ("mood", 0);
    p.settings.busyness = (float) (int) tree.getProperty ("busyness", 50) / 100.0f;
    p.scale = tree.getProperty ("scale", 1);
    p.seed = (juce::int64) tree.getProperty ("seed", 0);
    p.edited = tree.getProperty ("edited", false);

    // Saved from v0.0.9 (stage 6b). Older projects get the defaults and no name.
    p.settings.style = tree.getProperty ("style", Params::defaultStyleIndex);
    p.settings.loopLength = tree.getProperty ("loopLength", 4);
    p.settings.soul = tree.getProperty ("soul", false);
    p.patternName = tree.getProperty ("pattern").toString();
    p.feel = tree.getProperty ("feel").toString();
    p.variation = tree.getProperty ("variation").toString();
    p.sameShape = tree.getProperty ("sameShape", false);
    p.copiedLoop = tree.getProperty ("copiedLoop", 0); // from v0.0.11

    for (const auto& child : tree)
    {
        if (! child.hasType ("Chord"))
            continue;

        Chords::Chord chord;
        chord.root = child.getProperty ("root", 0);
        chord.quality = (Chords::Quality) (int) child.getProperty ("quality", 0);
        chord.seventh = (Chords::Seventh) (int) child.getProperty ("seventh", 0);
        chord.upper = (Chords::Upper) (int) child.getProperty ("upper", 0);
        chord.start = child.getProperty ("start", 0);
        chord.length = child.getProperty ("length", 16);
        chord.inversion = child.getProperty ("inversion", -1);
        chord.octave = child.getProperty ("octave", 0);
        chord.spread = child.getProperty ("spread", false);
        chord.locked = child.getProperty ("locked", false); // from v0.0.14

        for (const auto& token : juce::StringArray::fromTokens (child.getProperty ("voicing").toString(), " ", {}))
            if (token.isNotEmpty())
                chord.voicing.push_back (token.getIntValue());

        p.chords.push_back (chord);
    }

    return p;
}

Engine::Melody PluginProcessor::treeToMelody (const juce::ValueTree& tree)
{
    Engine::Melody m;
    m.settings.bars = tree.getProperty ("bars", 4);
    m.settings.key = tree.getProperty ("key", 0);
    m.settings.scaleChoice = tree.getProperty ("scaleChoice", 0);
    m.settings.mood = tree.getProperty ("mood", 0);
    m.settings.busyness = (float) (int) tree.getProperty ("busyness", 50) / 100.0f;
    m.settings.style = tree.getProperty ("style", Params::defaultStyleIndex);
    m.settings.loopLength = tree.getProperty ("loopLength", 4);
    m.settings.soul = tree.getProperty ("soul", false);
    m.scale = tree.getProperty ("scale", 1);
    m.seed = (juce::int64) tree.getProperty ("seed", 0);
    m.lowestPitch = tree.getProperty ("lowestPitch", 55);
    m.highestPitch = tree.getProperty ("highestPitch", 79);
    m.steps = tree.getProperty ("steps", 0);                               // from v0.0.12 (stage 7)
    for (const auto& token : juce::StringArray::fromTokens (tree.getProperty ("lockedBars").toString(), " ", {})) // from v0.0.14
        if (token.isNotEmpty())
            m.lockedBars.push_back (token.getIntValue());
    m.overChords = (juce::int64) tree.getProperty ("overChords", juce::int64 (0));

    for (const auto& child : tree)
    {
        if (! child.hasType ("Note"))
            continue;

        Engine::Note note;
        note.start = child.getProperty ("start", 0);
        note.length = child.getProperty ("length", 1);
        note.pitch = child.getProperty ("pitch", 60);
        note.velocity = child.getProperty ("velocity", 100);
        m.notes.push_back (note);
    }

    return m;
}

//==============================================================================
// This creates new instances of the plugin..
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new PluginProcessor();
}
