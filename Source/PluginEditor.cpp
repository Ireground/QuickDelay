#include "PluginEditor.h"

namespace
{
    // StageDeck (FabFilter Pro-R-like) dark blue scheme
    const juce::Colour cBgTop   { 0xFF22303F };
    const juce::Colour cBg      { 0xFF111A23 };
    const juce::Colour cPanel   { 0xFF0E161F };
    const juce::Colour cInset   { 0xFF18232F };
    const juce::Colour cInset2  { 0xFF223142 };
    const juce::Colour cLabel   { 0xFF8394A6 };
    const juce::Colour cText    { 0xFFE9EEF3 };
    const juce::Colour cTrack   { 0xFF2C3B4C };
    const juce::Colour cOnAcc   { 0xFF0D151D };   // dark text on coloured pills
    const juce::Colour cOrange  { 0xFFF2C14E };   // gold: selected tap / solo
    const juce::Colour cOrangeH { 0xFFE0AE3A };
    const juce::Colour cBlue    { 0xFF5AB4E8 };
    const juce::Colour cBlueH   { 0xFF479FD2 };
    const juce::Colour cTeal    { 0xFF4FC7B4 };
    const juce::Colour cPurple  { 0xFFA48CF0 };
    const juce::Colour cPurpleH { 0xFF8F77DC };
    const juce::Colour cPurpleL { 0xFF2A2F4A };
    const juce::Colour cGreen   { 0xFF4CC38A };
    const juce::Colour cGreenH  { 0xFF3EAF79 };

    constexpr int W = 820, H = 480;

    juce::Font mono (float size, bool bold = false)
    {
       #if JUCE_WINDOWS
        const juce::String name ("Consolas");
       #else
        const juce::String name (juce::Font::getDefaultMonospacedFontName());
       #endif
        return juce::Font (juce::FontOptions (name, size, bold ? juce::Font::bold : juce::Font::plain));
    }

    const juce::String dotSep (juce::CharPointer_UTF8 ("  \xc2\xb7  "));

    struct Division { int num, den; };
    const Division divisions[] = { { 1, 1 }, { 1, 2 }, { 1, 4 }, { 1, 8 }, { 1, 16 }, { 1, 32 }, { 1, 64 },
                                   { 3, 16 }, { 3, 8 }, { 2, 1 }, { 4, 1 } };

    const char* const rowLabels[] = { "FEEDBACK", "LOWPASS", "HIPASS", "RESOLUTION", "WIDTH", "VOLUME", "PAN" };
    const char* const modeLabels[] = { "NORMAL", "DOTTED", "TRIPLET", "MS" };

    juce::Rectangle<float> rowLinkRect (juce::Rectangle<float> row)  { return { row.getX(), row.getY() + 4, 40, 18 }; }
    juce::Rectangle<float> rowTrackRect (juce::Rectangle<float> row) { return { row.getX() + 136, row.getY(), 208, row.getHeight() }; }
    juce::Rectangle<float> mixTrackRect (juce::Rectangle<float> row) { return { row.getX() + 52, row.getY(), 168, row.getHeight() }; }
}

//==============================================================================
QuickDelayEditor::QuickDelayEditor (QuickDelayProcessor& p)
    : AudioProcessorEditor (p), proc (p)
{
    // dark blue popup menus to match the StageDeck scheme
    auto& lf = getLookAndFeel();
    lf.setColour (juce::PopupMenu::backgroundColourId, cPanel);
    lf.setColour (juce::PopupMenu::textColourId, cText);
    lf.setColour (juce::PopupMenu::highlightedBackgroundColourId, cBlue.withAlpha (0.35f));
    lf.setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
    using R = juce::Rectangle<float>;
    pHeader = R (10, 10, 800, 46);
    pTaps   = R (10, 64, 800, 120);
    for (int i = 0; i < P::NumTaps; ++i) tabs[(size_t) i] = R (24.0f + i * 97.0f, 90, 92, 28);
    timeline = R (24, 124, 772, 50);

    pTime = R (10, 192, 330, 160);
    modeBtns = { R (24, 222, 70, 22), R (98, 222, 70, 22), R (172, 222, 76, 22), R (252, 222, 74, 22) };
    display   = R (24, 252, 220, 56);
    bMenu     = R (252, 252, 74, 26);
    bTimeLink = R (252, 282, 74, 26);

    pMix = R (10, 360, 330, 110);
    mixRows = { R (24, 392, 302, 26), R (24, 426, 302, 26) };

    pTap = R (348, 192, 462, 278);
    bEn      = R (362, 222, 92, 22);
    bSolo    = R (460, 222, 116, 22);
    bLinkAll = R (582, 222, 96, 22);
    bReset   = R (684, 222, 112, 22);
    for (int i = 0; i < 7; ++i) rows[(size_t) i] = R (362, 256.0f + i * 29.0f, 434, 26);

    bSize = R (300, 23, 96, 20);

    // Read the saved size before setResizeLimits(): that call triggers resized() at the
    // minimum size, which used to overwrite the saved scale.
    const float s = juce::jlimit (0.75f, 2.5f, proc.uiScale.load());
    setResizable (true, true);
    setResizeLimits (W * 3 / 4, H * 3 / 4, W * 5 / 2, H * 5 / 2);
    if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) W / (double) H);
    setSize (juce::roundToInt (W * s), juce::roundToInt (H * s));
    sizeReady = true;
    startTimerHz (30);
}

