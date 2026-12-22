#include "Editor.h"

namespace
{
juce::Colour hex (juce::uint32 c) { return juce::Colour (c); }

void sheet (juce::Graphics& g, juce::Rectangle<int> area, const Scheme& s)
{
    g.setColour (hex (s.sheet));
    g.fillRoundedRectangle (area.toFloat(), 18);
    g.setColour (hex (s.edge).withMultipliedAlpha (0.6f));
    g.drawRoundedRectangle (area.toFloat().reduced (0.5f), 18, 1);
}

void focusRing (juce::Graphics& g, const juce::Component& c, const Scheme& s)
{
    if (! c.hasKeyboardFocus (false)) return;
    g.setColour (hex (s.hot));
    g.drawRoundedRectangle (c.getLocalBounds().toFloat().reduced (1), 12, 1.5f);
}
}

// Buttons

void TextButton::paintButton (juce::Graphics& g, bool over, bool)
{
    const auto& s = skin.get();
    if (fill || over)
    {
        g.setColour (hex (fill ? s.pill : s.pill).interpolatedWith (hex (s.hot), over ? 0.16f : 0.0f));
        g.fillRoundedRectangle (getLocalBounds().toFloat(), 12);
    }
    g.setColour (hex (s.ink).withMultipliedAlpha (isEnabled() ? 1.0f : 0.4f));
    if (getButtonText() == "<" || getButtonText() == ">")
    {
        const auto c = getLocalBounds().toFloat().getCentre();
        const float d = getButtonText() == "<" ? 3.0f : -3.0f;
        juce::Path p;
        p.startNewSubPath (c.x + d, c.y - 6);
        p.lineTo (c.x - d, c.y);
        p.lineTo (c.x + d, c.y + 6);
        g.strokePath (p, juce::PathStrokeType (2, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    else
    {
        g.setFont (Skin::font (16));
        g.drawText (getButtonText(), getLocalBounds(), juce::Justification::centred, false);
    }
    focusRing (g, *this, s);
}

void CompareButton::paintButton (juce::Graphics& g, bool over, bool)
{
    const auto& s = skin.get();
    g.setColour (hex (s.pill).interpolatedWith (hex (s.hot), over ? 0.16f : 0.0f));
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 12);
    const auto c = getLocalBounds().getCentre();
    const auto box = [&] (int from, int width) { return juce::Rectangle<int> (c.x + from, 0, width, getHeight()); };
    g.setFont (Skin::font (16));
    g.setColour (onB ? hex (s.dim).withMultipliedAlpha (0.55f) : hex (s.ink));
    g.drawText ("A", box (-19, 14), juce::Justification::centred, false);
    g.setColour (hex (s.dim).withMultipliedAlpha (0.45f));
    g.drawText ("/", box (-5, 10), juce::Justification::centred, false);
    g.setColour (onB ? hex (s.ink) : hex (s.dim).withMultipliedAlpha (0.55f));
    g.drawText ("B", box (5, 14), juce::Justification::centred, false);
    focusRing (g, *this, s);
}

AlgorithmSwitch::AlgorithmSwitch (SeptimaProcessor& p, Skin& s) : processor (p), skin (s)
{
    setWantsKeyboardFocus (true);
    setTitle ("Algorithm");
    setTooltip ("Reverb algorithm. A preset sets it; changing it keeps every other setting");
}

juce::Rectangle<float> AlgorithmSwitch::segment (int i) const
{
    const float w = (float (getWidth()) - 8) / 3;
    return { 4 + w * float (i), 4, w, float (getHeight()) - 8 };
}

int AlgorithmSwitch::segmentAt (juce::Point<int> p) const
{
    for (int i = 0; i < 3; ++i)
        if (segment (i).contains (p.toFloat())) return i;
    return -1;
}

void AlgorithmSwitch::paint (juce::Graphics& g)
{
    const auto& s = skin.get();
    const float r = float (getHeight()) / 2;
    g.setColour (hex (s.pill));
    g.fillRoundedRectangle (getLocalBounds().toFloat(), r);
    g.setFont (Skin::font (15, 500));
    for (int i = 0; i < 3; ++i)
    {
        const auto area = segment (i);
        if (i == shown)
        {
            g.setColour (hex (s.hot));
            g.fillRoundedRectangle (area, area.getHeight() / 2);
        }
        else if (i == over)
        {
            g.setColour (hex (s.hot).withMultipliedAlpha (0.16f));
            g.fillRoundedRectangle (area, area.getHeight() / 2);
        }
        g.setColour (i == shown ? hex (s.bg) : hex (s.ink).withMultipliedAlpha (i == over ? 1.0f : 0.7f));
        g.drawText (algorithmLabel (reverb::Algorithm (i)), area, juce::Justification::centred, false);
    }
    if (hasKeyboardFocus (false))
    {
        g.setColour (hex (s.hot));
        g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (1), r - 1, 1.5f);
    }
}

void AlgorithmSwitch::mouseMove (const juce::MouseEvent& e)
{
    const int now = segmentAt (e.getPosition());
    if (now == over) return;
    over = now;
    repaint();
}

void AlgorithmSwitch::mouseExit (const juce::MouseEvent&)
{
    over = -1;
    repaint();
}

void AlgorithmSwitch::mouseDown (const juce::MouseEvent& e)
{
    const int i = segmentAt (e.getPosition());
    if (i >= 0) processor.choose (reverb::Algorithm (i));
    refresh();
}

bool AlgorithmSwitch::keyPressed (const juce::KeyPress& k)
{
    const int d = k == juce::KeyPress::leftKey ? -1 : k == juce::KeyPress::rightKey ? 1 : 0;
    if (d == 0) return false;
    processor.choose (reverb::Algorithm (juce::jlimit (0, 2, int (processor.algorithm()) + d)));
    refresh();
    return true;
}

void AlgorithmSwitch::refresh()
{
    const int now = int (processor.algorithm());
    if (now == shown) return;
    shown = now;
    setDescription (algorithmLabel (processor.algorithm()));
    repaint();
}

// Sections

namespace
{
const char* const kSections[] { "Reverb", "Dynamics", "Surround", "EQ" };

void setParameter (SeptimaProcessor& p, int id, double v)
{
    auto& q = p.parameter (id);
    q.beginChangeGesture();
    q.setValueNotifyingHost (q.convertTo0to1 (float (v)));
    q.endChangeGesture();
}
}

SectionTabs::SectionTabs (SeptimaProcessor& p, Skin& s) : processor (p), skin (s)
{
    setWantsKeyboardFocus (true);
    setTitle ("Section");
}

void SectionTabs::paint (juce::Graphics& g)
{
    const auto& s = skin.get();
    for (int i = 0; i < 4; ++i)
    {
        const auto row = juce::Rectangle<float> (0, float (i * kRow), float (getWidth()), float (kRow - 4));
        const bool on = i == processor.tab;
        if (on || i == over)
        {
            g.setColour (on ? hex (s.pill) : hex (s.hot).withMultipliedAlpha (0.1f));
            g.fillRoundedRectangle (row, 10);
        }
        if (on)
        {
            g.setColour (hex (s.hot));
            g.fillEllipse (juce::Rectangle<float> (6, 6).withCentre ({ 14, row.getCentreY() }));
        }
        g.setColour (on ? hex (s.ink) : hex (s.dim));
        g.setFont (Skin::font (15, on ? 500 : 400));
        g.drawText (kSections[i], row.withTrimmedLeft (26), juce::Justification::centredLeft, false);
    }
    if (hasKeyboardFocus (false))
    {
        g.setColour (hex (s.hot));
        g.drawRoundedRectangle (juce::Rectangle<float> (0, float (processor.tab * kRow), float (getWidth()), float (kRow - 4)).reduced (1), 10, 1.5f);
    }
}

void SectionTabs::pick (int i)
{
    if (i < 0 || i > 3 || i == processor.tab) return;
    processor.tab = i;
    setDescription (kSections[i]);
    repaint();
    if (onChange) onChange();
}

void SectionTabs::mouseDown (const juce::MouseEvent& e) { pick (e.y / kRow); }

void SectionTabs::mouseMove (const juce::MouseEvent& e)
{
    const int now = e.y / kRow;
    if (now == over) return;
    over = now;
    repaint();
}

void SectionTabs::mouseExit (const juce::MouseEvent&)
{
    over = -1;
    repaint();
}

bool SectionTabs::keyPressed (const juce::KeyPress& k)
{
    const int d = k == juce::KeyPress::upKey ? -1 : k == juce::KeyPress::downKey ? 1 : 0;
    if (d == 0) return false;
    pick (juce::jlimit (0, 3, processor.tab + d));
    return true;
}

ParamSwitch::ParamSwitch (SeptimaProcessor& p, Skin& s, int parameterId) : Button (param::spec (parameterId).name), processor (p), skin (s), id (parameterId)
{
    setTitle (param::spec (id).name);
}

void ParamSwitch::paintButton (juce::Graphics& g, bool over, bool)
{
    const auto& s = skin.get();
    const bool on = processor.value (id) > 0.5;
    const auto r = getLocalBounds().toFloat().withSizeKeepingCentre (34, 20);
    g.setColour (on ? hex (s.hot) : hex (s.track).interpolatedWith (hex (s.hot), over ? 0.2f : 0.0f));
    g.fillRoundedRectangle (r, 10);
    g.setColour (on ? hex (s.bg) : hex (s.dim));
    g.fillEllipse (juce::Rectangle<float> (14, 14).withCentre ({ on ? r.getRight() - 10 : r.getX() + 10, r.getCentreY() }));
    if (hasKeyboardFocus (false))
    {
        g.setColour (hex (s.hot));
        g.drawRoundedRectangle (r.expanded (2.5f), 12, 1.5f);
    }
}

void ParamSwitch::clicked() { setParameter (processor, id, processor.value (id) > 0.5 ? 0 : 1); }

void ParamSwitch::refresh()
{
    const int now = processor.value (id) > 0.5 ? 1 : 0;
    if (now == shown) return;
    shown = now;
    setToggleState (now == 1, juce::dontSendNotification);
    repaint();
}

ShapeSwitch::ShapeSwitch (SeptimaProcessor& p, Skin& s, int parameterId, bool isHigh) : processor (p), skin (s), id (parameterId), high (isHigh)
{
    setTooltip ("Shelf or bell");
    setTitle (param::spec (id).name);
}

void ShapeSwitch::paint (juce::Graphics& g)
{
    const auto& s = skin.get();
    const bool shelf = processor.value (id) > 0.5;
    g.setColour (hex (s.pill));
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 8);
    for (int i = 0; i < 2; ++i)
    {
        const auto box = juce::Rectangle<float> (float (getWidth()) / 2, float (getHeight())).translated (float (i * getWidth()) / 2, 0).reduced (2);
        const bool on = (i == 0) == shelf;
        if (on)
        {
            g.setColour (hex (s.hot).withMultipliedAlpha (0.3f));
            g.fillRoundedRectangle (box, 6);
        }
        const auto c = box.getCentre();
        juce::Path p;
        if (i == 0)
        {
            const float lo = high ? 4.0f : -4.0f;
            p.startNewSubPath (c.x - 8, c.y + lo);
            p.lineTo (c.x - 3, c.y + lo);
            p.lineTo (c.x + 3, c.y - lo);
            p.lineTo (c.x + 8, c.y - lo);
        }
        else
        {
            p.startNewSubPath (c.x - 8, c.y + 4);
            p.lineTo (c.x - 4, c.y + 4);
            p.lineTo (c.x, c.y - 4);
            p.lineTo (c.x + 4, c.y + 4);
            p.lineTo (c.x + 8, c.y + 4);
        }
        g.setColour (on ? hex (s.ink) : hex (s.dim));
        g.strokePath (p, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
}

void ShapeSwitch::mouseDown (const juce::MouseEvent& e)
{
    for (const int s : { int (param::eqOn), int (id == param::loShelf ? param::loOn : param::hiOn) })
        if (processor.value (s) < 0.5) setParameter (processor, s, 1);
    setParameter (processor, id, e.x < getWidth() / 2 ? 1 : 0);
}

void ShapeSwitch::refresh()
{
    const int now = processor.value (id) > 0.5 ? 1 : 0;
    if (now == shown) return;
    shown = now;
    repaint();
}

ChoiceSwitch::ChoiceSwitch (SeptimaProcessor& p, Skin& s, int parameterId, juce::StringArray names) : processor (p), skin (s), id (parameterId), labels (names)
{
    setTitle (param::spec (id).name);
}

void ChoiceSwitch::paint (juce::Graphics& g)
{
    const auto& s = skin.get();
    const int now = processor.value (id) > 0.5 ? 1 : 0;
    g.setColour (hex (s.pill));
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 8);
    g.setFont (Skin::font (14, 500));
    const float w = float (getWidth()) / float (labels.size());
    for (int i = 0; i < labels.size(); ++i)
    {
        const auto box = juce::Rectangle<float> (w * float (i), 0, w, float (getHeight())).reduced (2);
        const bool on = labels.size() == 1 ? now == 1 : i == now;
        if (on)
        {
            g.setColour (hex (s.hot).withMultipliedAlpha (0.3f));
            g.fillRoundedRectangle (box, 6);
        }
        g.setColour (on ? hex (s.ink) : hex (s.dim));
        g.drawText (labels[i], box, juce::Justification::centred, false);
    }
}

void ChoiceSwitch::mouseDown (const juce::MouseEvent& e)
{
    const int pick = labels.size() == 1 ? (processor.value (id) > 0.5 ? 0 : 1) : juce::jlimit (0, 1, e.x * labels.size() / juce::jmax (1, getWidth()));
    setParameter (processor, id, pick);
}

void ChoiceSwitch::refresh()
{
    const int now = processor.value (id) > 0.5 ? 1 : 0;
    if (now == shown) return;
    shown = now;
    repaint();
}

ModeMenu::ModeMenu (SeptimaProcessor& p, Skin& s) : processor (p), skin (s)
{
    setTitle ("Surround propagation");
    setTooltip ("How the reverb travels between speakers");
}

void ModeMenu::paint (juce::Graphics& g)
{
    const auto& s = skin.get();
    g.setColour (hex (s.pill));
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 8);
    g.setColour (hex (s.ink));
    g.setFont (Skin::font (14, 500));
    g.drawText (param::text (param::surMode, processor.value (param::surMode)), getLocalBounds().withTrimmedLeft (12).withTrimmedRight (28), juce::Justification::centredLeft, true);
    juce::Path v;
    const float x = float (getWidth() - 18), y = float (getHeight()) / 2;
    v.startNewSubPath (x - 4, y - 2);
    v.lineTo (x, y + 2);
    v.lineTo (x + 4, y - 2);
    g.setColour (hex (s.dim));
    g.strokePath (v, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

void ModeMenu::mouseDown (const juce::MouseEvent&)
{
    juce::PopupMenu menu;
    const auto names = param::surroundModes();
    const int now = int (std::lround (processor.value (param::surMode)));
    for (int i = 0; i < names.size(); ++i) menu.addItem (i + 1, names[i], true, i == now);
    juce::Component::SafePointer<ModeMenu> self (this);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [self] (int picked) {
        if (self != nullptr && picked > 0) setParameter (self->processor, param::surMode, picked - 1);
    });
}

void ModeMenu::refresh()
{
    const int now = int (std::lround (processor.value (param::surMode)));
    if (now == shown) return;
    shown = now;
    setDescription (param::surroundModes()[now]);
    repaint();
}

SpeakerMap::SpeakerMap (SeptimaProcessor& p, Skin& s) : processor (p), skin (s)
{
    setTitle ("Speakers");
    setTooltip ("Click a speaker to set its row");
}

void SpeakerMap::place()
{
    spots.clear();
    const auto& lay = processor.speakers();
    const bool flip = processor.value (param::surFlip) > 0.5;
    const auto centre = getLocalBounds().toFloat().getCentre();
    const float radius = float (juce::jmin (getWidth(), getHeight())) * 0.42f;
    for (int p = 0; p < int (lay.planes.size()); ++p)
    {
        const auto& P = lay.planes[std::size_t (p)];
        const int row = surround::planeRow (lay, p, flip);
        double az = P.az;
        if (P.swappable && flip) az = row == surround::kRowSide ? 90 : 150;
        const bool high = P.el > 20;
        const float r = radius * (high ? 0.55f : 1.0f);
        const float a = float (az * juce::MathConstants<double>::pi / 180);
        const juce::Point<float> left { centre.x - r * std::sin (a), centre.y - r * std::cos (a) };
        spots.push_back ({ left, row, high });
        if (! P.mono()) spots.push_back ({ { 2 * centre.x - left.x, left.y }, row, high });
    }
}

void SpeakerMap::paint (juce::Graphics& g)
{
    const auto& s = skin.get();
    g.setColour (hex (s.bg).withAlpha (0.5f));
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 10);
    const auto centre = getLocalBounds().toFloat().getCentre();
    g.setColour (hex (s.track));
    g.fillEllipse (juce::Rectangle<float> (12, 12).withCentre (centre));
    for (const auto& spot : spots)
    {
        const bool on = spot.row == processor.surroundRow;
        const float d = spot.high ? 9.0f : 12.0f;
        g.setColour (on ? hex (s.hot) : hex (s.dim).withAlpha (0.7f));
        if (spot.high) g.drawEllipse (juce::Rectangle<float> (d, d).withCentre (spot.at), 2.0f);
        else g.fillEllipse (juce::Rectangle<float> (d, d).withCentre (spot.at));
    }
}

