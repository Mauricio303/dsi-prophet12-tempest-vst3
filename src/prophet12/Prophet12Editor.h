#pragma once
#include <juce_gui_extra/juce_gui_extra.h>
#include "Prophet12Plugin.h"

class SequentialKnobLNF : public juce::LookAndFeel_V4 {
public:
    void drawRotarySlider(juce::Graphics& g, int x, int y, int w, int h,
                          float sliderPos, float startAngle, float endAngle,
                          juce::Slider&) override {
        auto bounds = juce::Rectangle<float>(static_cast<float>(x), static_cast<float>(y),
                                             static_cast<float>(w), static_cast<float>(h)).reduced(3.0f);
        float radius = std::min(bounds.getWidth(), bounds.getHeight()) * 0.5f;
        auto center = bounds.getCentre();
        float angle = startAngle + sliderPos * (endAngle - startAngle);

        // Radial Sequential tick marks (11 ticks)
        for (int i = 0; i < 11; ++i) {
            float ta = startAngle + (static_cast<float>(i) / 10.0f) * (endAngle - startAngle) - juce::MathConstants<float>::halfPi;
            float r1 = radius * 0.80f;
            float r2 = radius * ((i == 0 || i == 5 || i == 10) ? 1.0f : 0.92f);
            g.setColour(juce::Colours::white.withAlpha((i == 0 || i == 5 || i == 10) ? 0.80f : 0.40f));
            g.drawLine(center.x + std::cos(ta) * r1, center.y + std::sin(ta) * r1,
                       center.x + std::cos(ta) * r2, center.y + std::sin(ta) * r2, 1.1f);
        }

        float kr = radius * 0.72f;
        juce::ColourGradient capGrad(juce::Colour(0xff3e434d), center.x - kr * 0.4f, center.y - kr * 0.4f,
                                     juce::Colour(0xff101216), center.x + kr * 0.6f, center.y + kr * 0.6f, true);
        g.setGradientFill(capGrad);
        g.fillEllipse(center.x - kr, center.y - kr, kr * 2.0f, kr * 2.0f);
        g.setColour(juce::Colour(0xff060709));
        g.drawEllipse(center.x - kr, center.y - kr, kr * 2.0f, kr * 2.0f, 1.5f);

        // White pointer line
        float pa = angle - juce::MathConstants<float>::halfPi;
        g.setColour(juce::Colours::white);
        g.drawLine(center.x + std::cos(pa) * (kr * 0.25f), center.y + std::sin(pa) * (kr * 0.25f),
                   center.x + std::cos(pa) * (kr * 0.88f), center.y + std::sin(pa) * (kr * 0.88f), 2.2f);
    }
};