//==============================================================================
float QuickDelayEditor::toNorm (int p, float v)
{
    switch (p)
    {
        case P::Fb:    return (v + 60.0f) / 60.0f;
        case P::Lp:
        case P::Hp:    return std::log (v / 20.0f) / std::log (1000.0f);
        case P::Bits:  return (v - 1.0f) / 23.0f;
        case P::Width:
        case P::Pan:   return (v + 1.0f) / 2.0f;
        case P::Vol:   return (v + 60.0f) / 72.0f;
        default:       return 0.0f;
    }
}

float QuickDelayEditor::fromNorm (int p, float n)
{
    n = juce::jlimit (0.0f, 1.0f, n);
    switch (p)
    {
        case P::Fb:    return n * 60.0f - 60.0f;
        case P::Lp:
        case P::Hp:    return 20.0f * std::pow (1000.0f, n);
        case P::Bits:  return std::floor (1.0f + n * 23.0f + 0.5f);
        case P::Width:
        case P::Pan:   return n * 2.0f - 1.0f;
        case P::Vol:   return n * 72.0f - 60.0f;
        default:       return 0.0f;
    }
}

juce::String QuickDelayEditor::formatValue (int p, float v)
{
    auto hz = [] (float f) { return f >= 1000.0f ? juce::String (f / 1000.0f, 2) + " kHz" : juce::String (juce::roundToInt (f)) + " Hz"; };
    switch (p)
    {
        case P::Fb:    return v <= -59.9f ? juce::String ("OFF") : juce::String (v, 1) + " dB";
        case P::Lp:    return v >= 19990.0f ? juce::String ("OPEN") : hz (v);
        case P::Hp:    return v <= 20.5f ? juce::String ("OFF") : hz (v);
        case P::Bits:  return juce::String ((int) v) + " bit";
        case P::Width: return juce::String (v, 2);
        case P::Vol:   return v <= -59.9f ? juce::String ("-inf dB") : (v >= 0 ? "+" : "") + juce::String (v, 1) + " dB";
        case P::Pan:
        {
            const int pc = juce::roundToInt (std::abs (v) * 100.0f);
            return pc == 0 ? juce::String ("C") : (v < 0 ? "L" : "R") + juce::String (pc);
        }
        default: return {};
    }
}

juce::String QuickDelayEditor::shortTime (int t) const
{
    const int mode = (int) proc.tapValue (t, P::Mode);
    if (mode == P::Millis)
    {
        const float ms = proc.tapValue (t, P::Ms);
        return ms >= 1000.0f ? juce::String (ms / 1000.0f, 2) + "s" : juce::String (juce::roundToInt (ms)) + "ms";
    }
    return juce::String ((int) proc.tapValue (t, P::Num)) + "/" + juce::String ((int) proc.tapValue (t, P::Den))
         + (mode == P::Dotted ? "D" : mode == P::Triplet ? "T" : "");
}

void QuickDelayEditor::setTap (int p, float v)
{
    const int a = act();
    proc.setTapValue (a, p, v);
    const int g = P::linkGroup (p);
    if (g < 0 || ! proc.isLinked (g)) return;

    for (int t = 0; t < P::NumTaps; ++t)
    {
        if (t == a) continue;
        if (g == 0)   // time is linked as a whole
            for (int q = P::Mode; q <= P::Ms; ++q) proc.setTapValue (t, q, proc.tapValue (a, q));
        else
            proc.setTapValue (t, p, v);
    }
}

//==============================================================================
double QuickDelayEditor::timelineSeconds() const
{
    const double beat = 60.0 / std::max (1.0, proc.getBpm());
    double maxs = proc.tapSeconds (act());
    for (int t = 0; t < P::NumTaps; ++t)
        if (proc.tapValue (t, P::En) > 0.5f) maxs = std::max (maxs, proc.tapSeconds (t));
    return std::max (4.0 * beat, std::ceil (maxs * 1.12 / beat) * beat);
}