void SpeakerMap::mouseDown (const juce::MouseEvent& e)
{
    float best = 1e9f;
    int row = -1;
    for (const auto& spot : spots)
        if (const float d = spot.at.getDistanceFrom (e.position); d < best)
        {
            best = d;
            row = spot.row;
        }
    if (row < 0 || best > 30) return;
    processor.surroundRow = row;
    repaint();
    if (onPick) onPick();
}

void SpeakerMap::refresh()
{
    const int flip = processor.value (param::surFlip) > 0.5 ? 1 : 0, count = int (processor.speakers().planes.size());
    if (flip == shownFlip && count == shownCount && processor.surroundRow == shownRow) return;
    shownFlip = flip;
    shownCount = count;
    shownRow = processor.surroundRow;
    place();
    repaint();
}

void CutMeter::paint (juce::Graphics& g)
{
    const auto& s = skin.get();
    const auto bar = juce::Rectangle<float> (float (getWidth() - 12) / 2, 0, 12, float (getHeight() - 22));
    g.setColour (hex (s.track));
    g.fillRoundedRectangle (bar, 6);
    const float part = juce::jlimit (0.0f, 1.0f, shown / 24);
    if (part > 0.002f)
    {
        g.setColour (hex (s.hot));
        g.fillRoundedRectangle (bar.withHeight (juce::jmax (6.0f, bar.getHeight() * part)), 6);
    }
    g.setColour (hex (s.dim));
    g.setFont (Skin::font (14));
    g.drawText ("Cut", juce::Rectangle<float> (0, float (getHeight() - 18), float (getWidth()), 18), juce::Justification::centred, false);
}

