#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "Params.h"
#include "MelodyEngine.h"

class PluginProcessor : public juce::AudioProcessor
{
public:
    PluginProcessor();
    ~PluginProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;

    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override;

    const juce::String getName() const override;

    bool acceptsMidi() const override;
    bool producesMidi() const override;
    bool isMidiEffect() const override;
    double getTailLengthSeconds() const override;

    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int index, const juce::String& newName) override;

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // All of the plugin's settings (see Params.h). Saved with the DAW project.
    juce::AudioProcessorValueTreeState apvts { *this, nullptr, "MelodyMakerState", Params::createLayout() };

    //==============================================================================
    // The melody. Also saved with the DAW project.
    void generateMelody();                    // a new seed with the current settings
    Engine::Melody getMelody() const;         // a copy, safe to call from any thread
    Engine::Settings currentSettings() const; // what Generate would use right now
    int octaveShift() const;                  // the Octave setting, -3 to +3

    // The melody's name: used for the dragged clip. Generate resets it to autoName().
    juce::String getMelodyName() const;
    void setMelodyName (const juce::String& newName);
    static juce::String autoName (const Engine::Melody&); // e.g. "Melody Maker A Phrygian 48213"

    // The project's tempo, as last reported by the DAW (120 until it says otherwise)
    double getHostBpm() const { return hostBpm.load(); }

    juce::ChangeBroadcaster melodyChanged;    // tells the window to redraw

private:
    static juce::ValueTree melodyToTree (const Engine::Melody&);
    static Engine::Melody treeToMelody (const juce::ValueTree&);

    Engine::Melody melody;
    juce::String melodyName;
    juce::CriticalSection melodyLock;
    std::atomic<double> hostBpm { 120.0 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PluginProcessor)
};
