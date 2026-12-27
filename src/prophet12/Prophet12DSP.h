#pragma once
#include <array>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>
#include "Prophet12Presets.h"

namespace p12 {

static constexpr double kPi = 3.14159265358979323846;
static constexpr double kTwoPi = 2.0 * kPi;

inline double clampd(double x, double lo, double hi) { return std::max(lo, std::min(hi, x)); }
inline float clampf(float x, float lo, float hi) { return std::max(lo, std::min(hi, x)); }
inline double midiToHz(double m) { return 440.0 * std::pow(2.0, (m - 69.0) / 12.0); }

inline double polyBlep(double t, double dt) {
    if (dt <= 0.0) return 0.0;
    if (t < dt) {
        t /= dt;
        return t + t - t * t - 1.0;
    } else if (t > 1.0 - dt) {
        t = (t - 1.0) / dt;
        return t * t + t + t + 1.0;
    }
    return 0.0;
}

inline double evalOscShape(int shape, double ph, double dt, double pw, uint32_t& rng) {
    double a = kTwoPi * ph;
    switch (shape) {
        case 0: // Saw
            return (2.0 * ph - 1.0) - polyBlep(ph, dt);
        case 1: { // Pulse with real PWM
            double w = clampd(pw, 0.08, 0.92);
            double v = (ph < w) ? 1.0 : -1.0;
            v += polyBlep(ph, dt);
            double ph2 = ph - w;
            if (ph2 < 0.0) ph2 += 1.0;
            v -= polyBlep(ph2, dt);
            return v;
        }
        case 2: // Tri
            return ph < 0.5 ? (4.0 * ph - 1.0) : (3.0 - 4.0 * ph);
        case 3: // Sine
            return std::sin(a);
        case 4: // Tine
            return 0.72 * std::sin(a) + 0.19 * std::sin(2 * a) + 0.08 * std::sin(3 * a) + 0.13 * std::sin(4 * a) + 0.09 * std::sin(6 * a);
        case 5: // Mellow
            return 0.76 * std::sin(a) + 0.28 * std::sin(2 * a) + 0.14 * std::sin(3 * a) + 0.06 * std::sin(4 * a);
        case 6: // Church
            return 0.54 * std::sin(a) + 0.44 * std::sin(2 * a) + 0.30 * std::sin(4 * a) + 0.18 * std::sin(8 * a);
        case 7: // Muted
            return 0.68 * std::sin(a) + 0.34 * std::sin(2 * a) + 0.18 * std::sin(3 * a);
        case 8: // Nasal
            return 0.30 * std::sin(a) + 0.52 * std::sin(2 * a) + 0.56 * std::sin(3 * a) + 0.38 * std::sin(4 * a) + 0.24 * std::sin(5 * a);
        case 9: // Boing
            return 0.64 * std::sin(a) + 0.30 * std::sin(2 * a) + 0.24 * std::sin(5 * a) + 0.12 * std::sin(7 * a);
        case 10: // Bell
            return 0.60 * std::sin(a) + 0.34 * std::sin(3 * a) + 0.24 * std::sin(6 * a) + 0.16 * std::sin(7 * a) + 0.10 * std::sin(9 * a);
        case 11: // Formant
            return 0.42 * std::sin(a) + 0.18 * std::sin(2 * a) + 0.48 * std::sin(4 * a) + 0.36 * std::sin(5 * a) + 0.18 * std::sin(7 * a);
        case 12: // Choir
            return 0.54 * std::sin(a) + 0.34 * std::sin(2 * a) + 0.44 * std::sin(3 * a) + 0.22 * std::sin(4 * a) + 0.24 * std::sin(5 * a) + 0.14 * std::sin(7 * a);
        case 13: // Brassy
            return 0.66 * ((2.0 * ph - 1.0) - polyBlep(ph, dt)) + 0.34 * std::sin(2 * a);
        case 14: // Glass
            return 0.58 * std::sin(a) + 0.14 * std::sin(3 * a) + 0.34 * std::sin(5 * a) + 0.24 * std::sin(7 * a) + 0.16 * std::sin(9 * a);
        case 15: { // White Noise
            rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
            return (static_cast<double>(rng) / 2147483648.0) - 1.0;
        }
        default:
            return std::sin(a);
    }
}

struct ADSR {
    enum Stage { Idle, Attack, Decay, Sustain, Release };
    Stage stage = Idle;
    double value = 0.0;

    void noteOn() { stage = Attack; }
    void noteOff() { if (stage != Idle) stage = Release; }
    void reset() { stage = Idle; value = 0.0; }