void CutMeter::refresh()
{
    const float now = cut.load();
    if (std::abs (now - shown) < 0.05f) return;
    shown = now;
    setDescription (juce::String (now, 1) + " dB");
    repaint();
}

void SwatchButton::paintButton (juce::Graphics& g, bool over, bool)
{
    const auto& s = skin.get();
    if (over)
    {
        g.setColour (hex (s.pill));
        g.fillRoundedRectangle (getLocalBounds().toFloat(), 10);
    }
    if (index < 0)
    {
        const auto c = getLocalBounds().toFloat().getCentre();
        g.setColour (hex (s.hot));
        g.fillEllipse (juce::Rectangle<float> (18, 18).withCentre (c.translated (-6, 0)));
        g.setColour (hex (over ? s.pill : s.bg));
        g.fillEllipse (juce::Rectangle<float> (22, 22).withCentre (c.translated (6, 0)));
        g.setColour (hex (s.alt));
        g.fillEllipse (juce::Rectangle<float> (18, 18).withCentre (c.translated (6, 0)));
    }
    else
    {
        const auto& t = Skin::schemes()[std::size_t (index)];
        const juce::Rectangle<float> chip (10, 8, 46, 30);
        g.setColour (hex (t.bg));
        g.fillRoundedRectangle (chip, 8);
        g.setColour (hex (t.edge));
        g.drawRoundedRectangle (chip, 8, 1);
        g.setColour (hex (t.hot));
        g.fillEllipse (juce::Rectangle<float> (16, 16).withCentre ({ 26, 23 }));
        g.setColour (hex (t.alt));
        g.fillEllipse (juce::Rectangle<float> (11, 11).withCentre ({ 41, 23 }));
        g.setColour (hex (s.ink));
        g.setFont (Skin::font (16));
        g.drawText (t.name, getLocalBounds().withTrimmedLeft (68), juce::Justification::centredLeft, false);
        if (skin.chosen() == index)
        {
            g.setColour (hex (s.hot));
            g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (1), 10, 2);
        }
    }
    focusRing (g, *this, s);
}