float QuickDelayEditor::markerX (int t) const
{
    return timeline.getX() + 6.0f + (timeline.getWidth() - 12.0f) * (float) (proc.tapSeconds (t) / timelineSeconds());
}

QuickDelayEditor::Target QuickDelayEditor::findTarget (juce::Point<float> pt) const
{
    for (int i = 0; i < P::NumTaps; ++i)
        if (tabs[(size_t) i].contains (pt))
            return { pt.x < tabs[(size_t) i].getX() + 24 ? TabDot : Tab, i };

    if (timeline.contains (pt))
    {
        int best = -1; float bestD = 8.0f;
        for (int t = 0; t < P::NumTaps; ++t)
        {
            if (proc.tapValue (t, P::En) < 0.5f && t != act()) continue;
            const float d = std::abs (pt.x - markerX (t));
            if (d < bestD) { bestD = d; best = t; }
        }
        return best >= 0 ? Target { Marker, best } : Target {};
    }

    for (int i = 0; i < 4; ++i)
        if (modeBtns[(size_t) i].contains (pt)) return { ModeBtn, i };

    if (display.contains (pt))
    {
        if ((int) tv (P::Mode) == P::Millis) return { MsBox, -1 };
        return { pt.x < display.getCentreX() ? FracNum : FracDen, -1 };
    }
    if (bSize.contains (pt))     return { SizeBtn, -1 };
    if (bMenu.contains (pt))     return { MenuBtn, -1 };
    if (bTimeLink.contains (pt)) return { TimeLink, -1 };

    for (int i = 0; i < 2; ++i)
        if (mixTrackRect (mixRows[(size_t) i]).expanded (9, 4).contains (pt)) return { Mix, i };

    if (bEn.contains (pt))      return { EnBtn, -1 };
    if (bSolo.contains (pt))    return { SoloBtn, -1 };
    if (bLinkAll.contains (pt)) return { LinkAll, -1 };
    if (bReset.contains (pt))   return { ResetBtn, -1 };

    for (int i = 0; i < 7; ++i)
    {
        if (rowLinkRect (rows[(size_t) i]).contains (pt)) return { RowLink, i };
        if (rowTrackRect (rows[(size_t) i]).expanded (9, 4).contains (pt)) return { RowSlider, i };
    }
    return {};
}

//==============================================================================
void QuickDelayEditor::mouseMove (const juce::MouseEvent& e)
{
    const auto t = findTarget (pos (e));
    if (! (t == hover)) { hover = t; repaint(); }
}

void QuickDelayEditor::mouseExit (const juce::MouseEvent&)
{
    hover = {};
    repaint();
}

void QuickDelayEditor::mouseDown (const juce::MouseEvent& e)
{
    const auto t = findTarget (pos (e));
    active = {};
    dragStartX = pos (e).x;
    dragStartY = pos (e).y;
    dragShift = e.mods.isShiftDown();

    switch (t.kind)
    {
        case Tab:
        case Marker:   proc.setActiveTap (t.index); break;
        case TabDot:   proc.setTapValue (t.index, P::En, proc.tapValue (t.index, P::En) > 0.5f ? 0.0f : 1.0f); break;
        case ModeBtn:  setTap (P::Mode, (float) t.index); break;
        case MenuBtn:  openDivisionMenu(); break;
        case SizeBtn:  openSizeMenu(); break;
        case TimeLink: proc.setLinked (0, ! proc.isLinked (0)); break;
        case EnBtn:    proc.setTapValue (act(), P::En, tv (P::En) > 0.5f ? 0.0f : 1.0f); break;
        case SoloBtn:  proc.setGlobalValue ("solo", proc.globalValue ("solo") > 0.5f ? 0.0f : 1.0f); break;
        case LinkAll:
        {
            bool all = true;
            for (int g = 0; g < P::NumLinks; ++g) all = all && proc.isLinked (g);
            for (int g = 0; g < P::NumLinks; ++g) proc.setLinked (g, ! all);
            break;
        }
        case ResetBtn:
            for (int p : rowParams) setTap (p, P::defaultValue (act(), p));
            break;
        case RowLink:
        {
            const int g = P::linkGroup (rowParams[t.index]);
            proc.setLinked (g, ! proc.isLinked (g));
            break;
        }
        case RowSlider: active = t; dragStartVal = toNorm (rowParams[t.index], tv (rowParams[t.index])); break;
        case Mix:       active = t; dragStartVal = (proc.globalValue (t.index == 0 ? "wet" : "dry") + 60.0f) / 72.0f; break;
        case FracNum:   active = t; dragStartVal = tv (P::Num); break;
        case FracDen:   active = t; dragStartVal = tv (P::Den); break;
        case MsBox:     active = t; dragStartVal = tv (P::Ms); break;
        case None:
        default: break;
    }
    repaint();
}

