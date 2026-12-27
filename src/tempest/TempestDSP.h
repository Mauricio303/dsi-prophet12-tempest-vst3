#pragma once
#include <array>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace tmp {

static constexpr double kPi = 3.14159265358979323846;
static constexpr double kTwoPi = 2.0 * kPi;

inline double clampd(double x, double lo, double hi) { return std::max(lo, std::min(hi, x)); }
inline double midiToHz(double m) { return 440.0 * std::pow(2.0, (m - 69.0) / 12.0); }

struct SoundPatch {
    const char* name = "Sound";
    const char* shortName = "SND";
    int pitch = 48;
    int osc1Wave = 0; // 0=Saw, 1=Tri, 2=SawTri, 3=Pulse
    int osc2Wave = 1;
    int osc2Semi = 0;
    float osc12Mix = 0.35f;
    float subLvl = 0.40f;
    int dig1Sample = 15; // 0..14 ROM, 15=Off
    int dig2Sample = 15;
    float digMix = 0.35f;
    bool pole4 = true;
    float cutoff = 0.55f;
    float res = 0.20f;
    float filtEnvAmt = 0.45f;
    float audioMod = 0.0f;
    float hpf = 0.04f;
    float pitchEnvAmt = 0.0f;
    float pitchDecay = 0.045f;
    float aAttack = 0.002f;
    float aDecay = 0.22f;
    float aSustain = 0.0f;
    float aRelease = 0.14f;
    float level = 0.85f;
    float pan = 0.0f;
    float feedback = 0.10f;
    float dubSend = 0.0f;
    std::array<uint8_t, 16> steps{};
    std::array<int8_t, 16> notes{};
};

struct BeatData {
    const char* name = "Beat";
    const char* shortName = "BT";
    float bpm = 122.0f;
    float swing = 54.0f;
    float comp = 0.42f;
    float dist = 0.14f;
    bool dubOn = true;
    std::array<SoundPatch, 16> sounds;
};

inline std::array<uint8_t, 16> parsePat(const char* str) {
    std::array<uint8_t, 16> out{};
    int idx = 0;
    for (const char* p = str; *p && idx < 16; ++p) {
        if (*p == ' ') continue;
        out[static_cast<size_t>(idx++)] = (*p == 'X') ? 120 : (*p == 'x') ? 88 : (*p == 'o') ? 58 : 0;
    }
    return out;
}

