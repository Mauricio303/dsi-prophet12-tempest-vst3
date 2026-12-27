#pragma once
#include <juce_gui_extra/juce_gui_extra.h>
#include "TempestPlugin.h"

class TempestKnobLNF : public juce::LookAndFeel_V4 {
public:
    void drawRotarySlider(juce::Graphics& g, int x, int y, int w, int h,
                          float sliderPos, float startAngle, float endAngle,
                          juce::Slider&) override {
        auto b = juce::Rectangle<float>(static_cast<float>(x), static_cast<float>(y),
                                        static_cast<float>(w), static_cast<float>(h)).reduced(3.0f);
        float r = std::min(b.getWidth(), b.getHeight()) * 0.44f;
        auto c = b.getCentre();
        float ang = startAngle + sliderPos * (endAngle - startAngle) - juce::MathConstants<float>::halfPi;

        // Black fluted skirt
        g.setColour(juce::Colour(0xff0d0f13));
        g.fillEllipse(c.x - r * 1.15f, c.y - r * 1.15f, r * 2.30f, r * 2.30f);

        // White pointer wing
        g.setColour(juce::Colour(0xffdce3ec));
        g.drawLine(c.x + std::cos(ang) * (r * 0.45f), c.y + std::sin(ang) * (r * 0.45f),
                   c.x + std::cos(ang) * (r * 1.22f), c.y + std::sin(ang) * (r * 1.22f), 4.0f);

        // Brushed silver-grey cap
        juce::ColourGradient cap(juce::Colour(0xffcfd5dd), c.x - r * 0.4f, c.y - r * 0.4f,
                                 juce::Colour(0xff727984), c.x + r * 0.6f, c.y + r * 0.6f, true);
        g.setGradientFill(cap);
        g.fillEllipse(c.x - r * 0.85f, c.y - r * 0.85f, r * 1.70f, r * 1.70f);
    }

    void drawLinearSlider(juce::Graphics& g, int x, int y, int w, int h,
                          float sliderPos, float, float, juce::Slider::SliderStyle, juce::Slider&) override {
        g.setColour(juce::Colour(0xff0d0f13));
        g.fillRoundedRectangle(static_cast<float>(x), static_cast<float>(y), static_cast<float>(w), static_cast<float>(h), 3.0f);
        g.setColour(juce::Colours::black);
        g.drawRoundedRectangle(static_cast<float>(x), static_cast<float>(y), static_cast<float>(w), static_cast<float>(h), 3.0f, 1.0f);

        float norm = 1.0f - (sliderPos - static_cast<float>(y)) / std::max(1.0f, static_cast<float>(h));
        constexpr int kSegs = 12;
        float segH = (static_cast<float>(h) - 14.0f) / static_cast<float>(kSegs);
        for (int i = 0; i < kSegs; ++i) {
            float segY = static_cast<float>(y + h) - 8.0f - static_cast<float>(i + 1) * segH;
            bool lit = (static_cast<float>(i + 1) / static_cast<float>(kSegs)) <= (norm + 0.04f);
            g.setColour(lit ? juce::Colour(0xff5cb8ff) : juce::Colour(0xff141c28));
            g.fillRect(static_cast<float>(x + 5), segY + 1.5f, 8.0f, segH - 3.0f);
        }
    }
};

class TempestEditor : public juce::AudioProcessorEditor, private juce::Timer {
public:
    enum PadMode { ModeSounds, ModeSteps, ModeMutes, ModeBeats, ModeTunings };

