#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
    const char* const pNames[]  = { "en", "mode", "num", "den", "ms", "fb", "lp", "hp", "bits", "width", "vol", "pan" };
    const char* const pLabels[] = { "On", "Time Mode", "Numerator", "Denominator", "Time ms", "Feedback",
                                    "Lowpass", "Hipass", "Resolution", "Width", "Volume", "Pan" };

    juce::NormalisableRange<float> logRange (float lo, float hi)
    {
        return { lo, hi,
                 [] (float s, float e, float t) { return s * std::pow (e / s, t); },
                 [] (float s, float e, float v) { return std::log (v / s) / std::log (e / s); },
                 [] (float s, float e, float v) { return juce::jlimit (s, e, v); } };
    }

    float dbToGain (float db) { return db <= -59.9f ? 0.0f : std::pow (10.0f, db / 20.0f); }

    juce::String dbText (float v, int, bool off)
    {
        if (v <= -59.9f) return off ? "OFF" : "-inf dB";
        return (v > 0 ? "+" : "") + juce::String (v, 1) + " dB";
    }
}

//==============================================================================
QuickDelayProcessor::QuickDelayProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout())
{
    for (int t = 0; t < NumTaps; ++t)
        for (int p = 0; p < NumP; ++p)
            raw[(size_t) t][(size_t) p] = apvts.getRawParameterValue (paramId (t, p));
    wetParam  = apvts.getRawParameterValue ("wet");
    dryParam  = apvts.getRawParameterValue ("dry");
    soloParam = apvts.getRawParameterValue ("solo");
    for (auto& l : links) l = false;
}

juce::String QuickDelayProcessor::paramId (int tap, int p)
{
    return "t" + juce::String (tap + 1) + "_" + pNames[p];
}

float QuickDelayProcessor::defaultValue (int tap, int p)
{
    switch (p)
    {
        case En:    return tap == 0 ? 1.0f : 0.0f;
        case Mode:  return 0.0f;
        case Num:   return (float) (tap + 1);
        case Den:   return 8.0f;
        case Ms:    return 250.0f * (float) (tap + 1);
        case Fb:    return -12.0f;
        case Lp:    return 20000.0f;
        case Hp:    return 20.0f;
        case Bits:  return 24.0f;
        case Width: return 1.0f;
        case Vol:   return 0.0f;
        case Pan:   return 0.0f;
        default:    return 0.0f;
    }
}

int QuickDelayProcessor::linkGroup (int p)
{
    if (p >= Mode && p <= Ms) return 0;
    if (p >= Fb && p <= Pan)  return p - 4;
    return -1;
}