inline std::array<SoundPatch, 16> makeKit(
    int root, int kickPitch,
    const char* kickP, const char* subP, const char* snareP, const char* clapP,
    const char* chhP, const char* ohhP, const char* shkrP, const char* rimP,
    const char* bongoP, const char* tomP, const char* bassP, const char* bleepP,
    const char* dubP, const char* plckP, const char* padP, const char* leadP,
    const std::array<int8_t, 16>& bassN = {0,0,0,12, 0,0,3,7, 0,0,12,10, 0,7,3,0}
) {
    std::array<SoundPatch, 16> k;
    // 0: Kick
    k[0] = {"Tempest Kick","Kick",kickPitch,1,1,0,0.3f,0.84f,0,15,0.18f,true,0.24f,0.18f,0.46f,0.0f,0.02f,0.86f,0.044f,0.001f,0.26f,0.0f,0.12f,0.96f,0.0f,0.24f,0.0f,parsePat(kickP),{}};
    // 1: Sub 808
    k[1] = {"Analog Sub","Sub",kickPitch-2,1,1,0,0.3f,0.92f,1,15,0.10f,true,0.18f,0.14f,0.22f,0.0f,0.02f,0.42f,0.060f,0.002f,0.46f,0.0f,0.20f,0.78f,0.0f,0.18f,0.0f,parsePat(subP),{}};
    // 2: Snare
    k[2] = {"Analog Snare","Snare",55,1,0,0,0.45f,0.10f,2,13,0.68f,false,0.66f,0.22f,0.35f,0.0f,0.24f,0.34f,0.032f,0.001f,0.16f,0.0f,0.12f,0.82f,-0.06f,0.20f,0.18f,parsePat(snareP),{}};
    // 3: Clap
    k[3] = {"Dub Clap","Clap",62,3,0,0,0.4f,0.0f,3,13,0.86f,false,0.70f,0.26f,0.32f,0.0f,0.36f,0.0f,0.04f,0.001f,0.16f,0.0f,0.14f,0.80f,0.08f,0.16f,0.42f,parsePat(clapP),{}};
    // 4: Closed Hat
    k[4] = {"Closed Hat","ClHat",74,3,3,7,0.5f,0.0f,4,13,0.86f,false,0.94f,0.16f,0.14f,0.25f,0.82f,0.0f,0.03f,0.001f,0.048f,0.0f,0.035f,0.64f,-0.22f,0.08f,0.0f,parsePat(chhP),{}};
    // 5: Open Hat
    k[5] = {"Open Hat","OpHat",72,3,3,11,0.5f,0.0f,5,9,0.86f,false,0.94f,0.18f,0.20f,0.32f,0.78f,0.0f,0.03f,0.002f,0.24f,0.0f,0.18f,0.66f,0.24f,0.08f,0.14f,parsePat(ohhP),{}};
    // 6: Shaker
    k[6] = {"16th Shaker","Shakr",78,3,3,0,0.4f,0.0f,6,14,0.94f,false,0.88f,0.20f,0.15f,0.0f,0.74f,0.0f,0.03f,0.008f,0.062f,0.0f,0.045f,0.52f,0.32f,0.04f,0.0f,parsePat(shkrP),{}};
    // 7: Rim
    k[7] = {"Wood Rim","Rim",64,1,3,19,0.4f,0.0f,7,15,0.56f,true,0.56f,0.42f,0.48f,0.0f,0.32f,0.22f,0.018f,0.001f,0.075f,0.0f,0.06f,0.66f,-0.36f,0.12f,0.36f,parsePat(rimP),{}};
    // 8: Bongo
    k[8] = {"Rolling Bongo","Bongo",root+12,1,1,12,0.35f,0.18f,8,15,0.34f,true,0.38f,0.38f,0.54f,0.0f,0.16f,0.36f,0.036f,0.001f,0.15f,0.0f,0.12f,0.72f,0.40f,0.22f,0.46f,parsePat(bongoP),{0,0,0,0,0,0,3,0,0,7,0,0,0,0,5,3}};
    // 9: Tom
    k[9] = {"Analog Tom","Tom",root+5,1,0,0,0.22f,0.45f,8,15,0.20f,true,0.30f,0.32f,0.46f,0.0f,0.08f,0.52f,0.068f,0.001f,0.24f,0.0f,0.18f,0.74f,-0.44f,0.16f,0.24f,parsePat(tomP),{}};
    // 10: Bass
    k[10] = {"Rolling Bass","Bass",root,0,3,0,0.42f,0.74f,15,15,0.0f,true,0.22f,0.36f,0.62f,0.0f,0.04f,0.0f,0.03f,0.002f,0.20f,0.18f,0.12f,0.88f,0.0f,0.26f,0.10f,parsePat(bassP),bassN};
    // 11: Bleep
    k[11] = {"FM Bleep","Bleep",root+31,1,3,12,0.45f,0.0f,10,11,0.44f,false,0.46f,0.44f,0.56f,0.38f,0.34f,0.0f,0.03f,0.001f,0.13f,0.0f,0.22f,0.62f,0.34f,0.14f,0.66f,parsePat(bleepP),{0,0,0,0,0,0,-5,0,0,0,0,4,0,0,-5,0}};
    // 12: Dub Chord
    k[12] = {"Dub Chord","Chord",root+12,0,3,7,0.50f,0.12f,12,15,0.24f,true,0.26f,0.52f,0.64f,0.0f,0.26f,0.0f,0.03f,0.003f,0.28f,0.06f,0.36f,0.68f,-0.32f,0.24f,0.78f,parsePat(dubP),{}};
    // 13: Pluck
    k[13] = {"Pluck Arp","Pluck",root+24,0,2,12,0.40f,0.0f,11,15,0.22f,false,0.38f,0.30f,0.56f,0.0f,0.22f,0.0f,0.03f,0.002f,0.22f,0.0f,0.32f,0.60f,0.28f,0.12f,0.56f,parsePat(plckP),{0,3,7,10,12,10,7,3,7,10,12,15,12,10,7,3}};
    // 14: Pad
    k[14] = {"Curtis Pad","Pad",root+12,0,2,7,0.48f,0.20f,12,15,0.30f,false,0.42f,0.20f,0.36f,0.0f,0.18f,0.0f,0.05f,0.28f,0.55f,0.55f,0.90f,0.58f,-0.18f,0.10f,0.52f,parsePat(padP),{}};
    // 15: Lead
    k[15] = {"Synth Lead","Lead",root+24,0,3,0,0.46f,0.18f,10,15,0.16f,false,0.48f,0.30f,0.52f,0.0f,0.18f,0.0f,0.04f,0.010f,0.36f,0.42f,0.48f,0.66f,0.14f,0.18f,0.58f,parsePat(leadP),{}};
    return k;
}

