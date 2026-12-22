#pragma once

#include "Processor.h"
#include "Skin.h"

class Knob : public juce::Component, public juce::SettableTooltipClient
{
public:
    enum class Kind { large, small };

    Knob (SeptimaProcessor&, Skin&, int id, Kind);
    virtual void refresh();
    void paint (juce::Graphics&) override;
    bool hitTest (int, int) override { return ! idle; }
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    bool keyPressed (const juce::KeyPress&) override;
    void focusGained (FocusChangeType) override { repaint(); }
    void focusLost (FocusChangeType) override { repaint(); }
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;
    void typeValue();
    int parameterId() const { return id; }
    std::function<void()> onTouch;

protected:
    SeptimaProcessor& processor;
    Skin& skin;
    int id;
    Kind kind;
    float shown = -1;
    bool idle = false;
    virtual juce::Rectangle<int> valueArea() const;
    virtual float travel() const { return 190.0f; }
    juce::RangedAudioParameter& parameter() const { return processor.parameter (id); }
    void drawFocus (juce::Graphics&);

private:
    float position = 0, lastY = 0;
    bool resetting = false;
    bool dragging = false, moved = false;
    std::unique_ptr<juce::TextEditor> editor;
    void nudge (int direction, bool coarse);
    void setOnce (float normalised);
    void closeEditor (bool keep);
};

class Dial final : public Knob
{
public:
    Dial (SeptimaProcessor&, Skin&);
    void refresh() override;
    void paint (juce::Graphics&) override;
    bool hitTest (int, int) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    int ringAt (juce::Point<float>) const;

    static constexpr int kRings = 7;
    static constexpr std::array<double, kRings> kHz { 63, 125, 250, 500, 1000, 4000, 10000 };

private:
    std::array<double, kRings> seconds {};
    int hovered = -1;
    reverb::Algorithm algorithm = reverb::Algorithm::v1;
    juce::Rectangle<int> valueArea() const override;
    float travel() const override { return 300.0f; }
    float unit() const { return float (getWidth()) / 400.0f; }
};

namespace draw
{
void arc (juce::Graphics&, juce::Point<float> centre, float radius, float from, float to, juce::Colour, float width);
juce::Point<float> onArc (juce::Point<float> centre, float radius, float position);
void face (juce::Graphics&, juce::Point<float> centre, float radius, const Scheme&, float drop);
}