void PresetBar::refresh()
{
    const auto now = processor.preset() + "\n" + processor.section() + (processor.edited() ? juce::String::fromUTF8 (" \xc2\xb7 edited") : juce::String());
    if (now == shown) return;
    shown = now;
    setTitle ("Preset " + now.replace ("\n", ", "));
    repaint();
}

void PresetBar::paintButton (juce::Graphics& g, bool over, bool)
{
    const auto& s = skin.get();
    g.setColour (hex (s.pill).interpolatedWith (hex (s.hot), over ? 0.08f : 0.0f));
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 12);
    const auto text = getLocalBounds().reduced (50, 0);
    g.setColour (hex (s.ink));
    g.setFont (Skin::font (18));
    g.drawText (shown.upToFirstOccurrenceOf ("\n", false, false), text.withTrimmedTop (5).withHeight (22), juce::Justification::centred, true);
    g.setColour (hex (s.dim));
    g.setFont (Skin::font (14));
    g.drawText (shown.fromFirstOccurrenceOf ("\n", false, false), text.withTrimmedTop (27).withHeight (17), juce::Justification::centred, true);
    focusRing (g, *this, s);
}

// Lists

void RowList::setRows (std::vector<Row> r, int current, int width)
{
    rows = std::move (r);
    chosen = current;
    over = -1;
    setSize (width, juce::jmax (kRow, kRow * ((count() + columns - 1) / columns)));
    repaint();
}

juce::Rectangle<int> RowList::rowArea (int i) const
{
    const int perColumn = juce::jmax (1, (count() + columns - 1) / columns), w = getWidth() / columns;
    return { (i / perColumn) * w, (i % perColumn) * kRow, w - 4, kRow - 2 };
}

int RowList::rowAt (juce::Point<int> p) const
{
    for (int i = 0; i < count(); ++i)
        if (rowArea (i).contains (p)) return i;
    return -1;
}

void RowList::paint (juce::Graphics& g)
{
    const auto& s = skin.get();
    g.setFont (Skin::font (16));
    for (int i = 0; i < count(); ++i)
    {
        const auto area = rowArea (i);
        const bool on = rows[std::size_t (i)].id == chosen;
        if (on || i == over)
        {
            g.setColour (hex (on ? s.hot : s.pill));
            g.fillRoundedRectangle (area.toFloat(), 9);
        }
        g.setColour (hex (on ? s.onHot : s.ink));
        g.drawText (rows[std::size_t (i)].text, area.reduced (12, 0), juce::Justification::centredLeft, true);
    }
}

void RowList::mouseMove (const juce::MouseEvent& e)
{
    const int i = rowAt (e.getPosition());
    if (i != over) { over = i; repaint(); }
}

void RowList::mouseExit (const juce::MouseEvent&)
{
    over = -1;
    repaint();
}

void RowList::mouseUp (const juce::MouseEvent& e)
{
    const int i = rowAt (e.getPosition());
    if (i >= 0 && ! e.mouseWasDraggedSinceMouseDown() && onChoose) onChoose (rows[std::size_t (i)].id);
}

// Preset browser

Browser::Browser (SeptimaProcessor& p, Skin& s) : save (s, "Save", true), remove (s, "Delete", false), sections (s, 1), list (s, 2), processor (p), skin (s)
{
    setWantsKeyboardFocus (true);
    for (auto* c : std::initializer_list<juce::Component*> { &search, &name, &save, &remove, &sectionView, &listView }) addAndMakeVisible (c);
    sectionView.setViewedComponent (&sections, false);
    listView.setViewedComponent (&list, false);
    for (auto* v : { &sectionView, &listView })
    {
        v->setScrollBarsShown (true, false);
        v->setScrollBarThickness (7);
    }
    search.onTextChange = [this] { fill(); };
    search.onEscapeKey = name.onEscapeKey = [this] { if (onClose) onClose(); };
    search.onReturnKey = [this] {
        const auto t = search.getText().trim();
        const auto& all = processor.bank().all();
        for (std::size_t i = 0; i < all.size() && t.isNotEmpty(); ++i)
            if (all[i].name.containsIgnoreCase (t))
            {
                processor.load (int (i));
                fill();
                break;
            }
    };
    sections.onChoose = [this] (int i) {
        section = names[i];
        search.setText ({}, false);
        listView.setViewPosition (0, 0);
        fill();
    };
    list.onChoose = [this] (int i) {
        processor.load (i);
        message.clear();
        sure = false;
        fill();
    };
    save.onClick = name.onReturnKey = [this] {
        message = processor.saveAs (name.getText());
        if (message.isEmpty())
        {
            message = "Saved";
            section = PresetBank::kUser;
            search.setText ({}, false);
        }
        fill();
    };
    remove.onClick = [this] {
        if (! sure)
        {
            sure = true;
            remove.setButtonText ("Really?");
            return;
        }
        message = processor.bank().remove (processor.bank().find (PresetBank::kUser, processor.preset()));
        if (message.isEmpty()) message = "Deleted";
        sure = false;
        fill();
    };
}