    explicit TempestEditor(TempestProcessor& p)
        : AudioProcessorEditor(&p), processor(p)
    {
        setLookAndFeel(&lnf);
        setSize(1080, 660);

        // Master APVTS Knobs (BPM, Swing, Distort, Compress, Volume)
        addMasterKnob(kBpm,      "bpm",      "BPM");
        addMasterKnob(kSwing,    "swing",    "SWING");
        addMasterKnob(kDistort,  "distort",  "DISTORT");
        addMasterKnob(kCompress, "compress", "COMPRESS");
        addMasterKnob(kVolume,   "volume",   "VOLUME");

        // Vertical Real Time FX Sliders (FX1 / FX2)
        auto setupFx = [&](juce::Slider& s, const char* id, std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>& att) {
            s.setSliderStyle(juce::Slider::LinearVertical);
            s.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
            s.setPopupDisplayEnabled(true, false, this);
            addAndMakeVisible(s);
            att = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(processor.apvts, id, s);
        };
        setupFx(fx1Slider, "fx1", fx1Att);
        setupFx(fx2Slider, "fx2", fx2Att);

        // Per-Pad Real-Time Sound Sculpting Knobs
        addSoundKnob(sPitch,  "PITCH",    24.0, 84.0, [this](float v){ processor.updateSelectedSoundParam(processor.selectedPad.load(), [v](tmp::SoundPatch& sp){ sp.pitch = static_cast<int>(v); }); });
        addSoundKnob(sDigMix, "ANA/DIG",   0.0,  1.0, [this](float v){ processor.updateSelectedSoundParam(processor.selectedPad.load(), [v](tmp::SoundPatch& sp){ sp.digMix = v; }); });
        addSoundKnob(sCutoff, "LPF FREQ",  0.02, 0.99,[this](float v){ processor.updateSelectedSoundParam(processor.selectedPad.load(), [v](tmp::SoundPatch& sp){ sp.cutoff = v; }); });
        addSoundKnob(sRes,    "RES",       0.0,  0.90,[this](float v){ processor.updateSelectedSoundParam(processor.selectedPad.load(), [v](tmp::SoundPatch& sp){ sp.res = v; }); });
        addSoundKnob(sHpf,    "HPF",       0.0,  0.95,[this](float v){ processor.updateSelectedSoundParam(processor.selectedPad.load(), [v](tmp::SoundPatch& sp){ sp.hpf = v; }); });
        addSoundKnob(sFb,     "FEEDBACK",  0.0,  0.90,[this](float v){ processor.updateSelectedSoundParam(processor.selectedPad.load(), [v](tmp::SoundPatch& sp){ sp.feedback = v; }); });
        addSoundKnob(sDecay,  "DECAY",     0.02, 0.95,[this](float v){ processor.updateSelectedSoundParam(processor.selectedPad.load(), [v](tmp::SoundPatch& sp){ sp.aDecay = v; }); });
        addSoundKnob(sLevel,  "LEVEL",     0.0,  1.0, [this](float v){ processor.updateSelectedSoundParam(processor.selectedPad.load(), [v](tmp::SoundPatch& sp){ sp.level = v; }); });
        addSoundKnob(sDub,    "DELAY SND", 0.0,  1.0, [this](float v){ processor.updateSelectedSoundParam(processor.selectedPad.load(), [v](tmp::SoundPatch& sp){ sp.dubSend = v; }); });

        auto styleBtn = [](juce::TextButton& b, juce::Colour bg = juce::Colour(0xff1e2229), juce::Colour onBg = juce::Colour(0xff19a8e8)) {
            b.setColour(juce::TextButton::buttonColourId, bg);
            b.setColour(juce::TextButton::buttonOnColourId, onBg);
            b.setColour(juce::TextButton::textColourOffId, juce::Colours::white);
            b.setColour(juce::TextButton::textColourOnId, juce::Colours::white);
        };

        styleBtn(btnBeats);  btnBeats.onClick  = [this]{ padMode = ModeBeats;  updateButtonStates(); repaint(); };
        styleBtn(btnSteps);  btnSteps.onClick  = [this]{ padMode = ModeSteps;  updateButtonStates(); repaint(); };
        styleBtn(btnSounds); btnSounds.onClick = [this]{ padMode = ModeSounds; updateButtonStates(); repaint(); };
        styleBtn(btnMutes);  btnMutes.onClick  = [this]{ padMode = ModeMutes;  updateButtonStates(); repaint(); };
        styleBtn(btnTuning); btnTuning.onClick = [this]{ padMode = ModeTunings;updateButtonStates(); repaint(); };

        styleBtn(btnRoll, juce::Colour(0xff1e2229), juce::Colour(0xfff59e0b));
        btnRoll.setClickingTogglesState(true);
        btnRoll.onClick = [this]{ processor.rollActive.store(btnRoll.getToggleState()); };

        styleBtn(btnDubOn, juce::Colour(0xff1e2229), juce::Colour(0xff19a8e8));
        btnDubOn.setClickingTogglesState(true);
        dubAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(processor.apvts, "dubOn", btnDubOn);

        styleBtn(btnSync, juce::Colour(0xff1e2229), juce::Colour(0xff10b981));
        btnSync.setClickingTogglesState(true);
        btnSync.setToggleState(processor.hostSync.load(), juce::dontSendNotification);
        btnSync.onClick = [this]{ processor.hostSync.store(btnSync.getToggleState()); };

        styleBtn(btnClear, juce::Colour(0xff2c1f22));
        btnClear.onClick = [this]{ processor.clearSoundSteps(processor.selectedPad.load()); repaint(); };

        styleBtn(btnRec,  juce::Colour(0xffcc251c), juce::Colour(0xffff3b30));
        styleBtn(btnStop, juce::Colour(0xff20242c));
        styleBtn(btnPlay, juce::Colour(0xff20242c), juce::Colour(0xff19a8e8));
        btnStop.onClick = [this]{ processor.playing.store(false); updateButtonStates(); };
        btnPlay.onClick = [this]{ processor.playing.store(!processor.playing.load()); updateButtonStates(); };
        btnRec.onClick  = [this]{ processor.selectBeat((processor.curBeatIdx.load() + 1) % processor.getNumPrograms()); syncSelectedSoundKnobs(); repaint(); };

        for (auto* b : {&btnBeats, &btnSteps, &btnSounds, &btnMutes, &btnTuning, &btnRoll, &btnDubOn, &btnSync, &btnClear, &btnRec, &btnStop, &btnPlay})
            addAndMakeVisible(*b);

        syncSelectedSoundKnobs();
        updateButtonStates();
        startTimerHz(25);
    }