void QuickDelayEditor::applyDrag (const juce::MouseEvent& e)
{
    const bool fine = e.mods.isShiftDown();
    if (fine != dragShift)
    {
        // re-anchor so switching to fine mode doesn't jump
        dragShift = fine;
        dragStartX = pos (e).x;
        dragStartY = pos (e).y;
        switch (active.kind)
        {
            case RowSlider: dragStartVal = toNorm (rowParams[active.index], tv (rowParams[active.index])); break;
            case Mix:       dragStartVal = (proc.globalValue (active.index == 0 ? "wet" : "dry") + 60.0f) / 72.0f; break;
            case FracNum:   dragStartVal = tv (P::Num); break;
            case FracDen:   dragStartVal = tv (P::Den); break;
            case MsBox:     dragStartVal = tv (P::Ms); break;
            default: break;
        }
    }
    const auto pt = pos (e);
    const float dx = pt.x - dragStartX, dy = dragStartY - pt.y;

    switch (active.kind)
    {
        case RowSlider:
        {
            const int p = rowParams[active.index];
            const float w = rowTrackRect (rows[(size_t) active.index]).getWidth();
            setTap (p, fromNorm (p, dragStartVal + dx / w * (fine ? 0.15f : 1.0f)));
            break;
        }
        case Mix:
        {
            const float w = mixTrackRect (mixRows[(size_t) active.index]).getWidth();
            const float n = juce::jlimit (0.0f, 1.0f, dragStartVal + dx / w * (fine ? 0.15f : 1.0f));
            proc.setGlobalValue (active.index == 0 ? "wet" : "dry", n * 72.0f - 60.0f);
            break;
        }
        case FracNum:
            setTap (P::Num, juce::jlimit (1.0f, 32.0f, std::floor (dragStartVal + dy / (fine ? 24.0f : 9.0f) + 0.5f)));
            break;
        case FracDen:
            setTap (P::Den, juce::jlimit (1.0f, 64.0f, std::floor (dragStartVal + dy / (fine ? 24.0f : 9.0f) + 0.5f)));
            break;
        case MsBox:
        {
            const float v = dragStartVal * std::pow (2.0f, dy / (fine ? 600.0f : 120.0f));
            setTap (P::Ms, juce::jlimit (1.0f, 10000.0f, std::floor (v * 10.0f + 0.5f) / 10.0f));
            break;
        }
        default: break;
    }
}

void QuickDelayEditor::mouseDrag (const juce::MouseEvent& e)
{
    if (active.kind != None) { applyDrag (e); repaint(); }
}

void QuickDelayEditor::mouseUp (const juce::MouseEvent& e)
{
    active = {};
    hover = findTarget (pos (e));
    repaint();
}

void QuickDelayEditor::mouseDoubleClick (const juce::MouseEvent& e)
{
    const auto t = findTarget (pos (e));
    switch (t.kind)
    {
        case RowSlider: { const int p = rowParams[t.index]; setTap (p, P::defaultValue (act(), p)); break; }
        case Mix:       proc.setGlobalValue (t.index == 0 ? "wet" : "dry", t.index == 0 ? -6.0f : 0.0f); break;
        case FracNum:   setTap (P::Num, 1.0f); break;
        case FracDen:   setTap (P::Den, 8.0f); break;
        case MsBox:     setTap (P::Ms, 250.0f); break;
        default: break;
    }
    active = {};
    repaint();
}

void QuickDelayEditor::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    if (std::abs (w.deltaY) < 1.0e-4f) return;
    const float dir = w.deltaY > 0 ? 1.0f : -1.0f;
    const bool fine = e.mods.isShiftDown();
    const auto t = findTarget (pos (e));
    switch (t.kind)
    {
        case RowSlider:
        {
            const int p = rowParams[t.index];
            const float st = p == P::Bits ? 1.0f / 23.0f : (fine ? 0.002f : 0.01f);
            setTap (p, fromNorm (p, toNorm (p, tv (p)) + dir * st));
            break;
        }
        case Mix:
        {
            const char* id = t.index == 0 ? "wet" : "dry";
            proc.setGlobalValue (id, juce::jlimit (-60.0f, 12.0f, proc.globalValue (id) + dir * (fine ? 0.1f : 0.5f)));
            break;
        }
        case FracNum: setTap (P::Num, juce::jlimit (1.0f, 32.0f, tv (P::Num) + dir)); break;
        case FracDen: setTap (P::Den, juce::jlimit (1.0f, 64.0f, tv (P::Den) + dir)); break;
        case MsBox:
        {
            const float ms = tv (P::Ms);
            const float st = fine ? 0.1f : ms < 100.0f ? 1.0f : ms < 1000.0f ? 5.0f : 25.0f;
            setTap (P::Ms, juce::jlimit (1.0f, 10000.0f, ms + dir * st));
            break;
        }
        default: return;
    }
    repaint();
}

