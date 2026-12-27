#include "TempestPlugin.h"
#include "TempestEditor.h"

juce::AudioProcessorValueTreeState::ParameterLayout TempestProcessor::createParameterLayout() {
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> p;
    auto addF = [&](const char* id, const char* name, float mn, float mx, float def) {
        p.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID(id, 1), name, juce::NormalisableRange<float>(mn, mx, 0.001f), def));
    };
    addF("bpm",      "Tempo BPM",  70.0f, 170.0f, 122.0f);
    addF("swing",    "Linn Swing", 50.0f,  75.0f,  54.0f);
    addF("distort",  "Distort",     0.0f,   1.0f,  0.14f);
    addF("compress", "Compress",    0.0f,   1.0f,  0.42f);
    addF("volume",   "Main Volume", 0.0f,   1.0f,  0.86f);
    addF("fx1",      "FX1 Filter",  0.0f,   1.0f,  0.50f);
    addF("fx2",      "FX2 Drive",   0.0f,   1.0f,  0.00f);
    p.push_back(std::make_unique<juce::AudioParameterBool>(juce::ParameterID("dubOn", 1), "Delay On", true));
    return { p.begin(), p.end() };
}

TempestProcessor::TempestProcessor()
    : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "TEMPEST_STATE", createParameterLayout()),
      beats(tmp::createFactoryBeats())
{
    for (auto& m : mutes) m.store(false);
    for (auto& f : padFlashCounters) f.store(0);
    selectBeat(0);
}

void TempestProcessor::prepareToPlay(double sampleRate, int) {
    sr = std::max(22050.0, sampleRate);
    engine.prepare(sr);
    samplesUntilNextStep = 0.0;
    seqStep = -1;
}