class Prophet12Editor : public juce::AudioProcessorEditor, private juce::Timer {
public:
    explicit Prophet12Editor(Prophet12Processor& p)
        : AudioProcessorEditor(&p), processor(p),
          keyboard(p.keyboardState, juce::MidiKeyboardComponent::horizontalKeyboard)
    {
        setLookAndFeel(&lnf);
        setSize(1080, 620);

        // Preset selector (all 112 Guy J presets)
        const auto& presets = p12::getFactoryPresets();
        for (int i = 0; i < static_cast<int>(presets.size()); ++i) {
            const auto& pr = presets[static_cast<size_t>(i)];
            presetBox.addItem("B" + juce::String(pr.bank) + " P" + juce::String(i + 1) + " - " + pr.name, i + 1);
        }
        presetBox.setColour(juce::ComboBox::backgroundColourId, juce::Colour(0xff14171d));
        presetBox.setColour(juce::ComboBox::textColourId, juce::Colours::white);
        presetBox.setColour(juce::ComboBox::outlineColourId, juce::Colour(0xff3a404b));
        presetBox.onChange = [this] {
            int idx = presetBox.getSelectedItemIndex();
            if (idx >= 0 && idx != processor.currentPresetIndex.load()) {
                processor.applyPreset(idx);
            }
        };
        addAndMakeVisible(presetBox);

        auto styleBtn = [](juce::TextButton& b, juce::Colour bg = juce::Colour(0xff262a33)) {
            b.setColour(juce::TextButton::buttonColourId, bg);
            b.setColour(juce::TextButton::buttonOnColourId, juce::Colour(0xffd93529));
            b.setColour(juce::TextButton::textColourOffId, juce::Colours::white);
        };
        styleBtn(btnPrev);
        styleBtn(btnNext);
        styleBtn(btnOblivion, juce::Colour(0xff3a1d1d));
        styleBtn(btnSecret, juce::Colour(0xff3a1d1d));
        styleBtn(btnPlacebo, juce::Colour(0xff3a1d1d));
        styleBtn(btnPanic, juce::Colour(0xff4c1818));
        styleBtn(btnPole4, juce::Colour(0xff2b303a));

        btnPrev.onClick = [this] { stepPreset(-1); };
        btnNext.onClick = [this] { stepPreset(1); };
        btnOblivion.onClick = [this] { cycleKitPrefix("Oblivion:"); };
        btnSecret.onClick   = [this] { cycleKitPrefix("Secret:"); };
        btnPlacebo.onClick  = [this] { cycleKitPrefix("Placebo:"); };
        btnPanic.onClick    = [this] { processor.panicAllNotesOff(); };

        btnPole4.setClickingTogglesState(true);
        pole4Att = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(processor.apvts, "pole4", btnPole4);

        addAndMakeVisible(btnPrev);
        addAndMakeVisible(btnNext);
        addAndMakeVisible(btnOblivion);
        addAndMakeVisible(btnSecret);
        addAndMakeVisible(btnPlacebo);
        addAndMakeVisible(btnPanic);
        addAndMakeVisible(btnPole4);

        // Add all rotary synthesis knobs grouped cleanly across hardware sections
        addKnob("osc1Shape", "OSC 1");
        addKnob("osc2Shape", "OSC 2");
        addKnob("subOct",    "SUB OCT");
        addKnob("fmAmt",     "FM AMT");

        addKnob("girth",      "GIRTH");
        addKnob("air",        "AIR");
        addKnob("drive",      "DRIVE");
        addKnob("decimation", "HACK");

        addKnob("lpfFreq",   "CUTOFF");
        addKnob("lpfRes",    "RES");
        addKnob("lpfEnvAmt", "ENV AMT");
        addKnob("hpfFreq",   "HPF");

        addKnob("fA", "FLT ATK");
        addKnob("fD", "FLT DEC");
        addKnob("fS", "FLT SUS");
        addKnob("fR", "FLT REL");

        addKnob("vA", "AMP ATK");
        addKnob("vD", "AMP DEC");
        addKnob("vS", "AMP SUS");
        addKnob("vR", "AMP REL");

        addKnob("delTime",   "DEL TIME");
        addKnob("delMix",    "DEL MIX");
        addKnob("delFb",     "DEL FB");
        addKnob("fbAmt",     "FEEDBACK");
        addKnob("panSpread", "SPREAD");
        addKnob("distortion","DISTORT");
        addKnob("masterVol", "VOLUME");

        keyboard.setKeyWidth(24.0f);
        keyboard.setLowestVisibleKey(36);
        addAndMakeVisible(keyboard);

        presetBox.setSelectedItemIndex(processor.currentPresetIndex.load(), juce::dontSendNotification);
        startTimerHz(25);
    }

    ~Prophet12Editor() override {
        stopTimer();
        setLookAndFeel(nullptr);
    }