void QuickDelayEditor::openDivisionMenu()
{
    juce::PopupMenu m;
    const bool synced = (int) tv (P::Mode) != P::Millis;
    for (int i = 0; i < (int) std::size (divisions); ++i)
    {
        const auto& d = divisions[i];
        const bool tick = synced && (int) tv (P::Num) == d.num && (int) tv (P::Den) == d.den;
        m.addItem (i + 1, juce::String (d.num) + "/" + juce::String (d.den), true, tick);
    }
    juce::Component::SafePointer<QuickDelayEditor> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this)
                                               .withTargetScreenArea (localAreaToGlobal ((bMenu * uiScale()).toNearestInt())),
                     [safe] (int r)
                     {
                         if (safe == nullptr || r <= 0) return;
                         const auto& d = divisions[r - 1];
                         if ((int) safe->tv (P::Mode) == P::Millis) safe->setTap (P::Mode, 0.0f);
                         safe->setTap (P::Num, (float) d.num);
                         safe->setTap (P::Den, (float) d.den);
                         safe->repaint();
                     });
}

void QuickDelayEditor::openSizeMenu()
{
    juce::PopupMenu m;
    const int pcts[] = { 100, 125, 150, 175, 200 };
    const int cur = juce::roundToInt (uiScale() * 100.0f);
    for (int i = 0; i < 5; ++i)
        m.addItem (i + 1, juce::String (pcts[i]) + "%", true, std::abs (cur - pcts[i]) <= 1);
    juce::Component::SafePointer<QuickDelayEditor> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this)
                                               .withTargetScreenArea (localAreaToGlobal ((bSize * uiScale()).toNearestInt())),
                     [safe, pcts] (int r)
                     {
                         if (safe == nullptr || r <= 0) return;
                         const float f = pcts[r - 1] / 100.0f;
                         safe->setSize (juce::roundToInt (W * f), juce::roundToInt (H * f));
                     });
}

void QuickDelayEditor::resized()
{
    if (sizeReady) proc.uiScale = uiScale();
}

//==============================================================================
void QuickDelayEditor::drawPanel (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& title, juce::Colour dot) const
{
    g.setColour (cPanel);
    g.fillRoundedRectangle (r, 7.0f);
    g.setColour (cLabel);
    g.setFont (mono (12.0f));
    g.drawText (title, r.getX() + 14, r.getY() + 8, r.getWidth() - 40, 14, juce::Justification::centredLeft);
    g.setColour (dot);
    g.fillEllipse (r.getRight() - 19, r.getY() + 11, 8, 8);
}

void QuickDelayEditor::drawPill (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& text,
                                 juce::Colour fill, juce::Colour textCol, float fontSize) const
{
    g.setColour (fill);
    g.fillRoundedRectangle (r, r.getHeight() / 2.0f);
    g.setColour (textCol);
    g.setFont (mono (fontSize, true));
    g.drawText (text, r, juce::Justification::centred);
}

void QuickDelayEditor::drawLine (juce::Graphics& g, juce::Rectangle<float> tr, float n, juce::Colour col, bool hot) const
{
    n = juce::jlimit (0.0f, 1.0f, n);
    const float y = tr.getCentreY(), x = tr.getX() + n * tr.getWidth();
    g.setColour (cTrack);
    g.fillRoundedRectangle (tr.getX(), y - 2, tr.getWidth(), 4.0f, 2.0f);
    g.setColour (col.withAlpha (hot ? 1.0f : 0.85f));
    g.fillRoundedRectangle (tr.getX(), y - 2, std::max (4.0f, x - tr.getX()), 4.0f, 2.0f);

    // round handle (easier to grab than a thin line)
    const float r = hot ? 7.5f : 6.5f;
    g.setColour (juce::Colours::black.withAlpha (0.45f));
    g.fillEllipse (x - r, y - r + 1.5f, r * 2, r * 2);
    g.setColour (col);
    g.fillEllipse (x - r, y - r, r * 2, r * 2);
    g.setColour (hot ? cText : col.brighter (0.4f));
    g.drawEllipse (x - r + 0.75f, y - r + 0.75f, r * 2 - 1.5f, r * 2 - 1.5f, hot ? 1.5f : 1.0f);
}