    ~TempestEditor() override {
        stopTimer();
        setLookAndFeel(nullptr);
    }

    void paint(juce::Graphics& g) override {
        auto r = getLocalBounds();
        g.fillAll(juce::Colour(0xff121519));

        // Mahogany Side Panels
        auto drawMahogany = [&](juce::Rectangle<int> wb) {
            juce::ColourGradient mg(juce::Colour(0xff9e4219), static_cast<float>(wb.getX()), 0,
                                    juce::Colour(0xff521c08), static_cast<float>(wb.getRight()), 0, false);
            g.setGradientFill(mg);
            g.fillRect(wb);
        };
        drawMahogany(r.removeFromLeft(30));
        drawMahogany(r.removeFromRight(30));

        // Slate Functional Modules (1:1 DSI Tempest dark grey blocks)
        auto block = [&](int x, int y, int w, int h, const juce::String& title = "") {
            g.setColour(juce::Colour(0xff242930));
            g.fillRoundedRectangle(static_cast<float>(x), static_cast<float>(y), static_cast<float>(w), static_cast<float>(h), 3.0f);
            if (title.isNotEmpty()) {
                g.setColour(juce::Colour(0xff95a0b0));
                g.setFont(juce::Font(juce::FontOptions(9.5f).withStyle("Bold")));
                g.drawText(title, x + 8, y + 4, w - 16, 14, juce::Justification::centredLeft);
            }
        };

        // Top Branding (Dave Smith cyan + TEMPEST white + Roger Linn cyan)
        g.setColour(juce::Colour(0xff1ca8e8));
        g.setFont(juce::Font(juce::FontOptions(22.0f).withStyle("Italic")));
        g.drawText("Dave Smith", 46, 14, 140, 26, juce::Justification::centredLeft);
        g.setFont(juce::Font(juce::FontOptions(9.0f).withStyle("Bold")));
        g.drawText("I N S T R U M E N T S", 48, 40, 140, 14, juce::Justification::centredLeft);

        g.setColour(juce::Colours::white);
        g.setFont(juce::Font(juce::FontOptions(32.0f).withStyle("Bold")));
        g.drawText("T E M P E S T", 190, 10, 310, 32, juce::Justification::centred);
        g.setColour(juce::Colour(0xff1ca8e8));
        g.setFont(juce::Font(juce::FontOptions(10.0f).withStyle("Bold")));
        g.drawText("A N A L O G   D R U M   M A C H I N E", 190, 42, 310, 14, juce::Justification::centred);

        g.setFont(juce::Font(juce::FontOptions(15.0f).withStyle("Italic")));
        g.drawText("with RogerLinn", 506, 18, 128, 22, juce::Justification::centredLeft);
        g.fillRoundedRectangle(552.0f, 40.0f, 52.0f, 13.0f, 6.0f);
        g.setColour(juce::Colour(0xff121519));
        g.setFont(juce::Font(juce::FontOptions(8.0f).withStyle("Bold")));
        g.drawText("DESIGN", 552, 40, 52, 13, juce::Justification::centred);

        // Top-Right BPM/Swing & Main Out Blocks
        block(644, 10, 146, 86, "BPM / SWING");
        block(796, 10, 244, 86, "MAIN OUT");

        // Synthesis & Right OLED Tower
        block(42,  104, 748, 198, "SELECTED PAD ANALOG + HYBRID SYNTHESIS (OSCS / CURTIS FILTER / AMP / MIXER)");
        block(796, 104, 244, 304, "OLED DISPLAY & TRANSPORT");

        // Mid Control Strip
        block(42,  310, 168, 336, "REAL TIME FX");
        block(216, 310, 574, 98,  "PAD FUNCTION  |  PAD OPTIONS  |  ABLETON SYNC");

        // Bottom-Right Milky-White 2x8 Pad Well
        block(216, 416, 824, 230);

        // Bright Cyan-Blue OLED Screen (Right Tower)
        auto beat = processor.getBeatCopy();
        int sel = processor.selectedPad.load();
        int stepNow = processor.currentStep.load();
        juce::Rectangle<int> oled(808, 126, 220, 92);
        g.setColour(juce::Colour(0xff041a26));
        g.fillRoundedRectangle(oled.toFloat(), 3.0f);
        g.setColour(juce::Colour(0xff29ccff));
        g.drawRoundedRectangle(oled.toFloat(), 3.0f, 1.2f);

        // OLED Header Bar
        g.fillRect(oled.getX() + 2, oled.getY() + 2, oled.getWidth() - 4, 14);
        g.setColour(juce::Colour(0xff041a26));
        g.setFont(juce::Font(juce::FontOptions(9.0f).withStyle("Bold")));
        int bpmDisp = static_cast<int>(processor.apvts.getRawParameterValue("bpm")->load());
        int swDisp  = static_cast<int>(processor.apvts.getRawParameterValue("swing")->load());
        g.drawText("B" + juce::String(processor.curBeatIdx.load() + 1) + ":" + beat.name + "  " + juce::String(bpmDisp) + "BPM SW:" + juce::String(swDisp) + "%",
                   oled.getX() + 5, oled.getY() + 2, oled.getWidth() - 10, 14, juce::Justification::centredLeft);

        // OLED 2x8 Pad Map
        for (int i = 0; i < 16; ++i) {
            int col = i % 8, row = i / 8;
            int px = oled.getX() + 4 + col * 26;
            int py = oled.getY() + 22 + row * 24;
            bool isSel = (padMode == ModeBeats) ? (i == processor.curBeatIdx.load()) : (i == sel);
            g.setColour(isSel ? juce::Colour(0xff29ccff) : juce::Colour(0xff082c3e));
            g.fillRect(px, py, 24, 21);
            g.setColour(juce::Colour(0xff29ccff));
            g.drawRect(px, py, 24, 21, 1);
            g.setColour(isSel ? juce::Colour(0xff041a26) : juce::Colour(0xff9eeeff));
            g.setFont(juce::Font(juce::FontOptions(7.5f).withStyle("Bold")));
            juce::String txt = (padMode == ModeBeats) ? (i < 8 ? "BT" + juce::String(i + 1) : "---") : juce::String(beat.sounds[static_cast<size_t>(i)].shortName).substring(0, 4);
            g.drawText(txt, px + 1, py, 22, 21, juce::Justification::centred);
        }

        // OLED Bottom Bar
        g.setColour(juce::Colour(0xff29ccff));
        g.fillRect(oled.getX() + 2, oled.getBottom() - 14, oled.getWidth() - 4, 12);
        g.setColour(juce::Colour(0xff041a26));
        g.setFont(juce::Font(juce::FontOptions(8.5f).withStyle("Bold")));
        const char* modeNames[] = { "16 SOUNDS", "16 STEPS", "16 MUTES", "16 BEATS", "16 TUNINGS" };
        g.drawText("PAD " + juce::String(sel + 1) + ": " + beat.sounds[static_cast<size_t>(sel)].shortName + "  |  " + modeNames[padMode] +
                   (stepNow >= 0 ? "  ST:" + juce::String(stepNow + 1) : ""),
                   oled.getX() + 5, oled.getBottom() - 14, oled.getWidth() - 10, 12, juce::Justification::centredLeft);

        // Draw 16 Milky-White Backlit Translucent Pads (2 x 8)
        for (int i = 0; i < 16; ++i) {
            auto pr = getPadBounds(i);
            g.setColour(juce::Colour(0xffd6dde6));
            g.setFont(juce::Font(juce::FontOptions(11.0f).withStyle("Bold")));
            g.drawText(juce::String(i + 1), pr.getX(), pr.getY() - 16, pr.getWidth(), 14, juce::Justification::centred);

            bool flash = processor.padFlashCounters[static_cast<size_t>(i)].load(std::memory_order_relaxed) > 0;
            bool isMuted = processor.mutes[static_cast<size_t>(i)].load(std::memory_order_relaxed);
            bool stepLit = (padMode == ModeSteps) && beat.sounds[static_cast<size_t>(sel)].steps[static_cast<size_t>(i)] > 0;
            bool isPlayhead = (padMode == ModeSteps) && (stepNow == i);
            bool beatLit = (padMode == ModeBeats) && (i == processor.curBeatIdx.load());

            juce::Colour inner(0xffc6ffff), outer(0xffcfd8e2);
            if (isPlayhead) { inner = juce::Colour(0xffffffff); outer = juce::Colour(0xfff59e0b); }
            else if (flash || stepLit || beatLit) { inner = juce::Colour(0xffffffff); outer = juce::Colour(0xff29ccff); }
            else if ((padMode == ModeMutes || padMode == ModeSounds) && isMuted) { inner = juce::Colour(0xff8a94a2); outer = juce::Colour(0xff6b7482); }
            else if (padMode == ModeSteps && !stepLit) { inner = juce::Colour(0xffb5bec9); outer = juce::Colour(0xff9aa4b0); }

            juce::ColourGradient pg(inner, pr.getCentreX(), pr.getCentreY(), outer, static_cast<float>(pr.getX()), static_cast<float>(pr.getY()), true);
            g.setGradientFill(pg);
            g.fillRoundedRectangle(pr.toFloat(), 4.0f);

            bool isSelected = (padMode == ModeSounds && i == sel);
            g.setColour(isSelected ? juce::Colour(0xff24c6ff) : juce::Colour(0xff101318));
            g.drawRoundedRectangle(pr.toFloat(), 4.0f, isSelected ? 2.4f : 1.4f);

            // Subtle pad short label at bottom for quick DAW readability
            g.setColour(juce::Colour(0xff15222c).withAlpha(0.72f));
            g.setFont(juce::Font(juce::FontOptions(9.0f).withStyle("Bold")));
            juce::String sub = (padMode == ModeSteps) ? (stepLit ? "ON" : "") :
                               (padMode == ModeBeats) ? (i < 8 ? "BEAT " + juce::String(i + 1) : "") :
                               (padMode == ModeMutes) ? (isMuted ? "MUTE" : beat.sounds[static_cast<size_t>(i)].shortName) :
                               juce::String(beat.sounds[static_cast<size_t>(i)].shortName);
            g.drawText(sub, pr.getX(), pr.getBottom() - 18, pr.getWidth(), 14, juce::Justification::centred);
        }

        // Slider Captions
        g.setColour(juce::Colour(0xffcbd5e1));
        g.setFont(juce::Font(juce::FontOptions(9.5f).withStyle("Bold")));
        g.drawText("FX1 FLT", 56, 336, 58, 14, juce::Justification::centred);
        g.drawText("FX2 DRV", 132, 336, 58, 14, juce::Justification::centred);
    }