juce::AudioProcessorValueTreeState::ParameterLayout QuickDelayProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    using F = juce::AudioParameterFloat;
    using A = juce::AudioParameterFloatAttributes;

    layout.add (std::make_unique<F> (juce::ParameterID { "wet", 1 }, "Wet", juce::NormalisableRange<float> (-60.0f, 12.0f, 0.1f), -6.0f,
                                     A().withStringFromValueFunction ([] (float v, int n) { return dbText (v, n, false); })));
    layout.add (std::make_unique<F> (juce::ParameterID { "dry", 1 }, "Dry", juce::NormalisableRange<float> (-60.0f, 12.0f, 0.1f), 0.0f,
                                     A().withStringFromValueFunction ([] (float v, int n) { return dbText (v, n, false); })));
    layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "solo", 1 }, "Solo Active Tap", false));

    for (int t = 0; t < NumTaps; ++t)
    {
        auto group = std::make_unique<juce::AudioProcessorParameterGroup> ("tap" + juce::String (t + 1), "Tap " + juce::String (t + 1), "|");
        auto name = [t] (int p) { return "T" + juce::String (t + 1) + " " + pLabels[p]; };
        auto id   = [t] (int p) { return juce::ParameterID { paramId (t, p), 1 }; };

        group->addChild (std::make_unique<juce::AudioParameterBool> (id (En), name (En), defaultValue (t, En) > 0.5f));
        group->addChild (std::make_unique<juce::AudioParameterChoice> (id (Mode), name (Mode),
                                                                        juce::StringArray { "Normal", "Dotted", "Triplet", "ms" }, 0));
        group->addChild (std::make_unique<F> (id (Num), name (Num), juce::NormalisableRange<float> (1.0f, 32.0f, 1.0f), defaultValue (t, Num)));
        group->addChild (std::make_unique<F> (id (Den), name (Den), juce::NormalisableRange<float> (1.0f, 64.0f, 1.0f), defaultValue (t, Den)));
        group->addChild (std::make_unique<F> (id (Ms), name (Ms), logRange (1.0f, 10000.0f), defaultValue (t, Ms),
                                              A().withLabel ("ms")));
        group->addChild (std::make_unique<F> (id (Fb), name (Fb), juce::NormalisableRange<float> (-60.0f, 0.0f, 0.1f), defaultValue (t, Fb),
                                              A().withStringFromValueFunction ([] (float v, int n) { return dbText (v, n, true); })));
        group->addChild (std::make_unique<F> (id (Lp), name (Lp), logRange (20.0f, 20000.0f), defaultValue (t, Lp), A().withLabel ("Hz")));
        group->addChild (std::make_unique<F> (id (Hp), name (Hp), logRange (20.0f, 20000.0f), defaultValue (t, Hp), A().withLabel ("Hz")));
        group->addChild (std::make_unique<F> (id (Bits), name (Bits), juce::NormalisableRange<float> (1.0f, 24.0f, 1.0f), defaultValue (t, Bits),
                                              A().withLabel ("bits")));
        group->addChild (std::make_unique<F> (id (Width), name (Width), juce::NormalisableRange<float> (-1.0f, 1.0f, 0.01f), defaultValue (t, Width)));
        group->addChild (std::make_unique<F> (id (Vol), name (Vol), juce::NormalisableRange<float> (-60.0f, 12.0f, 0.1f), defaultValue (t, Vol),
                                              A().withStringFromValueFunction ([] (float v, int n) { return dbText (v, n, false); })));
        group->addChild (std::make_unique<F> (id (Pan), name (Pan), juce::NormalisableRange<float> (-1.0f, 1.0f, 0.01f), defaultValue (t, Pan)));
        layout.add (std::move (group));
    }
    return layout;
}

float QuickDelayProcessor::globalValue (const char* id) const
{
    if (auto* v = apvts.getRawParameterValue (id)) return v->load();
    return 0.0f;
}

static void setPlain (juce::RangedAudioParameter* p, float plain)
{
    if (p == nullptr) return;
    const float norm = p->convertTo0to1 (plain);
    if (std::abs (norm - p->getValue()) < 1.0e-7f) return;
    p->beginChangeGesture();
    p->setValueNotifyingHost (norm);
    p->endChangeGesture();
}

void QuickDelayProcessor::setTapValue (int tap, int p, float plain)
{
    setPlain (apvts.getParameter (paramId (tap, p)), plain);
}

void QuickDelayProcessor::setGlobalValue (const char* id, float plain)
{
    setPlain (apvts.getParameter (id), plain);
}

double QuickDelayProcessor::tapSeconds (int t) const
{
    const int mode = (int) tapValue (t, Mode);
    if (mode == Millis) return tapValue (t, Ms) / 1000.0;
    double sec = 4.0 * tapValue (t, Num) / std::max (1.0f, tapValue (t, Den)) * 60.0 / std::max (1.0, bpm.load());
    if (mode == Dotted)  sec *= 1.5;
    if (mode == Triplet) sec *= 2.0 / 3.0;
    return sec;
}

//==============================================================================
bool QuickDelayProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet(), out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::stereo() && out != juce::AudioChannelSet::mono()) return false;
    return in == out;
}

