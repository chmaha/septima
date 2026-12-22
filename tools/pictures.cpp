#include "Editor.h"
#include "TempHome.h"

#include <initializer_list>
#include <utility>

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter();

namespace
{
std::unique_ptr<SeptimaProcessor> make (const juce::AudioChannelSet& speakers)
{
    std::unique_ptr<SeptimaProcessor> p (static_cast<SeptimaProcessor*> (createPluginFilter()));
    p->setNonRealtime (true);
    auto layout = p->getBusesLayout();
    layout.outputBuses.getReference (0) = speakers;
    p->setBusesLayout (layout);
    p->prepareToPlay (48000, 256);
    return p;
}

void set (SeptimaProcessor& p, std::initializer_list<std::pair<int, double>> values)
{
    for (const auto& [id, v] : values) p.parameter (id).setValueNotifyingHost (p.parameter (id).convertTo0to1 (float (v)));
}

void play (SeptimaProcessor& p)
{
    juce::Random random (3);
    juce::MidiBuffer midi;
    juce::AudioBuffer<float> b (p.getTotalNumOutputChannels(), 256);
    for (int n = 0; n < 200; ++n)
    {
        b.clear();
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < 256; ++i) b.setSample (c, i, 0.2f * (2 * random.nextFloat() - 1));
        p.processBlock (b, midi);
    }
}

void picture (SeptimaEditor& e, const juce::File& folder, const juce::String& name)
{
    e.refresh();
    const auto file = folder.getChildFile (name + ".png");
    file.deleteFile();
    juce::FileOutputStream s (file);
    juce::PNGImageFormat().writeImageToStream (e.createComponentSnapshot (e.getLocalBounds(), true, 2.0f), s);
}

struct Window
{
    explicit Window (SeptimaProcessor& p) : made (p.createEditor()), editor (*static_cast<SeptimaEditor*> (made.get())) { editor.setSize (SeptimaEditor::kWidth, SeptimaEditor::kHeight); }
    std::unique_ptr<juce::AudioProcessorEditor> made;
    SeptimaEditor& editor;
};
}

int main (int argc, char** argv)
{
    if (argc < 2) return 1;
    const juce::File out = juce::File::getCurrentWorkingDirectory().getChildFile (juce::String (argv[1]));
    out.createDirectory();
    const TempHome home;
    juce::ScopedJuceInitialiser_GUI gui;
    {
        auto p = make (juce::AudioChannelSet::stereo());
        p->load (p->bank().find ("Halls", "Large Hall"));
        Window w (*p);
        for (int i = 0; i < int (Skin::schemes().size()); ++i)
        {
            w.editor.skin.choose (i);
            picture (w.editor, out, juce::String (Skin::schemes()[std::size_t (i)].name).toLowerCase());
        }
        w.editor.skin.choose (Skin::kMidnight);
        p->tab = SeptimaProcessor::eqTab;
        set (*p, { { param::eqOn, 1 }, { param::lcOn, 1 }, { param::lcHz, 120 }, { param::loOn, 1 }, { param::loDb, -3 }, { param::hiOn, 1 }, { param::hiDb, 2.5 } });
        w.editor.showTab();
        picture (w.editor, out, "eq");
        p->tab = SeptimaProcessor::dynamicsTab;
        set (*p, { { param::duckOn, 1 }, { param::compOn, 1 }, { param::compThr, -36 } });
        play (*p);
        w.editor.showTab();
        picture (w.editor, out, "dynamics");
        p->tab = SeptimaProcessor::reverbTab;
        w.editor.showTab();
        for (auto* c : w.editor.getChildComponent (0)->getChildren())
            if (auto* bar = dynamic_cast<PresetBar*> (c)) bar->onClick();
        picture (w.editor, out, "browser");
    }
    {
        auto p = make (juce::AudioChannelSet::create7point1point4());
        p->load (p->bank().find ("Halls", "Large Hall"));
        p->tab = SeptimaProcessor::surroundTab;
        Window w (*p);
        picture (w.editor, out, "surround");
    }
    return 0;
}