    void resized() override {
        placeKnob(kBpm,      652, 26);
        placeKnob(kSwing,    722, 26);
        placeKnob(kDistort,  808, 26);
        placeKnob(kCompress, 886, 26);
        placeKnob(kVolume,   964, 26);

        // 9 Sound Synthesis Knobs across row 1 & 2 inside upper synthesis panel
        placeKnob(sPitch,  62, 130);
        placeKnob(sDigMix, 144, 130);
        placeKnob(sCutoff, 236, 130);
        placeKnob(sRes,    318, 130);
        placeKnob(sHpf,    400, 130);
        placeKnob(sFb,     482, 130);
        placeKnob(sDecay,  564, 130);
        placeKnob(sLevel,  646, 130);
        placeKnob(sDub,    718, 130);

        // Mid Control Buttons
        btnBeats.setBounds(230,  334, 86, 28);
        btnSteps.setBounds(322,  334, 96, 28);
        btnSounds.setBounds(230, 368, 86, 28);
        btnMutes.setBounds(322,  368, 96, 28);
        btnTuning.setBounds(428, 334, 86, 28);
        btnRoll.setBounds(428,   368, 86, 28);
        btnDubOn.setBounds(524,  334, 86, 28);
        btnClear.setBounds(524,  368, 86, 28);
        btnSync.setBounds(620,   334, 156, 62);

        // Right Tower Transport (below OLED)
        btnRec.setBounds(810,  346, 68, 42);
        btnStop.setBounds(884, 346, 68, 42);
        btnPlay.setBounds(958, 346, 68, 42);

        // Vertical Real Time FX Sliders
        fx1Slider.setBounds(58,  356, 54, 272);
        fx2Slider.setBounds(134, 356, 54, 272);
    }