    double process(double sr, double aNorm, double dNorm, double sLvl, double rNorm) {
        double aSec = 0.001 + std::pow(clampd(aNorm, 0.0, 1.0), 2.2) * 3.2;
        double dSec = 0.008 + std::pow(clampd(dNorm, 0.0, 1.0), 2.0) * 3.8;
        double rSec = 0.012 + std::pow(clampd(rNorm, 0.0, 1.0), 2.0) * 4.5;
        double s = clampd(sLvl, 0.0, 1.0);

        switch (stage) {
            case Idle:
                value = 0.0;
                break;
            case Attack:
                value += 1.0 / (aSec * sr);
                if (value >= 1.0) { value = 1.0; stage = Decay; }
                break;
            case Decay: {
                double coeff = std::exp(-4.5 / (dSec * sr));
                value = s + (value - s) * coeff;
                if (std::abs(value - s) < 1e-4) { value = s; stage = Sustain; }
                break;
            }
            case Sustain:
                value = s;
                break;
            case Release: {
                double coeff = std::exp(-4.8 / (rSec * sr));
                value *= coeff;
                if (value < 1e-4) { value = 0.0; stage = Idle; }
                break;
            }
        }
        return value;
    }
};

struct CurtisLadder {
    double s1 = 0, s2 = 0, s3 = 0, s4 = 0;
    double hp1 = 0, hp2 = 0;

    void reset() { s1 = s2 = s3 = s4 = hp1 = hp2 = 0.0; }

    double process(double in, double sr, double lpfHz, double res, bool pole4, double hpfHz, double hpRes) {
        double fc = clampd(lpfHz, 26.0, std::min(18000.0, sr * 0.44));
        double f = clampd(2.0 * std::sin(kPi * fc / sr), 0.001, 0.90);
        double k = clampd(res, 0.0, 0.92) * (pole4 ? 3.50 : 2.25);

        double out = 0.0;
        for (int os = 0; os < 2; ++os) {
            double fb = pole4 ? s4 : s2;
            double x = std::tanh(in - k * fb);
            s1 += f * 0.5 * (x - s1);
            s2 += f * 0.5 * (std::tanh(s1) - s2);
            s3 += f * 0.5 * (std::tanh(s2) - s3);
            s4 += f * 0.5 * (std::tanh(s3) - s4);
            out = pole4 ? s4 : s2;
        }

        if (hpfHz > 24.0) {
            double hfc = clampd(hpfHz, 24.0, std::min(9500.0, sr * 0.42));
            double g = std::tan(kPi * hfc / sr);
            double r = 1.0 / (0.72 + clampd(hpRes, 0.0, 0.85) * 4.5);
            double a1 = 1.0 / (1.0 + g * (g + r));
            double a2 = g * a1;
            double a3 = g * a2;
            double v3 = out - hp2;
            double v1 = a1 * hp1 + a2 * v3;
            double v2 = hp2 + a2 * hp1 + a3 * v3;
            hp1 = 2.0 * v1 - hp1;
            hp2 = 2.0 * v2 - hp2;
            out = out - r * v1 - v2;
        }
        return out;
    }
};

struct LiveParams {
    // Live UI/DAW parameter overrides on top of active PresetData
    int osc1Shape = 0;
    int osc2Shape = 1;
    float subOct = 0.25f;
    float fmAmt = 0.0f;
    float girth = 0.45f;
    float air = 0.45f;
    float drive = 0.18f;
    float decimation = 0.0f;
    bool pole4 = true;
    float lpfFreq = 0.45f;
    float lpfRes = 0.25f;
    float lpfEnvAmt = 0.5f;
    float hpfFreq = 0.05f;
    float fA = 0.01f, fD = 0.28f, fS = 0.18f, fR = 0.35f;
    float vA = 0.01f, vD = 0.30f, vS = 0.55f, vR = 0.42f;
    float panSpread = 0.5f;
    float fbAmt = 0.12f;
    float fbTune = 0.55f;
    float delTime = 0.369f;
    float delMix = 0.35f;
    float delFb = 0.45f;
    float distortion = 0.10f;
    float masterVol = 0.82f;
    float pitchBend = 0.0f; // -1..1 (+/- 2 semitones)
    float modWheel = 0.0f;  // 0..1
};

struct Voice {
    bool active = false;
    bool sustained = false;
    int midiNote = 60;
    double velocity = 0.8;
    uint64_t age = 0;
    double currentMidi = 60.0;
    double ph[4] = {0, 0, 0, 0};
    double phSub = 0.0;
    double slopCents[4] = {0, 0, 0, 0};
    double auxPitchEnv = 0.0;
    double panPos = 0.0;
    uint32_t rng = 1234567u;
    ADSR vcaEnv, fltEnv;
    CurtisLadder filter;