    void paint(juce::Graphics& g) override {
        auto r = getLocalBounds();
        // Charcoal anodized chassis
        g.setGradientFill(juce::ColourGradient(juce::Colour(0xff23262d), 0, 0,
                                               juce::Colour(0xff13151a), 0, static_cast<float>(r.getHeight()), false));
        g.fillAll();

        // Rich American Walnut End Cheeks
        auto drawWood = [&](juce::Rectangle<int> wb) {
            juce::ColourGradient wg(juce::Colour(0xff6b2e16), static_cast<float>(wb.getX()), 0,
                                    juce::Colour(0xff351408), static_cast<float>(wb.getRight()), 0, false);
            g.setGradientFill(wg);
            g.fillRect(wb);
            g.setColour(juce::Colours::black.withAlpha(0.55f));
            g.drawRect(wb, 1);
        };
        drawWood(r.removeFromLeft(30));
        drawWood(r.removeFromRight(30));

        // Top Branding Strip
        g.setColour(juce::Colour(0xffd8dee8));
        g.setFont(juce::Font(juce::FontOptions(13.0f).withStyle("Bold")));
        g.drawText("DAVE SMITH INSTRUMENTS  |  SEQUENTIAL", 44, 12, 340, 20, juce::Justification::centredLeft);

        g.setColour(juce::Colours::white);
        g.setFont(juce::Font(juce::FontOptions(24.0f).withStyle("Bold")));
        g.drawText("prophet", 848, 8, 118, 28, juce::Justification::centredRight);
        g.setColour(juce::Colour(0xffe6392e));
        g.setFont(juce::Font(juce::FontOptions(26.0f).withStyle("Bold")));
        g.drawText("12", 968, 7, 46, 28, juce::Justification::centredLeft);

        // 12-Voice LED Matrix
        int mask = processor.activeVoiceMask.load(std::memory_order_relaxed);
        for (int i = 0; i < 12; ++i) {
            bool on = (mask & (1 << i)) != 0;
            float lx = 646.0f + static_cast<float>(i) * 14.0f;
            float ly = 19.0f;
            g.setColour(on ? juce::Colour(0xffff453a) : juce::Colour(0xff2e1414));
            g.fillEllipse(lx, ly, 8.0f, 8.0f);
            if (on) {
                g.setColour(juce::Colour(0xffff453a).withAlpha(0.35f));
                g.fillEllipse(lx - 2.0f, ly - 2.0f, 12.0f, 12.0f);
            }
        }

        // Sequential Red Section Header Bars
        auto drawSec = [&](int x, int y, int w, int h, const juce::String& title) {
            g.setColour(juce::Colour(0xff101216).withAlpha(0.55f));
            g.fillRoundedRectangle(static_cast<float>(x), static_cast<float>(y), static_cast<float>(w), static_cast<float>(h), 5.0f);
            g.setColour(juce::Colours::white.withAlpha(0.08f));
            g.drawRoundedRectangle(static_cast<float>(x), static_cast<float>(y), static_cast<float>(w), static_cast<float>(h), 5.0f, 1.0f);
            g.setColour(juce::Colour(0xffc92c22));
            g.fillRoundedRectangle(static_cast<float>(x), static_cast<float>(y), static_cast<float>(w), 17.0f, 4.0f);
            g.setColour(juce::Colours::white);
            g.setFont(juce::Font(juce::FontOptions(9.5f).withStyle("Bold")));
            g.drawText(title, x + 8, y, w - 16, 17, juce::Justification::centredLeft);
        };

        drawSec(44,  44, 300, 126, "OSCILLATORS (4 + SUB + FM)");
        drawSec(354, 44, 372, 126, "OLED DISPLAY & GUY J PRESETS (112)");
        drawSec(736, 44, 300, 126, "CHARACTER (GIRTH / AIR / DRIVE / HACK)");

        drawSec(44,  180, 340, 134, "CURTIS LOW-PASS & HIGH-PASS FILTERS");
        drawSec(394, 180, 316, 134, "FILTER ENVELOPE");
        drawSec(720, 180, 316, 134, "VCA AMP ENVELOPE");

        drawSec(44,  324, 992, 132, "4-TAP DELAY  |  TUNED FEEDBACK  |  SPREAD  |  MASTER DISTORTION & OUTPUT");

        // Central Monochrome OLED Screen + Live Oscilloscope
        juce::Rectangle<int> oled(366, 68, 348, 56);
        g.setColour(juce::Colour(0xff05090d));
        g.fillRoundedRectangle(oled.toFloat(), 4.0f);
        g.setColour(juce::Colour(0xff2a3846));
        g.drawRoundedRectangle(oled.toFloat(), 4.0f, 1.2f);

        const auto& presets = p12::getFactoryPresets();
        int idx = std::clamp(processor.currentPresetIndex.load(), 0, static_cast<int>(presets.size()) - 1);
        const auto& pr = presets[static_cast<size_t>(idx)];
        g.setColour(juce::Colour(0xff9ee8ff));
        g.setFont(juce::Font(juce::FontOptions(10.0f).withStyle("Bold")));
        g.drawText("BANK " + juce::String(pr.bank) + "  |  P" + juce::String(idx + 1) + " / " + juce::String(presets.size()),
                   oled.getX() + 8, oled.getY() + 4, 200, 14, juce::Justification::centredLeft);
        g.setColour(juce::Colours::white);
        g.setFont(juce::Font(juce::FontOptions(14.0f).withStyle("Bold")));
        g.drawText(pr.name, oled.getX() + 8, oled.getY() + 19, 210, 18, juce::Justification::centredLeft);
        g.setColour(juce::Colour(0xff7ca4bd));
        g.setFont(juce::Font(juce::FontOptions(9.0f)));
        g.drawText(juce::String(pr.notes).substring(0, 56), oled.getX() + 8, oled.getY() + 38, 332, 14, juce::Justification::centredLeft);

        // Live Oscilloscope waveform on right half of OLED
        juce::Path scopePath;
        float sx = static_cast<float>(oled.getX() + 220);
        float sy = static_cast<float>(oled.getY() + 24);
        float sw = 118.0f;
        for (int i = 0; i < Prophet12Processor::kScopeSize; ++i) {
            float sample = processor.scopeBuffer[static_cast<size_t>(i)].load(std::memory_order_relaxed);
            float px = sx + (static_cast<float>(i) / static_cast<float>(Prophet12Processor::kScopeSize - 1)) * sw;
            float py = sy - std::clamp(sample, -1.0f, 1.0f) * 16.0f;
            if (i == 0) scopePath.startNewSubPath(px, py);
            else scopePath.lineTo(px, py);
        }
        g.setColour(juce::Colour(0xff6ee7ff));
        g.strokePath(scopePath, juce::PathStrokeType(1.4f));
    }