    void mouseDown(const juce::MouseEvent& e) override {
        for (int i = 0; i < 16; ++i) {
            auto pr = getPadBounds(i);
            if (pr.contains(e.getPosition())) {
                float vel = std::clamp(0.40f + static_cast<float>(e.y - pr.getY()) / static_cast<float>(pr.getHeight()) * 0.60f, 0.40f, 1.0f);
                handlePadClick(i, vel);
                return;
            }
        }
    }

private:
    struct KPair {
        juce::Slider slider;
        juce::Label label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att;
    };

    juce::Rectangle<int> getPadBounds(int i) const {
        int col = i % 8, row = i / 8;
        int x = 232 + col * 99;
        int y = (row == 0) ? 438 : 546;
        return { x, y, 86, 84 };
    }

    void addMasterKnob(KPair& k, const char* id, const char* title) {
        k.slider.setSliderStyle(juce::Slider::RotaryVerticalDrag);
        k.slider.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
        k.slider.setPopupDisplayEnabled(true, false, this);
        addAndMakeVisible(k.slider);
        k.label.setText(title, juce::dontSendNotification);
        k.label.setJustificationType(juce::Justification::centred);
        k.label.setFont(juce::Font(juce::FontOptions(9.0f).withStyle("Bold")));
        k.label.setColour(juce::Label::textColourId, juce::Colour(0xffcbd5e1));
        addAndMakeVisible(k.label);
        k.att = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(processor.apvts, id, k.slider);
    }

