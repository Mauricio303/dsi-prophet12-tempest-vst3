#include "Prophet12Plugin.h"
#include "Prophet12Editor.h"

static const juce::StringArray kOscShapeNames {
    "Saw", "Pulse", "Tri", "Sine", "Tine", "Mellow", "Church", "Muted",
    "Nasal", "Boing", "Bell", "Formant", "Choir", "Brassy", "Glass", "Noise"
};

juce::AudioProcessorValueTreeState::ParameterLayout Prophet12Processor::createParameterLayout() {
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;
    auto addF = [&](const char* id, const char* name, float mn, float mx, float def) {
        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID(id, 1), name, juce::NormalisableRange<float>(mn, mx, 0.001f), def));
    };
    params.push_back(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID("osc1Shape", 1), "Osc 1 Shape", kOscShapeNames, 0));
    params.push_back(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID("osc2Shape", 1), "Osc 2 Shape", kOscShapeNames, 1));
    addF("subOct", "Sub Octave", 0.0f, 1.0f, 0.25f);
    addF("fmAmt", "FM Amount", 0.0f, 1.0f, 0.0f);

    addF("girth", "Girth", 0.0f, 1.0f, 0.45f);
    addF("air", "Air", 0.0f, 1.0f, 0.45f);
    addF("drive", "Drive", 0.0f, 1.0f, 0.18f);
    addF("decimation", "Decimation", 0.0f, 1.0f, 0.0f);

    params.push_back(std::make_unique<juce::AudioParameterBool>(juce::ParameterID("pole4", 1), "4-Pole LPF", true));
    addF("lpfFreq", "LPF Cutoff", 0.0f, 1.0f, 0.45f);
    addF("lpfRes", "LPF Resonance", 0.0f, 1.0f, 0.25f);
    addF("lpfEnvAmt", "LPF Env Amt", -1.0f, 1.0f, 0.50f);
    addF("hpfFreq", "HPF Cutoff", 0.0f, 1.0f, 0.05f);

    addF("fA", "Filter Attack", 0.0f, 1.0f, 0.01f);
    addF("fD", "Filter Decay", 0.0f, 1.0f, 0.28f);
    addF("fS", "Filter Sustain", 0.0f, 1.0f, 0.18f);
    addF("fR", "Filter Release", 0.0f, 1.0f, 0.35f);

    addF("vA", "Amp Attack", 0.0f, 1.0f, 0.01f);
    addF("vD", "Amp Decay", 0.0f, 1.0f, 0.30f);
    addF("vS", "Amp Sustain", 0.0f, 1.0f, 0.55f);
    addF("vR", "Amp Release", 0.0f, 1.0f, 0.42f);

    addF("panSpread", "Pan Spread", 0.0f, 1.0f, 0.50f);
    addF("fbAmt", "Tuned Feedback", 0.0f, 1.0f, 0.12f);
    addF("fbTune", "Feedback Tune", 0.0f, 1.0f, 0.55f);

    addF("delTime", "Delay Time", 0.05f, 1.2f, 0.369f);
    addF("delMix", "Delay Mix", 0.0f, 1.0f, 0.35f);
    addF("delFb", "Delay Feedback", 0.0f, 0.9f, 0.45f);

    addF("distortion", "Master Distortion", 0.0f, 1.0f, 0.10f);
    addF("masterVol", "Master Volume", 0.0f, 1.0f, 0.82f);

    return { params.begin(), params.end() };
}

Prophet12Processor::Prophet12Processor()
    : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "PROPHET12_STATE", createParameterLayout())
{
    for (auto& s : scopeBuffer) s.store(0.0f);
    applyPreset(0);
}

void Prophet12Processor::prepareToPlay(double sampleRate, int) {
    engine.prepare(sampleRate);
    const auto& presets = p12::getFactoryPresets();
    int idx = std::clamp(currentPresetIndex.load(), 0, static_cast<int>(presets.size()) - 1);
    engine.loadPreset(presets[static_cast<size_t>(idx)]);
}