void QuickDelayProcessor::prepareToPlay (double sampleRate, int)
{
    sr = sampleRate > 0 ? sampleRate : 44100.0;
    bufLen = (int) std::ceil (sr * MaxSeconds) + 8;
    for (auto& t : taps)
    {
        t.bufL.assign ((size_t) bufLen, 0.0f);
        t.bufR.assign ((size_t) bufLen, 0.0f);
        t.lpL.reset(); t.lpR.reset(); t.hpL.reset(); t.hpR.reset();
        t.gain = 0.0f;
    }
    wpos = 0;
    firstBlock = true;
}

void QuickDelayProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    const int numCh = buffer.getNumChannels();
    if (n == 0 || numCh == 0 || bufLen == 0) return;

    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
            if (auto b = pos->getBpm())
                if (*b > 0) bpm = *b;

    struct Coef
    {
        float dtg, gtg, fbg, la1, la2, la3, ha1, ha2, ha3, q, w, pl, pr;
        bool lpOn, hpOn;
    };
    std::array<Coef, NumTaps> c {};

    const bool solo = soloParam->load() > 0.5f;
    const int act = activeTap.load();
    const float lim = (float) (0.45 * sr);
    constexpr float k = 1.414213562f;

    for (int t = 0; t < NumTaps; ++t)
    {
        auto& cc = c[(size_t) t];
        cc.dtg = (float) juce::jlimit (1.0, (double) bufLen - 4, tapSeconds (t) * sr);
        if (firstBlock) taps[(size_t) t].dcur = cc.dtg;

        const bool on = solo ? (t == act) : tapValue (t, En) > 0.5f;
        cc.gtg = on ? dbToGain (tapValue (t, Vol)) : 0.0f;
        cc.fbg = on ? dbToGain (tapValue (t, Fb)) : 0.0f;

        const float lpF = tapValue (t, Lp);
        cc.lpOn = lpF < 19990.0f && lpF < lim;
        float g = (float) std::tan (juce::MathConstants<double>::pi * std::min (lpF, lim) / sr);
        cc.la1 = 1.0f / (1.0f + g * (g + k)); cc.la2 = g * cc.la1; cc.la3 = g * cc.la2;

        const float hpF = tapValue (t, Hp);
        cc.hpOn = hpF > 20.5f;
        g = (float) std::tan (juce::MathConstants<double>::pi * std::min (hpF, lim) / sr);
        cc.ha1 = 1.0f / (1.0f + g * (g + k)); cc.ha2 = g * cc.ha1; cc.ha3 = g * cc.ha2;

        const float bits = std::floor (tapValue (t, Bits));
        cc.q = bits >= 24.0f ? 0.0f : std::pow (2.0f, bits - 1.0f);
        cc.w = tapValue (t, Width);
        const float pan = tapValue (t, Pan);
        cc.pl = std::min (1.0f, 1.0f - pan);
        cc.pr = std::min (1.0f, 1.0f + pan);
    }

    const float wetT = dbToGain (wetParam->load()), dryT = dbToGain (dryParam->load());
    if (firstBlock) { wetG = wetT; dryG = dryT; firstBlock = false; }

    const float dsc = (float) (1.0 - std::exp (-1.0 / (sr * 0.08)));
    const float gsc = (float) (1.0 - std::exp (-1.0 / (sr * 0.01)));
    const float wsc = (float) (1.0 - std::exp (-1.0 / (sr * 0.02)));

    float* L = buffer.getWritePointer (0);
    float* R = numCh > 1 ? buffer.getWritePointer (1) : nullptr;

    for (int i = 0; i < n; ++i)
    {
        const float inL = L[i], inR = R != nullptr ? R[i] : inL;
        float outL = 0.0f, outR = 0.0f;
        wetG += (wetT - wetG) * wsc;
        dryG += (dryT - dryG) * wsc;

        for (int t = 0; t < NumTaps; ++t)
        {
            auto& tp = taps[(size_t) t];
            const auto& cc = c[(size_t) t];
            tp.dcur += (cc.dtg - tp.dcur) * dsc;
            tp.gain += (cc.gtg - tp.gain) * gsc;

            float rp = (float) wpos - tp.dcur;
            if (rp < 0) rp += (float) bufLen;
            const int i0 = (int) rp;
            const float fr = rp - (float) i0;
            const int i1 = i0 + 1 >= bufLen ? 0 : i0 + 1;
            float l = tp.bufL[(size_t) i0] + (tp.bufL[(size_t) i1] - tp.bufL[(size_t) i0]) * fr;
            float r = tp.bufR[(size_t) i0] + (tp.bufR[(size_t) i1] - tp.bufR[(size_t) i0]) * fr;

            if (cc.q > 0.0f)
            {
                l = std::floor (l * cc.q + 0.5f) / cc.q;
                r = std::floor (r * cc.q + 0.5f) / cc.q;
            }
            float band;
            if (cc.lpOn)
            {
                l = tp.lpL.tick (l, cc.la1, cc.la2, cc.la3, band);
                r = tp.lpR.tick (r, cc.la1, cc.la2, cc.la3, band);
            }
            if (cc.hpOn)
            {
                float low = tp.hpL.tick (l, cc.ha1, cc.ha2, cc.ha3, band); l = l - k * band - low;
                low       = tp.hpR.tick (r, cc.ha1, cc.ha2, cc.ha3, band); r = r - k * band - low;
            }

            tp.bufL[(size_t) wpos] = juce::jlimit (-4.0f, 4.0f, inL + l * cc.fbg);
            tp.bufR[(size_t) wpos] = juce::jlimit (-4.0f, 4.0f, inR + r * cc.fbg);

            const float m = (l + r) * 0.5f, s = (l - r) * 0.5f * cc.w;
            outL += (m + s) * tp.gain * cc.pl;
            outR += (m - s) * tp.gain * cc.pr;
        }
        if (++wpos >= bufLen) wpos = 0;

        // safety: never pass invalid values to the host
        if (! std::isfinite (outL) || ! std::isfinite (outR))
        {
            outL = outR = 0.0f;
            for (auto& tp : taps)
            {
                std::fill (tp.bufL.begin(), tp.bufL.end(), 0.0f);
                std::fill (tp.bufR.begin(), tp.bufR.end(), 0.0f);
                tp.lpL.reset(); tp.lpR.reset(); tp.hpL.reset(); tp.hpR.reset();
            }
        }

        if (R != nullptr)
        {
            L[i] = inL * dryG + outL * wetG;
            R[i] = inR * dryG + outR * wetG;
        }
        else
        {
            L[i] = inL * dryG + (outL + outR) * 0.5f * wetG;
        }
    }
}

