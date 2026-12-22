#pragma once

#include "Knob.h"

class TextButton final : public juce::Button
{
public:
    TextButton (Skin& s, const juce::String& label, bool filled) : Button (label), skin (s), fill (filled) { setButtonText (label); }
    void paintButton (juce::Graphics&, bool over, bool down) override;

private:
    Skin& skin;
    bool fill;
};

class CompareButton final : public juce::Button
{
public:
    explicit CompareButton (Skin& s) : Button ("Compare A and B"), skin (s) {}
    void paintButton (juce::Graphics&, bool over, bool down) override;
    void show (bool b)
    {
        if (b == onB) return;
        onB = b;
        repaint();
    }

private:
    Skin& skin;
    bool onB = false;
};

class AlgorithmSwitch final : public juce::Component, public juce::SettableTooltipClient
{
public:
    AlgorithmSwitch (SeptimaProcessor&, Skin&);
    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    bool keyPressed (const juce::KeyPress&) override;
    void focusGained (FocusChangeType) override { repaint(); }
    void focusLost (FocusChangeType) override { repaint(); }
    void refresh();

private:
    SeptimaProcessor& processor;
    Skin& skin;
    int shown = -1, over = -1;
    int segmentAt (juce::Point<int>) const;
    juce::Rectangle<float> segment (int) const;
};

class SectionTabs final : public juce::Component
{
public:
    SectionTabs (SeptimaProcessor&, Skin&);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    bool keyPressed (const juce::KeyPress&) override;
    void focusGained (FocusChangeType) override { repaint(); }
    void focusLost (FocusChangeType) override { repaint(); }
    std::function<void()> onChange;
    static constexpr int kRow = 34;

private:
    SeptimaProcessor& processor;
    Skin& skin;
    int over = -1;
    void pick (int);
};

class ParamSwitch final : public juce::Button
{
public:
    ParamSwitch (SeptimaProcessor&, Skin&, int id);
    void paintButton (juce::Graphics&, bool over, bool down) override;
    void clicked() override;
    void refresh();

private:
    SeptimaProcessor& processor;
    Skin& skin;
    int id;
    int shown = -1;
};

class ShapeSwitch final : public juce::Component, public juce::SettableTooltipClient
{
public:
    ShapeSwitch (SeptimaProcessor&, Skin&, int id, bool high);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void refresh();

private:
    SeptimaProcessor& processor;
    Skin& skin;
    int id;
    bool high;
    int shown = -1;
};

class ChoiceSwitch final : public juce::Component, public juce::SettableTooltipClient
{
public:
    ChoiceSwitch (SeptimaProcessor&, Skin&, int id, juce::StringArray labels);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void refresh();

private:
    SeptimaProcessor& processor;
    Skin& skin;
    int id;
    juce::StringArray labels;
    int shown = -1;
};

class ModeMenu final : public juce::Component, public juce::SettableTooltipClient
{
public:
    ModeMenu (SeptimaProcessor&, Skin&);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void refresh();

private:
    SeptimaProcessor& processor;
    Skin& skin;
    int shown = -1;
};

class SpeakerMap final : public juce::Component, public juce::SettableTooltipClient
{
public:
    SpeakerMap (SeptimaProcessor&, Skin&);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void refresh();
    std::function<void()> onPick;

private:
    struct Spot
    {
        juce::Point<float> at;
        int row;
        bool high;
    };
    SeptimaProcessor& processor;
    Skin& skin;
    std::vector<Spot> spots;
    int shownRow = -1, shownFlip = -1, shownCount = -1;
    void place();
};

class CutMeter final : public juce::Component
{
public:
    CutMeter (Skin& s, const std::atomic<float>& source) : skin (s), cut (source) { setTitle ("Gain reduction"); }
    void paint (juce::Graphics&) override;
    void refresh();

private:
    Skin& skin;
    const std::atomic<float>& cut;
    float shown = 0;
};

class SwatchButton final : public juce::Button
{
public:
    SwatchButton (Skin& s, int schemeIndex) : Button (schemeIndex < 0 ? "Colour scheme" : Skin::schemes()[std::size_t (schemeIndex)].name), skin (s), index (schemeIndex) {}
    void paintButton (juce::Graphics&, bool over, bool down) override;

private:
    Skin& skin;
    int index;
};