inline std::vector<BeatData> createFactoryBeats() {
    std::vector<BeatData> b;
    b.push_back({"Guy J Early Morn","GuyJ1",122,54,0.42f,0.14f,true, makeKit(40,38,"X...X...X...X...","................","....o.......o...","....X.......X...","x.xxx.xxx.xxx.xx","..X...X...X...X.",".oXo.oXo.oXo.oXo","......o.......x.","...x..x..o....xo",".............o..","X.xX.xx.X.xX.xx.","x..x..o..x.X..o.","...X......o.....","....x..o....x..o","x...............","................")});
    b.push_back({"Placebo 122 Club","Placbo",122,53,0.48f,0.18f,true, makeKit(43,39,"X...X...X...X...","................","................","....X.......X...","x.xxx.xxx.xxxxx.","..X...X...X...X.",".oXo.oXo.oXo.oXo","................","...x..x..x....xo","................","X.xX.xx.X.xX.xx.","X..x..x..x.X..x.","...X.........x..","..o.x..o..o.x..o","x...............","................",{0,0,0,12,0,0,4,7,0,0,12,11,0,7,4,0})});
    b.push_back({"Detroit 909","Det909",128,56,0.62f,0.34f,false, makeKit(36,37,"X...X...X...X..o","................","....X.......X...","....X.......X..o","xoxxxoxxxoxxxoxx","..X...X...X...X.","................","..o...x...o...x.","................",".......x..o..x..","X.X.x.X.X.X.x.Xx","................","...X......X.....","................","................","................")});
    b.push_back({"Linn Swing 116","Linn80",116,63,0.56f,0.24f,false, makeKit(38,38,"X..x..X...X..x..","X.........x.....","....X.......X...","....X.......X..o","x.x.x.xxx.x.x.xx","..o.......X.....","................",".o....x..o....x.","...x.o.....x.o..","................","X..x..X...X.x.x.","..x.......x...o.","................","x..x..o.x..x..o.","................","................")});
    b.push_back({"Berlin Minimal","Berlin",126,52,0.58f,0.30f,true, makeKit(33,34,"X...X...X...X...","..o...o...o...o.","................","....X.......X...",".x.x.x.x.x.x.x.x","..X...X...X...X.","xoxoxoxoxoxoxoxo","...X..o....X..o.",".....x.......x.o","................","X.....x.X.....x.",".......X.......o","..X...........o.","................","x...............","................")});
    b.push_back({"Deep House 120","DeepH",120,59,0.44f,0.12f,true, makeKit(41,37,"X...X...X...X...","................","....o.......o...","....X.......X...","x.xxx.xxx.xxx.xx","..X...X...X...X.",".oXo.oXo.oXo.oXo","................","...x..x..o.x..x.","................","X..x..X..x..X.o.","................","...X......X.....","................","X...............","................")});
    b.push_back({"Analog Breaks","Breaks",130,55,0.66f,0.36f,false, makeKit(36,36,"X.....X...X.....","X.........X.....","....X..o.o..X...","....X.......X...","x.xxx.xxx.xxx.xx","..o.......o...X.","................","................","...o.......o....","..............xx","X..x..X...X..x.o","................","X...............","................","................","................")});
    b.push_back({"6-Voice Synth","Poly6",118,51,0.36f,0.10f,true, makeKit(40,38,"X.......X.......","................","................","...............o","................","................",".o.o.o.o.o.o.o.o","................","................","................","X.....x.X.....x.","x..x..x.x..x..x.","...X......X.....","x.x.x.x.x.x.x.x.","X...............","X..x..X..x..X...")});
    return b;
}