    void trigger(int note, double vel, double prevMidi, bool useGlide, double pan, uint64_t stamp, uint32_t seed) {
        active = true;
        sustained = false;
        midiNote = note;
        velocity = vel;
        age = stamp;
        currentMidi = useGlide ? prevMidi : static_cast<double>(note);
        panPos = pan;
        rng = seed ? seed : 9876543u;
        for (int k = 0; k < 4; ++k) {
            rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
            double r = (static_cast<double>(rng) / 2147483648.0) - 1.0;
            slopCents[k] = r * 11.0;
            ph[k] = std::abs(r) * 0.25;
        }
        phSub = 0.0;
        auxPitchEnv = 1.0;
        vcaEnv.noteOn();
        fltEnv.noteOn();
    }

    void release() {
        sustained = false;
        vcaEnv.noteOff();
        fltEnv.noteOff();
    }
};

class Prophet12Engine {
public:
    static constexpr int kMaxVoices = 12;

    void prepare(double sampleRate) {
        sr = std::max(22050.0, sampleRate);
        size_t maxDel = static_cast<size_t>(sr * 1.6) + 16;
        delBufL.assign(maxDel, 0.0);
        delBufR.assign(maxDel, 0.0);
        combBuf.assign(static_cast<size_t>(sr * 0.06) + 16, 0.0);
        delWp = combWp = 0;
        delLpL = delLpR = girthLpL = girthLpR = airLpL = airLpR = 0.0;
        decimCounter = 0.0;
        holdL = holdR = 0.0;
        for (auto& v : voices) { v.active = false; v.vcaEnv.reset(); v.fltEnv.reset(); v.filter.reset(); }
    }

    void loadPreset(const PresetData& p) {
        curPreset = p;
    }

    void noteOn(int note, float velocity) {
        int slot = findVoiceSlot(note);
        double pan = ((slot % 2 == 0) ? -1.0 : 1.0) * (0.25 + 0.75 * (static_cast<double>(slot % 6) / 5.0));
        voices[slot].trigger(note, clampd(velocity, 0.05, 1.0), lastMidiNote, curPreset.glide, pan, ++voiceClock, seedCounter += 7919u);
        lastMidiNote = static_cast<double>(note);
    }

    void noteOff(int note) {
        for (auto& v : voices) {
            if (v.active && v.midiNote == note) {
                if (sustainPedal) v.sustained = true;
                else v.release();
            }
        }
    }

    void setSustain(bool down) {
        sustainPedal = down;
        if (!down) {
            for (auto& v : voices) if (v.active && v.sustained) v.release();
        }
    }

    void allNotesOff() {
        sustainPedal = false;
        for (auto& v : voices) { v.active = false; v.vcaEnv.reset(); v.fltEnv.reset(); }
    }

    int getActiveVoiceMask() const {
        int mask = 0;
        for (int i = 0; i < kMaxVoices; ++i)
            if (voices[i].active) mask |= (1 << i);
        return mask;
    }