//==============================================================================
void QuickDelayProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("activeTap", activeTap.load(), nullptr);
    state.setProperty ("uiScale", uiScale.load(), nullptr);
    for (int g = 0; g < NumLinks; ++g)
        state.setProperty ("link" + juce::String (g), links[(size_t) g].load(), nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void QuickDelayProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    auto xml = getXmlFromBinary (data, sizeInBytes);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType())) return;
    auto state = juce::ValueTree::fromXml (*xml);
    apvts.replaceState (state);
    activeTap = juce::jlimit (0, NumTaps - 1, (int) state.getProperty ("activeTap", 0));
    uiScale = juce::jlimit (0.75f, 2.5f, (float) state.getProperty ("uiScale", 1.0f));
    if (auto* ed = dynamic_cast<juce::AudioProcessorEditor*> (getActiveEditor()))
        juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<juce::AudioProcessorEditor> (ed), this]
        {
            if (safe != nullptr) safe->setSize (juce::roundToInt (820 * uiScale.load()), juce::roundToInt (480 * uiScale.load()));
        });
    for (int g = 0; g < NumLinks; ++g)
        links[(size_t) g] = (bool) state.getProperty ("link" + juce::String (g), false);
}

juce::AudioProcessorEditor* QuickDelayProcessor::createEditor() { return new QuickDelayEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new QuickDelayProcessor(); }
