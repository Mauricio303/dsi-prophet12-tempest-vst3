#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include <atomic>
#include <array>
#include "Prophet12DSP.h"

class Prophet12Processor : public juce::AudioProcessor {
public:
    Prophet12Processor();
    ~Prophet12Processor() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Prophet 12 Guy J"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 2.5; }

    int getNumPrograms() override { return static_cast<int>(p12::getFactoryPresets().size()); }
    int getCurrentProgram() override { return currentPresetIndex.load(); }
    void setCurrentProgram(int index) override;
    const juce::String getProgramName(int index) override;
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    void applyPreset(int index);
    void panicAllNotesOff() { panicRequested.store(true); }

    juce::AudioProcessorValueTreeState apvts;
    juce::MidiKeyboardState keyboardState;
    std::atomic<int> currentPresetIndex { 0 };
    std::atomic<int> activeVoiceMask { 0 };

    static constexpr int kScopeSize = 128;
    std::array<std::atomic<float>, kScopeSize> scopeBuffer;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    p12::Prophet12Engine engine;
    std::atomic<bool> presetDirty { false };
    std::atomic<int> pendingPreset { 0 };
    std::atomic<bool> panicRequested { false };
    std::atomic<float> pitchBendVal { 0.0f };
    std::atomic<float> modWheelVal { 0.0f };
    int scopeWriteIdx = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Prophet12Processor)
};
