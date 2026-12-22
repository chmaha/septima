#include "Editor.h"
#include "TestSignal.h"

#include <cstdio>
#include <cstdlib>

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter();

namespace
{
int failures = 0;

void check (bool ok, const juce::String& what)
{
    std::printf ("%s  %s\n", ok ? "ok  " : "FAIL", what.toRawUTF8());
    failures += ok ? 0 : 1;
}

double loudness (const juce::AudioBuffer<float>& b, int from, int n)
{
    double e = 1e-20;
    for (int c = 0; c < 2; ++c)
        for (int i = from; i < from + n; ++i) e += double (b.getSample (c, i)) * b.getSample (c, i);
    return 10 * std::log10 (e / (2 * n));
}

juce::AudioBuffer<float> noise (int n, int on)
{
    juce::Random r (3);
    juce::AudioBuffer<float> b (2, n);
    b.clear();
    for (int c = 0; c < 2; ++c)
        for (int i = 0; i < on; ++i) b.setSample (c, i, 0.2f * (2 * r.nextFloat() - 1));
    return b;
}

void play (SeptimaProcessor& p, juce::AudioBuffer<float>& b, int block)
{
    juce::MidiBuffer midi;
    for (int at = 0; at < b.getNumSamples(); at += block)
    {
        juce::AudioBuffer<float> part (b.getArrayOfWritePointers(), 2, at, juce::jmin (block, b.getNumSamples() - at));
        p.processBlock (part, midi);
    }
}

void set (SeptimaProcessor& p, int id, double v) { p.parameter (id).setValueNotifyingHost (p.parameter (id).convertTo0to1 (float (v))); }

void shot (SeptimaEditor& e, const juce::File& f)
{
    e.refresh();
    auto image = e.createComponentSnapshot (e.getLocalBounds(), true, 1.0f);
    f.deleteFile();
    juce::FileOutputStream s (f);
    juce::PNGImageFormat().writeImageToStream (image, s);
}
}

