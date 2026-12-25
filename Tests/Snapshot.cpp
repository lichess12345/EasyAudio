// ClaritySnapshot, the developer tool: draws the window to a PNG and runs tests and measurements.
//   <file.png> [preset] [buttonIDs] [width] [parameterID=value ...]   picture of the window with live audio
//   --proctest / --windowtest                                        self-tests (ProcessorTest.cpp, WindowTest.cpp)
//   --fuzztest [seed] [rounds]                                       random settings, sample rates and block sizes
//   --bench [preset] [parameterID=value ...]                         CPU load
//   --dump <file> [preset] [parameterID=value ...]                   raw output, to compare two versions bit by bit
//   --params                                                         list of all parameters (used by the manual)
#include "SnapshotTools.h"
#include <chrono>
#include <map>
#include <random>

// Arguments "parameterID=value"
void applySettings (ClarityAudioProcessor& p, const juce::StringArray& args)
{
    for (auto& arg : args)
        if (const auto kv = juce::StringArray::fromTokens (arg, "=", ""); kv.size() == 2)
            if (auto* prm = p.apvts.getParameter (kv[0])) prm->setValueNotifyingHost (prm->convertTo0to1 (kv[1].getFloatValue()));
}

// Component with this ID or name, anywhere in the window
juce::Component* findComponent (juce::Component* c, const juce::String& id)
{
    if (c->getComponentID() == id || c->getName() == id) return c;
    for (auto* child : c->getChildren()) if (auto* found = findComponent (child, id)) return found;
    return nullptr;
}

// Random values for all parameters while the format changes: every sample rate, mono and stereo, blocks of any size. Finds values
// that are not finite, writes outside of a buffer (build with -fsanitize=address) and settings that nobody would try.
static int fuzzTest (int seed, int rounds)
{
    juce::Random random (seed);
    int bad = 0;
    for (int round = 0; round < rounds; ++round)
    {
        static constexpr double rates[] { 44100.0, 48000.0, 88200.0, 96000.0, 176400.0, 192000.0 };
        const double sr = rates[round % 6];
        const int channels = round % 4 == 3 ? 1 : 2, largest = 1 << random.nextInt ({ 5, 12 });
        ClarityAudioProcessor p;
        p.setPlayConfigDetails (channels, channels, sr, largest);
        p.prepareToPlay (sr, largest);
        juce::MidiBuffer midi;
        juce::String last;
        double t = 0.0;
        for (int b = 0; b < 120; ++b)
        {
            for (auto* prm : p.getParameters())
                if (b == 0 || random.nextInt (60) == 0) prm->setValueNotifyingHost (random.nextInt (4) == 0 ? (float) random.nextInt (2) : random.nextFloat());
            if (b % 20 == 7) p.setCurrentProgram (random.nextInt (p.getNumPrograms()));
            if (p.isLivePrepared() != (p.apvts.getRawParameterValue (ParamID::liveMode)->load() > 0.5f)) p.prepareToPlay (sr, largest);
            const int n = random.nextInt (8) == 0 ? random.nextInt (3) : 1 + random.nextInt (largest);
            juce::AudioBuffer<float> buf (channels, n);
            for (int i = 0; i < n; ++i, t += 1.0 / sr)
                for (int c = 0; c < channels; ++c)
                    buf.setSample (c, i, b % 30 > 25 ? 0.0f : (float) (0.5 * std::sin (6.2831853 * 110.0 * (c + 1) * t)) + 0.4f * (random.nextFloat() - 0.5f));
            p.processBlock (buf, midi);
            for (int c = 0; c < channels; ++c)
                for (int i = 0; i < n; ++i)
                    if (! std::isfinite (buf.getSample (c, i))) { std::printf ("round %d, block %d: value is not finite\n", round, b); ++bad; i = n; }
        }
    }
    std::printf ("%s (%d rounds)\n", bad == 0 ? "FUZZ TEST PASSED" : "FUZZ TEST FAILED", rounds);
    return bad;
}