class PresetBar final : public juce::Button
{
public:
    PresetBar (SeptimaProcessor& p, Skin& s) : Button ("Choose preset"), processor (p), skin (s) {}
    void paintButton (juce::Graphics&, bool over, bool down) override;
    void refresh();

private:
    SeptimaProcessor& processor;
    Skin& skin;
    juce::String shown;
};

class RowList final : public juce::Component
{
public:
    RowList (Skin& s, int columnCount) : skin (s), columns (columnCount) { setWantsKeyboardFocus (false); }
    struct Row
    {
        juce::String text;
        int id;
    };
    std::function<void (int)> onChoose;
    void setRows (std::vector<Row> rows, int current, int width);
    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    juce::Rectangle<int> rowArea (int i) const;
    int count() const { return int (rows.size()); }

private:
    static constexpr int kRow = 36;
    Skin& skin;
    int columns, chosen = -1, over = -1;
    std::vector<Row> rows;
    int rowAt (juce::Point<int>) const;
};

class Browser final : public juce::Component
{
public:
    Browser (SeptimaProcessor&, Skin&);
    void open();
    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;
    std::function<void()> onClose;

    juce::TextEditor search, name;
    TextButton save, remove;
    RowList sections, list;

private:
    SeptimaProcessor& processor;
    Skin& skin;
    juce::Viewport sectionView, listView;
    juce::String section, message;
    juce::StringArray names;
    bool sure = false;
    void fill();
    void style (juce::TextEditor&, const juce::String& hint);
};

class Schemes final : public juce::Component
{
public:
    Schemes (Skin&, std::function<void()> changed);
    void paint (juce::Graphics&) override;
    std::vector<std::unique_ptr<SwatchButton>> buttons;

private:
    Skin& skin;
};

class NameButton final : public juce::Button
{
public:
    explicit NameButton (Skin& s) : Button ("About Septima"), skin (s) {}
    void paintButton (juce::Graphics&, bool over, bool down) override;

private:
    Skin& skin;
};

class About final : public juce::Component
{
public:
    explicit About (Skin&);
    void open();
    void paint (juce::Graphics&) override;
    bool keyPressed (const juce::KeyPress&) override;
    std::function<void()> onClose;

private:
    Skin& skin;
    std::vector<std::unique_ptr<TextButton>> links;
};

class SeptimaEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    static constexpr int kWidth = 1180, kHeight = 700, kStrip = 524;
    static constexpr int kSmall = 74, kTexture = 176, kEarly = 352, kDecay = 528, kDelay = 926;
    static constexpr int kDuck = 176, kComp = 700;
    static constexpr int kSurRow = 540, kSurBetween = 800, kSurSwitch = 980;
    static constexpr int kEq = 176, kBand = 68, kCut = 96, kLowCut = 262, kLow = 378, kMid = 602, kHigh = 826, kHighCut = 1052;

    explicit SeptimaEditor (SeptimaProcessor&);
    ~SeptimaEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void refresh();
    void showTab();

    Skin skin;

private:
    struct Stage final : juce::Component
    {
        explicit Stage (Skin& s) : skin (s) {}
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override { if (onPress) onPress(); }
        std::function<void()> onPress;
        Skin& skin;
        const int* tab = nullptr;
        const int* row = nullptr;
        std::function<bool()> surround;
    };

    SeptimaProcessor& processor;
    juce::LookAndFeel_V4 look;
    Stage stage;
    Dial dial;
    std::vector<std::unique_ptr<Knob>> knobs;
    PresetBar bar;
    TextButton previous, next;
    CompareButton compare;
    AlgorithmSwitch algorithms;
    SectionTabs tabs;
    std::vector<juce::Component*> reverbParts, eqParts, dynamicParts, surroundParts;
    std::array<std::vector<juce::Component*>, 6> rowParts;
    ModeMenu modes;
    SpeakerMap map;
    bool wasSurround = false;
    int shownRow = -1;
    std::vector<std::unique_ptr<ChoiceSwitch>> choices;
    CutMeter duckMeter, compMeter;
    std::vector<std::unique_ptr<ParamSwitch>> switches;
    std::vector<std::unique_ptr<ShapeSwitch>> shapes;
    SwatchButton colours;
    Browser browser;
    Schemes schemes;
    NameButton title;
    About about;
    juce::TooltipWindow tooltips { this, 900 };
    void step (int);
    void closePanels();
    void timerCallback() override { refresh(); }
    void recolour();

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SeptimaEditor)
};