void QuickDelayEditor::paint (juce::Graphics& g)
{
    g.setGradientFill (juce::ColourGradient (cBgTop, 0, 0, cBg, 0, (float) getHeight(), false));
    g.fillAll();
    g.addTransform (juce::AffineTransform::scale (uiScale()));
    const int a = act();
    const double bpm = proc.getBpm();
    const bool solo = proc.globalValue ("solo") > 0.5f;
    auto hov = [this] (Kind k, int idx = -1) { return hover.kind == k && hover.index == idx && active.kind == None; };

    // ---------- header ----------
    g.setColour (cPanel);
    g.fillRoundedRectangle (pHeader, 7.0f);
    g.setFont (mono (25.0f, true));
    g.setColour (cText);
    g.drawText ("QUICK", pHeader.getX() + 16, pHeader.getY(), 90, pHeader.getHeight(), juce::Justification::centredLeft);
    g.setColour (cBlue);
    g.drawText ("DELAY", pHeader.getX() + 16 + 70, pHeader.getY(), 90, pHeader.getHeight(), juce::Justification::centredLeft);
    g.setFont (mono (11.0f));
    g.setColour (cLabel);
    g.drawText ("8-TAP DELAY", pHeader.getX() + 176, pHeader.getY() + 2, 120, pHeader.getHeight(), juce::Justification::centredLeft);

    {
        drawPill (g, bSize, "SIZE " + juce::String (juce::roundToInt (uiScale() * 100.0f)) + "%",
                  hov (SizeBtn) ? cInset2 : cInset, cText);
        juce::Path tri;
        const float tx = bSize.getRight() - 12, ty = bSize.getCentreY();
        tri.addTriangle (tx - 3.5f, ty - 2, tx + 3.5f, ty - 2, tx, ty + 2.5f);
        g.setColour (cText);
        g.fillPath (tri);
    }

    int onCount = 0;
    for (int t = 0; t < P::NumTaps; ++t) onCount += proc.tapValue (t, P::En) > 0.5f ? 1 : 0;
    {
        const juce::String st = juce::String (bpm, 1) + " BPM" + dotSep + juce::String (onCount) + "/8 ON" + (solo ? dotSep + "SOLO" : juce::String());
        const float pw = st.length() * 6.4f + 22.0f;
        drawPill (g, { pHeader.getRight() - 14 - pw, pHeader.getY() + 13, pw, 20 }, st, solo ? cOrange : cTeal, cOnAcc, 11.0f);
    }

    // ---------- taps ----------
    drawPanel (g, pTaps, "TAPS", cOrange);
    g.setFont (mono (11.0f));
    g.setColour (cLabel);
    g.drawText ("CLICK A TAB OR MARKER TO EDIT   CLICK THE DOT = ON/OFF", pTaps.getX(), pTaps.getY() + 8,
                pTaps.getWidth() - 36, 14, juce::Justification::centredRight);
    for (int i = 0; i < P::NumTaps; ++i)
    {
        const auto r = tabs[(size_t) i];
        const bool sel = i == a, en = proc.tapValue (i, P::En) > 0.5f;
        const bool h = hov (Tab, i) || hov (TabDot, i);
        g.setColour (sel ? (h ? cOrangeH : cOrange) : (h ? cInset2 : cInset));
        g.fillRoundedRectangle (r, r.getHeight() / 2.0f);

        const auto dot = juce::Rectangle<float> (r.getX() + 9, r.getCentreY() - 4.5f, 9, 9);
        if (sel)
        {
            g.setColour (cOnAcc);
            if (en) g.fillEllipse (dot); else g.drawEllipse (dot.reduced (0.5f), 1.4f);
        }
        else if (en) { g.setColour (cGreen); g.fillEllipse (dot); }
        else         { g.setColour (cLabel); g.drawEllipse (dot.reduced (0.5f), 1.4f); }
        if (hov (TabDot, i)) { g.setColour (sel ? cOnAcc : cText); g.drawEllipse (dot.expanded (2.5f), 1.0f); }

        g.setColour (sel ? cOnAcc : (en ? cText : cLabel));
        g.setFont (mono (13.0f, true));
        g.drawText (juce::String (i + 1), r.getX() + 24, r.getY(), 16, r.getHeight(), juce::Justification::centredLeft);
        g.setFont (mono (11.0f));
        g.drawText (shortTime (i), r.getX() + 36, r.getY(), r.getWidth() - 46, r.getHeight(), juce::Justification::centredRight);
    }

    // timeline
    g.setColour (cInset);
    g.fillRoundedRectangle (timeline, 5.0f);
    {
        const double beat = 60.0 / std::max (1.0, bpm);
        const double tmax = timelineSeconds();
        const int bstep = tmax / beat > 48.0 ? 4 : 1;
        const float x0 = timeline.getX() + 6.0f, tw = timeline.getWidth() - 12.0f;
        const float base = timeline.getBottom() - 4.0f, maxH = timeline.getHeight() - 12.0f;
        for (int k = bstep; k * beat < tmax; k += bstep)
        {
            g.setColour (k % 4 == 0 ? cLabel.withAlpha (0.6f) : cInset2);
            const float x = x0 + tw * (float) (k * beat / tmax);
            g.fillRect (x, timeline.getY() + 4, 1.0f, timeline.getHeight() - 8);
        }
        for (int pass = 0; pass < 2; ++pass)
            for (int t = 0; t < P::NumTaps; ++t)
            {
                const bool isAct = t == a, en = proc.tapValue (t, P::En) > 0.5f;
                if ((pass == 0) == isAct || ! (en || isAct)) continue;
                const double sec = proc.tapSeconds (t);
                const float vdb = proc.tapValue (t, P::Vol), fdb = proc.tapValue (t, P::Fb);
                const auto col = isAct ? cOrange : (en ? cText : cLabel);

                if (fdb > -59.9f)   // feedback repeats
                {
                    g.setColour (col.withAlpha (0.3f));
                    float gdb = vdb + fdb;
                    for (int k = 2; k <= 64 && k * sec < tmax && gdb > -60.0f; ++k, gdb += fdb)
                    {
                        const float hh = maxH * juce::jlimit (0.0f, 1.0f, (gdb + 60.0f) / 72.0f);
                        g.fillRect (x0 + tw * (float) (k * sec / tmax) - 1.0f, base - hh, 2.0f, hh);
                    }
                }
                const float hh = maxH * juce::jlimit (0.08f, 1.0f, (vdb + 60.0f) / 72.0f);
                const float x = x0 + tw * (float) (sec / tmax);
                g.setColour (col.withAlpha (en ? 1.0f : 0.5f));
                g.fillRect (x - 1.5f, base - hh, 3.0f, hh);
                g.fillEllipse (x - 3.5f, base - hh - 3.5f, 7.0f, 7.0f);
                g.setFont (mono (10.0f, true));
                g.drawText (juce::String (t + 1), (int) x + 5, (int) timeline.getY() + 2, 14, 12, juce::Justification::centredLeft);
                if (hov (Marker, t)) { g.setColour (col); g.drawEllipse (x - 6, base - hh - 6, 12, 12, 1.2f); }
            }
    }

    // ---------- time ----------
    drawPanel (g, pTime, "TIME", cBlue);
    const int mode = (int) tv (P::Mode);
    for (int i = 0; i < 4; ++i)
    {
        const bool on = mode == i;
        drawPill (g, modeBtns[(size_t) i], modeLabels[i],
                  on ? (hov (ModeBtn, i) ? cBlueH : cBlue) : (hov (ModeBtn, i) ? cInset2 : cInset),
                  on ? cOnAcc : cText);
    }
    g.setColour (cInset);
    g.fillRoundedRectangle (display, 7.0f);
    g.setColour (cBlue);
    if (mode == P::Millis)
    {
        if (hov (MsBox) || active.kind == MsBox) { g.setColour (cInset2); g.fillRoundedRectangle (display.reduced (4), 5.0f); }
        const float ms = tv (P::Ms);
        g.setColour (cBlue);
        g.setFont (mono (30.0f, true));
        g.drawText (ms >= 1000.0f ? juce::String (ms / 1000.0f, 3) + " s" : juce::String (ms, 1) + " ms", display, juce::Justification::centred);
    }
    else
    {
        const auto left = display.withWidth (display.getWidth() / 2), right = left.withX (display.getCentreX());
        if (hov (FracNum) || active.kind == FracNum) { g.setColour (cInset2); g.fillRoundedRectangle (left.reduced (4).withTrimmedRight (8), 5.0f); }
        if (hov (FracDen) || active.kind == FracDen) { g.setColour (cInset2); g.fillRoundedRectangle (right.reduced (4).withTrimmedLeft (8), 5.0f); }
        g.setColour (cBlue);
        g.setFont (mono (32.0f, true));
        g.drawText (juce::String ((int) tv (P::Num)), left.withTrimmedRight (16), juce::Justification::centredRight);
        g.drawText ("/", display.withSizeKeepingCentre (20, display.getHeight()), juce::Justification::centred);
        g.drawText (juce::String ((int) tv (P::Den)), right.withTrimmedLeft (16), juce::Justification::centredLeft);
    }
    {
        drawPill (g, bMenu, "MENU", hov (MenuBtn) ? cInset2 : cInset, cText);
        juce::Path tri;
        const float tx = bMenu.getRight() - 16, ty = bMenu.getCentreY();
        tri.addTriangle (tx - 4, ty - 2, tx + 4, ty - 2, tx, ty + 3);
        g.setColour (cText);
        g.fillPath (tri);
        const bool on = proc.isLinked (0);
        drawPill (g, bTimeLink, "LINK", on ? (hov (TimeLink) ? cPurpleH : cPurple) : (hov (TimeLink) ? cPurpleL : cInset),
                  on ? cOnAcc : cPurple);
    }
    {
        const double sec = proc.tapSeconds (a);
        const double beat = 60.0 / std::max (1.0, bpm);
        juce::String info = mode == P::Millis ? "= " + juce::String (sec / beat, 2) + " beats @ " + juce::String (bpm, 1) + " BPM"
                                              : "= " + juce::String (sec * 1000.0, 1) + " ms @ " + juce::String (bpm, 1) + " BPM";
        if (sec > P::MaxSeconds) info << "  (max 10 s)";
        g.setFont (mono (12.0f));
        g.setColour (cLabel);
        g.drawText (info, 24, 314, 300, 16, juce::Justification::centredLeft);
        g.setFont (mono (10.5f));
        g.drawText (mode == P::Millis ? "DRAG UP/DOWN   WHEEL   DBL-CLICK RESET" : "DRAG NUMBERS UP/DOWN   WHEEL   DBL-CLICK",
                    24, 331, 300, 14, juce::Justification::centredLeft);
    }

    // ---------- mix ----------
    drawPanel (g, pMix, "MIX", cTeal);
    for (int i = 0; i < 2; ++i)
    {
        const auto row = mixRows[(size_t) i];
        const float v = proc.globalValue (i == 0 ? "wet" : "dry");
        g.setFont (mono (12.0f));
        g.setColour (cLabel);
        g.drawText (i == 0 ? "WET" : "DRY", row.getX(), row.getY(), 50, row.getHeight(), juce::Justification::centredLeft);
        drawLine (g, mixTrackRect (row), (v + 60.0f) / 72.0f, cTeal, (active.kind == Mix && active.index == i) || hov (Mix, i));
        g.setFont (mono (13.0f, true));
        g.setColour (cText);
        g.drawText (formatValue (P::Vol, v), row.getRight() - 80, row.getY(), 80, row.getHeight(), juce::Justification::centredRight);
    }

    // ---------- tap ----------
    drawPanel (g, pTap, "TAP " + juce::String (a + 1), cPurple);
    {
        const bool en = tv (P::En) > 0.5f;
        drawPill (g, bEn, en ? "ENABLED" : "DISABLED", en ? (hov (EnBtn) ? cGreenH : cGreen) : (hov (EnBtn) ? cInset2 : cInset),
                  en ? cOnAcc : cLabel);
        drawPill (g, bSolo, "SOLO ACTIVE", solo ? (hov (SoloBtn) ? cOrangeH : cOrange) : (hov (SoloBtn) ? cInset2 : cInset),
                  solo ? cOnAcc : cText);
        bool all = true;
        for (int gr = 0; gr < P::NumLinks; ++gr) all = all && proc.isLinked (gr);
        drawPill (g, bLinkAll, "LINK ALL", all ? (hov (LinkAll) ? cPurpleH : cPurple) : (hov (LinkAll) ? cPurpleL : cInset),
                  all ? cOnAcc : cPurple);
        drawPill (g, bReset, "RESET TAP", hov (ResetBtn) ? cInset2 : cInset, cText);
    }
    for (int i = 0; i < 7; ++i)
    {
        const auto row = rows[(size_t) i];
        const int p = rowParams[i];
        const bool linked = proc.isLinked (P::linkGroup (p));
        drawPill (g, rowLinkRect (row), "LINK", linked ? (hov (RowLink, i) ? cPurpleH : cPurple) : (hov (RowLink, i) ? cPurpleL : cInset),
                  linked ? cOnAcc : cPurple, 10.0f);
        g.setFont (mono (12.0f));
        g.setColour (cLabel);
        g.drawText (rowLabels[i], row.getX() + 50, row.getY(), 86, row.getHeight(), juce::Justification::centredLeft);
        const float v = tv (p);
        drawLine (g, rowTrackRect (row), toNorm (p, v), cPurple, (active.kind == RowSlider && active.index == i) || hov (RowSlider, i));
        g.setFont (mono (13.0f, true));
        g.setColour (cText);
        g.drawText (formatValue (p, v), row.getRight() - 80, row.getY(), 80, row.getHeight(), juce::Justification::centredRight);
    }
}
