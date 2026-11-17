#pragma once
#include <JuceHeader.h>
#include <array>
#include <atomic>
#include <vector>

class QuickDelayProcessor : public juce::AudioProcessor
{
public:
    static constexpr int NumTaps = 8;
    static constexpr double MaxSeconds = 10.0;

    // per-tap parameter indices
    enum P { En, Mode, Num, Den, Ms, Fb, Lp, Hp, Bits, Width, Vol, Pan, NumP };
    // time modes
    enum TimeMode { Normal = 0, Dotted = 1, Triplet = 2, Millis = 3 };

    QuickDelayProcessor();
    ~QuickDelayProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "QuickDelay"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return MaxSeconds; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // ---- parameters ----
    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    static juce::String paramId (int tap, int p);
    static float defaultValue (int tap, int p);

    float tapValue (int tap, int p) const { return raw[(size_t) tap][(size_t) p]->load(); }
    float globalValue (const char* id) const;
    void setTapValue (int tap, int p, float plain);        // message thread, single tap
    void setGlobalValue (const char* id, float plain);     // message thread

    // seconds of delay for a tap at the current tempo
    double tapSeconds (int tap) const;
    double getBpm() const { return bpm.load(); }

    // ---- editor state (saved with the project, not automatable) ----
    int getActiveTap() const { return activeTap.load(); }
    void setActiveTap (int t) { activeTap = juce::jlimit (0, NumTaps - 1, t); }
    // link groups: 0 time, 1 feedback, 2 lowpass, 3 hipass, 4 resolution, 5 width, 6 volume, 7 pan
    static constexpr int NumLinks = 8;
    bool isLinked (int group) const { return links[(size_t) group].load(); }
    void setLinked (int group, bool on) { links[(size_t) group] = on; }
    static int linkGroup (int p);

    // editor size (1.0 = 100%), saved with the project
    std::atomic<float> uiScale { 1.0f };

private:
    struct Svf
    {
        float ic1 = 0, ic2 = 0;
        void reset() { ic1 = ic2 = 0; }
        // returns lowpass, writes band to `band`
        inline float tick (float v0, float a1, float a2, float a3, float& band)
        {
            const float v3 = v0 - ic2;
            const float v1 = a1 * ic1 + a2 * v3;
            const float v2 = ic2 + a2 * ic1 + a3 * v3;
            ic1 = 2.0f * v1 - ic1;
            ic2 = 2.0f * v2 - ic2;
            band = v1;
            return v2;
        }
    };

    struct Tap
    {
        std::vector<float> bufL, bufR;
        float dcur = 1.0f, gain = 0.0f;
        Svf lpL, lpR, hpL, hpR;
    };

    std::array<Tap, NumTaps> taps;
    std::array<std::array<std::atomic<float>*, NumP>, NumTaps> raw {};
    std::atomic<float>* wetParam = nullptr;
    std::atomic<float>* dryParam = nullptr;
    std::atomic<float>* soloParam = nullptr;

    std::atomic<int> activeTap { 0 };
    std::array<std::atomic<bool>, NumLinks> links {};
    std::atomic<double> bpm { 120.0 };

    double sr = 44100.0;
    int bufLen = 0, wpos = 0;
    float wetG = 0.0f, dryG = 1.0f;
    bool firstBlock = true;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (QuickDelayProcessor)
};
