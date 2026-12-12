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
    // Use this method as the place to do any pre-playback
    // initialisation that you need..
    juce::ignoreUnused (sampleRate, samplesPerBlock);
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
    juce::ignoreUnused (midiMessages);

    // Keep track of the project's tempo, for the dragged MIDI clip
    if (auto* hostPlayHead = getPlayHead())
        if (auto position = hostPlayHead->getPosition())
            if (auto bpm = position->getBpm())
                hostBpm.store (*bpm);

    juce::ScopedNoDenormals noDenormals;
    auto totalNumInputChannels  = getTotalNumInputChannels();
    auto totalNumOutputChannels = getTotalNumOutputChannels();

    // In case we have more outputs than inputs, this code clears any output
    // channels that didn't contain input data, (because these aren't
    // guaranteed to be empty - they may contain garbage).
    // This is here to avoid people getting screaming feedback
    // when they first compile a plugin, but obviously you don't need to keep
    // this code if your algorithm always overwrites all the output channels.
    for (auto i = totalNumInputChannels; i < totalNumOutputChannels; ++i)
        buffer.clear (i, 0, buffer.getNumSamples());

    // This is the place where you'd normally do the guts of your plugin's
    // audio processing...
    // Make sure to reset the state if your inner loop is processing
    // the samples and the outer loop is handling the channels.
    // Alternatively, you can process the samples with the channels
    // interleaved by keeping the same state.
    for (int channel = 0; channel < totalNumInputChannels; ++channel)
    {
        auto* channelData = buffer.getWritePointer (channel);
        juce::ignoreUnused (channelData);
        // ..do something to the data...
    }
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
        {
            auto tree = melodyToTree (melody);
            tree.setProperty ("name", melodyName, nullptr);
            state.appendChild (tree, nullptr);
        }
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

    {
        const juce::ScopedLock lock (melodyLock);
        melody = savedMelody.isValid() ? treeToMelody (savedMelody) : Engine::Melody {};
        melodyName = savedMelody.getProperty ("name").toString();
        if (melodyName.isEmpty() && ! melody.isEmpty())
            melodyName = autoName (melody);
    }

    // The melody lives outside the parameters, so take it out before handing the rest back
    if (savedMelody.isValid())
        state.removeChild (savedMelody, nullptr);

    apvts.replaceState (state);
    melodyChanged.sendChangeMessage();
}

//==============================================================================
void PluginProcessor::generateMelody()
{
    const auto settings = currentSettings();

    {
        const juce::ScopedLock lock (melodyLock);

        juce::int64 seed;
        do
            seed = 1 + juce::Random::getSystemRandom().nextInt (99999);
        while (seed == melody.seed);

        melody = Engine::generate (settings, seed);
        melodyName = autoName (melody);
    }

    melodyChanged.sendChangeMessage();

    // Tell the DAW there's something new to save. Without this, a new melody isn't a
    // "change" as far as the DAW knows, so it may close the project without saving it.
    updateHostDisplay (juce::AudioProcessorListener::ChangeDetails().withNonParameterStateChanged (true));
}

Engine::Melody PluginProcessor::getMelody() const
{
    const juce::ScopedLock lock (melodyLock);
    return melody;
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

juce::String PluginProcessor::autoName (const Engine::Melody& m)
{
    return juce::String ("Melody Maker ") + Params::keyChoices[m.settings.key] + " "
         + Params::scaleChoices[m.scale] + " " + juce::String (m.seed);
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
    tree.setProperty ("scale", m.scale, nullptr);
    tree.setProperty ("seed", m.seed, nullptr);
    tree.setProperty ("lowestPitch", m.lowestPitch, nullptr);
    tree.setProperty ("highestPitch", m.highestPitch, nullptr);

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

Engine::Melody PluginProcessor::treeToMelody (const juce::ValueTree& tree)
{
    Engine::Melody m;
    m.settings.bars = tree.getProperty ("bars", 4);
    m.settings.key = tree.getProperty ("key", 0);
    m.settings.scaleChoice = tree.getProperty ("scaleChoice", 0);
    m.settings.mood = tree.getProperty ("mood", 0);
    m.settings.busyness = (float) (int) tree.getProperty ("busyness", 50) / 100.0f;
    m.scale = tree.getProperty ("scale", 1);
    m.seed = (juce::int64) tree.getProperty ("seed", 0);
    m.lowestPitch = tree.getProperty ("lowestPitch", 55);
    m.highestPitch = tree.getProperty ("highestPitch", 79);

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
