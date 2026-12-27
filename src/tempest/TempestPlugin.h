#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <atomic>
#include <array>
#include <mutex>
#include "TempestDSP.h"

class TempestProcessor : public juce::AudioProcessor {
public:
    TempestProcessor();
    ~TempestProcessor() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "DSI Tempest Analog"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 1.5; }

    int getNumPrograms() override { return static_cast<int>(beats.size()); }
    int getCurrentProgram() override { return curBeatIdx.load(); }
    void setCurrentProgram(int index) override;
    const juce::String getProgramName(int index) override;
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    // UI interaction helpers (thread-safe)
    void selectBeat(int idx);
    void triggerPadFromUI(int padIdx, float velocity = 0.92f, int semiOffset = 0);
    void toggleStep(int padIdx, int stepIdx);
    void toggleMute(int padIdx);
    void clearSoundSteps(int padIdx);
    void updateSelectedSoundParam(int padIdx, std::function<void(tmp::SoundPatch&)> fn);
    tmp::BeatData getBeatCopy() const;

    juce::AudioProcessorValueTreeState apvts;
    std::atomic<int> curBeatIdx { 0 };
    std::atomic<int> selectedPad { 0 };
    std::atomic<int> currentStep { -1 };
    std::atomic<bool> playing { false };
    std::atomic<bool> hostSync { true };
    std::atomic<bool> rollActive { false };
    std::array<std::atomic<bool>, 16> mutes;
    std::array<std::atomic<int>, 16> padFlashCounters;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    mutable std::mutex beatMutex;
    std::vector<tmp::BeatData> beats;
    tmp::TempestEngine engine;
    double sr = 44100.0;
    double samplesUntilNextStep = 0.0;
    int seqStep = -1;
    int rollAnchor = 0;

    struct PendingTrig { int pad = -1; float vel = 0.9f; int semi = 0; };
    std::mutex trigMutex;
    std::vector<PendingTrig> pendingTrigs;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(TempestProcessor)
};