void Browser::style (juce::TextEditor& t, const juce::String& hint)
{
    const auto& s = skin.get();
    t.setFont (Skin::font (16));
    t.setIndents (12, 0);
    t.setJustification (juce::Justification::centredLeft);
    t.setColour (juce::TextEditor::backgroundColourId, hex (s.pill == s.sheet ? s.bg : s.pill));
    t.setColour (juce::TextEditor::textColourId, hex (s.ink));
    t.setColour (juce::TextEditor::outlineColourId, juce::Colours::transparentBlack);
    t.setColour (juce::TextEditor::focusedOutlineColourId, hex (s.hot));
    t.setColour (juce::TextEditor::highlightColourId, hex (s.hot));
    t.setColour (juce::TextEditor::highlightedTextColourId, hex (s.onHot));
    t.setColour (juce::CaretComponent::caretColourId, hex (s.ink));
    t.setTextToShowWhenEmpty (hint, hex (s.dim));
    t.applyColourToAllText (hex (s.ink));
}

void Browser::open()
{
    style (search, "Search presets");
    style (name, "Name for a new preset");
    for (auto* v : { &sectionView, &listView }) v->getVerticalScrollBar().setColour (juce::ScrollBar::thumbColourId, hex (skin.get().edge));
    search.setText ({}, false);
    name.setText (processor.bank().find (PresetBank::kUser, processor.preset()) >= 0 ? processor.preset() : juce::String(), false);
    section = processor.section();
    message.clear();
    sure = false;
    fill();
    setVisible (true);
    toFront (true);
    search.grabKeyboardFocus();
}

void Browser::fill()
{
    const auto& all = processor.bank().all();
    names.clear();
    for (const auto& p : all) names.addIfNotAlreadyThere (p.section);
    if (names.contains (PresetBank::kUser)) names.move (names.indexOf (PresetBank::kUser), 0);
    if (! names.contains (section)) section = names[0];
    const auto t = search.getText().trim();
    std::vector<RowList::Row> a, b;
    for (int i = 0; i < names.size(); ++i) a.push_back ({ names[i], i });
    for (std::size_t i = 0; i < all.size(); ++i)
        if (t.isEmpty() ? all[i].section == section : all[i].name.containsIgnoreCase (t)) b.push_back ({ all[i].name, int (i) });
    sections.setRows (a, t.isEmpty() ? names.indexOf (section) : -1, sectionView.getWidth() - 10);
    list.setRows (b, processor.bank().find (processor.section(), processor.preset()), listView.getWidth() - 10);
    remove.setButtonText ("Delete");
    remove.setVisible (processor.bank().find (PresetBank::kUser, processor.preset()) >= 0 && processor.section() == PresetBank::kUser);
    repaint();
}

void Browser::paint (juce::Graphics& g)
{
    const auto& s = skin.get();
    sheet (g, getLocalBounds(), s);
    g.setColour (hex (s.dim));
    g.setFont (Skin::font (15));
    g.drawText (message, juce::Rectangle<int> (16, getHeight() - 54, 172, 40), juce::Justification::centredLeft, true);
}

void Browser::resized()
{
    search.setBounds (16, 16, getWidth() - 32, 42);
    sectionView.setBounds (16, 70, 172, getHeight() - 70 - 66);
    listView.setBounds (200, 70, getWidth() - 216, getHeight() - 70 - 66);
    remove.setBounds (getWidth() - 16 - 88, getHeight() - 54, 88, 40);
    save.setBounds (getWidth() - 16 - 88 - 8 - 88, getHeight() - 54, 88, 40);
    name.setBounds (200, getHeight() - 54, save.getX() - 208, 40);
}

bool Browser::keyPressed (const juce::KeyPress& k)
{
    if (k != juce::KeyPress::escapeKey) return false;
    if (onClose) onClose();
    return true;
}

// Colour schemes

Schemes::Schemes (Skin& s, std::function<void()> changed) : skin (s)
{
    for (int i = 0; i < int (Skin::schemes().size()); ++i)
    {
        buttons.push_back (std::make_unique<SwatchButton> (s, i));
        auto& b = *buttons.back();
        b.setBounds (i < 5 ? 16 : 208, 44 + (i % 5) * 50, 180, 46);
        b.onClick = [this, i, changed] {
            skin.choose (i);
            changed();
        };
        addAndMakeVisible (b);
    }
    setSize (404, 306);
}

void Schemes::paint (juce::Graphics& g)
{
    const auto& s = skin.get();
    sheet (g, getLocalBounds(), s);
    g.setColour (hex (s.ink));
    g.setFont (Skin::font (15, 500));
    g.drawText ("Light", 26, 16, 100, 22, juce::Justification::centredLeft, false);
    g.drawText ("Dark", 218, 16, 100, 22, juce::Justification::centredLeft, false);
}

// About

void NameButton::paintButton (juce::Graphics& g, bool over, bool)
{
    const auto& s = skin.get();
    g.setColour (hex (over ? s.hot : s.ink));
    g.setFont (Skin::font (29));
    g.drawText ("Septima", getLocalBounds().withTrimmedLeft (8), juce::Justification::centredLeft, false);
    focusRing (g, *this, s);
}

About::About (Skin& s) : skin (s)
{
    setTitle ("About Septima");
    setWantsKeyboardFocus (true);
    setSize (560, 424);
    int x = 32;
    for (const auto& [label, address, width] : std::initializer_list<std::tuple<const char*, const char*, int>> {
             { "Website", "https://chmaha.github.io/septima/", 100 },
             { "Manual", "https://chmaha.github.io/septima/Septima-Manual.pdf", 100 },
             { "Source code", "https://github.com/chmaha/septima", 128 },
             { "Report a problem", "https://github.com/chmaha/septima/issues", 144 } })
    {
        links.push_back (std::make_unique<TextButton> (s, label, true));
        auto& b = *links.back();
        b.setBounds (x, 158, width, 40);
        b.setTooltip (address);
        b.onClick = [url = juce::URL (address)] { url.launchInDefaultBrowser(); };
        addAndMakeVisible (b);
        x += width + 8;
    }
}

