#pragma once
#include <JuceHeader.h>
#include "PluginProcessor.h"

class QuickDelayEditor : public juce::AudioProcessorEditor,
                         private juce::Timer
{
public:
    explicit QuickDelayEditor (QuickDelayProcessor&);
    ~QuickDelayEditor() override = default;

    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void resized() override;

private:
    void timerCallback() override { repaint(); }

    enum Kind { None, Tab, TabDot, Marker, ModeBtn, FracNum, FracDen, MsBox, MenuBtn, TimeLink,
                Mix, EnBtn, SoloBtn, LinkAll, ResetBtn, RowLink, RowSlider, SizeBtn };
    struct Target
    {
        Kind kind = None; int index = -1;
        bool operator== (const Target& o) const { return kind == o.kind && index == o.index; }
    };

    Target findTarget (juce::Point<float>) const;
    float markerX (int tap) const;
    double timelineSeconds() const;

    // values
    using P = QuickDelayProcessor;
    int act() const { return proc.getActiveTap(); }
    float tv (int p) const { return proc.tapValue (act(), p); }
    void setTap (int p, float v);                 // honours the LINK switches
    static float toNorm (int p, float v);
    static float fromNorm (int p, float n);
    static juce::String formatValue (int p, float v);
    juce::String shortTime (int tap) const;
    void openDivisionMenu();
    void openSizeMenu();
    float uiScale() const { return (float) getWidth() / 820.0f; }
    juce::Point<float> pos (const juce::MouseEvent& e) const { return e.position / uiScale(); }
    void applyDrag (const juce::MouseEvent&);

    // drawing
    void drawPanel (juce::Graphics&, juce::Rectangle<float>, const juce::String& title, juce::Colour dot) const;
    void drawPill (juce::Graphics&, juce::Rectangle<float>, const juce::String& text, juce::Colour fill,
                   juce::Colour textCol, float fontSize = 11.0f) const;
    void drawLine (juce::Graphics&, juce::Rectangle<float> track, float norm, juce::Colour col, bool hot) const;

    QuickDelayProcessor& proc;

    // layout
    juce::Rectangle<float> pHeader, pTaps, pTime, pMix, pTap, timeline, display, bMenu, bTimeLink,
                           bEn, bSolo, bLinkAll, bReset, bSize;
    std::array<juce::Rectangle<float>, QuickDelayProcessor::NumTaps> tabs;
    std::array<juce::Rectangle<float>, 4> modeBtns;
    std::array<juce::Rectangle<float>, 2> mixRows;
    std::array<juce::Rectangle<float>, 7> rows;
    static constexpr int rowParams[7] = { P::Fb, P::Lp, P::Hp, P::Bits, P::Width, P::Vol, P::Pan };

    Target hover, active;
    float dragStartX = 0, dragStartY = 0, dragStartVal = 0;
    bool dragShift = false;

    bool sizeReady = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (QuickDelayEditor)
};