bool Prophet12Processor::isBusesLayoutSupported(const BusesLayout& layouts) const {
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void Prophet12Processor::setCurrentProgram(int index) {
    applyPreset(index);
}

const juce::String Prophet12Processor::getProgramName(int index) {
    const auto& presets = p12::getFactoryPresets();
    if (index >= 0 && index < static_cast<int>(presets.size())) {
        const auto& p = presets[static_cast<size_t>(index)];
        return "B" + juce::String(p.bank) + " P" + juce::String(index + 1) + " - " + juce::String(p.name);
    }
    return "Init";
}

void Prophet12Processor::applyPreset(int index) {
    const auto& presets = p12::getFactoryPresets();
    if (presets.empty()) return;
    int idx = std::clamp(index, 0, static_cast<int>(presets.size()) - 1);
    const auto& p = presets[static_cast<size_t>(idx)];
    currentPresetIndex.store(idx);
    pendingPreset.store(idx);
    presetDirty.store(true);

    auto setParam = [&](const char* id, float val) {
        if (auto* param = apvts.getParameter(id)) {
            param->setValueNotifyingHost(param->convertTo0to1(val));
        }
    };
    setParam("osc1Shape", static_cast<float>(p.oscs[0].shape));
    setParam("osc2Shape", static_cast<float>(p.oscs[1].shape));
    setParam("subOct", p.subOct);
    setParam("fmAmt", p.oscs[0].fm);
    setParam("girth", p.girth);
    setParam("air", p.air);
    setParam("drive", p.drive);
    setParam("decimation", p.decimation);
    setParam("pole4", p.pole4 ? 1.0f : 0.0f);
    setParam("lpfFreq", p.lpfFreq);
    setParam("lpfRes", p.lpfRes);
    setParam("lpfEnvAmt", p.lpfEnvAmt);
    setParam("hpfFreq", p.hpfFreq);
    setParam("fA", p.fA);
    setParam("fD", p.fD);
    setParam("fS", p.fS);
    setParam("fR", p.fR);
    setParam("vA", p.vA);
    setParam("vD", p.vD);
    setParam("vS", p.vS);
    setParam("vR", p.vR);
    setParam("panSpread", p.panSpread);
    setParam("fbAmt", p.fbAmt);
    setParam("fbTune", p.fbTune);
    setParam("delTime", std::clamp(p.delTime1, 0.05f, 1.2f));
    setParam("delMix", p.delAmt1);
    setParam("delFb", std::clamp(p.delFb1, 0.0f, 0.88f));
    setParam("distortion", p.distortion);
}

void Prophet12Processor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages) {
    juce::ScopedNoDenormals noDenormals;
    buffer.clear();

    if (presetDirty.exchange(false)) {
        const auto& presets = p12::getFactoryPresets();
        int idx = std::clamp(pendingPreset.load(), 0, static_cast<int>(presets.size()) - 1);
        engine.loadPreset(presets[static_cast<size_t>(idx)]);
    }
    if (panicRequested.exchange(false)) {
        engine.allNotesOff();
    }

    keyboardState.processNextMidiBuffer(midiMessages, 0, buffer.getNumSamples(), true);

    p12::LiveParams lp;
    lp.osc1Shape  = static_cast<int>(apvts.getRawParameterValue("osc1Shape")->load());
    lp.osc2Shape  = static_cast<int>(apvts.getRawParameterValue("osc2Shape")->load());
    lp.subOct     = apvts.getRawParameterValue("subOct")->load();
    lp.fmAmt      = apvts.getRawParameterValue("fmAmt")->load();
    lp.girth      = apvts.getRawParameterValue("girth")->load();
    lp.air        = apvts.getRawParameterValue("air")->load();
    lp.drive      = apvts.getRawParameterValue("drive")->load();
    lp.decimation = apvts.getRawParameterValue("decimation")->load();
    lp.pole4      = apvts.getRawParameterValue("pole4")->load() > 0.5f;
    lp.lpfFreq    = apvts.getRawParameterValue("lpfFreq")->load();
    lp.lpfRes     = apvts.getRawParameterValue("lpfRes")->load();
    lp.lpfEnvAmt  = apvts.getRawParameterValue("lpfEnvAmt")->load();
    lp.hpfFreq    = apvts.getRawParameterValue("hpfFreq")->load();
    lp.fA         = apvts.getRawParameterValue("fA")->load();
    lp.fD         = apvts.getRawParameterValue("fD")->load();
    lp.fS         = apvts.getRawParameterValue("fS")->load();
    lp.fR         = apvts.getRawParameterValue("fR")->load();
    lp.vA         = apvts.getRawParameterValue("vA")->load();
    lp.vD         = apvts.getRawParameterValue("vD")->load();
    lp.vS         = apvts.getRawParameterValue("vS")->load();
    lp.vR         = apvts.getRawParameterValue("vR")->load();
    lp.panSpread  = apvts.getRawParameterValue("panSpread")->load();
    lp.fbAmt      = apvts.getRawParameterValue("fbAmt")->load();
    lp.fbTune     = apvts.getRawParameterValue("fbTune")->load();
    lp.delTime    = apvts.getRawParameterValue("delTime")->load();
    lp.delMix     = apvts.getRawParameterValue("delMix")->load();
    lp.delFb      = apvts.getRawParameterValue("delFb")->load();
    lp.distortion = apvts.getRawParameterValue("distortion")->load();
    lp.masterVol  = apvts.getRawParameterValue("masterVol")->load();
    lp.pitchBend  = pitchBendVal.load();
    lp.modWheel   = modWheelVal.load();

    auto* outL = buffer.getWritePointer(0);
    auto* outR = buffer.getNumChannels() > 1 ? buffer.getWritePointer(1) : outL;
    int numSamples = buffer.getNumSamples();

    auto midiIt = midiMessages.cbegin();
    for (int i = 0; i < numSamples; ++i) {
        while (midiIt != midiMessages.cend() && (*midiIt).samplePosition <= i) {
            const auto msg = (*midiIt).getMessage();
            if (msg.isNoteOn()) engine.noteOn(msg.getNoteNumber(), msg.getFloatVelocity());
            else if (msg.isNoteOff()) engine.noteOff(msg.getNoteNumber());
            else if (msg.isPitchWheel()) {
                float pb = (static_cast<float>(msg.getPitchWheelValue()) - 8192.0f) / 8192.0f;
                pitchBendVal.store(pb);
                lp.pitchBend = pb;
            } else if (msg.isController()) {
                if (msg.getControllerNumber() == 1) {
                    float mw = static_cast<float>(msg.getControllerValue()) / 127.0f;
                    modWheelVal.store(mw);
                    lp.modWheel = mw;
                } else if (msg.getControllerNumber() == 64) {
                    engine.setSustain(msg.getControllerValue() >= 64);
                }
            } else if (msg.isAllNotesOff() || msg.isAllSoundOff()) {
                engine.allNotesOff();
            }
            ++midiIt;
        }

        float sL = 0.0f, sR = 0.0f;
        engine.processSample(lp, sL, sR);
        outL[i] = sL;
        outR[i] = sR;

        if ((i & 3) == 0) {
            scopeBuffer[static_cast<size_t>(scopeWriteIdx)].store(0.5f * (sL + sR), std::memory_order_relaxed);
            scopeWriteIdx = (scopeWriteIdx + 1) % kScopeSize;
        }
    }
    activeVoiceMask.store(engine.getActiveVoiceMask(), std::memory_order_relaxed);
}

void Prophet12Processor::getStateInformation(juce::MemoryBlock& destData) {
    auto state = apvts.copyState();
    state.setProperty("presetIndex", currentPresetIndex.load(), nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary(*xml, destData);
}

void Prophet12Processor::setStateInformation(const void* data, int sizeInBytes) {
    if (auto xml = getXmlFromBinary(data, sizeInBytes)) {
        if (xml->hasTagName(apvts.state.getType())) {
            auto tree = juce::ValueTree::fromXml(*xml);
            int pIdx = static_cast<int>(tree.getProperty("presetIndex", 0));
            currentPresetIndex.store(pIdx);
            pendingPreset.store(pIdx);
            presetDirty.store(true);
            apvts.replaceState(tree);
        }
    }
}

juce::AudioProcessorEditor* Prophet12Processor::createEditor() {
    return new Prophet12Editor(*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() {
    return new Prophet12Processor();
}