    void processSample(const LiveParams& lp, float& outL, float& outR) {
        double lfoHz = 0.06 + std::pow(clampd(curPreset.lfoRate, 0.0, 1.0), 2.0) * 12.0;
        lfoPhase += lfoHz / sr;
        if (lfoPhase >= 1.0) lfoPhase -= 1.0;
        double lfoVal = std::sin(kTwoPi * lfoPhase);
        double lfoCutMod = (curPreset.lfoDest == 0) ? (lfoVal * curPreset.lfoAmt * 0.25) : 0.0;
        double lfoVibSt  = (curPreset.lfoDest == 2) ? (lfoVal * curPreset.lfoAmt * 0.45) : (lfoVal * lp.modWheel * 0.28);

        double sumL = 0.0, sumR = 0.0;
        double glideRate = curPreset.glide ? (1.0 - std::exp(-1.0 / (0.045 * sr))) : 1.0;
        double auxDecayCoeff = std::exp(-4.5 / (std::max(0.012, static_cast<double>(curPreset.auxD)) * sr));

        for (int i = 0; i < kMaxVoices; ++i) {
            auto& v = voices[i];
            if (!v.active) continue;

            double vEnv = v.vcaEnv.process(sr, lp.vA, lp.vD, lp.vS, lp.vR);
            if (v.vcaEnv.stage == ADSR::Idle) { v.active = false; continue; }
            double fEnv = v.fltEnv.process(sr, lp.fA, lp.fD, lp.fS, lp.fR);

            v.currentMidi += (static_cast<double>(v.midiNote) - v.currentMidi) * glideRate;
            v.auxPitchEnv *= auxDecayCoeff;

            // Pitch sweep for synthesized kicks/toms (Aux Dest 2)
            double pitchDropSt = (curPreset.auxDest == 2) ? (curPreset.auxAmt * 36.0 * v.auxPitchEnv) : 0.0;
            double baseMidi = v.currentMidi + lp.pitchBend * 2.0 + lfoVibSt + pitchDropSt;

            // Evaluate 4 Oscillators + Sub
            double oscOut[4] = {0, 0, 0, 0};
            // Osc 2 first for Osc2 -> Osc1 FM
            for (int oi : {1, 0, 2, 3}) {
                const auto& op = curPreset.oscs[oi];
                int sh = (oi == 0) ? lp.osc1Shape : (oi == 1) ? lp.osc2Shape : op.shape;
                if (op.level <= 0.001f) continue;
                double semi = baseMidi + op.pitch + (op.fine + v.slopCents[oi] * op.slop) / 100.0;
                double hz = midiToHz(semi);
                if (oi == 0) {
                    double fmTotal = clampd(lp.fmAmt + op.fm, 0.0, 1.5);
                    if (fmTotal > 0.001) hz += fmTotal * hz * 2.2 * oscOut[1] * (0.35 + 0.65 * fEnv);
                }
                double dt = clampd(hz / sr, 0.00001, 0.46);
                double pw = clampd(op.shapeMod + 0.12 * lfoVal * curPreset.lfoAmt, 0.10, 0.90);
                double s = evalOscShape(sh, v.ph[oi], dt, pw, v.rng);
                if (op.am > 0.01f && oi > 0) s = s * (1.0 - op.am * 0.6 + op.am * 0.6 * oscOut[0]);
                oscOut[oi] = s;
                v.ph[oi] += dt;
                if (v.ph[oi] >= 1.0) v.ph[oi] -= std::floor(v.ph[oi]);
                else if (v.ph[oi] < 0.0) v.ph[oi] += 1.0;
            }

            double subHz = midiToHz(baseMidi - 12.0);
            double subVal = (lp.subOct > 0.001f) ? std::sin(kTwoPi * v.phSub) : 0.0;
            v.phSub += clampd(subHz / sr, 0.00001, 0.45);
            if (v.phSub >= 1.0) v.phSub -= 1.0;

            double sig = (oscOut[0] * curPreset.oscs[0].level
                        + oscOut[1] * curPreset.oscs[1].level
                        + oscOut[2] * curPreset.oscs[2].level
                        + oscOut[3] * curPreset.oscs[3].level
                        + subVal * lp.subOct) * 0.24;

            if (lp.drive > 0.01f) {
                double g = 1.0 + lp.drive * 4.2;
                sig = std::tanh(sig * g) / std::tanh(g);
            }

            double keyShift = (v.midiNote - 60) * curPreset.lpfKey * 0.012;
            double cutNorm = clampd(lp.lpfFreq + keyShift + lfoCutMod + lp.modWheel * 0.18, 0.01, 0.99);
            double baseCut = 34.0 * std::pow(480.0, cutNorm);
            double envOct = lp.lpfEnvAmt * 5.2 * fEnv * (0.45 + 0.55 * v.velocity);
            double lpfHz = clampd(baseCut * std::pow(2.0, envOct), 28.0, 17800.0);
            double hpfHz = (lp.hpfFreq > 0.02f) ? (24.0 * std::pow(360.0, clampd(lp.hpfFreq, 0.0, 0.98))) : 0.0;

            double fltOut = v.filter.process(sig, sr, lpfHz, lp.lpfRes, lp.pole4, hpfHz, curPreset.hpfRes);
            double voiceOut = fltOut * vEnv * v.velocity;

            double p = clampd(v.panPos * lp.panSpread, -0.95, 0.95);
            double gL = std::cos((p + 1.0) * 0.25 * kPi);
            double gR = std::sin((p + 1.0) * 0.25 * kPi);
            sumL += voiceOut * gL;
            sumR += voiceOut * gR;
        }

        // Character: Decimation / Hack
        if (lp.decimation > 0.02f) {
            double step = 1.0 + lp.decimation * 14.0;
            decimCounter += 1.0;
            if (decimCounter >= step) {
                decimCounter -= step;
                holdL = sumL; holdR = sumR;
            }
            sumL = holdL; sumR = holdR;
        }

        // Character: Girth (warm low shelf ~120 Hz) + Air (high shelf ~6 kHz)
        double gCoeff = 1.0 - std::exp(-kTwoPi * 130.0 / sr);
        girthLpL += gCoeff * (sumL - girthLpL);
        girthLpR += gCoeff * (sumR - girthLpR);
        sumL += girthLpL * (lp.girth * 0.65);
        sumR += girthLpR * (lp.girth * 0.65);

        double aCoeff = 1.0 - std::exp(-kTwoPi * 5500.0 / sr);
        airLpL += aCoeff * (sumL - airLpL);
        airLpR += aCoeff * (sumR - airLpR);
        sumL += (sumL - airLpL) * (lp.air * 0.55);
        sumR += (sumR - airLpR) * (lp.air * 0.55);

        // Tuned Feedback Comb Resonator
        if (lp.fbAmt > 0.01f && !combBuf.empty()) {
            double cHz = 55.0 * std::pow(18.0, clampd(lp.fbTune, 0.0, 1.0));
            size_t cLen = std::min(combBuf.size() - 2, std::max<size_t>(16, static_cast<size_t>(sr / cHz)));
            size_t rp = (combWp + combBuf.size() - cLen) % combBuf.size();
            double cOut = combBuf[rp];
            double mono = 0.5 * (sumL + sumR);
            combBuf[combWp] = std::tanh(mono + cOut * clampd(lp.fbAmt * 0.82, 0.0, 0.85));
            combWp = (combWp + 1) % combBuf.size();
            sumL += cOut * lp.fbAmt * 0.35;
            sumR += cOut * lp.fbAmt * 0.35;
        }

        // Tempo-Synced Stereo 4-Tap Style Cross-Delay
        if (lp.delMix > 0.005f && !delBufL.empty()) {
            size_t dL = std::min(delBufL.size() - 2, std::max<size_t>(64, static_cast<size_t>(clampd(lp.delTime, 0.04, 1.4) * sr)));
            size_t dR = std::min(delBufR.size() - 2, std::max<size_t>(64, static_cast<size_t>(clampd(lp.delTime * 1.333, 0.04, 1.45) * sr)));
            size_t rL = (delWp + delBufL.size() - dL) % delBufL.size();
            size_t rR = (delWp + delBufR.size() - dR) % delBufR.size();
            double yL = delBufL[rL];
            double yR = delBufR[rR];
            delLpL += 0.28 * (yL - delLpL);
            delLpR += 0.28 * (yR - delLpR);
            double fb = clampd(lp.delFb, 0.0, 0.86);
            delBufL[delWp] = sumL + delLpR * fb;
            delBufR[delWp] = sumR + delLpL * fb;
            delWp = (delWp + 1) % delBufL.size();
            sumL += delLpL * lp.delMix * 0.72;
            sumR += delLpR * lp.delMix * 0.72;
        }

        // Master Distortion + Warm Limiter
        double mDrive = 1.0 + lp.distortion * 3.5;
        sumL = std::tanh(sumL * mDrive) * lp.masterVol;
        sumR = std::tanh(sumR * mDrive) * lp.masterVol;
        outL = static_cast<float>(clampd(sumL, -0.98, 0.98));
        outR = static_cast<float>(clampd(sumR, -0.98, 0.98));
    }

private:
    int findVoiceSlot(int note) {
        for (int i = 0; i < kMaxVoices; ++i)
            if (voices[i].active && voices[i].midiNote == note) return i;
        for (int i = 0; i < kMaxVoices; ++i)
            if (!voices[i].active) return i;
        int oldest = 0;
        for (int i = 1; i < kMaxVoices; ++i)
            if (voices[i].age < voices[oldest].age) oldest = i;
        return oldest;
    }

    double sr = 44100.0;
    PresetData curPreset;
    std::array<Voice, kMaxVoices> voices;
    uint64_t voiceClock = 0;
    uint32_t seedCounter = 1001u;
    double lastMidiNote = 60.0;
    bool sustainPedal = false;
    double lfoPhase = 0.0;

    std::vector<double> delBufL, delBufR, combBuf;
    size_t delWp = 0, combWp = 0;
    double delLpL = 0, delLpR = 0;
    double girthLpL = 0, girthLpR = 0, airLpL = 0, airLpR = 0;
    double decimCounter = 0.0, holdL = 0.0, holdR = 0.0;
};

} // namespace p12