int main (int argc, char** argv)
{
    const auto home = juce::File::createTempFile ("septima");
    home.createDirectory();
   #if ! JUCE_WINDOWS
    setenv ("HOME", home.getFullPathName().toRawUTF8(), 1);
    setenv ("CFFIXED_USER_HOME", home.getFullPathName().toRawUTF8(), 1);
    setenv ("XDG_CONFIG_HOME", home.getChildFile (".config").getFullPathName().toRawUTF8(), 1);
   #endif
    {
        juce::ScopedJuceInitialiser_GUI gui;
        std::unique_ptr<SeptimaProcessor> p (static_cast<SeptimaProcessor*> (createPluginFilter()));
        p->setNonRealtime (true);
        const auto& all = p->bank().all();
        check (all.size() == 221, "221 presets, found " + juce::String (int (all.size())));

        for (int i = 0; i < param::count; ++i)
        {
            const auto& s = param::spec (i);
            bool good = true;
            for (int k = 0; k <= 40; ++k)
            {
                auto& q = p->parameter (i);
                const double v = q.convertFrom0to1 (float (k) / 40);
                const double back = param::parse (i, param::text (i, v));
                good = good && v >= s.lo - 1e-3 && v <= s.hi * (s.hi > 0 ? 1.0001 : 1) + 1e-3 && std::abs (back - v) <= juce::jmax (0.6 * s.step, 0.051 * std::abs (v), 0.006);
            }
            if (! good) check (false, juce::String (s.name) + " text and value agree");
        }
        check (true, "value text checked for all controls");

        if (argc > 1 && juce::String (argv[1]) == "levels")
        {
            const int part = argc > 3 ? std::atoi (argv[2]) : 0, parts = argc > 3 ? std::atoi (argv[3]) : 1;
            for (int i = part; i < int (all.size()); i += parts)
            {
                p->load (i);
                set (*p, param::mix, 100);
                p->prepareToPlay (48000, 256);
                const auto [white, pink] = wetLevels ([&] (juce::AudioBuffer<float>& b) { play (*p, b, 256); });
                std::printf ("%s\t%.2f\t%.2f\n", all[std::size_t (i)].name.toRawUTF8(), white, pink);
            }
            p.reset();
            home.deleteRecursively();
            return 0;
        }

        int wrong = 0;
        for (std::size_t i = 0; i < all.size(); ++i)
        {
            p->load (int (i));
            wrong += p->edited() || p->algorithm() != all[i].algorithm || p->preset() != all[i].name;
            for (int k = 0; k < param::kPresetValues; ++k) wrong += std::abs (p->value (k) - all[i].values[std::size_t (k)]) > 2e-4 * juce::jmax (1.0, std::abs (all[i].values[std::size_t (k)]));
        }
        check (wrong == 0, "every preset loads exactly, " + juce::String (wrong) + " wrong values");

        p->load (p->bank().find ("Halls", "Large Hall"));
        const double time = p->value (param::rt);
        p->choose (reverb::Algorithm::v2);
        check (p->algorithm() == reverb::Algorithm::v2 && juce::approximatelyEqual (p->value (param::rt), time) && p->edited() && p->preset() == "Large Hall", "choosing V2 keeps every setting and shows as edited");
        p->choose (reverb::Algorithm::v1);
        check (! p->edited(), "choosing the preset's own algorithm again is not an edit");

        const int v2 = p->bank().find ("Moving Halls", "Moving Large Hall");
        p->load (v2);
        set (*p, param::rt, 3.3);
        check (p->edited(), "a changed preset shows as edited");
        juce::MemoryBlock state;
        p->getStateInformation (state);
        SeptimaProcessor other;
        other.setStateInformation (state.getData(), int (state.getSize()));
        check (other.algorithm() == reverb::Algorithm::v2 && std::abs (other.value (param::rt) - 3.3) < 1e-3 && other.preset() == "Moving Large Hall" && other.edited(), "a saved project comes back with preset, algorithm and changes");
        other.setStateInformation ("rubbish", 7);
        check (std::abs (other.value (param::rt) - 3.3) < 1e-3, "a damaged project state is ignored");

        check (p->saveAs ("My\tHall").isEmpty(), "a preset saves");
        PresetBank again;
        const int mine = again.find (PresetBank::kUser, "My Hall");
        check (mine >= 0 && again.all()[std::size_t (juce::jmax (0, mine))].algorithm == reverb::Algorithm::v2, "the saved preset is read back and keeps its algorithm");
        check (again.remove (mine).isEmpty() && PresetBank().find (PresetBank::kUser, "My Hall") < 0, "the saved preset can be deleted");

        p->load (0);
        const double first = p->value (param::rt);
        p->swapSlots();
        set (*p, param::rt, 9);
        p->swapSlots();
        const bool a = std::abs (p->value (param::rt) - first) < 1e-3;
        p->swapSlots();
        check (a && std::abs (p->value (param::rt) - 9) < 1e-3, "A and B hold separate sounds");

        for (const double rate : { 44100.0, 96000.0 })
        {
            p->load (p->bank().find ("Halls", "Large Hall"));
            set (*p, param::mix, 100);
            p->prepareToPlay (rate, 256);
            auto b = noise (int (rate * 3), int (rate * 0.5));
            play (*p, b, 256);
            const double fall = loudness (b, int (rate * 0.8), int (rate * 0.2)) - loudness (b, int (rate * 1.8), int (rate * 0.2));
            check (fall > 20 && fall < 36, "reverb dies away at " + juce::String (rate) + " Hz, " + juce::String (60 / fall, 2) + " s");
        }
        set (*p, param::mix, 0);
        p->prepareToPlay (48000, 256);
        auto b = noise (48000, 48000);
        const auto same = noise (48000, 48000);
        play (*p, b, 300);
        double off = 0;
        for (int i = 0; i < 48000; ++i) off = juce::jmax (off, double (std::abs (b.getSample (0, i) - same.getSample (0, i))));
        check (off < 1e-5, "mix at 0 passes the input untouched");
        {
            const auto at = [&] (double mix) {
                set (*p, param::mix, mix);
                p->prepareToPlay (48000, 256);
                auto x = noise (24000, 24000);
                play (*p, x, 256);
                return x;
            };
            const auto full = at (100), half = at (50), low = at (35), high = at (75);
            double worst = 0;
            for (int i = 0; i < 24000; ++i)
            {
                const double d = same.getSample (0, i), w = full.getSample (0, i);
                worst = std::max ({ worst, std::abs (half.getSample (0, i) - d - w), std::abs (low.getSample (0, i) - d - std::pow (0.7, 1.5) * w), std::abs (high.getSample (0, i) - std::pow (0.5, 1.5) * d - w) });
            }
            const bool sound = std::isfinite (full.getRMSLevel (0, 0, 24000)) && full.getRMSLevel (0, 0, 24000) > 1e-3f;
            check (sound && worst < 1e-4, "mix follows its curve at 35, 50, 75 and 100");
        }
        set (*p, param::mix, 40);
        bool finite = true;
        float peak = 0;
        for (int k = 0; k < 60; ++k)
        {
            p->load ((k * 37) % int (all.size()));
            auto c = noise (9600, 9600);
            play (*p, c, 128);
            peak = juce::jmax (peak, c.getMagnitude (0, 9600));
            for (int i = 0; i < 9600; ++i) finite = finite && std::isfinite (c.getSample (0, i));
        }
        check (finite && peak < 3, "60 preset changes while playing, peak " + juce::String (peak, 2));

        // Window
        std::unique_ptr<juce::AudioProcessorEditor> made (p->createEditor());
        auto& e = *static_cast<SeptimaEditor*> (made.get());
        check (e.getWidth() == SeptimaEditor::kWidth * 17 / 20 && e.getHeight() == SeptimaEditor::kHeight * 17 / 20, "the window opens at 85 % size");
        e.setSize (SeptimaEditor::kWidth, SeptimaEditor::kHeight);
        p->load (p->bank().find ("Halls", "Large Hall"));
        set (*p, param::mix, 35);
        const juce::File out (argc > 1 ? juce::String (argv[1]) : home.getFullPathName());
        shot (e, out.getChildFile ("main.png"));
        auto* stage = e.getChildComponent (0);
        const auto find = [&] (const juce::String& title) -> juce::Component* {
            for (auto* c : stage->getChildren())
                if (c->getTitle() == title || c->getName() == title) return c;
            return nullptr;
        };
        {
            auto* title = dynamic_cast<NameButton*> (find ("About Septima"));
            About* about = nullptr;
            for (auto* c : stage->getChildren())
                if (auto* a = dynamic_cast<About*> (c)) about = a;
            bool good = title != nullptr && about != nullptr && ! about->isVisible();
            if (good)
            {
                title->onClick();
                good = about->isVisible() && stage->getLocalBounds().contains (about->getBounds()) && about->getNumChildComponents() == 4;
                shot (e, out.getChildFile ("about.png"));
                const int scheme = e.skin.chosen();
                e.skin.choose (0);
                shot (e, out.getChildFile ("about-light.png"));
                e.skin.choose (scheme);
                about->keyPressed (juce::KeyPress (juce::KeyPress::escapeKey));
                good = good && ! about->isVisible();
                title->onClick();
                title->onClick();
                good = good && ! about->isVisible();
            }
            check (good, "the name opens the About panel, and Escape or a second click closes it");
        }
        int stuck = 0, dragged = 0;
        const auto source = juce::Desktop::getInstance().getMainMouseSource();
        const auto at = [&] (juce::Component& c, juce::Point<float> from, juce::Point<float> now, bool moved, int clicks = 1) { return juce::MouseEvent (source, now, juce::ModifierKeys::leftButtonModifier, 0, 0, 0, 0, 0, &c, &c, juce::Time(), from, juce::Time(), clicks, moved); };
        int knobs = 0;
        for (auto* c : stage->getChildren())
            if (auto* k = dynamic_cast<Knob*> (c))
            {
                ++knobs;
                const auto before = p->value (k->parameterId());
                std::array<double, param::count> others {};
                for (int i = 0; i < param::count; ++i) others[std::size_t (i)] = p->value (i);
                const float up = p->parameter (k->parameterId()).getValue() > 0.5f ? 60.0f : -60.0f;
                const juce::Point<float> s { 40, 40 };
                k->mouseDown (at (*k, s, s, false));
                k->mouseDrag (at (*k, s, s.translated (0, up), true));
                k->mouseUp (at (*k, s, s.translated (0, up), true));
                const bool changed = ! juce::approximatelyEqual (before, p->value (k->parameterId()));
                for (int i = 0; i < param::count; ++i)
                    if (i != k->parameterId() && ! juce::approximatelyEqual (others[std::size_t (i)], p->value (i))
                        && ! (k->parameterId() >= param::lcHz && k->parameterId() <= param::hcHz && (i == param::eqOn || i == param::lcOn || i == param::loOn || i == param::midOn || i == param::hiOn || i == param::hcOn)))
                    {
                        ++dragged;
                        std::printf ("   turning %s also moved %s\n", k->getTitle().toRawUTF8(), param::spec (i).name);
                    }
                k->mouseDoubleClick (at (*k, s, s, false, 2));
                if (! changed || std::abs (p->value (k->parameterId()) - before) > 1e-3 * juce::jmax (1.0, std::abs (before))) { ++stuck; std::printf ("   %s\n", k->getTitle().toRawUTF8()); }
            }
        check (knobs == 62 && stuck == 0, juce::String (knobs) + " knobs turn and return on double click");
        check (dragged == 0, "turning a knob changes nothing else");
        for (const auto id : { param::eqOn, param::loOn, param::midOn }) set (*p, id, 0);
        for (auto* c : stage->getChildren())
            if (auto* k = dynamic_cast<Knob*> (c); k != nullptr && k->parameterId() == param::loHz)
            {
                const juce::Point<float> s { 40, 40 };
                k->mouseDown (at (*k, s, s, false));
                k->mouseDrag (at (*k, s, s.translated (0, -20), true));
                k->mouseUp (at (*k, s, s.translated (0, -20), true));
            }
        check (p->value (param::eqOn) > 0.5 && p->value (param::loOn) > 0.5 && p->value (param::midOn) < 0.5, "turning an EQ knob switches on the EQ and its band only");
        for (const auto id : { param::eqOn, param::loOn }) set (*p, id, 0);
        auto& dial = *dynamic_cast<Dial*> (find ("Reverb Time"));
        const juce::Point<float> ring { 200, 200 - 110 };
        dial.mouseMove (at (dial, ring, ring, false));
        check (dial.ringAt (ring) == 4, "pointing at a ring finds 1 kHz");
        shot (e, out.getChildFile ("ring.png"));
        dial.mouseExit (at (dial, ring, ring, false));
        dynamic_cast<juce::Button*> (find ("Colour scheme"))->onClick();
        shot (e, out.getChildFile ("schemes.png"));
        dynamic_cast<PresetBar*> (stage->getChildComponent (0));
        for (auto* c : stage->getChildren())
            if (auto* bar = dynamic_cast<PresetBar*> (c)) bar->onClick();
        shot (e, out.getChildFile ("browser.png"));
        for (auto* c : stage->getChildren())
            if (auto* br = dynamic_cast<Browser*> (c)) br->onClose();
        p->tab = SeptimaProcessor::eqTab;
        e.showTab();
        for (const auto& [id, v] : std::initializer_list<std::pair<int, double>> { { param::eqOn, 1 }, { param::lcOn, 1 }, { param::lcHz, 300 }, { param::loOn, 1 }, { param::loDb, -6 }, { param::midOn, 1 }, { param::midDb, 18 }, { param::midQ, 3 }, { param::hiOn, 1 }, { param::hiDb, 8 }, { param::hcOn, 1 }, { param::hcHz, 6000 } }) set (*p, id, v);
        shot (e, out.getChildFile ("eq.png"));
        {
            juce::AudioBuffer<float> b (2, 48000);
            b.clear();
            b.setSample (0, 100, 1);
            b.setSample (1, 100, 1);
            play (*p, b, 256);
            check (b.getMagnitude (0, 48000) < 4 && std::isfinite (b.getRMSLevel (0, 0, 48000)), "the EQ at extreme settings stays stable");
        }
        p->tab = SeptimaProcessor::dynamicsTab;
        e.showTab();
        for (const auto& [id, v] : std::initializer_list<std::pair<int, double>> { { param::duckOn, 1 }, { param::compOn, 1 }, { param::compThr, -40 }, { param::compRatio, 8 } }) set (*p, id, v);
        {
            juce::AudioBuffer<float> b = noise (48000, 48000);
            play (*p, b, 256);
            check (p->duckCut.load() > 3 && p->compCut.load() > 1 && std::isfinite (b.getRMSLevel (0, 0, 48000)), "the ducker and compressor cut on loud input (" + juce::String (p->duckCut.load(), 1) + " and " + juce::String (p->compCut.load(), 1) + " dB)");
        }
        shot (e, out.getChildFile ("dynamics.png"));
        {
            std::array<float, 2> cut {}, level {};
            for (int boosted = 0; boosted < 2; ++boosted)
            {
                auto q = std::unique_ptr<SeptimaProcessor> (static_cast<SeptimaProcessor*> (createPluginFilter()));
                q->setNonRealtime (true);
                for (const auto& [id, v] : std::initializer_list<std::pair<int, double>> { { param::mix, 100 }, { param::compOn, 1 }, { param::compThr, -40 }, { param::compRatio, 8 }, { param::eqOn, double (boosted) }, { param::midOn, double (boosted) }, { param::midDb, 18 } }) set (*q, id, v);
                q->prepareToPlay (48000, 256);
                juce::AudioBuffer<float> b = noise (48000, 48000);
                play (*q, b, 256);
                cut[std::size_t (boosted)] = q->compCut.load();
                level[std::size_t (boosted)] = b.getRMSLevel (0, 24000, 24000);
            }
            check (cut[0] > 1 && std::abs (cut[0] - cut[1]) < 0.01f && level[1] > 1.5f * level[0], "the EQ comes after the compressor (cut " + juce::String (cut[0], 2) + " dB flat, " + juce::String (cut[1], 2) + " dB boosted)");
        }
        p->tab = SeptimaProcessor::surroundTab;
        e.showTab();
        shot (e, out.getChildFile ("surround-stereo.png"));
        for (const auto id : { param::duckOn, param::compOn, param::eqOn }) set (*p, id, 0);
        p->tab = SeptimaProcessor::reverbTab;
        e.showTab();
        p->load (p->bank().find ("Nonlinear", "Nonlinear B"));
        shot (e, out.getChildFile ("nonlinear.png"));
        p->load (p->bank().find ("Moving Halls", "Moving Large Hall"));
        e.skin.choose (0);
        shot (e, out.getChildFile ("light.png"));
        e.setSize (SeptimaEditor::kWidth * 7 / 10, SeptimaEditor::kHeight * 7 / 10);
        e.skin.choose (9);
        shot (e, out.getChildFile ("compact.png"));
        made.reset();
    }
    {
        using Set = juce::AudioChannelSet;
        for (const auto& [in, outSet, name] : { std::tuple { Set::stereo(), Set::create5point1(), "5.1" }, std::tuple { Set::mono(), Set::create5point1(), "mono to 5.1" }, std::tuple { Set::create7point1point4(), Set::create7point1point4(), "7.1.4" } })
        {
            std::unique_ptr<SeptimaProcessor> s (static_cast<SeptimaProcessor*> (createPluginFilter()));
            auto layout = s->getBusesLayout();
            layout.inputBuses.getReference (0) = in;
            layout.outputBuses.getReference (0) = outSet;
            const bool took = s->setBusesLayout (layout);
            check (took, juce::String ("Septima accepts ") + name);
            if (! took) continue;
            s->prepareToPlay (48000, 256);
            const int chans = juce::jmax (in.size(), outSet.size()), length = 96000;
            juce::AudioBuffer<float> b (chans, length);
            b.clear();
            for (int c = 0; c < in.size(); ++c) b.setSample (c, 0, 1);
            juce::MidiBuffer midi;
            for (int at = 0; at < length; at += 256)
            {
                juce::AudioBuffer<float> part (b.getArrayOfWritePointers(), chans, at, juce::jmin (256, length - at));
                s->processBlock (part, midi);
            }
            int silent = 0;
            const int lfe = outSet.getChannelIndexForType (Set::LFE);
            for (int c = 0; c < outSet.size(); ++c)
                if (c != lfe && b.getRMSLevel (c, 2400, 48000) < 1e-5f) ++silent;
            check (silent == 0, juce::String (name) + ": every speaker gets reverb");
            check (lfe < 0 || b.getMagnitude (lfe, 1, length - 1) < 1e-9f, juce::String (name) + ": the LFE stays dry");
            const int left = outSet.getChannelIndexForType (Set::left), back = juce::jmax (outSet.getChannelIndexForType (Set::leftSurround), outSet.getChannelIndexForType (Set::leftSurroundRear));
            double xy = 0, xx = 1e-30, yy = 1e-30;
            for (int i = 4800; i < 48000; ++i)
            {
                const double x = b.getSample (left, i), y = b.getSample (back, i);
                xy += x * y; xx += x * x; yy += y * y;
            }
            const double likeness = xy / std::sqrt (xx * yy);
            check (std::abs (likeness) < 0.5, juce::String (name) + ": front and rear reverbs differ (likeness " + juce::String (likeness, 2) + ")");
        }
        std::unique_ptr<SeptimaProcessor> s (static_cast<SeptimaProcessor*> (createPluginFilter()));
        auto layout = s->getBusesLayout();
        layout.outputBuses.getReference (0) = Set::create5point1();
        s->setBusesLayout (layout);
        s->prepareToPlay (48000, 256);
        juce::AudioBuffer<float> b (6, 48000 * 6);
        b.clear();
        juce::Random r (5);
        for (int i = 0; i < b.getNumSamples(); ++i)
            for (int c = 0; c < 2; ++c) b.setSample (c, i, 0.2f * (2 * r.nextFloat() - 1));
        juce::MidiBuffer midi;
        float jump = 0, peak = 0;
        bool finite = true;
        std::vector<float> last (6, 0.0f);
        for (int at = 0, turn = 0; at < b.getNumSamples(); at += 256, ++turn)
        {
            if (turn % 20 == 10)
            {
                const int k = turn / 20;
                set (*s, param::surMode, k % 8);
                set (*s, param::surFeed, k % 3 == 0 ? -24 : 3);
                set (*s, param::surFeedMs, (k * 37) % 100);
                set (*s, param::surFlip, k % 2);
                set (*s, param::trim0 + k % 6, k % 4 == 0 ? -24 : -6);
                set (*s, param::lag0 + k % 6, (k * 13) % 50);
                set (*s, param::width0 + k % 6, (k * 50) % 200);
            }
            juce::AudioBuffer<float> part (b.getArrayOfWritePointers(), 6, at, 256);
            juce::AudioBuffer<float> before;
            before.makeCopyOf (part);
            s->processBlock (part, midi);
            for (int c = 0; c < 6; ++c)
                for (int i = 0; i < 256; ++i)
                {
                    const float y = part.getSample (c, i), x = before.getSample (c, i);
                    finite = finite && std::isfinite (y);
                    peak = juce::jmax (peak, std::abs (y));
                    if (c >= 2 && c != 3) jump = juce::jmax (jump, std::abs (y - last[std::size_t (c)]));
                    last[std::size_t (c)] = y;
                    juce::ignoreUnused (x);
                }
        }
        {
            const juce::File out (argc > 1 ? juce::String (argv[1]) : home.getFullPathName());
            s->tab = SeptimaProcessor::surroundTab;
            std::unique_ptr<juce::AudioProcessorEditor> made (s->createEditor());
            auto& e = *static_cast<SeptimaEditor*> (made.get());
            e.setSize (SeptimaEditor::kWidth, SeptimaEditor::kHeight);
            e.refresh();
            shot (e, out.getChildFile ("surround.png"));
            int visible = 0;
            for (auto* c : e.getChildren().getFirst()->getChildren()) visible += c->isVisible() && c->getTitle() == "Speakers";
            check (visible == 1, "the Surround tab shows the speakers on a 5.1 track");
        }
        check (finite && peak < 4 && jump < 0.5f, "surround controls move smoothly while playing (peak " + juce::String (peak, 2) + ", largest step " + juce::String (jump, 3) + ")");
    }
    home.deleteRecursively();
    std::printf ("%d failed\n", failures);
    return failures == 0 ? 0 : 1;
}