    void addSoundKnob(KPair& k, const char* title, double mn, double mx, std::function<void(float)> onChg) {
        k.slider.setSliderStyle(juce::Slider::RotaryVerticalDrag);
        k.slider.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
        k.slider.setRange(mn, mx, 0.005);
        k.slider.setPopupDisplayEnabled(true, false, this);
        k.slider.onValueChange = [this, &k, onChg] {
            if (!syncingKnobs) onChg(static_cast<float>(k.slider.getValue()));
        };
        addAndMakeVisible(k.slider);
        k.label.setText(title, juce::dontSendNotification);
        k.label.setJustificationType(juce::Justification::centred);
        k.label.setFont(juce::Font(juce::FontOptions(9.0f).withStyle("Bold")));
        k.label.setColour(juce::Label::textColourId, juce::Colour(0xffcbd5e1));
        addAndMakeVisible(k.label);
    }

    void placeKnob(KPair& k, int x, int y) {
        k.slider.setBounds(x, y, 58, 52);
        k.label.setBounds(x - 6, y + 50, 70, 14);
    }

    void syncSelectedSoundKnobs() {
        syncingKnobs = true;
        auto beat = processor.getBeatCopy();
        const auto& s = beat.sounds[static_cast<size_t>(processor.selectedPad.load())];
        sPitch.slider.setValue(s.pitch, juce::dontSendNotification);
        sDigMix.slider.setValue(s.digMix, juce::dontSendNotification);
        sCutoff.slider.setValue(s.cutoff, juce::dontSendNotification);
        sRes.slider.setValue(s.res, juce::dontSendNotification);
        sHpf.slider.setValue(s.hpf, juce::dontSendNotification);
        sFb.slider.setValue(s.feedback, juce::dontSendNotification);
        sDecay.slider.setValue(s.aDecay, juce::dontSendNotification);
        sLevel.slider.setValue(s.level, juce::dontSendNotification);
        sDub.slider.setValue(s.dubSend, juce::dontSendNotification);
        syncingKnobs = false;
    }