    void resized() override {
        presetBox.setBounds(366, 130, 270, 26);
        btnPrev.setBounds(642, 130, 34, 26);
        btnNext.setBounds(680, 130, 34, 26);

        // Oscillators row (4 knobs)
        layoutRow({0, 1, 2, 3}, 52, 72, 71);
        // Character row (4 knobs)
        layoutRow({4, 5, 6, 7}, 744, 72, 71);

        // Filters row (4 knobs + 4-Pole toggle)
        layoutRow({8, 9, 10, 11}, 52, 208, 66);
        btnPole4.setBounds(318, 224, 56, 32);

        // Filter Env (4 knobs)
        layoutRow({12, 13, 14, 15}, 404, 208, 74);
        // VCA Amp Env (4 knobs)
        layoutRow({16, 17, 18, 19}, 730, 208, 74);

        // Bottom Effects + Master + Kit Quick Buttons
        layoutRow({20, 21, 22, 23, 24, 25, 26}, 56, 352, 86);

        btnOblivion.setBounds(678, 358, 114, 28);
        btnSecret.setBounds(798, 358, 114, 28);
        btnPlacebo.setBounds(918, 358, 106, 28);
        btnPanic.setBounds(678, 398, 346, 28);

        keyboard.setBounds(44, 468, 992, 136);
    }

private:
    struct KnobItem {
        std::unique_ptr<juce::Slider> slider;
        std::unique_ptr<juce::Label> label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att;
    };

    void addKnob(const char* paramID, const char* title) {
        auto item = std::make_unique<KnobItem>();
        item->slider = std::make_unique<juce::Slider>(juce::Slider::RotaryVerticalDrag, juce::Slider::NoTextBox);
        item->slider->setPopupDisplayEnabled(true, false, this);
        addAndMakeVisible(*item->slider);

        item->label = std::make_unique<juce::Label>("", title);
        item->label->setJustificationType(juce::Justification::centred);
        item->label->setFont(juce::Font(juce::FontOptions(9.5f).withStyle("Bold")));
        item->label->setColour(juce::Label::textColourId, juce::Colour(0xffcbd5e1));
        addAndMakeVisible(*item->label);

        item->att = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(processor.apvts, paramID, *item->slider);
        knobs.push_back(std::move(item));
    }

    void layoutRow(std::initializer_list<size_t> indices, int startX, int y, int spacing) {
        int x = startX;
        for (size_t idx : indices) {
            if (idx < knobs.size()) {
                knobs[idx]->slider->setBounds(x, y, 60, 60);
                knobs[idx]->label->setBounds(x - 4, y + 60, 68, 16);
            }
            x += spacing;
        }
    }

    void stepPreset(int delta) {
        int total = static_cast<int>(p12::getFactoryPresets().size());
        int next = (processor.currentPresetIndex.load() + delta + total) % total;
        processor.applyPreset(next);
        presetBox.setSelectedItemIndex(next, juce::dontSendNotification);
    }

    void cycleKitPrefix(const juce::String& prefix) {
        const auto& presets = p12::getFactoryPresets();
        std::vector<int> matches;
        for (int i = 0; i < static_cast<int>(presets.size()); ++i)
            if (juce::String(presets[static_cast<size_t>(i)].name).startsWith(prefix)) matches.push_back(i);
        if (matches.empty()) return;
        int cur = processor.currentPresetIndex.load();
        int next = matches[0];
        for (size_t k = 0; k < matches.size(); ++k) {
            if (matches[k] == cur) { next = matches[(k + 1) % matches.size()]; break; }
        }
        processor.applyPreset(next);
        presetBox.setSelectedItemIndex(next, juce::dontSendNotification);
    }

    void timerCallback() override {
        int cur = processor.currentPresetIndex.load();
        if (presetBox.getSelectedItemIndex() != cur)
            presetBox.setSelectedItemIndex(cur, juce::dontSendNotification);
        repaint(364, 16, 480, 114);
    }

    Prophet12Processor& processor;
    SequentialKnobLNF lnf;
    juce::ComboBox presetBox;
    juce::TextButton btnPrev{"<"}, btnNext{">"}, btnOblivion{"In Oblivion (12)"},
                     btnSecret{"Secret Serv1ce (12)"}, btnPlacebo{"Placebo (12)"},
                     btnPanic{"ALL NOTES OFF (PANIC)"}, btnPole4{"4-POLE"};
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> pole4Att;
    std::vector<std::unique_ptr<KnobItem>> knobs;
    juce::MidiKeyboardComponent keyboard;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Prophet12Editor)
};