struct TempestCurtis {
    double s1 = 0, s2 = 0, s3 = 0, s4 = 0, hp1 = 0, hp2 = 0;
    void reset() { s1 = s2 = s3 = s4 = hp1 = hp2 = 0; }
    double process(double in, double sr, double lpfHz, double res, bool pole4, double hpfHz) {
        double fc = clampd(lpfHz, 28.0, std::min(17800.0, sr * 0.44));
        double f = clampd(2.0 * std::sin(kPi * fc / sr), 0.001, 0.90);
        double k = clampd(res, 0.0, 0.90) * (pole4 ? 3.45 : 2.2);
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
        if (hpfHz > 25.0) {
            double g = std::tan(kPi * clampd(hpfHz, 25.0, std::min(9200.0, sr * 0.42)) / sr);
            double r = 1.15;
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

struct DrumVoice {
    bool active = false;
    int padIdx = 0;
    uint64_t age = 0;
    double t = 0.0;
    double dur = 0.3;
    double vel = 0.9;
    double baseMidi = 48.0;
    double ph1 = 0, ph2 = 0, phSub = 0;
    double smpPos1 = 0, smpPos2 = 0;
    SoundPatch patch;
    TempestCurtis flt;
};

class TempestEngine {
public:
    static constexpr int kVoices = 6;

    void prepare(double sampleRate) {
        sr = std::max(22050.0, sampleRate);
        buildRomSamples();
        size_t maxDel = static_cast<size_t>(sr * 1.5) + 16;
        delL.assign(maxDel, 0.0);
        delR.assign(maxDel, 0.0);
        delWp = 0;
        delLpL = delLpR = 0.0;
        compEnv = 0.0;
        fxFltL.reset(); fxFltR.reset();
        for (auto& v : voices) { v.active = false; v.flt.reset(); }
    }

    void triggerPad(int padIdx, const SoundPatch& sp, float vel, int semiOffset = 0) {
        int slot = findSlot(padIdx);
        auto& v = voices[slot];
        v.active = true;
        v.padIdx = padIdx;
        v.age = ++clock;
        v.t = 0.0;
        v.vel = clampd(vel, 0.08, 1.0);
        v.baseMidi = static_cast<double>(sp.pitch + semiOffset);
        v.dur = std::max(0.06, static_cast<double>(sp.aAttack + sp.aDecay + sp.aRelease + 0.05));
        v.ph1 = v.ph2 = v.phSub = 0.0;
        v.smpPos1 = v.smpPos2 = 0.0;
        v.patch = sp;
        v.flt.reset();
    }

    void processSample(float bpm, float compAmt, float distAmt, float masterVol,
                       float fx1, float fx2, bool dubOn, float& outL, float& outR) {
        double sumL = 0.0, sumR = 0.0, sendL = 0.0, sendR = 0.0;

        for (int i = 0; i < kVoices; ++i) {
            auto& v = voices[i];
            if (!v.active) continue;
            v.t += 1.0 / sr;
            if (v.t >= v.dur) { v.active = false; continue; }

            const auto& sp = v.patch;
            // Amp envelope
            double att = std::max(0.001, static_cast<double>(sp.aAttack));
            double dec = std::max(0.015, static_cast<double>(sp.aDecay));
            double vEnv = (v.t < att) ? (v.t / att) : std::exp(-4.0 * (v.t - att) / dec);
            if (vEnv < 1e-4 && v.t > att) { v.active = false; continue; }

            // Pitch envelope
            double pMult = (sp.pitchEnvAmt > 0.01f) ? std::pow(2.0, (sp.pitchEnvAmt * 34.0 * std::exp(-v.t / std::max(0.008, static_cast<double>(sp.pitchDecay)))) / 12.0) : 1.0;
            double hz1 = clampd(midiToHz(v.baseMidi) * pMult, 20.0, sr * 0.42);
            double hz2 = clampd(midiToHz(v.baseMidi + sp.osc2Semi) * pMult * 1.004, 20.0, sr * 0.42);
            double hzSub = clampd(hz1 * 0.5, 18.0, sr * 0.40);

            auto evalA = [](int w, double ph) {
                if (w == 0) return 2.0 * ph - 1.0;
                if (w == 1) return ph < 0.5 ? (4.0 * ph - 1.0) : (3.0 - 4.0 * ph);
                if (w == 2) return 0.5 * (2.0 * ph - 1.0) + 0.5 * (ph < 0.5 ? (4.0 * ph - 1.0) : (3.0 - 4.0 * ph));
                return ph < 0.42 ? 1.0 : -1.0;
            };

            double o1 = evalA(sp.osc1Wave, v.ph1);
            double o2 = evalA(sp.osc2Wave, v.ph2);
            double oSub = std::sin(kTwoPi * v.phSub);
            v.ph1 += hz1 / sr; if (v.ph1 >= 1.0) v.ph1 -= 1.0;
            v.ph2 += hz2 / sr; if (v.ph2 >= 1.0) v.ph2 -= 1.0;
            v.phSub += hzSub / sr; if (v.phSub >= 1.0) v.phSub -= 1.0;

            double ana = o1 * (1.0 - sp.osc12Mix * 0.7) * 0.55 + o2 * (0.3 + sp.osc12Mix * 0.7) * 0.50 + oSub * sp.subLvl * 0.75;

            // Digital ROM Samples
            double dig = 0.0;
            if (sp.digMix > 0.01f) {
                auto readRom = [&](int smpIdx, double& pos, double gain) {
                    if (smpIdx < 0 || smpIdx >= 15) return 0.0;
                    const auto& buf = rom[static_cast<size_t>(smpIdx)];
                    size_t idx = static_cast<size_t>(pos);
                    if (idx + 1 >= buf.size()) return 0.0;
                    double frac = pos - static_cast<double>(idx);
                    double val = buf[idx] * (1.0 - frac) + buf[idx + 1] * frac;
                    double rate = (smpIdx >= 7 && smpIdx <= 12) ? std::pow(2.0, (v.baseMidi - 60.0) / 12.0) : 1.0;
                    pos += clampd(rate, 0.25, 3.5);
                    return val * gain;
                };
                dig += readRom(sp.dig1Sample, v.smpPos1, 0.90);
                dig += readRom(sp.dig2Sample, v.smpPos2, 0.45);
            }

            double sig = ana * (1.0 - sp.digMix * 0.85) + dig * sp.digMix;

            // Curtis LPF + Audio Mod + HPF
            double fEnv = std::exp(-4.2 * v.t / std::max(0.02, dec * 0.9));
            double baseCut = 40.0 * std::pow(400.0, clampd(sp.cutoff, 0.02, 0.99));
            double cutHz = clampd(baseCut * std::pow(2.0, sp.filtEnvAmt * 4.5 * fEnv * v.vel) + sp.audioMod * 2200.0 * o2, 30.0, 17500.0);
            double hpfHz = (sp.hpf > 0.02f) ? (24.0 * std::pow(360.0, clampd(sp.hpf, 0.0, 0.98))) : 0.0;
            double fltOut = v.flt.process(sig, sr, cutHz, sp.res, sp.pole4, hpfHz);

            // VCA Analog Feedback Drive
            double fbDrive = 1.0 + (sp.feedback + fx2 * 0.4) * 3.8;
            double voiceOut = (std::tanh(fltOut * fbDrive) / std::tanh(fbDrive)) * vEnv * v.vel * sp.level * 0.65;

            double pan = clampd(sp.pan, -1.0, 1.0);
            double l = voiceOut * std::cos((pan + 1.0) * 0.25 * kPi);
            double r = voiceOut * std::sin((pan + 1.0) * 0.25 * kPi);
            sumL += l; sumR += r;
            if (sp.dubSend > 0.01f) { sendL += l * sp.dubSend * 0.55; sendR += r * sp.dubSend * 0.55; }
        }

        // Tempo-synced Stereo Dub Delay
        if (dubOn && !delL.empty()) {
            double beatSec = 60.0 / std::max(50.0, static_cast<double>(bpm));
            size_t dL = std::min(delL.size() - 2, std::max<size_t>(64, static_cast<size_t>(beatSec * 0.75 * sr)));
            size_t dR = std::min(delR.size() - 2, std::max<size_t>(64, static_cast<size_t>(beatSec * 0.50 * sr)));
            double yL = delL[(delWp + delL.size() - dL) % delL.size()];
            double yR = delR[(delWp + delR.size() - dR) % delR.size()];
            delLpL += 0.28 * (yL - delLpL);
            delLpR += 0.28 * (yR - delLpR);
            double fb = 0.46 + fx2 * 0.22;
            delL[delWp] = sendL + delLpR * fb;
            delR[delWp] = sendR + delLpL * fb;
            delWp = (delWp + 1) % delL.size();
            sumL += delLpL * 0.52;
            sumR += delLpR * 0.52;
        }

        // Real Time FX1: Master DJ Filter (0.5 = neutral, <0.5 LPF, >0.5 HPF)
        if (fx1 < 0.47f) {
            double p = fx1 / 0.47;
            double fc = 150.0 * std::pow(115.0, p);
            double q = 0.15 + (1.0 - p) * 0.55;
            sumL = fxFltL.process(sumL, sr, fc, q, false, 0.0);
            sumR = fxFltR.process(sumR, sr, fc, q, false, 0.0);
        } else if (fx1 > 0.53f) {
            double p = (fx1 - 0.53) / 0.47;
            double hc = 28.0 * std::pow(150.0, p);
            sumL = fxFltL.process(sumL, sr, 17500.0, 0.0, false, hc);
            sumR = fxFltR.process(sumR, sr, 17500.0, 0.0, false, hc);
        }

        // Master Analog Distortion + Stereo Analog Compressor
        double dGain = 1.0 + clampd(distAmt + fx2 * 0.65, 0.0, 1.0) * 5.2;
        sumL = std::tanh(sumL * dGain) / std::tanh(dGain);
        sumR = std::tanh(sumR * dGain) / std::tanh(dGain);

        double det = std::max(std::abs(sumL), std::abs(sumR));
        double atk = 1.0 - std::exp(-1.0 / (0.008 * sr));
        double rel = 1.0 - std::exp(-1.0 / (0.120 * sr));
        compEnv += (det > compEnv ? atk : rel) * (det - compEnv);
        double thresh = 0.55 - compAmt * 0.36;
        double gr = (compEnv > thresh) ? std::pow(thresh / std::max(1e-5, compEnv), 0.55 * compAmt) : 1.0;
        double makeup = 1.0 + compAmt * 0.55;

        outL = static_cast<float>(clampd(std::tanh(sumL * gr * makeup * masterVol * 1.15), -0.98, 0.98));
        outR = static_cast<float>(clampd(std::tanh(sumR * gr * makeup * masterVol * 1.15), -0.98, 0.98));
    }

private:
    int findSlot(int padIdx) {
        for (int i = 0; i < kVoices; ++i)
            if (voices[i].active && voices[i].padIdx == padIdx) return i;
        for (int i = 0; i < kVoices; ++i)
            if (!voices[i].active) return i;
        int oldest = 0;
        for (int i = 1; i < kVoices; ++i)
            if (voices[i].age < voices[oldest].age) oldest = i;
        return oldest;
    }

    void buildRomSamples() {
        uint32_t rng = 42424242u;
        auto rnd = [&]() {
            rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
            return (static_cast<double>(rng) / 2147483648.0) - 1.0;
        };
        auto mk = [&](int idx, double sec, auto fn) {
            size_t len = static_cast<size_t>(std::max(64.0, sr * sec));
            rom[static_cast<size_t>(idx)].resize(len);
            fn(rom[static_cast<size_t>(idx)]);
        };
        mk(0, 0.045, [&](auto& d){ for(size_t i=0;i<d.size();++i){ double t=i/sr; d[i]=(std::sin(kTwoPi*(1600*std::exp(-t*95))*t)*0.7+rnd()*0.5)*std::exp(-t/0.006);} });
        mk(1, 0.06,  [&](auto& d){ for(size_t i=0;i<d.size();++i){ double t=i/sr; d[i]=std::sin(kTwoPi*(420*std::exp(-t*45)+55)*t)*std::exp(-t/0.018);} });
        mk(2, 0.28,  [&](auto& d){ double lp=0; for(size_t i=0;i<d.size();++i){ double t=i/sr,n=rnd(); lp+=0.35*(n-lp); d[i]=(n-lp*0.4)*std::exp(-t/0.075)+std::sin(kTwoPi*210*t)*std::exp(-t/0.03)*0.45;} });
        mk(3, 0.26,  [&](auto& d){ double lp=0,pr=0; for(size_t i=0;i<d.size();++i){ double t=i/sr,n=rnd(),hp=n-0.65*pr; pr=n; lp+=0.34*(hp-lp); double b=(t<0.01?1:0)+(t>=0.011&&t<0.022?0.92:0)+(t>=0.024&&t<0.035?0.85:0)+std::exp(-std::max(0.0,t-0.028)/0.062); d[i]=lp*b*0.85;} });
        mk(4, 0.09,  [&](auto& d){ double pr=0; for(size_t i=0;i<d.size();++i){ double t=i/sr,m=std::sin(kTwoPi*3320*t)*std::sin(kTwoPi*5740*t)+std::sin(kTwoPi*8190*t)*0.5,n=rnd()*0.75+m*0.35,hp=n-0.85*pr; pr=n; d[i]=hp*std::exp(-t/0.022);} });
        mk(5, 0.45,  [&](auto& d){ double pr=0; for(size_t i=0;i<d.size();++i){ double t=i/sr,m=std::sin(kTwoPi*3140*t)*std::sin(kTwoPi*5290*t)+std::sin(kTwoPi*7620*t)*0.45,n=rnd()*0.72+m*0.42,hp=n-0.84*pr; pr=n; d[i]=hp*std::exp(-t/0.13);} });
        mk(6, 0.12,  [&](auto& d){ double pr=0; for(size_t i=0;i<d.size();++i){ double t=i/sr,n=rnd(),hp=n-0.88*pr; pr=n; d[i]=hp*(1-std::exp(-t/0.008))*std::exp(-t/0.028)*1.1;} });
        mk(7, 0.08,  [&](auto& d){ for(size_t i=0;i<d.size();++i){ double t=i/sr; d[i]=(std::sin(kTwoPi*465*t)*0.7+std::sin(kTwoPi*1690*t)*0.5+rnd()*0.25*std::exp(-t/0.004))*std::exp(-t/0.015);} });
        mk(8, 0.22,  [&](auto& d){ for(size_t i=0;i<d.size();++i){ double t=i/sr,f=220*(1+0.55*std::exp(-t/0.014)); d[i]=(std::sin(kTwoPi*f*t)*0.8+std::sin(kTwoPi*2.1*f*t)*0.25*std::exp(-t/0.025)+rnd()*0.2*std::exp(-t/0.004))*std::exp(-t/0.06);} });
        mk(9, 0.90,  [&](auto& d){ double pr=0; for(size_t i=0;i<d.size();++i){ double t=i/sr,m=std::sin(kTwoPi*2970*t)*std::sin(kTwoPi*4890*t)*0.4,n=rnd()*0.8+m,hp=n-0.82*pr; pr=n; d[i]=hp*std::exp(-t/0.34);} });
        mk(10,0.40,  [&](auto& d){ for(size_t i=0;i<d.size();++i){ double t=i/sr; d[i]=(std::sin(kTwoPi*440*t)*0.55+std::sin(kTwoPi*1214*t)*0.35+std::sin(kTwoPi*2410*t)*0.25)*std::exp(-t/0.12);} });
        mk(11,0.35,  [&](auto& d){ for(size_t i=0;i<d.size();++i){ double t=i/sr,mod=std::sin(kTwoPi*1320*t)*2.6*std::exp(-t/0.08); d[i]=std::sin(kTwoPi*440*t+mod)*std::exp(-t/0.11);} });
        mk(12,0.70,  [&](auto& d){ for(size_t i=0;i<d.size();++i){ double t=i/sr,e=(1-std::exp(-t/0.05))*std::exp(-t/0.50); d[i]=(std::sin(kTwoPi*220*t)*0.45+std::sin(kTwoPi*440*t)*0.3+std::sin(kTwoPi*660*t)*0.35+std::sin(kTwoPi*1100*t)*0.18)*e;} });
        mk(13,0.45,  [&](auto& d){ for(size_t i=0;i<d.size();++i) d[i]=rnd(); });
        mk(14,0.45,  [&](auto& d){ double b0=0,b1=0,b2=0; for(size_t i=0;i<d.size();++i){ double w=rnd(); b0=0.997*b0+w*0.029; b1=0.985*b1+w*0.032; b2=0.95*b2+w*0.048; d[i]=(b0+b1+b2+w*0.18)*0.8;} });
    }

    double sr = 44100.0;
    std::array<DrumVoice, kVoices> voices;
    std::array<std::vector<double>, 15> rom;
    uint64_t clock = 0;
    std::vector<double> delL, delR;
    size_t delWp = 0;
    double delLpL = 0, delLpR = 0;
    double compEnv = 0.0;
    TempestCurtis fxFltL, fxFltR;
};

} // namespace tmp