    void handlePadClick(int idx, float vel) {
        static constexpr int kScale[16] = { 0, 2, 3, 5, 7, 8, 10, 12, 14, 15, 17, 19, 20, 22, 24, 27 };
        if (padMode == ModeSounds) {
            processor.selectedPad.store(idx);
            processor.triggerPadFromUI(idx, vel, 0);
            syncSelectedSoundKnobs();
        } else if (padMode == ModeSteps) {
            processor.toggleStep(processor.selectedPad.load(), idx);
        } else if (padMode == ModeMutes) {
            processor.toggleMute(idx);
        } else if (padMode == ModeBeats) {
            if (idx < processor.getNumPrograms()) {
                processor.selectBeat(idx);
                syncSelectedSoundKnobs();
            }
        } else if (padMode == ModeTunings) {
            processor.triggerPadFromUI(processor.selectedPad.load(), vel, kScale[idx]);
        }
        repaint();
    }

    void updateButtonStates() {
        btnBeats.setToggleState(padMode == ModeBeats, juce::dontSendNotification);
        btnSteps.setToggleState(padMode == ModeSteps, juce::dontSendNotification);
        btnSounds.setToggleState(padMode == ModeSounds, juce::dontSendNotification);
        btnMutes.setToggleState(padMode == ModeMutes, juce::dontSendNotification);
        btnTuning.setToggleState(padMode == ModeTunings, juce::dontSendNotification);
        btnPlay.setToggleState(processor.playing.load(), juce::dontSendNotification);
    }

    void timerCallback() override {
        for (int i = 0; i < 16; ++i) {
            int c = processor.padFlashCounters[static_cast<size_t>(i)].load(std::memory_order_relaxed);
            if (c > 0) processor.padFlashCounters[static_cast<size_t>(i)].store(c - 1, std::memory_order_relaxed);
        }
        updateButtonStates();
        repaint();
    }

    TempestProcessor& processor;
    TempestKnobLNF lnf;
    PadMode padMode = ModeSounds;
    bool syncingKnobs = false;

    KPair kBpm, kSwing, kDistort, kCompress, kVolume;
    KPair sPitch, sDigMix, sCutoff, sRes, sHpf, sFb, sDecay, sLevel, sDub;
    juce::Slider fx1Slider, fx2Slider;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> fx1Att, fx2Att;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> dubAtt;

    juce::TextButton btnBeats{"16 Beats"}, btnSteps{"16 Time Steps"}, btnSounds{"16 Sounds"},
                     btnMutes{"16 Mutes"}, btnTuning{"16 Tunings"}, btnRoll{"Roll"},
                     btnDubOn{"Delay On"}, btnClear{"Erase Trk"}, btnSync{"ABLETON SYNC\n(BPM + PLAY)"},
                     btnRec{"NEXT BT"}, btnStop{"STOP"}, btnPlay{"PLAY"};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(TempestEditor)
};
