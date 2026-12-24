#pragma once
// The plugin itself: reads the parameters, runs all stages in signal order (processBlock) and reports the latency.
// The sound is made in the stage classes included below; this class only connects them.
#include <juce_audio_processors/juce_audio_processors.h>
#include "EditHistory.h"
#include "SpectralEngine.h"
#include "CharacterChain.h"
#include "DelayLine.h"
#include "Glide.h"
#include "Analyzer.h"
#include "StereoTools.h"
#include "Loudness.h"
#include "TruePeakGuard.h"
#include "TransientStage.h"
#include "Parameters.h"
#include "ParameterPointers.h"

struct Preset
{
    juce::String name;
    std::vector<std::pair<juce::String, float>> values;   // real (unnormalised) values
};

class ClarityAudioProcessor : public juce::AudioProcessor,
                              private juce::AsyncUpdater
{
public:
    ClarityAudioProcessor();
    ~ClarityAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "EasyAudio Lite"; }
    bool acceptsMidi() const override  { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override;
    int getCurrentProgram() override { return currentPreset; }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;
    // GUI access (thread-safe reads of display data)
    float reductionAt (float hz) const noexcept;
    float maxReductionDb() const noexcept;
    int   displayVersion() const noexcept;
    clarity::AnalyzerCapture& getCapture() noexcept { return capture; }

    struct LevelMeter
    {
        std::array<std::atomic<float>, 2> peak {}, rms {};
        void measure (const juce::AudioBuffer<float>& b, int nch, int n) noexcept
        {
            for (int c = 0; c < 2; ++c)
            {
                const int src = std::min (c, nch - 1);
                const float pk = b.getMagnitude (src, 0, n), r = b.getRMSLevel (src, 0, n);
                // keep the loudest value until the GUI collects it
                if (pk > peak[(size_t) c].load()) peak[(size_t) c].store (pk);
                if (r  > rms[(size_t) c].load())  rms[(size_t) c].store (r);
            }
        }
        std::array<float, 2> takePeak() noexcept { return { peak[0].exchange (0.0f), peak[1].exchange (0.0f) }; }
        std::array<float, 2> takeRms()  noexcept { return { rms[0].exchange (0.0f),  rms[1].exchange (0.0f) }; }
    };
    LevelMeter inMeter, outMeter;
    clarity::EngineParams currentParams() const;
    clarity::EnhanceParams currentEnhance() const;
    clarity::MotionParams currentMotion() const;
    clarity::ShaperParams currentShaper() const;
    clarity::StereoParams currentStereo() const;
    float bellGainDb (int channel) const noexcept { return stereo.bellGainDb (channel); }   // dynamic bell of mid / side, now
    clarity::TransientParams currentTransient() const;
    // 1.4.0: loudness (BS.1770) of the input (after Volume In) and of the output
    clarity::LoudnessMeter inLoud, outLoud;
    void resetLoudness() noexcept { inLoud.requestReset(); outLoud.requestReset(); }
    int declickCount() const noexcept { return transStage.clicksFound(); }
    int transientLatency() const noexcept { return transStage.getLatencySamples(); }
    float autoGainDb() const noexcept { return agShownDb.load(); }
    // 1.0.2 A/B match: gain (dB) applied to the bypassed signal right now (0 when not matching),
    // and the measured offset (processed minus dry loudness) that Bypass + MATCH will use
    float abAppliedDb() const noexcept { return abShownDb.load(); }
    float abOffsetDb() const noexcept { return abOffsetShown.load(); }
    static constexpr float abMaxDb = 12.0f, abGateLufs = -60.0f;
    clarity::CharacterChain& getChain() noexcept { return chain; }
    float takeShaperDynDb (int band) noexcept { return chain.takeShaperDynDb (band); }
    float shaperDynAttackMs (int band) const noexcept { return chain.shaperDynAttackMs (band); }
    float shaperDynReleaseMs (int band) const noexcept { return chain.shaperDynReleaseMs (band); }
    // 1.5: oversampling lane for a target Nyquist (0 = manual lane), clamped to 1x..8x
    static int laneForTarget (int target, double sampleRate) noexcept;
    bool isRenderingOffline() const noexcept { return renderingNow.load(); }
    // LIVE: low-latency configuration (short CLEAN window, no oversampling, minimum-phase
    // filters) for tracking and live use. Switching re-prepares the DSP and reports the new latency.
    bool isLivePrepared() const noexcept { return livePrepared.load(); }

    static const std::vector<Preset>& presets();

    // user presets: one XML file per preset in Documents/EasyAudio Lite Presets (shared by all hosts;
    // presets from the old "Clarity-XL Presets" folder are copied over once, the old folder is kept)
    static juce::File userPresetDir();
    juce::StringArray userPresetNames() const;
    bool saveUserPreset (const juce::String& name);
    bool loadUserPreset (const juce::String& name);
    bool deleteUserPreset (const juce::String& name);
    juce::String currentPresetName() const;
    EditHistory& getHistory() noexcept { return history; }   // undo / redo

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    const ParameterPointers pointers;         // after apvts: looks the values up in it
    void handleAsyncUpdate() override;        // LIVE switched: re-prepare on the message thread
    std::atomic<bool> livePrepared { false };
    // Standard: one STFT (2048 @ 48k). Multi: 4096 below 2 kHz + 1024 above (less pre-echo on
    // highs/transients, finer bass resolution). Latency is constant (the 4096 engine) in both modes.
    clarity::SpectralEngine engine, engineLow, engineHigh;
    clarity::DelayLine padStd, padHigh, dryDelay, dryTotal, dryWetDelay;
    clarity::TruePeakGuard tpGuard;   // 1.5.9: true-peak CEILING at the very end
    clarity::BandSplitter split2k;            // fixed Multi-resolution split: linear phase, gentle slope
    // auto gain (output level follows the input level) + output DC removal
    double agRef = 0.0, agOut = 0.0; long long agCount = 0; float agGain = 1.0f; std::atomic<float> agShownDb { 0.0f };
    // While a control that changes the level is moved, auto gain measures and follows much faster
    std::vector<std::atomic<float>*> levelControls; std::vector<float> levelSeen;
    long long agFast = 0;                      // samples left
    bool levelControlMoved() noexcept;
    clarity::GainGlide inGlide, outGlide;
    clarity::Glide wetGlide, bypassGlide, routeGlide;
    // Settings that rebuild the signal path. A change waits until the output has faded to the original (Delta: to silence),
    // and the output comes back once the new path is filled.
    struct Route
    {
        int resolution = 0, lane = 0, filterMode = 0, filterSlope = 4; bool delta = false;
        auto all() const noexcept { return std::tie (resolution, lane, filterMode, filterSlope, delta); }
    } route;
    bool routeKnown = false, routeSilent = false; long long routeWait = 0;
    void updateRoute (Route wanted, bool heard) noexcept;
    void applyRouteFade (juce::AudioBuffer<float>&, int nch, int n) noexcept;
    void applyWet (juce::AudioBuffer<float>&, int nch, int n) noexcept;
    std::array<float, 2> dcX {}, dcY {};
    // 1.0.2 A/B match: short-term loudness (3 s, BS.1770) of the latency-aligned dry and of the processed output.
    // The dry is measured all the time; the processed output only while it is really heard (not bypass, not delta),
    // and the offset is only taken once its 3 s window holds processed audio only. Bypass holds the last offset.
    clarity::LoudnessMeter abDryLoud, abWetLoud;
    float abOffset = 0.0f;                     // dB, processed minus dry (held while bypassed)
    float abGain = 1.0f;                       // smoothed linear gain on the bypassed signal (exactly 1 when idle)
    long long abWetRun = 0;                    // samples the processed output has been heard without a break
    std::atomic<float> abShownDb { 0.0f }, abOffsetShown { 0.0f };
    void applyAbMatch (juce::AudioBuffer<float>&, int nch, int n, bool bypass, bool wet);
    clarity::StereoTools stereo;               // Utility-style stereo + Mid/Side EQ + air band (linear phase)
    clarity::TransientStage transStage;        // 1.4.0: de-click + transient shaper (after CLEAN, constant latency)
    // CLEAN switched back on: engines restart, dry until filled, then a short crossfade
    bool cleanWasOn = true; int cleanFade = 1 << 30, cleanOut = 0; static constexpr int fadeLen = 1024;
    int cleanWarmup() const noexcept { return livePrepared.load() ? engine.getLatencySamples()
                                                                  : engineLow.getLatencySamples() + split2k.getLatency(); }
    // processing stages (in signal order)
    void growBuffers (int nch, int n);
    void runClean (juce::AudioBuffer<float>&, int nch, int n, const clarity::EngineParams&, bool cleanOn);   // processClean + fades
    void processClean (juce::AudioBuffer<float>&, int nch, int n, const clarity::EngineParams&, bool cleanOn);
    void removeDc (juce::AudioBuffer<float>&, int nch, int n);
    void processStereo (juce::AudioBuffer<float>&, int nch, int n, bool apply);
    void applyAutoGain (juce::AudioBuffer<float>&, int nch, int n);
    void releaseAutoGain (juce::AudioBuffer<float>&, int n);
    void fadeToBypass (juce::AudioBuffer<float>&, int nch, int n, float target);
    juce::AudioBuffer<float> lowBuf, highBuf, dryBuf, dryTotalBuf, dryWetBuf;   // dryWetBuf: input after Volume In, in time with the output
    std::atomic<int> activeMode { 0 };
    clarity::AnalyzerCapture capture;
    clarity::CharacterChain chain;
    std::atomic<bool> renderingNow { false };
    int currentPreset = 0;
    juce::String currentUserPreset;           // non-empty while a user preset is active
    EditHistory history { *this, [this] { return EditHistory::PresetMark { currentPreset, currentUserPreset }; },
                          [this] (const EditHistory::PresetMark& m) { currentPreset = m.program; currentUserPreset = m.user; } };
    int preparedChannels = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ClarityAudioProcessor)
};