void About::open()
{
    setVisible (true);
    toFront (false);
    grabKeyboardFocus();
}

void About::paint (juce::Graphics& g)
{
    const auto& s = skin.get();
    sheet (g, getLocalBounds(), s);
    g.setColour (hex (s.edge));
    for (const auto& b : links) g.drawRoundedRectangle (b->getBounds().toFloat().expanded (0.5f), 12.5f, 1);
    for (int i = 0; i < 7; ++i)
    {
        juce::Path arc;
        const float r = 52.0f - 5.5f * float (i), start = -0.75f * juce::MathConstants<float>::pi;
        arc.addCentredArc (float (getWidth()) - 88, 84, r, r, 0, start, start + (4.1f - 0.32f * float (i)), true);
        g.setColour (hex (s.hot).withMultipliedAlpha (1.0f - 0.11f * float (i)));
        g.strokePath (arc, juce::PathStrokeType (2.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    const auto line = [&] (const juce::String& text, int y, float size, juce::uint32 colour, int weight = 400) {
        g.setColour (hex (colour));
        g.setFont (Skin::font (size, weight));
        g.drawText (text, 32, y, getWidth() - 64, int (size) + 8, juce::Justification::centredLeft, false);
    };
    line ("Septima", 24, 40, s.ink, 300);
    line ("Version " JucePlugin_VersionString, 78, 16, s.ink);
    line ("A free, open source reverb by chmaha", 104, 16, s.dim);
    line ("Licence", 220, 15, s.ink, 500);
    line (juce::String::fromUTF8 ("\xc2\xa9 2026 chmaha. Free software under the GNU General Public License,"), 242, 14, s.dim);
    line ("version 3. You may share and change it. It comes with no warranty.", 262, 14, s.dim);
    line ("Credits", 296, 15, s.ink, 500);
    line ("Some preset values come from Miracle7 by Philip Schopen.", 318, 14, s.dim);
    line ("Built with JUCE, CLAP, the Outfit typeface and Radix Colors.", 338, 14, s.dim);
    line ("Not affiliated with or endorsed by Bricasti Design.", 366, 14, s.dim);
    line ("VST is a registered trademark of Steinberg Media Technologies GmbH.", 386, 14, s.dim);
}

bool About::keyPressed (const juce::KeyPress& k)
{
    if (k != juce::KeyPress::escapeKey) return false;
    if (onClose) onClose();
    return true;
}

// Window

void SeptimaEditor::Stage::paint (juce::Graphics& g)
{
    const auto& s = skin.get();
    g.fillAll (hex (s.bg));
    g.setColour (hex (s.panel));
    g.fillRect (0, kStrip, kWidth, kHeight - kStrip);
    g.setColour (hex (s.track));
    g.fillRect (0, kStrip, kWidth, 1);
    g.setColour (hex (s.ink));
    g.setFont (Skin::font (16, 500));
    const int section = tab != nullptr ? *tab : int (SeptimaProcessor::reverbTab);
    if (section == SeptimaProcessor::reverbTab)
        for (const auto& [title, x] : std::initializer_list<std::pair<const char*, int>> { { "Texture", kTexture }, { "Early", kEarly }, { "Decay by frequency", kDecay }, { "Delay", kDelay } }) g.drawText (title, x + 8, kStrip + 14, 200, 22, juce::Justification::centredLeft, false);
    if (section == SeptimaProcessor::eqTab)
        for (const auto& [title, x] : std::initializer_list<std::pair<const char*, int>> { { "EQ", kEq + 46 }, { "Lo cut", kLowCut + 2 }, { "Low", kLow + 10 }, { "Mid", kMid + 10 }, { "High", kHigh + 10 }, { "Hi cut", kHighCut + 2 } }) g.drawText (title, x, kStrip + 14, 200, 22, juce::Justification::centredLeft, false);
    if (section == SeptimaProcessor::eqTab)
    {
        g.setColour (hex (s.dim));
        g.setFont (Skin::font (14));
        g.drawFittedText ("Shapes the reverb, not the dry sound", kEq, kStrip + 52, 70, 60, juce::Justification::topLeft, 3);
    }
    if (section == SeptimaProcessor::dynamicsTab)
        for (const auto& [title, x] : std::initializer_list<std::pair<const char*, int>> { { "Ducker", kDuck + 44 }, { "Compressor", kComp + 44 } }) g.drawText (title, x + 4, kStrip + 14, 200, 22, juce::Justification::centredLeft, false);
    if (section == SeptimaProcessor::surroundTab && surround != nullptr && surround())
    {
        g.drawText ("Surround", kTexture + 4, kStrip + 14, 100, 22, juce::Justification::centredLeft, false);
        const int r = row != nullptr ? juce::jlimit (0, 5, *row) : 0;
        g.drawText (juce::String (surround::surroundRowName (r)) + " speakers", kSurRow + 4, kStrip + 14, 220, 22, juce::Justification::centredLeft, false);
        g.drawText ("Between speakers", kSurBetween + 4, kStrip + 14, 200, 22, juce::Justification::centredLeft, false);
    }
    else if (section == SeptimaProcessor::surroundTab)
    {
        const auto area = juce::Rectangle<int> (kTexture, kStrip + 34, kWidth - 32 - kTexture, kHeight - kStrip - 60);
        g.setColour (hex (s.ink));
        g.setFont (Skin::font (18, 500));
        g.drawText ("Ready when you are.", area.withHeight (40), juce::Justification::centred, false);
        g.setColour (hex (s.dim));
        g.setFont (Skin::font (15));
        g.drawText ("Surround needs a track with more than two channels. Put Septima on one,", area.withTrimmedTop (44).withHeight (24), juce::Justification::centred, false);
        g.drawText ("from LCR up to 9.1.6, and your speakers appear here.", area.withTrimmedTop (68).withHeight (24), juce::Justification::centred, false);
    }
}

SeptimaEditor::SeptimaEditor (SeptimaProcessor& p)
    : AudioProcessorEditor (p), processor (p), stage (skin), dial (p, skin), bar (p, skin), previous (skin, "<", false), next (skin, ">", false), compare (skin), algorithms (p, skin), tabs (p, skin), modes (p, skin), map (p, skin), duckMeter (skin, p.duckCut), compMeter (skin, p.compCut), colours (skin, -1), browser (p, skin), schemes (skin, [this] { recolour(); }), title (skin), about (skin)
{
    setLookAndFeel (&look);
    addAndMakeVisible (stage);
    stage.setBounds (0, 0, kWidth, kHeight);
    stage.onPress = [this] { closePanels(); };
    stage.addAndMakeVisible (dial);
    dial.setBounds (590 - 200, 104, 400, 400);
    stage.addAndMakeVisible (algorithms);
    algorithms.setBounds (590 - 108, 70, 216, 32);

    const auto add = [this] (int id, Knob::Kind kind, juce::Rectangle<int> area) {
        knobs.push_back (std::make_unique<Knob> (processor, skin, id, kind));
        knobs.back()->setBounds (area);
        stage.addAndMakeVisible (*knobs.back());
    };
    const auto large = [&] (int id, int column, int row) { add (id, Knob::Kind::large, juce::Rectangle<int> (120, 136).withCentre ({ column, 226 + row * 156 })); };
    using namespace param;
    large (pre, 109, 0);
    large (size, 263, 0);
    large (mod, 109, 1);
    large (roll, 263, 1);
    large (early, 917, 0);
    large (late, 1071, 0);
    large (mix, 917, 1);
    large (out, 1071, 1);
    const auto group = [&] (int x, int width, std::initializer_list<int> ids, std::vector<juce::Component*>& into) {
        for (const int id : ids)
        {
            add (id, Knob::Kind::small, { x, kStrip + 46, width, 104 });
            into.push_back (knobs.back().get());
            x += width;
        }
    };
    group (kTexture, kSmall, { diff, dens }, reverbParts);
    group (kEarly, kSmall, { esel, eroll }, reverbParts);
    group (kDecay, kSmall, { lfm, lfx, hfm, hfx, vlf }, reverbParts);
    group (kDelay, kSmall, { dms, ddb, dmod }, reverbParts);
    group (kLowCut + (kCut - kBand) / 2, kBand, { lcHz }, eqParts);
    group (kLow, kBand, { loDb, loHz, loQ }, eqParts);
    group (kMid, kBand, { midDb, midHz, midQ }, eqParts);
    group (kHigh, kBand, { hiDb, hiHz, hiQ }, eqParts);
    group (kHighCut + (kCut - kBand) / 2, kBand, { hcHz }, eqParts);
    const auto toggle = [&] (int id, int x) {
        switches.push_back (std::make_unique<ParamSwitch> (processor, skin, id));
        switches.back()->setBounds (x, kStrip + 13, 40, 24);
        stage.addAndMakeVisible (*switches.back());
        eqParts.push_back (switches.back().get());
    };
    toggle (eqOn, kEq);
    toggle (lcOn, kLowCut + kCut - 42);
    toggle (loOn, kLow + 3 * kBand - 50);
    toggle (midOn, kMid + 3 * kBand - 50);
    toggle (hiOn, kHigh + 3 * kBand - 50);
    toggle (hcOn, kHighCut + kCut - 42);
    const auto shape = [&] (int id, int x, bool high) {
        shapes.push_back (std::make_unique<ShapeSwitch> (processor, skin, id, high));
        shapes.back()->setBounds (x, kStrip + 13, 52, 24);
        stage.addAndMakeVisible (*shapes.back());
        eqParts.push_back (shapes.back().get());
    };
    const auto band = [] (int id) {
        if (id == lcHz) return int (lcOn);
        if (id >= loShelf && id <= loQ) return int (loOn);
        if (id >= midDb && id <= midQ) return int (midOn);
        if (id >= hiShelf && id <= hiQ) return int (hiOn);
        if (id == hcHz) return int (hcOn);
        return -1;
    };
    for (auto& k : knobs)
        if (const int on = band (k->parameterId()); on >= 0)
            k->onTouch = [this, on] {
                for (const int s : { int (eqOn), on })
                    if (processor.value (s) < 0.5) setParameter (processor, s, 1);
            };
    shape (loShelf, kLow + 3 * kBand - 50 - 58, false);
    shape (hiShelf, kHigh + 3 * kBand - 50 - 58, true);
    group (kDuck, kSmall, { duckThr, duckRatio, duckAtk, duckRel, duckTrim }, dynamicParts);
    group (kComp, kSmall, { compThr, compRatio, compAtk, compRel, compGain }, dynamicParts);
    const auto dynamicToggle = [&] (int id, int x) {
        toggle (id, x);
        eqParts.pop_back();
        dynamicParts.push_back (switches.back().get());
    };
    dynamicToggle (duckOn, kDuck);
    dynamicToggle (compOn, kComp);
    const auto choice = [&] (int id, juce::StringArray names, juce::Rectangle<int> area, const char* tip) {
        choices.push_back (std::make_unique<ChoiceSwitch> (processor, skin, id, names));
        choices.back()->setBounds (area);
        choices.back()->setTooltip (tip);
        stage.addAndMakeVisible (*choices.back());
        dynamicParts.push_back (choices.back().get());
    };
    choice (duckAll, { "Tail only", "All" }, { kDuck + 120, kStrip + 12, 124, 26 }, "Duck only the reverb tail, or the early reflections too");
    choice (duckKey, { "Sidechain" }, { kDuck + 254, kStrip + 12, 96, 26 }, "Duck from the plugin's sidechain input instead of its own input");
    for (auto* m : { &duckMeter, &compMeter })
    {
        stage.addAndMakeVisible (*m);
        dynamicParts.push_back (m);
    }
    duckMeter.setBounds (kDuck + 5 * kSmall + 6, kStrip + 50, 30, 98);
    compMeter.setBounds (kComp + 5 * kSmall + 6, kStrip + 50, 30, 98);
    for (int r = 0; r < 6; ++r)
    {
        group (kSurRow, kSmall, { trim0 + r, lag0 + r, width0 + r }, surroundParts);
        for (int k = 0; k < 3; ++k) rowParts[std::size_t (r)].push_back (surroundParts[surroundParts.size() - 3 + std::size_t (k)]);
    }
    group (kSurBetween, kSmall, { surFeed, surFeedMs }, surroundParts);
    for (const auto& [id, label, y, tip] : std::initializer_list<std::tuple<int, const char*, int, const char*>> {
             { surToCentre, "Crossfeed to centre", 0, "Let the reverb from other speakers reach the centre speaker" },
             { surMonoCentre, "Mono to centre", 1, "Send a mono input to the centre speaker instead of left and right" },
             { surFlip, "Swap side and rear", 2, "Treat the side speakers as rear and the rear as side" } })
    {
        choices.push_back (std::make_unique<ChoiceSwitch> (processor, skin, id, juce::StringArray { label }));
        choices.back()->setBounds (kSurSwitch, kStrip + 48 + y * 36, 168, 28);
        choices.back()->setTooltip (tip);
        stage.addAndMakeVisible (*choices.back());
        surroundParts.push_back (choices.back().get());
    }
    for (auto* c : std::initializer_list<juce::Component*> { &modes, &map })
    {
        stage.addAndMakeVisible (c);
        surroundParts.push_back (c);
    }
    modes.setBounds (kTexture + 96, kStrip + 12, 230, 26);
    map.setBounds (kTexture + 60, kStrip + 46, 180, 118);
    map.onPick = [this] { showTab(); };
    stage.row = &processor.surroundRow;
    stage.surround = [this] { return processor.speakers().surround; };
    stage.addAndMakeVisible (tabs);
    tabs.setBounds (32, kStrip + 16, 120, 4 * SectionTabs::kRow);
    tabs.onChange = [this] { showTab(); };
    stage.tab = &processor.tab;

    for (auto* c : std::initializer_list<juce::Component*> { &title, &bar, &previous, &next, &colours, &compare }) stage.addAndMakeVisible (c);
    title.setBounds (24, 16, 122, 44);
    title.setTooltip ("Version, links and licence");
    title.onClick = [this] {
        const bool was = about.isVisible();
        closePanels();
        if (! was) about.open();
    };
    about.onClose = [this] { closePanels(); };
    bar.setBounds (375, 14, 430, 48);
    previous.setBounds (375, 14, 48, 48);
    next.setBounds (757, 14, 48, 48);
    colours.setBounds (1030, 16, 52, 44);
    compare.setBounds (1092, 16, 56, 44);
    previous.setTitle ("Previous preset");
    next.setTitle ("Next preset");
    compare.setTitle ("Compare A and B");
    compare.setTooltip ("Switch between two versions of the sound");
    previous.onClick = [this] { step (-1); };
    next.onClick = [this] { step (1); };
    compare.onClick = [this] {
        processor.swapSlots();
        refresh();
    };
    bar.onClick = [this] {
        const bool was = browser.isVisible();
        closePanels();
        if (! was) browser.open();
    };
    colours.onClick = [this] {
        const bool was = schemes.isVisible();
        closePanels();
        schemes.setVisible (! was);
        schemes.toFront (false);
    };
    browser.onClose = [this] { closePanels(); };
    stage.addChildComponent (browser);
    stage.addChildComponent (schemes);
    stage.addChildComponent (about);
    about.setTopLeftPosition (32, 68);
    browser.setBounds (240, 72, 700, 560);
    schemes.setTopLeftPosition (kWidth - 32 - schemes.getWidth(), 68);

    setResizable (true, true);
    setResizeLimits (kWidth * 6 / 10, kHeight * 6 / 10, kWidth * 2, kHeight * 2);
    getConstrainer()->setFixedAspectRatio (double (kWidth) / kHeight);
    setSize (kWidth * 17 / 20, kHeight * 17 / 20);
    recolour();
    showTab();
    refresh();
    startTimerHz (30);
}

SeptimaEditor::~SeptimaEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void SeptimaEditor::recolour()
{
    const auto& s = skin.get();
    look.setColour (juce::TooltipWindow::backgroundColourId, hex (s.sheet));
    look.setColour (juce::TooltipWindow::textColourId, hex (s.ink));
    look.setColour (juce::TooltipWindow::outlineColourId, hex (s.edge));
    repaint();
}

void SeptimaEditor::closePanels()
{
    browser.setVisible (false);
    schemes.setVisible (false);
    about.setVisible (false);
}

void SeptimaEditor::step (int d)
{
    const int n = int (processor.bank().all().size()), now = processor.bank().find (processor.section(), processor.preset());
    processor.load (now < 0 ? 0 : (now + d + n) % n);
    if (browser.isVisible()) browser.open();
    refresh();
}

void SeptimaEditor::refresh()
{
    dial.refresh();
    for (auto& k : knobs) k->refresh();
    bar.refresh();
    compare.show (processor.onB());
    algorithms.refresh();
    if (processor.tab == SeptimaProcessor::eqTab)
    {
        for (auto& s : switches) s->refresh();
        for (auto& s : shapes) s->refresh();
    }
    if (processor.tab == SeptimaProcessor::dynamicsTab)
    {
        for (auto& s : switches) s->refresh();
        for (auto& c : choices) c->refresh();
        duckMeter.refresh();
        compMeter.refresh();
    }
    if (processor.tab == SeptimaProcessor::surroundTab)
    {
        for (auto& c : choices) c->refresh();
        modes.refresh();
        const auto& lay = processor.speakers();
        bool present = false;
        for (int p = 0; p < int (lay.planes.size()); ++p) present = present || surround::planeRow (lay, p, processor.value (param::surFlip) > 0.5) == processor.surroundRow;
        if (! present && ! lay.planes.empty()) processor.surroundRow = surround::planeRow (lay, 0, processor.value (param::surFlip) > 0.5);
        map.refresh();
        if (lay.surround != wasSurround || shownRow != processor.surroundRow) showTab();
    }
}

void SeptimaEditor::showTab()
{
    for (auto* c : reverbParts) c->setVisible (processor.tab == SeptimaProcessor::reverbTab);
    for (auto* c : eqParts) c->setVisible (processor.tab == SeptimaProcessor::eqTab);
    for (auto* c : dynamicParts) c->setVisible (processor.tab == SeptimaProcessor::dynamicsTab);
    wasSurround = processor.speakers().surround;
    shownRow = processor.surroundRow;
    for (auto* c : surroundParts) c->setVisible (processor.tab == SeptimaProcessor::surroundTab && wasSurround);
    for (int r = 0; r < 6; ++r)
        for (auto* c : rowParts[std::size_t (r)]) c->setVisible (processor.tab == SeptimaProcessor::surroundTab && wasSurround && r == shownRow);
    stage.repaint();
}

void SeptimaEditor::paint (juce::Graphics& g) { g.fillAll (hex (skin.get().bg)); }

void SeptimaEditor::resized()
{
    stage.setTransform (juce::AffineTransform::scale (float (getWidth()) / kWidth));
}