// Every slider and switch is moved once while a low sound plays. Whatever appears above 9 kHz is a click; a level that
// stays wrong for long is auto gain lagging behind. "part of parts" splits the list over several processes.
static int sliderTest (int part, int parts, const juce::StringArray& extra)
{
    const double sr = 48000; const int bs = 480, warm = 200, tail = 90;
    const juce::StringArray base { "s1On=1","s2On=1","s3On=1","s1Drive=6","s2Drive=6","s3Drive=6","s1DynOn=1","s2DynOn=1","s3DynOn=1","s1DynDir=2","s2DynDir=2","s3DynDir=2",
                                   "lowHarm=0.3","midHarm=0.3","highHarm=0.3","sub=0.2","air=0.2","airBandGain=3","b1Motion=0.3","b2Motion=0.3","b3Motion=0.3","b4Motion=0.3",
                                   "declickOn=1","widthAbove=1.3","monoBelow=0.5","wet=0.8" };
    const juce::StringArray notHeard { ParamID::liveMode, ParamID::osRender };   // LIVE restarts the plugin; osRender is for offline rendering
    ClarityAudioProcessor list;
    int fails = 0, index = 0;
    for (auto* prm : list.getParameters())
    {
        auto* rp = dynamic_cast<juce::RangedAudioParameter*> (prm);
        if (rp == nullptr || notHeard.contains (rp->getParameterID()) || index++ % parts != part) continue;
        const auto id = rp->getParameterID();
        const bool slider = dynamic_cast<juce::AudioParameterFloat*> (prm) != nullptr;
        ClarityAudioProcessor p; p.setPlayConfigDetails (2, 2, sr, bs); applySettings (p, base); applySettings (p, extra); p.prepareToPlay (sr, bs);
        juce::AudioBuffer<float> buf (2, bs); juce::MidiBuffer midi; std::vector<float> out;
        for (int b = 0; b < warm + tail; ++b)
        {
            if (b == warm)
            {
                auto* q = p.apvts.getParameter (id);
                const float v = q->getValue(), step = slider ? 0.25f : 1.0f / (float) std::max (1, q->getNumSteps() - 1);
                q->setValueNotifyingHost (v + step <= 1.001f ? v + step : v - step);
            }
            for (int i = 0; i < bs; ++i)
            {
                const double t = (double) (b * bs + i) / sr;
                const float m = 0.2f * (float) std::sin (2 * M_PI * 100 * t) + 0.08f * (float) std::sin (2 * M_PI * 500 * t) + 0.04f * (float) std::sin (2 * M_PI * 2000 * t);
                const float d = 0.06f * (float) std::sin (2 * M_PI * 300 * t);
                buf.setSample (0, i, m + d); buf.setSample (1, i, m - d);
            }
            p.processBlock (buf, midi);
            out.insert (out.end(), buf.getReadPointer (0), buf.getReadPointer (0) + bs);
        }
        // energy above 9 kHz in windows of 2 ms, relative to the signal
        std::vector<float> high (out);
        for (int pass = 0; pass < 4; ++pass)
        {
            juce::dsp::IIR::Filter<float> f (juce::dsp::IIR::Coefficients<float>::makeHighPass (sr, 9000.0f));
            for (auto& x : high) x = f.processSample (x);
        }
        auto db = [] (const std::vector<float>& v, size_t from, size_t n) { double e = 0; for (size_t i = from; i < from + n; ++i) e += (double) v[i] * v[i]; return 10 * std::log10 (e / (double) n + 1e-20); };
        auto worst = [&] (int fromBlock, int toBlock) { double m = -200; for (size_t i = (size_t) (fromBlock * bs); i + 96 < (size_t) (toBlock * bs); i += 48) m = std::max (m, db (high, i, 96)); return m; };
        const double level = db (out, (size_t) ((warm - 50) * bs), (size_t) (50 * bs));
        const double steady = std::max (worst (warm - 40, warm), worst (warm + tail - 30, warm + tail)), click = worst (warm - 1, warm + tail - 30) - level;
        const double excess = click - (steady - level);
        const bool ok = excess < 6.0 || click < -80.0;
        fails += ok ? 0 : 1;
        std::printf ("SLIDER %-14s %+6.1f dB over steady (%6.1f dB re signal) %s\n", id.toRawUTF8(), excess, click, ok ? "OK" : "FAIL");
    }
    return fails;
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    if (argc > 1 && juce::String (argv[1]) == "--slidertest")   // [part parts] [id=value ...]
    {
        juce::StringArray extra; for (int i = 4; i < argc; ++i) extra.add (argv[i]);
        return sliderTest (argc > 3 ? std::atoi (argv[2]) : 0, argc > 3 ? std::max (1, std::atoi (argv[3])) : 1, extra);
    }
    if (argc > 1 && juce::String (argv[1]) == "--fuzztest")     // [seed] [rounds]
        return fuzzTest (argc > 2 ? juce::String (argv[2]).getIntValue() : 1, argc > 3 ? juce::String (argv[3]).getIntValue() : 24);
    if (argc > 1 && juce::String (argv[1]) == "--proctest") return procTest();
    if (argc > 1 && juce::String (argv[1]) == "--params")   // TSV for the manual: name, range, default, unit text
    {
        ClarityAudioProcessor proc;
        for (auto* prm : proc.getParameters())
            if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (prm))
            {
                const auto& nr = r->getNormalisableRange();
                juce::String range;
                if (auto* c = dynamic_cast<juce::AudioParameterChoice*> (r)) range = c->choices.joinIntoString (" / ");
                else if (dynamic_cast<juce::AudioParameterBool*> (r)) range = "Off / On";
                else range = r->getText (0.0f, 32) + " ... " + r->getText (1.0f, 32);
                juce::ignoreUnused (nr);
                std::printf ("%s\t%s\t%s\t%s\n", r->getParameterID().toRawUTF8(), r->getName (64).toRawUTF8(),
                             range.toRawUTF8(), r->getText (r->getDefaultValue(), 32).toRawUTF8());
            }
        return 0;
    }
    if (argc > 1 && juce::String (argv[1]) == "--bench")   // [preset] [parameterID=value ...]: CPU load, best of 11 runs of 10 s noise
    {
        using Clock = std::chrono::steady_clock;
        const int bs = 480;
        auto proc = std::make_unique<ClarityAudioProcessor>();
        proc->setPlayConfigDetails (2, 2, 48000, bs); proc->prepareToPlay (48000, bs);
        const int preset = argc > 2 ? juce::String (argv[2]).getIntValue() : 0;
        proc->setCurrentProgram (preset);
        applySettings (*proc, juce::StringArray (argv + 3, std::max (0, argc - 3)));
        juce::AudioBuffer<float> in (2, 1000 * bs), buf (2, bs); juce::MidiBuffer midi; std::mt19937 rng (5); std::normal_distribution<float> nd (0, 0.1f);
        for (int c = 0; c < 2; ++c) for (int i = 0; i < in.getNumSamples(); ++i) in.setSample (c, i, nd (rng));
        double best = 1e99;
        for (int run = 0; run < 12; ++run)
        {
            double sum = 0;
            for (int b = 0; b < 1000; ++b)
            {
                for (int c = 0; c < 2; ++c) buf.copyFrom (c, 0, in, c, b * bs, bs);
                const auto t = Clock::now(); proc->processBlock (buf, midi);
                sum += std::chrono::duration<double> (Clock::now() - t).count();
            }
            if (run > 0) best = std::min (best, sum);
        }
        std::printf ("preset %d: %.2f %% of one core\n", preset, best * 10.0);
        return 0;
    }
    if (argc > 2 && juce::String (argv[1]) == "--dump")   // raw float output of 6 s of test audio (bit-exact comparisons between builds)
    {
        ClarityAudioProcessor proc; const double sr = 48000; const int bs = 480;
        proc.setPlayConfigDetails (2, 2, sr, bs); proc.prepareToPlay (sr, bs);
        if (argc > 3) proc.setCurrentProgram (juce::String (argv[3]).getIntValue());
        applySettings (proc, juce::StringArray (argv + 4, std::max (0, argc - 4)));   // further arguments: parameterID=value
        juce::AudioBuffer<float> buf (2, bs); juce::MidiBuffer midi; std::mt19937 rng (5); std::normal_distribution<float> nd (0, 1);
        juce::FileOutputStream os (juce::File::getCurrentWorkingDirectory().getChildFile (argv[2])); os.setPosition (0); os.truncate();
        for (int b = 0; b < (int) (6 * sr / bs); ++b)
        {
            for (int i = 0; i < bs; ++i)
            {
                const double t = (double) (b * bs + i) / sr;
                const float tone = 0.15f * (float) std::sin (2 * M_PI * 220 * t) + 0.05f * (float) std::sin (2 * M_PI * 3150 * t);
                buf.setSample (0, i, tone + 0.03f * nd (rng) * (float) (0.5 + 0.5 * std::sin (2 * M_PI * 7 * t)));
                buf.setSample (1, i, tone + 0.03f * nd (rng));
            }
            proc.processBlock (buf, midi);
            for (int c = 0; c < 2; ++c) os.write (buf.getReadPointer (c), (size_t) bs * sizeof (float));
        }
        return 0;
    }
    if (argc > 4 && juce::String (argv[1]) == "--process")   // --process <in.raw> <out.raw> <preset> [id=value ...]: own audio through the plugin
    {   // raw = 32-bit float, stereo interleaved, 48 kHz; the output is latency compensated
        ClarityAudioProcessor proc; const double sr = 48000; const int bs = 480;
        proc.setPlayConfigDetails (2, 2, sr, bs); proc.prepareToPlay (sr, bs);
        proc.setCurrentProgram (juce::String (argv[4]).getIntValue());
        applySettings (proc, juce::StringArray (argv + 5, std::max (0, argc - 5)));
        proc.prepareToPlay (sr, bs);   // liveMode only takes effect here (in a host the message loop does this)
        juce::MemoryBlock in; juce::File::getCurrentWorkingDirectory().getChildFile (argv[2]).loadFileAsData (in);
        const auto* x = static_cast<const float*> (in.getData());
        const int frames = (int) (in.getSize() / (2 * sizeof (float))), latency = proc.getLatencySamples();
        juce::AudioBuffer<float> buf (2, bs); juce::MidiBuffer midi; std::vector<float> out;
        for (int pos = 0; pos < frames + latency; pos += bs)
        {
            for (int c = 0; c < 2; ++c) for (int i = 0; i < bs; ++i) buf.setSample (c, i, pos + i < frames ? x[2 * (pos + i) + c] : 0.0f);
            proc.processBlock (buf, midi);
            for (int i = 0; i < bs; ++i) for (int c = 0; c < 2; ++c) out.push_back (buf.getSample (c, i));
        }
        juce::File::getCurrentWorkingDirectory().getChildFile (argv[3]).replaceWithData (out.data() + 2 * latency, (size_t) frames * 2 * sizeof (float));
        return 0;
    }
    if (argc > 1 && juce::String (argv[1]) == "--windowtest") return windowTest();
    ClarityAudioProcessor proc;
    const double sr = 48000; const int bs = 512;
    proc.setPlayConfigDetails (2, 2, sr, bs);
    proc.prepareToPlay (sr, bs);
    if (argc > 2) proc.setCurrentProgram (juce::String (argv[2]).getIntValue());
    if (argc > 5) applySettings (proc, juce::StringArray (argv + 5, argc - 5));   // <png> <preset> <buttons> <width> id=value ...
    std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
    juce::AudioBuffer<float> buf (2, bs); juce::MidiBuffer midi;
    std::mt19937 rng (3); std::normal_distribution<float> nd (0, 1);
    double t = 0;
    for (int blk = 0; blk < 200; ++blk)
    {
        for (int i = 0; i < bs; ++i, t += 1.0 / sr)
        {
            float s = 0.12f * (float) std::sin (2 * M_PI * 220 * t) + 0.08f * (float) std::sin (2 * M_PI * 330 * t)
                    + 0.04f * (float) std::sin (2 * M_PI * 3150 * t)
                    + 0.03f * nd (rng) * (float) (0.5 + 0.5 * std::sin (2 * M_PI * 11 * t)) * (float) std::sin (2 * M_PI * 8000 * t)
                    + 0.01f * nd (rng);
            buf.setSample (0, i, s); buf.setSample (1, i, s);
        }
        proc.processBlock (buf, midi);
        if (blk % 6 == 0) juce::MessageManager::getInstance()->runDispatchLoopUntil (35);
    }
    if (argc > 3)
    {
        // several buttons: "tabShaper,details1" (clicked in order)
        for (auto& id : juce::StringArray::fromTokens (argv[3], ",", ""))
            if (auto* b = dynamic_cast<juce::Button*> (findComponent (ed.get(), id))) b->triggerClick();
    }
    if (argc > 4) ed->setSize (juce::String (argv[4]).getIntValue(), juce::roundToInt (juce::String (argv[4]).getIntValue() * 740.0f / 1060.0f));
    juce::MessageManager::getInstance()->runDispatchLoopUntil (300);
    auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
    juce::File out (argc > 1 ? argv[1] : "/tmp/clarity.png");
    out.deleteFile();
    juce::FileOutputStream os (out);
    juce::PNGImageFormat().writeImageToStream (img, os);
    std::printf ("wrote %s %dx%d\n", out.getFullPathName().toRawUTF8(), img.getWidth(), img.getHeight());
    ed.reset();
    return 0;
}