bool TempestProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const {
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void TempestProcessor::setCurrentProgram(int index) { selectBeat(index); }

const juce::String TempestProcessor::getProgramName(int index) {
    if (index >= 0 && index < static_cast<int>(beats.size()))
        return "B" + juce::String(index + 1) + ": " + beats[static_cast<size_t>(index)].name;
    return "Beat";
}

void TempestProcessor::selectBeat(int idx) {
    int c = std::clamp(idx, 0, static_cast<int>(beats.size()) - 1);
    curBeatIdx.store(c);
    tmp::BeatData copy;
    {
        std::lock_guard<std::mutex> lk(beatMutex);
        copy = beats[static_cast<size_t>(c)];
    }
    auto setP = [&](const char* id, float val) {
        if (auto* param = apvts.getParameter(id))
            param->setValueNotifyingHost(param->convertTo0to1(val));
    };
    setP("bpm", copy.bpm);
    setP("swing", copy.swing);
    setP("compress", copy.comp);
    setP("distort", copy.dist);
    setP("dubOn", copy.dubOn ? 1.0f : 0.0f);
}

void TempestProcessor::triggerPadFromUI(int padIdx, float velocity, int semiOffset) {
    std::lock_guard<std::mutex> lk(trigMutex);
    pendingTrigs.push_back({std::clamp(padIdx, 0, 15), velocity, semiOffset});
}

void TempestProcessor::toggleStep(int padIdx, int stepIdx) {
    std::lock_guard<std::mutex> lk(beatMutex);
    auto& st = beats[static_cast<size_t>(curBeatIdx.load())].sounds[static_cast<size_t>(padIdx & 15)].steps[static_cast<size_t>(stepIdx & 15)];
    st = (st > 0) ? 0 : 112;
}

void TempestProcessor::toggleMute(int padIdx) {
    int p = padIdx & 15;
    mutes[static_cast<size_t>(p)].store(!mutes[static_cast<size_t>(p)].load());
}

void TempestProcessor::clearSoundSteps(int padIdx) {
    std::lock_guard<std::mutex> lk(beatMutex);
    beats[static_cast<size_t>(curBeatIdx.load())].sounds[static_cast<size_t>(padIdx & 15)].steps.fill(0);
}

void TempestProcessor::updateSelectedSoundParam(int padIdx, std::function<void(tmp::SoundPatch&)> fn) {
    std::lock_guard<std::mutex> lk(beatMutex);
    fn(beats[static_cast<size_t>(curBeatIdx.load())].sounds[static_cast<size_t>(padIdx & 15)]);
}

tmp::BeatData TempestProcessor::getBeatCopy() const {
    std::lock_guard<std::mutex> lk(beatMutex);
    return beats[static_cast<size_t>(curBeatIdx.load())];
}

void TempestProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages) {
    juce::ScopedNoDenormals noDenormals;
    buffer.clear();

    float bpm     = apvts.getRawParameterValue("bpm")->load();
    float swing   = apvts.getRawParameterValue("swing")->load();
    float dist    = apvts.getRawParameterValue("distort")->load();
    float comp    = apvts.getRawParameterValue("compress")->load();
    float vol     = apvts.getRawParameterValue("volume")->load();
    float fx1     = apvts.getRawParameterValue("fx1")->load();
    float fx2     = apvts.getRawParameterValue("fx2")->load();
    bool dubOn    = apvts.getRawParameterValue("dubOn")->load() > 0.5f;

    // Optional Ableton Live 11 host BPM & transport sync
    bool activePlay = playing.load();
    if (hostSync.load()) {
        if (auto* ph = getPlayHead()) {
            if (auto pos = ph->getPosition()) {
                if (auto hostBpm = pos->getBpm()) bpm = static_cast<float>(std::clamp(*hostBpm, 50.0, 200.0));
                if (pos->getIsPlaying()) activePlay = true;
            }
        }
    }

    // Snapshot active beat without blocking audio long
    tmp::BeatData beatSnap;
    {
        std::lock_guard<std::mutex> lk(beatMutex);
        beatSnap = beats[static_cast<size_t>(curBeatIdx.load())];
    }

    // Drain UI pad triggers
    {
        std::lock_guard<std::mutex> lk(trigMutex);
        for (const auto& tr : pendingTrigs) {
            if (tr.pad >= 0 && tr.pad < 16) {
                engine.triggerPad(tr.pad, beatSnap.sounds[static_cast<size_t>(tr.pad)], tr.vel, tr.semi);
                padFlashCounters[static_cast<size_t>(tr.pad)].store(4);
            }
        }
        pendingTrigs.clear();
    }

    auto* outL = buffer.getWritePointer(0);
    auto* outR = buffer.getNumChannels() > 1 ? buffer.getWritePointer(1) : outL;
    int numSamples = buffer.getNumSamples();
    auto midiIt = midiMessages.cbegin();

    for (int i = 0; i < numSamples; ++i) {
        // Incoming MIDI from Ableton Live 11 Drum Rack / Piano Roll (C1=36 .. D#2=51 -> Pads 1..16)
        while (midiIt != midiMessages.cend() && (*midiIt).samplePosition <= i) {
            const auto msg = (*midiIt).getMessage();
            if (msg.isNoteOn()) {
                int pad = (msg.getNoteNumber() - 36) & 15;
                engine.triggerPad(pad, beatSnap.sounds[static_cast<size_t>(pad)], msg.getFloatVelocity(), 0);
                padFlashCounters[static_cast<size_t>(pad)].store(4);
            }
            ++midiIt;
        }

        // Internal Roger Linn Swing 16-step sequencer
        if (activePlay) {
            if (samplesUntilNextStep <= 0.0) {
                seqStep = (seqStep + 1) & 15;
                if (!rollActive.load()) rollAnchor = seqStep;
                int ps = rollActive.load() ? ((rollAnchor + (seqStep & 1)) & 15) : seqStep;
                currentStep.store(ps, std::memory_order_relaxed);

                for (int p = 0; p < 16; ++p) {
                    if (mutes[static_cast<size_t>(p)].load(std::memory_order_relaxed)) continue;
                    const auto& snd = beatSnap.sounds[static_cast<size_t>(p)];
                    uint8_t vel = snd.steps[static_cast<size_t>(ps)];
                    if (vel > 0) {
                        engine.triggerPad(p, snd, static_cast<float>(vel) / 127.0f, snd.notes[static_cast<size_t>(ps)]);
                        padFlashCounters[static_cast<size_t>(p)].store(4);
                    }
                }
                double base16 = (60.0 / std::max(50.0, static_cast<double>(bpm))) / 4.0;
                double sw = (static_cast<double>(swing) - 50.0) / 100.0;
                double stepSec = ((seqStep & 1) == 0) ? base16 * (1.0 + sw * 1.45) : base16 * (1.0 - sw * 1.45);
                samplesUntilNextStep += stepSec * sr;
            }
            samplesUntilNextStep -= 1.0;
        } else {
            seqStep = -1;
            samplesUntilNextStep = 0.0;
            currentStep.store(-1, std::memory_order_relaxed);
        }

        float sL = 0.0f, sR = 0.0f;
        engine.processSample(bpm, comp, dist, vol, fx1, fx2, dubOn, sL, sR);
        outL[i] = sL;
        outR[i] = sR;
    }
}

void TempestProcessor::getStateInformation(juce::MemoryBlock& destData) {
    auto state = apvts.copyState();
    state.setProperty("beatIdx", curBeatIdx.load(), nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary(*xml, destData);
}

void TempestProcessor::setStateInformation(const void* data, int sizeInBytes) {
    if (auto xml = getXmlFromBinary(data, sizeInBytes)) {
        if (xml->hasTagName(apvts.state.getType())) {
            auto tree = juce::ValueTree::fromXml(*xml);
            curBeatIdx.store(static_cast<int>(tree.getProperty("beatIdx", 0)));
            apvts.replaceState(tree);
        }
    }
}

juce::AudioProcessorEditor* TempestProcessor::createEditor() {
    return new TempestEditor(*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() {
    return new TempestProcessor();
}
