#include "Knob.h"

namespace draw
{
constexpr float kFrom = -0.75f * juce::MathConstants<float>::pi, kSweep = 1.5f * juce::MathConstants<float>::pi;

void arc (juce::Graphics& g, juce::Point<float> c, float r, float from, float to, juce::Colour colour, float width)
{
    juce::Path p;
    p.addCentredArc (c.x, c.y, r, r, 0, kFrom + kSweep * from, kFrom + kSweep * juce::jmax (to, from + 0.0008f), true);
    g.setColour (colour);
    g.strokePath (p, juce::PathStrokeType (width, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

juce::Point<float> onArc (juce::Point<float> c, float r, float n)
{
    return c.getPointOnCircumference (r, kFrom + kSweep * n);
}

void face (juce::Graphics& g, juce::Point<float> c, float r, const Scheme& s, float drop)
{
    const auto area = juce::Rectangle<float> (2 * r, 2 * r).withCentre (c);
    g.setColour (juce::Colour (s.shade));
    g.fillEllipse (area.translated (0, drop));
    g.setGradientFill (juce::ColourGradient (juce::Colour (s.k1), c.x, c.y - r, juce::Colour (s.k2), c.x, c.y + r, false));
    g.fillEllipse (area);
    g.setColour (juce::Colour (s.edge));
    g.drawEllipse (area, 1.0f);
}
}

Knob::Knob (SeptimaProcessor& p, Skin& s, int parameterId, Kind k) : processor (p), skin (s), id (parameterId), kind (k)
{
    setWantsKeyboardFocus (true);
    setTitle (param::spec (id).name);
    setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
}

void Knob::refresh()
{
    const bool now = processor.algorithm() == reverb::Algorithm::nonlinear && (! param::usedByNonlinear (id) || id == param::size);
    const float value = parameter().getValue();
    if (juce::approximatelyEqual (value, shown) && now == idle) return;
    shown = value;
    if (now != idle)
    {
        idle = now;
        setWantsKeyboardFocus (! idle);
        setAlpha (idle ? 0.32f : 1.0f);
    }
    repaint();
}

juce::Rectangle<int> Knob::valueArea() const
{
    return kind == Kind::large ? juce::Rectangle<int> (0, 108, getWidth(), 24) : juce::Rectangle<int> (0, 66, getWidth(), 18);
}

void Knob::drawFocus (juce::Graphics& g)
{
    if (! hasKeyboardFocus (false)) return;
    g.setColour (juce::Colour (skin.get().hot).withAlpha (0.8f));
    g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (1), 12, 1.5f);
}

void Knob::paint (juce::Graphics& g)
{
    const auto& s = skin.get();
    const auto& p = param::spec (id);
    const bool large = kind == Kind::large;
    const float size = large ? 88.0f : 62.0f, u = size / 100, n = parameter().getValue();
    const juce::Point<float> c { getWidth() * 0.5f, large ? 20 + size / 2 : size / 2 + 1 };
    const float zero = p.lo < 0 && p.hi > 0 && p.step > 0 && id != param::mod ? float (-p.lo / (p.hi - p.lo)) : 0.0f;
    const bool isEarly = id == param::early || id == param::esel || id == param::eroll;

    draw::arc (g, c, 44 * u, 0, 1, juce::Colour (s.track), 6 * u);
    draw::arc (g, c, 44 * u, juce::jmin (zero, n), juce::jmax (zero, n), juce::Colour (isEarly ? s.alt : s.hot), 6 * u);
    draw::face (g, c, 33 * u, s, 4 * u);
    juce::Path mark;
    mark.startNewSubPath (draw::onArc (c, 14 * u, n));
    mark.lineTo (draw::onArc (c, 27 * u, n));
    g.setColour (juce::Colour (s.ink));
    g.strokePath (mark, juce::PathStrokeType (4 * u, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    g.setFont (Skin::font (large ? 19.0f : 15.0f, large ? 400 : 500));
    if (editor == nullptr) g.drawText (param::text (id, processor.value (id)), valueArea(), juce::Justification::centred, false);
    g.setColour (juce::Colour (s.dim));
    g.setFont (Skin::font (large ? 16.0f : 14.0f));
    g.drawText (p.label, large ? juce::Rectangle<int> (0, 0, getWidth(), 20) : juce::Rectangle<int> (0, 84, getWidth(), 18), juce::Justification::centred, false);
    drawFocus (g);
}

// Turning

void Knob::mouseDown (const juce::MouseEvent& e)
{
    if (idle) return;
    closeEditor (true);
    moved = false;
    lastY = e.position.y;
    position = parameter().getValue();
    dragging = true;
    parameter().beginChangeGesture();
}

void Knob::mouseDrag (const juce::MouseEvent& e)
{
    if (! dragging) return;
    if (! moved && e.mouseWasDraggedSinceMouseDown() && onTouch) onTouch();
    moved = moved || e.mouseWasDraggedSinceMouseDown();
    position = juce::jlimit (0.0f, 1.0f, position + (lastY - e.position.y) / travel() / (e.mods.isShiftDown() ? 6.0f : 1.0f));
    lastY = e.position.y;
    if (moved) parameter().setValueNotifyingHost (parameter().convertTo0to1 (parameter().convertFrom0to1 (position)));
    refresh();
}

void Knob::mouseUp (const juce::MouseEvent& e)
{
    if (! dragging) return;
    dragging = false;
    parameter().endChangeGesture();
    if (! moved && e.getNumberOfClicks() == 1 && valueArea().contains (e.getPosition())) typeValue();
}

void Knob::setOnce (float n)
{
    if (! resetting && onTouch) onTouch();
    parameter().beginChangeGesture();
    parameter().setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, n));
    parameter().endChangeGesture();
    refresh();
}

void Knob::mouseDoubleClick (const juce::MouseEvent&)
{
    if (idle) return;
    closeEditor (false);
    resetting = true;
    setOnce (parameter().convertTo0to1 (float (processor.home (id))));
    resetting = false;
}

void Knob::nudge (int direction, bool coarse)
{
    const auto& s = param::spec (id);
    if (s.step > 0) setOnce (parameter().convertTo0to1 (juce::jlimit (float (s.lo), float (s.hi), float (processor.value (id) + direction * s.step * (coarse ? 5 : 1)))));
    else setOnce (parameter().getValue() + float (direction) * (coarse ? 0.05f : 0.01f));
}

void Knob::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    if (! idle && ! juce::approximatelyEqual (w.deltaY, 0.0f)) nudge ((w.deltaY > 0) != w.isReversed ? 1 : -1, e.mods.isCommandDown());
}

bool Knob::keyPressed (const juce::KeyPress& k)
{
    if (idle) return false;
    if (k == juce::KeyPress::upKey || k == juce::KeyPress::rightKey) nudge (1, false);
    else if (k == juce::KeyPress::downKey || k == juce::KeyPress::leftKey) nudge (-1, false);
    else if (k == juce::KeyPress::pageUpKey) nudge (1, true);
    else if (k == juce::KeyPress::pageDownKey) nudge (-1, true);
    else if (k == juce::KeyPress::returnKey) typeValue();
    else return false;
    return true;
}

// Typing a value

void Knob::typeValue()
{
    const auto& s = skin.get();
    editor = std::make_unique<juce::TextEditor>();
    editor->setFont (Skin::font (kind == Kind::large ? 18.0f : 15.0f));
    editor->setJustification (juce::Justification::centred);
    editor->setColour (juce::TextEditor::backgroundColourId, juce::Colour (s.pill));
    editor->setColour (juce::TextEditor::textColourId, juce::Colour (s.ink));
    editor->setColour (juce::TextEditor::highlightColourId, juce::Colour (s.hot));
    editor->setColour (juce::TextEditor::highlightedTextColourId, juce::Colour (s.onHot));
    editor->setColour (juce::TextEditor::outlineColourId, juce::Colour (s.hot));
    editor->setColour (juce::TextEditor::focusedOutlineColourId, juce::Colour (s.hot));
    editor->setColour (juce::CaretComponent::caretColourId, juce::Colour (s.ink));
    editor->setText (param::text (id, processor.value (id)).replace (juce::String::fromUTF8 ("\xc3\x97 "), ""), false);
    addAndMakeVisible (*editor);
    editor->setBounds (valueArea().withSizeKeepingCentre (juce::jmin (getWidth() - 4, 96), valueArea().getHeight() + 4));
    editor->onReturnKey = editor->onFocusLost = [this] { closeEditor (true); };
    editor->onEscapeKey = [this] { closeEditor (false); };
    editor->grabKeyboardFocus();
    editor->selectAll();
    repaint();
}

void Knob::closeEditor (bool keep)
{
    if (editor == nullptr) return;
    const auto old = std::shared_ptr<juce::TextEditor> (std::move (editor));
    old->onReturnKey = old->onFocusLost = old->onEscapeKey = nullptr;
    if (keep && old->getText().containsAnyOf ("0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ")) setOnce (parameter().convertTo0to1 (float (param::parse (id, old->getText()))));
    old->setVisible (false);
    juce::MessageManager::callAsync ([old] {});
    repaint();
}

std::unique_ptr<juce::AccessibilityHandler> Knob::createAccessibilityHandler()
{
    struct Value final : juce::AccessibilityValueInterface
    {
        explicit Value (Knob& k) : knob (k) {}
        bool isReadOnly() const override { return knob.idle; }
        double getCurrentValue() const override { return knob.processor.value (knob.id); }
        juce::String getCurrentValueAsString() const override { return param::text (knob.id, getCurrentValue()); }
        void setValue (double v) override { knob.setOnce (knob.parameter().convertTo0to1 (float (v))); }
        void setValueAsString (const juce::String& t) override { setValue (param::parse (knob.id, t)); }
        AccessibleValueRange getRange() const override
        {
            const auto& s = param::spec (knob.id);
            return { { s.lo, s.hi }, s.step > 0 ? s.step : (s.hi - s.lo) / 100 };
        }
        Knob& knob;
    };
    return std::make_unique<juce::AccessibilityHandler> (*this, juce::AccessibilityRole::slider, juce::AccessibilityActions(), juce::AccessibilityHandler::Interfaces { std::make_unique<Value> (*this) });
}

// The large dial

Dial::Dial (SeptimaProcessor& p, Skin& s) : Knob (p, s, param::rt, Kind::large) {}

void Dial::refresh()
{
    const auto now = processor.algorithm();
    const auto c = processor.controls();
    std::array<double, kRings> next {};
    if (now != reverb::Algorithm::nonlinear)
        for (std::size_t i = 0; i < next.size(); ++i) next[i] = reverb::decaySeconds (c, reverb::factoryLaws().late[now == reverb::Algorithm::v2 ? 1 : 0], kHz[i]);
    id = now == reverb::Algorithm::nonlinear ? param::size : param::rt;
    const float value = parameter().getValue();
    if (now == algorithm && next == seconds && juce::approximatelyEqual (value, shown)) return;
    if (now != algorithm)
    {
        setTitle (param::spec (id).name);
        invalidateAccessibilityHandler();
    }
    algorithm = now;
    seconds = next;
    shown = value;
    repaint();
}

juce::Rectangle<int> Dial::valueArea() const
{
    return juce::Rectangle<float> (130 * unit(), 60 * unit()).withCentre ({ 200 * unit(), 186 * unit() }).toNearestInt();
}

bool Dial::hitTest (int x, int y)
{
    return juce::Point<float> (float (x), float (y)).getDistanceFrom ({ 200 * unit(), 200 * unit() }) < 190 * unit();
}

int Dial::ringAt (juce::Point<float> p) const
{
    if (algorithm == reverb::Algorithm::nonlinear) return -1;
    const juce::Point<float> c { 200 * unit(), 200 * unit() };
    const float r = p.getDistanceFrom (c) / unit(), angle = std::abs (c.getAngleToPoint (p));
    const int ring = int (std::lround ((146 - r) / 9));
    return angle < 0.77f * juce::MathConstants<float>::pi && ring >= 0 && ring < kRings && r < 151 ? ring : -1;
}

void Dial::mouseMove (const juce::MouseEvent& e)
{
    const int ring = ringAt (e.position);
    if (ring == hovered) return;
    hovered = ring;
    repaint();
}

void Dial::mouseExit (const juce::MouseEvent&)
{
    hovered = -1;
    repaint();
}

void Dial::paint (juce::Graphics& g)
{
    const auto& s = skin.get();
    const float u = unit(), n = parameter().getValue();
    const juce::Point<float> c { 200 * u, 200 * u };
    const bool gate = algorithm == reverb::Algorithm::nonlinear;

    draw::face (g, c, 158 * u, s, 6 * u);
    draw::arc (g, c, 176 * u, 0, 1, juce::Colour (s.track), 10 * u);
    draw::arc (g, c, 176 * u, 0, n, juce::Colour (s.hot), 10 * u);
    const auto handle = juce::Rectangle<float> (22 * u, 22 * u).withCentre (draw::onArc (c, 176 * u, n));
    g.setColour (juce::Colour (s.k1));
    g.fillEllipse (handle);
    g.setColour (juce::Colour (s.hot));
    g.drawEllipse (handle, 5 * u);

    if (! gate)
        for (int i = 0; i < kRings; ++i)
        {
            const float r = (146 - 9 * float (i)) * u, to = processor.parameter (param::rt).convertTo0to1 (float (juce::jlimit (0.1, 30.0, seconds[std::size_t (i)])));
            const bool lit = i == hovered;
            draw::arc (g, c, r, 0, 1, juce::Colour (s.track).withMultipliedAlpha (0.75f), 4 * u);
            draw::arc (g, c, r, 0, to, juce::Colour (s.hot).withMultipliedAlpha (lit ? 1.0f : hovered >= 0 ? 0.35f : 1 - 0.1f * float (i)), (lit ? 6.0f : 4.0f) * u);
        }

    const auto line = [&] (const juce::String& t, float y, float size, int weight, juce::uint32 colour) {
        g.setColour (juce::Colour (colour));
        g.setFont (Skin::font (size * u, weight));
        g.drawText (t, juce::Rectangle<float> (0, (y - size) * u, 400 * u, 2 * size * u), juce::Justification::centred, false);
    };
    if (gate)
    {
        line (param::text (param::size, processor.value (param::size)), 192, processor.value (param::size) <= 0 || processor.value (param::size) >= 30 ? 64 : 84, 300, s.ink);
        line ("gated length", 242, 17, 400, s.dim);
    }
    else
    {
        const double v = hovered >= 0 ? seconds[std::size_t (hovered)] : processor.value (param::rt);
        const double hz = hovered >= 0 ? kHz[std::size_t (hovered)] : 0;
        line (juce::String (v, v < 9.995 ? 2 : 1), 186, 54, 300, s.ink);
        line (hovered < 0 ? juce::String ("seconds") : "s at " + (hz < 1000 ? juce::String (hz, 0) + " Hz" : juce::String (hz / 1000, 0) + " kHz"), 222, 17, 400, s.dim);
        line ("Low to high frequencies", 302, 13.5f, 400, s.dim);
        line ("outer ring to inner", 319, 13.5f, 400, s.dim);
    }
    line (gate ? "Size" : "Reverb time", 386, 20, 400, s.ink);
}
