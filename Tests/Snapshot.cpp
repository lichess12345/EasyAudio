// Renders the editor to PNG with live audio (headless check of layout)
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <map>
#include "TruePeakGuard.h"
#include <chrono>
#include <random>
#include <cstdlib>
#include <new>

// Counts memory taken from the heap by this thread while "watchHeap" is on (the audio thread must not take any).
static thread_local bool watchHeap = false; static thread_local int heapCount = 0;
void* operator new (std::size_t n)   { if (watchHeap) ++heapCount; if (void* p = std::malloc (n > 0 ? n : 1)) return p; throw std::bad_alloc(); }
void* operator new[] (std::size_t n) { return operator new (n); }
void operator delete (void* p) noexcept                { std::free (p); }
void operator delete[] (void* p) noexcept              { std::free (p); }
void operator delete (void* p, std::size_t) noexcept   { std::free (p); }
void operator delete[] (void* p, std::size_t) noexcept { std::free (p); }

static int procTest()
{
    const double sr = 48000; const int bs = 480; int fails = 0;
    auto run = [&] (std::function<void (ClarityAudioProcessor&)> setup, double f, std::vector<float>& out, int& lat) {
        ClarityAudioProcessor proc; proc.setPlayConfigDetails (2, 2, sr, bs); proc.prepareToPlay (sr, bs); setup (proc);
        lat = proc.getLatencySamples(); juce::AudioBuffer<float> buf (2, bs); juce::MidiBuffer midi; out.clear();
        for (int b = 0; b < 400; ++b) { for (int i = 0; i < bs; ++i) { float x = (float) (0.25 * std::sin (2 * M_PI * f * (b * bs + i) / sr)); buf.setSample (0, i, x); buf.setSample (1, i, x); }
            proc.processBlock (buf, midi); for (int i = 0; i < bs; ++i) out.push_back (buf.getSample (0, i)); } };
    auto setP = [] (ClarityAudioProcessor& p, const char* id, float v) { auto* prm = p.apvts.getParameter (id); prm->setValueNotifyingHost (prm->convertTo0to1 (v)); };
    auto errVsDelayed = [&] (const std::vector<float>& o, int lat, double f) { double e = 0; for (size_t i = (size_t) lat + 20000; i < o.size(); ++i) e = std::max (e, std::abs (o[i] - 0.25 * std::sin (2 * M_PI * f * (double) (i - (size_t) lat) / sr))); return e; };
    auto level = [&] (const std::vector<float>& o, double f) { double c = 0, s2 = 0; size_t n0 = o.size() / 2; for (size_t i = n0; i < o.size(); ++i) { c += o[i] * std::cos (2 * M_PI * f * i / sr); s2 += o[i] * std::sin (2 * M_PI * f * i / sr); } return 20 * std::log10 (std::sqrt (c * c + s2 * s2) / (o.size() - n0) * 2); };
    std::vector<float> o; int lat = 0;
    {   // text of every parameter: shown -> typed back -> shown again must be the same, and typed numbers mean what they say
        ClarityAudioProcessor proc; int wrong = 0;
        for (auto* p : proc.getParameters())
            for (int i = 0; i <= 1000; ++i)
            {
                const auto shown = p->getText ((float) i / 1000.0f, 0), again = p->getText (p->getValueForText (shown), 0);
                if (shown != again && ++wrong <= 10) std::printf ("text %s: '%s' becomes '%s'\n", p->getName (40).toRawUTF8(), shown.toRawUTF8(), again.toRawUTF8());
            }
        auto typed = [&] (const juce::String& id, const char* text) { auto* p = proc.apvts.getParameter (id); return p->convertFrom0to1 (p->getValueForText (text)); };
        auto is = [&] (float v, float want) { if (std::abs (v - want) > 1.0e-3f * std::max (1.0f, std::abs (want))) { ++wrong; std::printf ("typed value: %g, expected %g\n", v, want); } };
        is (typed (ParamID::air, "5 %"), 0.05f); is (typed (ParamID::air, "30"), 0.3f); is (typed (ParamID::air, "12,5"), 0.125f);
        is (typed (ParamID::output, "-3.5"), -3.5f); is (typed (ParamID::output, "-3,5 dB"), -3.5f);
        is (typed (ParamID::monoHz, "150"), 150.0f); is (typed (ParamID::xover (1), "2.5 kHz"), 2500.0f); is (typed (ParamID::xover (1), "2.5k"), 2500.0f);
        is (typed (ParamID::balance, "L 30"), -0.3f); is (typed (ParamID::balance, "-30"), -0.3f); is (typed (ParamID::balance, "C"), 0.0f);
        is (typed (ParamID::sp (0, "DynRatio"), "1:4"), 4.0f); is (typed (ParamID::sp (0, "DynRatio"), "4"), 4.0f);
        is (typed (ParamID::sp (0, "MS"), "Side 40 %"), -0.4f); is (typed (ParamID::sp (0, "MS"), "Mid only"), 1.0f); is (typed (ParamID::sp (0, "MS"), "Mid+Side"), 0.0f);
        is (typed (ParamID::sp (0, "DynFloorGap"), "T -20 dB"), 20.0f); is (typed (ParamID::sp (0, "DynRange"), "Full"), 24.0f);
        std::printf ("typed values: %d wrong %s\n", wrong, wrong == 0 ? "ok" : "FAIL"); fails += wrong != 0;
    }
    {   // no memory from the heap on the audio thread, settled and while controls move
        int worst = 0;
        for (int preset : { 0, 1, 5, 8 })
        {
            ClarityAudioProcessor proc; proc.setPlayConfigDetails (2, 2, sr, bs); proc.prepareToPlay (sr, bs); proc.setCurrentProgram (preset);
            juce::AudioBuffer<float> buf (2, bs); juce::MidiBuffer midi;
            for (int b = 0; b < 200; ++b)
            {
                for (int c = 0; c < 2; ++c) for (int i = 0; i < bs; ++i) buf.setSample (c, i, 0.2f * (float) std::sin (0.03 * (b * bs + i)));
                heapCount = 0; watchHeap = true; proc.processBlock (buf, midi); watchHeap = false;
                if (b >= 50) worst = std::max (worst, heapCount);
            }
        }
        std::printf ("memory taken per block: %d times %s\n", worst, worst == 0 ? "ok" : "FAIL"); fails += worst != 0;
    }
    {   // 1.5.9: CEILING is a TRUE-PEAK ceiling at the very end, without the aliasing of a hard clamp
        auto truePeakDb = [&] (const std::vector<float>& v) {   // independent check: 16x windowed-sinc interpolation
            const int U = 16, H = 32; double m = 0;
            for (size_t i = v.size() / 2; i + H < v.size(); ++i)
                for (int f = 0; f < U; ++f) {
                    const double t = (double) i + (double) f / U; double y = 0;
                    for (int k = -H + 1; k <= H; ++k) { const double x = t - (double) ((long) i + k);
                        const double w = 0.5 + 0.5 * std::cos (M_PI * x / H); y += v[(size_t) ((long) i + k)] * (std::abs (x) < 1e-9 ? 1.0 : std::sin (M_PI * x) / (M_PI * x)) * w; }
                    m = std::max (m, std::abs (y)); }
            return 20 * std::log10 (m + 1e-12); };
        auto residualDb = [&] (const std::vector<float>& v, double f) {   // everything except the fundamental, re fundamental
            const size_t n0 = v.size() / 2, N = v.size() - n0; double c = 0, s2 = 0;
            for (size_t i = n0; i < v.size(); ++i) { c += v[i] * std::cos (2 * M_PI * f * i / sr); s2 += v[i] * std::sin (2 * M_PI * f * i / sr); }
            c *= 2.0 / N; s2 *= 2.0 / N; double e = 0, ef = 0;
            for (size_t i = n0; i < v.size(); ++i) { const double fit = c * std::cos (2 * M_PI * f * i / sr) + s2 * std::sin (2 * M_PI * f * i / sr); e += (v[i] - fit) * (v[i] - fit); ef += fit * fit; }
            return 10 * std::log10 (e / ef + 1e-20); };
        auto setup = [&] (int shaperOn, float outDb) { return [=, &setP] (auto& p) { setP (p, ParamID::strength, 0); setP (p, ParamID::satOn, (float) shaperOn); setP (p, ParamID::clipOn, 1);
            setP (p, ParamID::clipCeil, -6); setP (p, ParamID::input, 12); setP (p, ParamID::autoGain, 1); setP (p, ParamID::output, outDb); }; };
        double worst = -100;
        for (int shaperOn : { 0, 1 })
            for (float outDb : { 0.0f, 6.0f })
                for (double f : { 997.0, 7919.0 })
                { run (setup (shaperOn, outDb), f, o, lat); worst = std::max (worst, truePeakDb (o)); }
        std::printf ("CEILING is a true-peak ceiling (auto gain on, Volume Out 0/+6, SHAPER off/on, 1k/7.9k): max true peak %.2f dBTP vs ceiling -6 %s\n", worst, worst <= -5.9 ? "OK" : "FAIL");
        fails += worst <= -5.9 ? 0 : 1;
        // aliasing: 5 kHz pushed 6 dB over the ceiling by Volume Out; guard vs the 1.5.8 hard clamp
        run ([&] (auto& p) { setP (p, ParamID::strength, 0); setP (p, ParamID::satOn, 1); setP (p, ParamID::clipOn, 1);
                             setP (p, ParamID::clipCeil, -6); setP (p, ParamID::autoGain, 0); setP (p, ParamID::output, 6); setP (p, ParamID::input, 12); }, 5003.0, o, lat);
        const double rGuard = residualDb (o, 5003.0), tpGuard = truePeakDb (o);
        clarity::TruePeakGuard::testHardClamp = true;
        run ([&] (auto& p) { setP (p, ParamID::strength, 0); setP (p, ParamID::satOn, 1); setP (p, ParamID::clipOn, 1);
                             setP (p, ParamID::clipCeil, -6); setP (p, ParamID::autoGain, 0); setP (p, ParamID::output, 6); setP (p, ParamID::input, 12); }, 5003.0, o, lat);
        clarity::TruePeakGuard::testHardClamp = false;
        const double rClamp = residualDb (o, 5003.0), tpClamp = truePeakDb (o);
        std::printf ("5 kHz, 6 dB over the ceiling: distortion+aliasing %.1f dB (hard clamp 1.5.8: %.1f dB), true peak %.2f dBTP (clamp: %.2f) %s\n",
                     rGuard, rClamp, tpGuard, tpClamp, (rGuard < rClamp - 20.0 && tpGuard <= -5.9) ? "OK" : "FAIL");
        fails += (rGuard < rClamp - 20.0 && tpGuard <= -5.9) ? 0 : 1;
    }
    run ([&] (auto& p) { setP (p, ParamID::bypass, 1); }, 1000, o, lat);
    double e = errVsDelayed (o, lat, 1000); std::printf ("bypass: latency %d samples (%.1f ms), max err %.2e %s\n", lat, lat / sr * 1000, e, e < 1e-6 ? "OK" : "FAIL"); fails += e < 1e-6 ? 0 : 1;
    {   // Lite 1.1: Wet, UP FLOOR follows THRESH, CEILING without SHAPER, Tape
        auto check = [&] (const char* what, bool ok, const juce::String& detail = {}) { std::printf ("%s %s %s\n", what, detail.toRawUTF8(), ok ? "OK" : "FAIL"); fails += ok ? 0 : 1; };
        using Settings = std::vector<std::pair<juce::String, float>>;
        // 4 s of a tone through the plugin; returns the left channel, `ref` gets the latency-matched input
        auto tone = [&] (const Settings& settings, double hz, float amp, std::vector<float>& ref) {
            ClarityAudioProcessor p; p.setPlayConfigDetails (2, 2, sr, bs); p.prepareToPlay (sr, bs);
            for (auto& s : settings) setP (p, s.first.toRawUTF8(), s.second);
            const int latency = p.getLatencySamples(); juce::AudioBuffer<float> buf (2, bs); juce::MidiBuffer midi; std::vector<float> out; ref.clear();
            for (long long t0 = 0; t0 < (long long) (4 * sr); t0 += bs) {
                for (int i = 0; i < bs; ++i) { const float v = amp * (float) std::sin (2 * M_PI * hz * (double) (t0 + i) / sr); buf.setSample (0, i, v); buf.setSample (1, i, v);
                                               ref.push_back (amp * (float) std::sin (2 * M_PI * hz * (double) (t0 + i - latency) / sr)); }
                p.processBlock (buf, midi);
                for (int i = 0; i < bs; ++i) out.push_back (buf.getSample (0, i)); }
            return out; };
        auto level = [&] (const std::vector<float>& v) { double e = 0; const size_t from = v.size() * 3 / 4; for (size_t i = from; i < v.size(); ++i) e += (double) v[i] * v[i]; return 10 * std::log10 (e / (double) (v.size() - from) + 1e-30); };
        std::vector<float> ref;
        const Settings heavy { { ParamID::strength, 1 }, { ParamID::autoGain, 0 }, { ParamID::satOn, 1 }, { ParamID::sp (1, "On"), 1 }, { ParamID::sp (1, "Drive"), 18 } };
        {   // 0 % is the original in time
            auto s = heavy; s.push_back ({ ParamID::wet, 0 });
            const auto o = tone (s, 1000, 0.25f, ref); double worst = 0;
            for (size_t i = o.size() / 2; i < o.size(); ++i) worst = std::max (worst, (double) std::abs (o[i] - ref[i]));
            check ("Wet 0 %: only the original, in time;", worst < 1e-6, "max err " + juce::String (worst, 8));
        }
        for (double hz : { 60.0, 150.0, 1000.0, 2500.0, 9000.0 })   // half and half must not cancel (comb filter), Linear Phase bands
        {
            const Settings s { { ParamID::strength, 0 }, { ParamID::resDepth, 0 }, { ParamID::autoGain, 0 }, { ParamID::xMode, 3 }, { ParamID::satOn, 1 },
                               { ParamID::sp (0, "Out"), 0.01f }, { ParamID::sp (0, "On"), 1 }, { ParamID::sp (0, "Ceil"), 0 }, { ParamID::wet, 0.5f } };
            const auto o = tone (s, hz, 0.05f, ref); const double d = level (o) - level (ref);
            check ("Wet 50 %: no cancellation;", std::abs (d) < 0.3, juce::String (hz, 0) + " Hz " + juce::String (d, 2) + " dB");
        }
        {   // quiet tone 32 dB below THRESH: lifted with the old fixed floor, left alone when the floor follows
            Settings s { { ParamID::strength, 0 }, { ParamID::resDepth, 0 }, { ParamID::autoGain, 0 }, { ParamID::satOn, 1 }, { ParamID::sp (1, "DynOn"), 1 }, { ParamID::sp (1, "DynDir"), 2 },
                         { ParamID::sp (1, "DynThr"), -18 }, { ParamID::sp (1, "DynFloor"), -60 }, { ParamID::sp (1, "DynFloorLink"), 0 } };
            const double manual = level (tone (s, 700, 0.00316f, ref)) - level (ref);
            s.back().second = 1;
            const double linked = level (tone (s, 700, 0.00316f, ref)) - level (ref);
            s.push_back ({ ParamID::sp (1, "DynFloorGap"), 40 });
            const double wide = level (tone (s, 700, 0.00316f, ref)) - level (ref);
            check ("UP FLOOR switch:", manual > 6 && linked < 0.5 && wide > 6, "fixed -60 dB lifts " + juce::String (manual, 1) + ", follows at 12 dB " + juce::String (linked, 1) + ", at 40 dB " + juce::String (wide, 1) + " dB;");
        }
        {   // a state from before the switch existed keeps its fixed floor
            ClarityAudioProcessor a, b; juce::MemoryBlock mb; a.getStateInformation (mb);
            auto xml = juce::AudioProcessor::getXmlFromBinary (mb.getData(), (int) mb.getSize()); int removed = 0;
            std::function<void (juce::XmlElement&)> strip = [&] (juce::XmlElement& e) {
                for (auto* c = e.getFirstChildElement(); c != nullptr;) { auto* next = c->getNextElement();
                    if (c->getStringAttribute ("id").endsWith ("DynFloorLink")) { e.removeChildElement (c, true); ++removed; } else strip (*c);
                    c = next; } };
            strip (*xml); juce::AudioProcessor::copyXmlToBinary (*xml, mb); b.setStateInformation (mb.getData(), (int) mb.getSize());
            const bool fresh = a.apvts.getRawParameterValue (ParamID::sp (1, "DynFloorLink"))->load() > 0.5f, old = b.apvts.getRawParameterValue (ParamID::sp (1, "DynFloorLink"))->load() > 0.5f;
            check ("UP FLOOR: new projects follow, old ones keep their value;", removed == 3 && fresh && ! old);
        }
        {   // CEILING works on its own
            const auto o = tone ({ { ParamID::strength, 0 }, { ParamID::autoGain, 0 }, { ParamID::satOn, 0 }, { ParamID::clipOn, 1 }, { ParamID::clipCeil, -6 }, { ParamID::output, 12 } }, 1000, 0.5f, ref);
            double pk = 0; for (size_t i = o.size() / 2; i < o.size(); ++i) pk = std::max (pk, (double) std::abs (o[i]));
            check ("CEILING without SHAPER:", pk <= 0.5013 && pk > 0.45, "peak " + juce::String (20 * std::log10 (pk), 2) + " dB (set -6);");
        }
        {   // Tape alone: quiet = unchanged, any drive = bounded, and the way up differs from the way down
            clarity::TapeHysteresis q; q.start (0); double in = 0, out = 0;
            for (int i = 0; i < 48000; ++i) { const double h = 0.001 * std::sin (2 * M_PI * 1000 * i / 192000.0), y = q.process (h); in += h * h; out += y * y; }
            const double quietDb = 10 * std::log10 (out / in);
            clarity::TapeHysteresis w; w.start (0); std::mt19937 rng (3); std::normal_distribution<double> nd (0, 200); bool bounded = true;
            for (int i = 0; i < 400000; ++i) { const double y = w.process (nd (rng)); bounded = bounded && std::isfinite (y) && std::abs (y) <= 1.0001; }
            clarity::TapeHysteresis l; l.start (0); double up = 0, down = 0;
            for (int i = 0; i <= 3000; ++i) { const double h = 2 * std::sin (2 * M_PI * i / 1000.0), y = l.process (h); if (i == 2000) up = y; if (i == 2500) down = y; }
            check ("Tape:", std::abs (quietDb) < 0.1 && bounded && down - up > 0.05, "quiet gain " + juce::String (quietDb, 2) + " dB, loop " + juce::String (down - up, 3) + ";");
        }
        for (int band = 0; band < 3; ++band)   // Tape in each band by itself
        {
            const double hz = band == 0 ? 60 : band == 1 ? 700 : 5000;
            Settings s { { ParamID::strength, 0 }, { ParamID::resDepth, 0 }, { ParamID::autoGain, 0 }, { ParamID::satOn, 1 }, { ParamID::sp (band, "On"), 1 }, { ParamID::sp (band, "Curve"), 6 }, { ParamID::sp (band, "Drive"), 12 } };
            const auto o = tone (s, hz, 0.25f, ref);
            auto part = [&] (double f) { double a = 0, b = 0; const size_t from = o.size() / 2; for (size_t i = from; i < o.size(); ++i) { const double w = 2 * M_PI * f * (double) i / sr; a += o[i] * std::cos (w); b += o[i] * std::sin (w); }
                                         return 20 * std::log10 (2 * std::hypot (a, b) / (double) (o.size() - from) + 1e-12); };
            const double h3 = part (3 * hz) - part (hz), h2 = part (2 * hz) - part (hz);
            check ("Tape in the plugin:", h3 > -40 && h3 < -6 && h2 < -60, juce::String (hz, 0) + " Hz, 3rd harmonic " + juce::String (h3, 1) + " dB, 2nd " + juce::String (h2, 1) + " dB;");
        }
    }
    {   // a glided control must arrive at exactly its setting, at every sample rate and within 200 ms (otherwise bypass is never bit-exact)
        bool ok = true;
        for (double rate : { 44100.0, 48000.0, 96000.0, 192000.0 })
            for (float to : { 1.0f, 0.0f, 4.0f, 0.001f })
            {
                clarity::Glide g; g.prepare (rate); g.jumpTo (0.5f);
                for (int i = 0; i < (int) (0.2 * rate); ++i) g.step (to);
                ok = ok && g.isAt (to) && g.get() == to;
            }
        std::printf ("glide arrives exactly at 44.1 ... 192 kHz %s\n", ok ? "OK" : "FAIL"); fails += ok ? 0 : 1;
    }
    {   // 1.0.2 level-matched A/B (Bypass + MATCH): default off = bit-exact, matched loudness, no clicks
        auto signal = [&] (long long i, int ch) {   // deterministic "music": 2 tones + noise, stereo
            uint32_t h = (uint32_t) (i * 2654435761u) ^ (uint32_t) (ch * 0x9E3779B9u); h ^= h >> 13; h *= 0x5bd1e995u; h ^= h >> 15;
            const double nz = ((double) (h & 0xffff) / 65535.0 - 0.5) * 0.12;
            return (float) (0.15 * std::sin (2 * M_PI * 220 * i / sr) + 0.08 * std::sin (2 * M_PI * 1500 * i / sr + ch) + nz); };
        struct Step { int block; const char* id; float v; };
        // runs blocks of the test signal, changing parameters at given blocks; returns L, R and the input
        int guardLat = 0;
        auto runSeq = [&] (std::function<void (ClarityAudioProcessor&)> setup, std::vector<Step> steps, int blocks,
                           std::vector<float>& L, std::vector<float>& R, int& latency, bool sine = false, ClarityAudioProcessor** keep = nullptr) {
            auto* proc = new ClarityAudioProcessor(); proc->setPlayConfigDetails (2, 2, sr, bs); proc->prepareToPlay (sr, bs); setup (*proc);
            latency = proc->getLatencySamples(); juce::AudioBuffer<float> buf (2, bs); juce::MidiBuffer midi; L.clear(); R.clear();
            for (int b = 0; b < blocks; ++b) {
                for (auto& st : steps) if (st.block == b) setP (*proc, st.id, st.v);
                for (int i = 0; i < bs; ++i) { const long long t = (long long) b * bs + i;
                    buf.setSample (0, i, sine ? (float) (0.25 * std::cos (2 * M_PI * 1000 * (double) (t + latency - guardLat) / sr)) : signal (t, 0));
                    buf.setSample (1, i, sine ? (float) (0.25 * std::cos (2 * M_PI * 1000 * (double) (t + latency - guardLat) / sr)) : signal (t, 1)); }
                proc->processBlock (buf, midi);
                for (int i = 0; i < bs; ++i) { L.push_back (buf.getSample (0, i)); R.push_back (buf.getSample (1, i)); } }
            if (keep) *keep = proc; else delete proc; };
        auto lufs = [&] (const std::vector<float>& L, const std::vector<float>& R, size_t from) {   // BS.1770 short-term of 3 s
            clarity::LoudnessMeter m; m.prepare (sr, 2); m.process (L.data() + from, R.data() + from, (int) (3 * sr)); return (double) m.shortTerm(); };
        std::vector<float> L, R; int la = 0;
        { clarity::TruePeakGuard g; g.prepare (sr, 2); guardLat = g.getLatencySamples(); }   // bypass switches before it
        const int blk = (int) (sr / bs);   // blocks per second
        // (a) MATCH defaults to off: after 5 s of louder processing, bypass is still bit-exact
        bool defOff = false;
        { ClarityAudioProcessor p; defOff = p.apvts.getRawParameterValue (ParamID::abMatch)->load() < 0.5f; }
        runSeq ([&] (auto& p) { setP (p, ParamID::autoGain, 0); setP (p, ParamID::output, 6); }, { { 5 * blk, ParamID::bypass, 1 } }, 9 * blk, L, R, la);
        double eA = 0;
        for (size_t i = (size_t) (5 * blk * bs) + (size_t) la; i < L.size(); ++i)
            eA = std::max ({ eA, (double) std::abs (L[i] - signal ((long long) i - la, 0)), (double) std::abs (R[i] - signal ((long long) i - la, 1)) });
        std::printf ("A/B match (a) default %s, bypass after louder processing: max err %.1e (bit-exact) %s\n", defOff ? "off" : "ON", eA, defOff && eA == 0.0 ? "OK" : "FAIL");
        fails += defOff && eA == 0.0 ? 0 : 1;
        // (b) processing that changes the loudness by several dB: Bypass + MATCH within 0.5 LU of the processed output
        struct Case { const char* name; std::function<void (ClarityAudioProcessor&)> f; };
        const Case cases[] = {
            { "Volume Out +6 dB", [&] (auto& p) { setP (p, ParamID::autoGain, 0); setP (p, ParamID::output, 6); } },
            { "Volume Out -8 dB", [&] (auto& p) { setP (p, ParamID::autoGain, 0); setP (p, ParamID::output, -8); } },
            { "Shaper mid drive 12 dB + Volume In +4", [&] (auto& p) { setP (p, ParamID::autoGain, 0); setP (p, ParamID::ioLink, 0); setP (p, ParamID::input, 4);
                setP (p, ParamID::sp (1, "On").toRawUTF8(), 1); setP (p, ParamID::sp (1, "Drive").toRawUTF8(), 12); } },
        };
        for (auto& c : cases)
        {
            runSeq ([&] (auto& p) { c.f (p); setP (p, ParamID::abMatch, 1); }, { { 7 * blk, ParamID::bypass, 1 } }, 11 * blk, L, R, la);
            const double wet = lufs (L, R, (size_t) (4 * blk * bs)), byp = lufs (L, R, (size_t) (8 * blk * bs));
            runSeq ([&] (auto& p) { c.f (p); }, { { 7 * blk, ParamID::bypass, 1 } }, 11 * blk, L, R, la);
            const double plain = lufs (L, R, (size_t) (8 * blk * bs));
            const bool ok = std::abs (byp - wet) < 0.5 && std::abs (plain - wet) > 2.0;
            std::printf ("A/B match (b) %-38s processed %.2f LUFS, bypass+match %.2f (diff %+.2f LU), plain bypass %.2f (diff %+.2f) %s\n",
                         c.name, wet, byp, byp - wet, plain, plain - wet, ok ? "OK" : "FAIL"); fails += ok ? 0 : 1;
        }
        // (c) no clicks: 1 kHz cosine (phased so the switch points land on a peak at the output), Volume Out +6 dB (neutral otherwise). MATCH toggled while bypassed glides;
        //     Bypass toggled with MATCH on lands on the same level (plain bypass jumps by 6 dB)
        const double stepSine = 2 * std::sin (M_PI * 1000 / sr);   // max |x[n]-x[n-1]| per unit amplitude
        auto maxStepRel = [&] (const std::vector<float>& v, size_t a, size_t b) {   // worst step relative to the local amplitude
            double worst = 0; for (size_t i = a; i < b; ++i) { double pk = 1e-9; for (size_t k = i - 48; k <= i; ++k) pk = std::max (pk, (double) std::abs (v[k]));
                worst = std::max (worst, std::abs (v[i] - v[i - 1]) / (pk * stepSine)); } return worst; };
        auto neutral = [&] (ClarityAudioProcessor& p) { setP (p, ParamID::strength, 0); setP (p, ParamID::resDepth, 0); setP (p, ParamID::knee, 0);
                                                        setP (p, ParamID::autoGain, 0); setP (p, ParamID::output, 6); };
        runSeq (neutral, { { 5 * blk, ParamID::bypass, 1 }, { 6 * blk, ParamID::abMatch, 1 }, { 7 * blk, ParamID::abMatch, 0 }, { 8 * blk, ParamID::abMatch, 1 } },
                9 * blk, L, R, la, true);
        const double sMatch = maxStepRel (L, (size_t) (5 * blk * bs) + 100, L.size());
        double lvlOn = 0; for (size_t i = (size_t) (7 * blk * bs) - 4800; i < (size_t) (7 * blk * bs); ++i) lvlOn = std::max (lvlOn, (double) std::abs (L[i]));
        runSeq (neutral, { { 5 * blk, ParamID::abMatch, 1 }, { 6 * blk, ParamID::bypass, 1 }, { 7 * blk, ParamID::bypass, 0 } }, 8 * blk, L, R, la, true);
        const size_t sw = (size_t) (6 * blk * bs + guardLat), sw2 = (size_t) (7 * blk * bs + guardLat);   // where the switch is heard
        double jumpM = 0; for (size_t i = sw - 4; i < sw + 4; ++i) jumpM = std::max (jumpM, std::abs (L[i] - L[i - 1]) / (0.5 * stepSine));
        for (size_t i = sw2 - 4; i < sw2 + 4; ++i) jumpM = std::max (jumpM, std::abs (L[i] - L[i - 1]) / (0.5 * stepSine));
        runSeq (neutral, { { 6 * blk, ParamID::bypass, 1 } }, 7 * blk, L, R, la, true);
        double jumpP = 0; for (size_t i = sw - 4; i < sw + 4; ++i) jumpP = std::max (jumpP, std::abs (L[i] - L[i - 1]) / (0.5 * stepSine));
        const bool okC = sMatch < 1.05 && std::abs (20 * std::log10 (lvlOn / 0.25) - 6.0) < 0.3 && jumpM < 1.1 && jumpP < 1.1;
        std::printf ("A/B match (c) MATCH toggled while bypassed: max step %.3f x sine slope (matched level %+.2f dB); Bypass toggled: "
                     "max step %.3f x with MATCH, %.2f x plain %s\n", sMatch, 20 * std::log10 (lvlOn / 0.25), jumpM, jumpP, okC ? "OK" : "FAIL");
        fails += okC ? 0 : 1;
        // latency unchanged by MATCH
        runSeq ([&] (auto& p) { setP (p, ParamID::abMatch, 1); }, {}, 1, L, R, la);
        const int latM = la; runSeq ([] (auto&) {}, {}, 1, L, R, la);
        std::printf ("A/B match: latency %d with MATCH = %d without %s\n", latM, la, latM == la ? "OK" : "FAIL"); fails += latM == la ? 0 : 1;
    }
    for (int mode : { 0, 1 })
    {
        double worst = 0;
        for (double f : { 80.0, 500.0, 1900.0, 2100.0, 6000.0, 12000.0 }) {
            run ([&] (auto& p) { setP (p, ParamID::strength, 0); setP (p, ParamID::resDepth, 0); setP (p, ParamID::knee, 0); setP (p, ParamID::resolution, (float) mode); }, f, o, lat);
            worst = std::max (worst, std::abs (level (o, f) - 20 * std::log10 (0.25))); }
        std::printf ("%s neutral: latency %d, max level deviation %.3f dB %s\n", mode ? "multi   " : "standard", lat, worst, worst < 0.05 ? "OK" : "FAIL"); fails += worst < 0.05 ? 0 : 1;
    }
    run ([&] (auto& p) { setP (p, ParamID::cleanOn, 0); setP (p, ParamID::enhanceOn, 0); }, 700, o, lat);
    e = errVsDelayed (o, lat, 700); std::printf ("clean+enhance off: max err %.2e %s\n", e, e < 2e-3 ? "OK" : "FAIL"); fails += e < 2e-3 ? 0 : 1;
    for (int ag : { 0, 1 }) {   // shaper adds +~6 dB; auto gain must bring the output back to the input level
        run ([&] (auto& p) { setP (p, ParamID::strength, 0); setP (p, ParamID::resDepth, 0); setP (p, ParamID::knee, 0);
                             setP (p, ParamID::sp (1, "On").toRawUTF8(), 1); setP (p, ParamID::sp (1, "Curve").toRawUTF8(), 0);
                             setP (p, ParamID::sp (1, "Out").toRawUTF8(), 6); setP (p, ParamID::autoGain, (float) ag); }, 1000, o, lat);
        const double d = level (o, 1000) - 20 * std::log10 (0.25); const bool ok = ag ? std::abs (d) < 0.3 : std::abs (d - 6.0) < 0.3;
        std::printf ("shaper +6 dB, auto gain %s: output change %+.2f dB %s\n", ag ? "on " : "off", d, ok ? "OK" : "FAIL"); fails += ok ? 0 : 1; }
    run ([&] (auto& p) { setP (p, ParamID::strength, 0); setP (p, ParamID::resDepth, 0); setP (p, ParamID::knee, 0); setP (p, ParamID::monoAll, 1); }, 500, o, lat);
    { const double d = level (o, 500) - 20 * std::log10 (0.25); std::printf ("mono switch on mono input: %+.3f dB %s\n", d, std::abs (d) < 0.05 ? "OK" : "FAIL"); fails += std::abs (d) < 0.05 ? 0 : 1; }
    {   // M/S EQ: side low cut 200 Hz removes side bass at 60 Hz, mid untouched
        auto runLR = [&] (std::function<void (ClarityAudioProcessor&)> setup, double f, bool sideOnly) {
            ClarityAudioProcessor proc; proc.setPlayConfigDetails (2, 2, sr, bs); proc.prepareToPlay (sr, bs); setup (proc);
            juce::AudioBuffer<float> buf (2, bs); juce::MidiBuffer midi; std::vector<float> L, R;
            for (int b = 0; b < 400; ++b) { for (int i = 0; i < bs; ++i) { float x = (float) (0.25 * std::sin (2 * M_PI * f * (b * bs + i) / sr)); buf.setSample (0, i, x); buf.setSample (1, i, sideOnly ? -x : x); }
                proc.processBlock (buf, midi); for (int i = 0; i < bs; ++i) { L.push_back (buf.getSample (0, i)); R.push_back (buf.getSample (1, i)); } }
            return std::make_pair (L, R); };
        auto cut = [&] (auto& p) { setP (p, ParamID::strength, 0); setP (p, ParamID::resDepth, 0); setP (p, ParamID::knee, 0); setP (p, ParamID::autoGain, 0); setP (p, ParamID::eq (1, "HpOn").toRawUTF8(), 1); setP (p, ParamID::eq (1, "LowCut").toRawUTF8(), 200.0f); };
        const double side = level (runLR (cut, 60, true).first, 60) - 20 * std::log10 (0.25);
        const double mid  = level (runLR (cut, 60, false).first, 60) - 20 * std::log10 (0.25);
        const bool ok = side < -30 && std::abs (mid) < 0.1;
        std::printf ("side low cut 200 Hz @60 Hz: side %.1f dB, mid %+.2f dB %s\n", side, mid, ok ? "OK" : "FAIL"); fails += ok ? 0 : 1;
        auto vol = [&] (auto& p) { setP (p, ParamID::strength, 0); setP (p, ParamID::resDepth, 0); setP (p, ParamID::knee, 0); setP (p, ParamID::autoGain, 0); setP (p, ParamID::sideVol, -6.0f); };
        const double sv = level (runLR (vol, 1000, true).first, 1000) - 20 * std::log10 (0.25);
        std::printf ("side volume -6 dB: %+.2f dB %s\n", sv, std::abs (sv + 6) < 0.1 ? "OK" : "FAIL"); fails += std::abs (sv + 6) < 0.1 ? 0 : 1;
        auto air = [&] (auto& p) { setP (p, ParamID::strength, 0); setP (p, ParamID::resDepth, 0); setP (p, ParamID::knee, 0); setP (p, ParamID::autoGain, 0);
                                    setP (p, ParamID::airBand, 15.0f); setP (p, ParamID::airBandHz, 5); };
        const double a15 = level (runLR (air, 15000, false).first, 15000) - 20 * std::log10 (0.25);
        const double a1k = level (runLR (air, 1000, false).first, 1000) - 20 * std::log10 (0.25);
        std::printf ("air band 40 kHz +15 dB: 15 kHz %+.1f dB, 1 kHz %+.2f dB %s\n", a15, a1k, (a15 > 1.5 && std::abs (a1k) < 0.5) ? "OK" : "FAIL"); fails += (a15 > 1.5 && std::abs (a1k) < 0.5) ? 0 : 1;
        auto off = [&] (auto& p) { vol (p); setP (p, ParamID::stereoOn, 0); };
        const double so = level (runLR (off, 1000, true).first, 1000) - 20 * std::log10 (0.25);
        std::printf ("stereo section off (side vol -6 ignored): %+.2f dB %s\n", so, std::abs (so) < 0.05 ? "OK" : "FAIL"); fails += std::abs (so) < 0.05 ? 0 : 1;
    }
    {   // user preset round trip: save, change, reload, switch factory preset, reload again
        ClarityAudioProcessor p;
        setP (p, ParamID::sideVol, -7.0f); setP (p, ParamID::sp (2, "On").toRawUTF8(), 1);
        const bool saved = p.saveUserPreset ("zz test preset");
        setP (p, ParamID::sideVol, 3.0f); p.setCurrentProgram (1);
        const bool loaded = p.loadUserPreset ("zz test preset");
        const float sv = p.apvts.getRawParameterValue (ParamID::sideVol)->load();
        const float on = p.apvts.getRawParameterValue (ParamID::sp (2, "On"))->load();
        const bool listed = p.userPresetNames().contains ("zz test preset");
        const bool named = p.currentPresetName() == "zz test preset";
        juce::MemoryBlock mb; p.getStateInformation (mb); ClarityAudioProcessor q; q.setStateInformation (mb.getData(), (int) mb.getSize());
        const bool restored = q.currentPresetName() == "zz test preset";
        p.setCurrentProgram (2); const bool fac = p.currentPresetName() == p.getProgramName (2);
        const bool del = p.deleteUserPreset ("zz test preset") && ! p.userPresetNames().contains ("zz test preset");
        const bool ok = saved && loaded && std::abs (sv + 7) < 0.01 && on > 0.5f && listed && named && restored && fac && del;
        std::printf ("user preset save/load/delete: saved %d loaded %d sideVol %.1f on %.0f listed %d name %d host-restore %d factory %d delete %d %s\n",
                     saved, loaded, sv, on, listed, named, restored, fac, del, ok ? "OK" : "FAIL"); fails += ok ? 0 : 1;
    }
    {   // Lite 1.1: a state saved by 1.0 keeps the old exciter and hearing model, a state of 1.1 keeps its own
        ClarityAudioProcessor p; setP (p, ParamID::lowHarm, 0.4f);
        juce::MemoryBlock mb; p.getStateInformation (mb);
        auto xml = juce::AudioProcessor::getXmlFromBinary (mb.getData(), (int) mb.getSize());
        int removed = 0;
        for (auto* id : { ParamID::enhMode, ParamID::earModel })
            if (auto* c = xml->getChildByAttribute ("id", id)) { xml->removeChildElement (c, true); ++removed; }
        juce::MemoryBlock old; juce::AudioProcessor::copyXmlToBinary (*xml, old);
        ClarityAudioProcessor q, r; q.setStateInformation (old.getData(), (int) old.getSize()); r.setStateInformation (mb.getData(), (int) mb.getSize());
        auto val = [] (ClarityAudioProcessor& x, const char* id) { return x.apvts.getRawParameterValue (id)->load(); };
        const bool ok = removed == 2 && val (q, ParamID::enhMode) < 0.5f && val (q, ParamID::earModel) < 0.5f && std::abs (val (q, ParamID::lowHarm) - 0.4f) < 0.001f
                        && val (r, ParamID::enhMode) > 0.5f && val (r, ParamID::earModel) > 0.5f;
        std::printf ("state of 1.0 -> Classic + Bark, state of 1.1 -> Harmonic EQ + ERB %s\n", ok ? "OK" : "FAIL"); fails += ok ? 0 : 1;
    }
    {   // LIVE mode: low latency, still exact bypass, flat when neutral, EQ / air / shaper still work
        auto live = [&] (ClarityAudioProcessor& p) { setP (p, ParamID::liveMode, 1); p.prepareToPlay (sr, bs); };
        auto neutral = [&] (ClarityAudioProcessor& p) { setP (p, ParamID::strength, 0); setP (p, ParamID::resDepth, 0); setP (p, ParamID::knee, 0); setP (p, ParamID::autoGain, 0); };
        run ([&] (auto& p) { live (p); setP (p, ParamID::bypass, 1); }, 1000, o, lat);
        e = errVsDelayed (o, lat, 1000);
        const bool okB = e < 1e-6 && lat < (int) (0.020 * sr);   // LIVE incl. TRANSIENT look-ahead
        std::printf ("LIVE bypass: latency %d samples (%.1f ms), max err %.2e %s\n", lat, lat / sr * 1000, e, okB ? "OK" : "FAIL"); fails += okB ? 0 : 1;
        double worst = 0;
        for (double f : { 40.0, 80.0, 500.0, 2100.0, 6000.0, 12000.0, 18000.0 }) {
            run ([&] (auto& p) { live (p); neutral (p); }, f, o, lat);
            worst = std::max (worst, std::abs (level (o, f) - 20 * std::log10 (0.25))); }
        std::printf ("LIVE neutral: max level deviation %.3f dB %s\n", worst, worst < 0.1 ? "OK" : "FAIL"); fails += worst < 0.1 ? 0 : 1;
        // drive the shaper (all bands, linear-phase filter setting is forced to minimum phase) and the clipper
        run ([&] (auto& p) { live (p); neutral (p); setP (p, ParamID::xMode, 3);
                             for (int b = 0; b < 3; ++b) { setP (p, ParamID::sp (b, "On").toRawUTF8(), 1); setP (p, ParamID::sp (b, "Drive").toRawUTF8(), 12); }
                             setP (p, ParamID::clipOn, 1); }, 300, o, lat);
        bool finite = true; double pk = 0; for (float v : o) { finite = finite && std::isfinite (v); pk = std::max (pk, (double) std::abs (v)); }
        std::printf ("LIVE shaper driven: finite %d, peak %.2f %s\n", finite, pk, finite && pk < 2.0 ? "OK" : "FAIL"); fails += finite && pk < 2.0 ? 0 : 1;
        // switching from the host side: the processor re-prepares itself on the message thread
        ClarityAudioProcessor p; p.setPlayConfigDetails (2, 2, sr, bs); p.prepareToPlay (sr, bs);
        const int latStd = p.getLatencySamples();
        setP (p, ParamID::liveMode, 1);
        juce::AudioBuffer<float> buf (2, bs); buf.clear(); juce::MidiBuffer midi; p.processBlock (buf, midi);
        juce::MessageManager::getInstance()->runDispatchLoopUntil (50);
        const int latLive = p.getLatencySamples();
        setP (p, ParamID::liveMode, 0); p.processBlock (buf, midi);
        juce::MessageManager::getInstance()->runDispatchLoopUntil (50);
        const bool okS = latLive < (int) (0.020 * sr) && p.getLatencySamples() == latStd && p.isLivePrepared() == false;
        std::printf ("LIVE switch: latency %d (%.1f ms) -> %d (%.1f ms) -> %d %s\n", latStd, latStd / sr * 1000, latLive, latLive / sr * 1000,
                     p.getLatencySamples(), okS ? "OK" : "FAIL"); fails += okS ? 0 : 1;
    }
    {   // 1.4.0: TRANSIENT neutral by default, de-click preset stable, loudness meters measure IN and OUT
        ClarityAudioProcessor def; def.setPlayConfigDetails (2, 2, sr, bs); def.prepareToPlay (sr, bs);
        const int latDef = def.getLatencySamples();
        int presetIdx = -1;
        for (int i = 0; i < def.getNumPrograms(); ++i) if (def.getProgramName (i).startsWith ("AI Snap Fix")) presetIdx = i;
        run ([&] (auto& p) { p.setCurrentProgram (presetIdx); }, 300, o, lat);
        bool finite = true; for (float v : o) finite = finite && std::isfinite (v);
        const bool okP = presetIdx >= 0 && finite && lat == latDef;
        std::printf ("AI Snap Fix preset: found %d, finite %d, latency %d (= default %d) %s\n", presetIdx >= 0, finite, lat, latDef, okP ? "OK" : "FAIL"); fails += okP ? 0 : 1;
        ClarityAudioProcessor p; p.setPlayConfigDetails (2, 2, sr, bs); p.prepareToPlay (sr, bs);
        setP (p, ParamID::input, -6.0f); setP (p, ParamID::output, 0.0f); setP (p, ParamID::autoGain, 0); setP (p, ParamID::ioLink, 0);
        setP (p, ParamID::bypass, 1);
        juce::AudioBuffer<float> buf (2, bs); juce::MidiBuffer midi;
        for (int b = 0; b < 600; ++b) { for (int i = 0; i < bs; ++i) { float x = (float) (0.25 * std::sin (2 * M_PI * 997 * (b * bs + i) / sr)); buf.setSample (0, i, x); buf.setSample (1, i, x); }
            p.processBlock (buf, midi); }
        // 0.25 = -12.04 dBFS, stereo 997 Hz -> -12.04 LUFS. Input meter sits after Volume In (bypass skips it: -12.04 too)
        const float li = p.inLoud.integrated(), lo = p.outLoud.integrated();
        const bool okL = std::abs (li + 12.04f) < 0.15f && std::abs (lo + 12.04f) < 0.15f && std::abs (p.outLoud.truePeakDb() + 12.04f) < 0.3f;
        std::printf ("loudness meters (bypass, -12 dBFS sine): in %.2f LUFS, out %.2f LUFS, TP %.2f dBTP %s\n", li, lo, p.outLoud.truePeakDb(), okL ? "OK" : "FAIL"); fails += okL ? 0 : 1;
    }
    {   // 1.0.3 hole fill: default 0, constant latency, finite, bit-exact again after switching it off (standard + multi resolution)
        auto runFill = [&] (int mode, std::function<float (int)> fillAt, std::vector<float>& out, int& latency) {
            ClarityAudioProcessor proc; proc.setPlayConfigDetails (2, 2, sr, bs); proc.prepareToPlay (sr, bs);
            setP (proc, ParamID::strength, 2.0f); setP (proc, ParamID::range, 24.0f); setP (proc, ParamID::resolution, (float) mode);
            setP (proc, ParamID::autoGain, 0);   // auto gain has a 1.5 s memory of the output level
            latency = proc.getLatencySamples(); juce::AudioBuffer<float> buf (2, bs); juce::MidiBuffer midi; out.clear();
            std::mt19937 rng (21); std::normal_distribution<float> nd (0, 1);
            for (int b = 0; b < 500; ++b) {
                setP (proc, ParamID::holeFill, fillAt (b));
                for (int i = 0; i < bs; ++i) { const double t = (double) (b * bs + i) / sr;
                    const float am = (float) (0.5 + 0.5 * std::sin (2 * M_PI * 9 * t) * std::sin (2 * M_PI * 2.3 * t));
                    const float tone = 0.15f * (float) std::sin (2 * M_PI * 220 * t);
                    buf.setSample (0, i, tone + 0.05f * am * nd (rng) * (float) std::sin (2 * M_PI * 7000 * t));
                    buf.setSample (1, i, tone + 0.05f * am * nd (rng) * (float) std::sin (2 * M_PI * 7000 * t + 1)); }
                proc.processBlock (buf, midi); for (int i = 0; i < bs; ++i) { out.push_back (buf.getSample (0, i)); out.push_back (buf.getSample (1, i)); } } };
        bool def0 = false;
        { ClarityAudioProcessor q; def0 = q.apvts.getRawParameterValue (ParamID::holeFill)->load() == 0.0f; }
        bool ok = def0;
        for (int mode : { 0, 1 })
        {
            std::vector<float> o0, o1, oT; int l0 = 0, l1 = 0, lT = 0;
            runFill (mode, [] (int) { return 0.0f; }, o0, l0);
            runFill (mode, [] (int) { return 1.0f; }, o1, l1);
            runFill (mode, [] (int b) { return b >= 150 && b < 300 ? 1.0f : 0.0f; }, oT, lT);
            bool finite = true; double diff = 0, ref = 0;
            for (size_t i = 0; i < o1.size(); ++i) { finite = finite && std::isfinite (o1[i]) && std::isfinite (oT[i]);
                if (i > o1.size() / 2) { diff += (double) (o1[i] - o0[i]) * (o1[i] - o0[i]); ref += (double) o0[i] * o0[i]; } }
            // after switching off: the CLEAN output is bit-exact again (ClarityEngineTest [6c]); later stages with memory
            // (1 Hz DC removal) let the difference fade out: last second < -90 dBFS
            double tailDiff = 0; for (size_t i = oT.size() - (size_t) sr * 2; i < oT.size(); ++i) tailDiff = std::max (tailDiff, (double) std::abs (oT[i] - o0[i]));
            const bool back = tailDiff < 3e-5;
            bool before = true; for (size_t i = 0; i < (size_t) (150 * bs) * 2; ++i) before = before && oT[i] == o0[i];
            const double addDb = 10 * std::log10 (diff / ref + 1e-30);
            const bool okM = l0 == l1 && l0 == lT && finite && back && before && addDb > -60 && addDb < -10;
            std::printf ("hole fill (%s): default %s, latency %d = %d, finite %d, fill adds %.1f dB re output, "
                         "bit-exact before switching on %d, 2 s after switching off max diff %.1e %s\n", mode ? "multi" : "standard", def0 ? "0 %" : "NOT 0",
                         l1, l0, finite, addDb, before, tailDiff, okM ? "OK" : "FAIL");
            ok = ok && okM;
        }
        fails += ok ? 0 : 1;
    }
    {   // Auto oversampling: factor from the Nyquist target and the sample rate
        const bool ok = ClarityAudioProcessor::laneForTarget (3, 48000) == 2 && ClarityAudioProcessor::laneForTarget (3, 96000) == 1
                     && ClarityAudioProcessor::laneForTarget (3, 192000) == 0 && ClarityAudioProcessor::laneForTarget (2, 44100) == 1
                     && ClarityAudioProcessor::laneForTarget (2, 88200) == 0 && ClarityAudioProcessor::laneForTarget (1, 44100) == 0;
        std::printf ("Auto oversampling (96k: 4x@48k 2x@96k 1x@192k, 48k: 2x@44.1k 1x@88.2k): %s\n", ok ? "OK" : "FAIL"); fails += ok ? 0 : 1;
    }
    {   // 1.0.4: WIDTH moves only the room. Panned sources stay, mono sum and latency stay, 100 % is neutral
        auto runSt = [&] (int kind, float width, std::vector<float>& L, std::vector<float>& R, int& latency) {
            ClarityAudioProcessor proc; proc.setPlayConfigDetails (2, 2, sr, bs); proc.prepareToPlay (sr, bs);
            for (auto* id : { ParamID::strength, ParamID::resDepth, ParamID::knee, ParamID::autoGain }) setP (proc, id, 0);
            setP (proc, ParamID::width, width);
            latency = proc.getLatencySamples(); juce::AudioBuffer<float> buf (2, bs); juce::MidiBuffer midi; L.clear(); R.clear();
            std::mt19937 rng (9); std::normal_distribution<float> nd (0, 0.05f);
            for (int b = 0; b < 400; ++b) {
                for (int i = 0; i < bs; ++i) { const float a = nd (rng), c = nd (rng);
                    buf.setSample (0, i, a); buf.setSample (1, i, kind == 0 ? 0.5f * a : kind == 1 ? 0.0f : c); }   // half left, hard left, diffuse
                proc.processBlock (buf, midi);
                for (int i = 0; i < bs; ++i) { L.push_back (buf.getSample (0, i)); R.push_back (buf.getSample (1, i)); } } };
        auto rmsDb = [] (const std::vector<float>& a, const std::vector<float>& b, float g) {   // a + g b, second half
            double e = 0; for (size_t i = a.size() / 2; i < a.size(); ++i) { const double v = a[i] + g * b[i]; e += v * v; }
            return 10 * std::log10 (e / (double) (a.size() / 2) + 1e-20); };
        std::vector<float> L0, R0, L1, R1; int l0 = 0, l1 = 0; bool ok = true;
        for (int kind = 0; kind < 3; ++kind)
        {
            runSt (kind, 1.0f, L0, R0, l0);
            for (float w : { 0.5f, 2.0f, 4.0f })
            {
                runSt (kind, w, L1, R1, l1);
                const double left = rmsDb (L1, R1, 0) - rmsDb (L0, R0, 0), side = rmsDb (L1, R1, -1) - rmsDb (L0, R0, -1);
                const double right = kind == 1 ? rmsDb (R1, L1, 0) - rmsDb (L1, R1, 0) : rmsDb (R1, L1, 0) - rmsDb (R0, L0, 0);
                double mono = 0; for (size_t i = 0; i < L1.size(); ++i) mono = std::max (mono, (double) std::abs ((L1[i] + R1[i]) - (L0[i] + R0[i])));
                const bool okW = l1 == l0 && mono < 1e-5
                    && (kind == 0 ? std::abs (left) < 0.2 && std::abs (right) < 0.2 : kind == 1 ? std::abs (left) < 0.2 && right < -30.0
                                                                                  : (w < 1 ? side < -2.0 : side > 2.0));
                std::printf ("width %3.0f %% %s: left %+.2f dB, right %+.2f dB%s, side %+.2f dB, mono sum diff %.1e, latency %d %s\n", w * 100,
                             kind == 0 ? "half left" : kind == 1 ? "hard left" : "diffuse  ", left, right, kind == 1 ? " (re left)" : "", side, mono, l1, okW ? "OK" : "FAIL");
                ok = ok && okW;
            }
        }
        // switching the width while audio runs: no clicks (largest sample step stays in the range of the steady signal)
        ClarityAudioProcessor p; p.setPlayConfigDetails (2, 2, sr, bs); p.prepareToPlay (sr, bs);
        for (auto* id : { ParamID::strength, ParamID::resDepth, ParamID::knee, ParamID::autoGain }) setP (p, id, 0);
        juce::AudioBuffer<float> buf (2, bs); juce::MidiBuffer midi; double stepOn = 0, stepRef = 0; float last = 0;
        for (int b = 0; b < 400; ++b) {
            if (b >= 200) setP (p, ParamID::width, (b / 10) % 2 ? 4.0f : 0.0f);
            for (int i = 0; i < bs; ++i) { const double t = (double) (b * bs + i) / sr;
                buf.setSample (0, i, (float) (0.2 * std::sin (2 * M_PI * 220 * t))); buf.setSample (1, i, (float) (0.2 * std::sin (2 * M_PI * 331 * t))); }
            p.processBlock (buf, midi);
            for (int i = 0; i < bs; ++i) { const float v = buf.getSample (0, i); if (b > 100) { auto& m = b < 200 ? stepRef : stepOn; m = std::max (m, (double) std::abs (v - last)); } last = v; } }
        const bool okC = stepOn < 4.5 * stepRef;
        std::printf ("width switching: largest step %.4f (steady %.4f) %s\n", stepOn, stepRef, okC ? "OK" : "FAIL");
        fails += ok && okC ? 0 : 1;
    }
    {   // 1.0.4: LIVE has its own bass-mono filter (60 Hz, 12 dB/oct)
        ClarityAudioProcessor p; p.setPlayConfigDetails (2, 2, sr, bs); p.prepareToPlay (sr, bs);
        const auto a = p.currentStereo(); setP (p, ParamID::liveMode, 1); p.prepareToPlay (sr, bs); const auto b = p.currentStereo();
        const bool okD = std::abs (a.monoHz - 120) < 0.6 && a.slope == 4 && std::abs (b.monoHz - 60) < 0.6 && b.slope == 2;
        std::printf ("LIVE bass mono %.0f Hz slope %d (normal %.0f Hz slope %d) %s\n", b.monoHz, (int) b.slope, a.monoHz, (int) a.slope, okD ? "OK" : "FAIL"); fails += okD ? 0 : 1;
    }
    // punch protection: kick (150 -> 50 Hz) with click over a resonant pad, level lost in the first 60 ms of the kick
    {
        const double sr = 48000; const int bs = 480, period = 19200, hits = 12;
        std::vector<float> in ((size_t) (period * hits));
        std::mt19937 rng (3); std::normal_distribution<float> nd (0, 1);
        double phase = 0;
        for (size_t i = 0; i < in.size(); ++i)
        {
            const double t = (double) i / sr, k = (double) (i % (size_t) period) / sr;
            phase += 2 * M_PI * (50 + 100 * std::exp (-k / 0.02)) / sr;
            in[i] = (float) (0.6 * std::sin (phase) * std::exp (-k / 0.09)) + 0.25f * nd (rng) * (float) std::exp (-k / 0.012);
            for (double f : { 330.0, 880.0, 1320.0, 2640.0 }) in[i] += 0.03f * (float) std::sin (2 * M_PI * f * t);
        }
        auto run = [&] (float keep)
        {
            ClarityAudioProcessor p; p.setPlayConfigDetails (2, 2, sr, bs);
            setP (p, ParamID::autoGain, 0); setP (p, ParamID::transient, keep); setP (p, ParamID::strength, 1.5f); setP (p, ParamID::resDepth, 1.0f);
            p.prepareToPlay (sr, bs);
            const int lat = p.getLatencySamples();
            std::vector<float> out; juce::AudioBuffer<float> buf (2, bs); juce::MidiBuffer midi;
            for (size_t pos = 0; pos < in.size() + (size_t) lat; pos += (size_t) bs)
            {
                for (int i = 0; i < bs; ++i) for (int c = 0; c < 2; ++c) buf.setSample (c, i, pos + (size_t) i < in.size() ? in[pos + (size_t) i] : 0.0f);
                p.processBlock (buf, midi);
                out.insert (out.end(), buf.getReadPointer (0), buf.getReadPointer (0) + bs);
            }
            auto change = [&] (int from, int to)   // dB, window inside each hit, energy of the difference signal (more click than bass)
            {
                double a = 0, b = 0;
                for (int h = 4; h < hits; ++h) for (int i = from; i < to; ++i)
                {
                    const size_t n = (size_t) (h * period + i);
                    a += std::pow (in[n] - in[n - 1], 2.0); b += std::pow (out[n + (size_t) lat] - out[n + (size_t) lat - 1], 2.0);
                }
                return 10 * std::log10 (b / a);
            };
            struct { double first, second, tail; } r { change (0, 2880), change (9600, 17280), change (4800, 9600) };
            return r;
        };
        const auto off = run (0.0f), on = run (0.75f), full = run (1.0f);
        const bool ok = off.first < -0.3 && on.first > 0.4 * off.first && full.first > 0.3 * off.first && on.second < off.second + 1.0
                        && full.tail < off.tail + 0.5;   // 100-200 ms after the hit the resonances are cleaned as if there was no protection
        std::printf ("punch protection: hit %+.2f dB without, %+.2f dB default, %+.2f dB full; cleaning between hits %+.2f -> %+.2f dB, right after a hit %+.2f -> %+.2f dB (full) %s\n",
                     off.first, on.first, full.first, off.second, on.second, off.tail, full.tail, ok ? "OK" : "FAIL"); fails += ok ? 0 : 1;
    }
    std::printf (fails ? "PROCESSOR TESTS FAILED\n" : "PROCESSOR TESTS PASSED\n");
    return fails;
}

// Arguments "parameterID=value"
static void applySettings (ClarityAudioProcessor& p, const juce::StringArray& args)
{
    for (auto& arg : args)
        if (const auto kv = juce::StringArray::fromTokens (arg, "=", ""); kv.size() == 2)
            if (auto* prm = p.apvts.getParameter (kv[0])) prm->setValueNotifyingHost (prm->convertTo0to1 (kv[1].getFloatValue()));
}

// Component with this ID or name, anywhere in the window
static juce::Component* findComponent (juce::Component* c, const juce::String& id)
{
    if (c->getComponentID() == id || c->getName() == id) return c;
    for (auto* child : c->getChildren()) if (auto* found = findComponent (child, id)) return found;
    return nullptr;
}

// The window: every control exists once, old-project controls only appear when needed, LINK follows only the user.
static int windowTest()
{
    int fails = 0;
    auto check = [&fails] (const char* what, bool ok) { std::printf ("%s %s\n", what, ok ? "OK" : "FAIL"); fails += ok ? 0 : 1; };
    auto wait = [] { juce::MessageManager::getInstance()->runDispatchLoopUntil (400); };
    ClarityAudioProcessor proc;
    proc.setPlayConfigDetails (2, 2, 48000, 512); proc.prepareToPlay (48000, 512);
    std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
    auto find = [&] (const juce::String& id) { return findComponent (ed.get(), id); };
    auto open = [&] (const char* tab) { dynamic_cast<juce::Button*> (find (tab))->triggerClick(); wait(); };
    auto slider = [&] (const juce::String& id) { return dynamic_cast<juce::Slider*> (find (id)); };
    auto value = [&] (const juce::String& id) { return proc.apvts.getRawParameterValue (id)->load(); };
    wait();

    std::map<juce::String, int> count;
    std::function<void (juce::Component*)> walk = [&] (juce::Component* c)
    {
        if (proc.apvts.getParameter (c->getName()) != nullptr) ++count[c->getName()];
        for (auto* child : c->getChildren()) walk (child);
    };
    walk (ed.get());
    int twice = 0; for (auto& [id, n] : count) if (n > 1) { ++twice; std::printf ("  %s: %d controls\n", id.toRawUTF8(), n); }
    check ("every parameter has at most one control", twice == 0 && count.size() > 80);

    // nothing may be cut off by its panel or lie on top of another control, also with everything unfolded
    auto layoutFaults = [&]
    {
        int faults = 0;
        std::function<void (juce::Component*)> look = [&] (juce::Component* parent)
        {
            std::vector<juce::Component*> controls;
            for (auto* c : parent->getChildren())
            {
                if (! c->isVisible()) continue;
                look (c);
                if (proc.apvts.getParameter (c->getName()) == nullptr) continue;
                if (! parent->getLocalBounds().contains (c->getBounds()) || c->getHeight() < 14 /* a full panel squeezes the last row */) { ++faults; std::printf ("  cut off: %s\n", c->getName().toRawUTF8()); }
                for (auto* other : controls)
                    if (other->getBounds().intersects (c->getBounds())) { ++faults; std::printf ("  overlap: %s / %s\n", other->getName().toRawUTF8(), c->getName().toRawUTF8()); }
                controls.push_back (c);
            }
        };
        look (ed.get());
        return faults;
    };
    check ("no control is cut off or covered", layoutFaults() == 0);
    std::function<juce::Button* (juce::Component*)> advancedLine = [&] (juce::Component* c) -> juce::Button*
    {
        if (auto* b = dynamic_cast<juce::Button*> (c)) if (b->getButtonText() == "ADVANCED") return b;
        for (auto* child : c->getChildren()) if (auto* b = advancedLine (child)) return b;
        return nullptr;
    };
    auto* fold = advancedLine (ed.get());
    applySettings (proc, { "declickOn=1" });
    fold->triggerClick(); wait(); wait();
    check ("the same with ADVANCED and DE-CLICK unfolded", slider (ParamID::mix)->isVisible() && layoutFaults() == 0);
    applySettings (proc, { "declickOn=0" });
    fold->triggerClick(); wait(); wait();

    open ("tabMotion");
    check ("new project: no old controls", ! find ("updateSound")->isVisible() && ! slider (ParamID::bLevel (1))->isVisible() && ! slider (ParamID::midVol)->isVisible()
           && ! slider (ParamID::sideVol)->isVisible());
    check ("Wet is on the front, Clean Mix is folded away in ADVANCED", slider (ParamID::wet)->isVisible() && ! slider (ParamID::mix)->isVisible());
    applySettings (proc, { "enhMode=0", "earModel=0", "midVolume=-3", "sideVolume=2", ParamID::bLevel (1) + "=2" });
    wait();
    check ("1.0 project: MOTION level and update button appear", find ("updateSound")->isVisible() && slider (ParamID::bLevel (1))->isVisible());
    open ("tabAnalyzer");
    check ("old project: MID VOLUME and SIDE VOLUME appear", slider (ParamID::midVol)->isVisible() && slider (ParamID::sideVol)->isVisible());
    dynamic_cast<juce::Button*> (find ("updateSound"))->triggerClick(); wait();
    check ("update button switches to the current sound", value ("enhMode") > 0.5f && value ("earModel") > 0.5f && ! find ("updateSound")->isVisible());

    auto* in = slider (ParamID::input);
    in->onDragStart(); in->setValue (6.0, juce::sendNotificationSync); in->onDragEnd();
    check ("LINK: user moves In +6, Out goes to -6", std::abs (value (ParamID::output) + 6.0f) < 0.01f);
    applySettings (proc, { "input=2", "output=1" }); wait();
    check ("LINK: automation / presets keep their own values", std::abs (value (ParamID::input) - 2.0f) < 0.01f && std::abs (value (ParamID::output) - 1.0f) < 0.01f);
    applySettings (proc, { "input=20", "output=20" });
    in->onDragStart(); in->setValue (-24.0, juce::sendNotificationSync); in->setValue (20.0, juce::sendNotificationSync); in->onDragEnd();
    check ("LINK: there and back past the limit returns to the start", std::abs (value (ParamID::output) - 20.0f) < 0.01f);
    std::printf (fails == 0 ? "WINDOW TEST PASSED\n" : "WINDOW TEST: %d FAILED\n", fails);
    return fails;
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
    if (argc > 2 && juce::String (argv[1]) == "--bench")   // CPU load with a factory preset: best of 11 runs of 10 s noise
    {
        using Clock = std::chrono::steady_clock;
        const int bs = 480;
        auto proc = std::make_unique<ClarityAudioProcessor>();
        proc->setPlayConfigDetails (2, 2, 48000, bs); proc->prepareToPlay (48000, bs);
        proc->setCurrentProgram (juce::String (argv[2]).getIntValue());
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
        std::printf ("preset %s: %.2f %% of one core\n", argv[2], best * 10.0);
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
    if (argc > 1 && juce::String (argv[1]) == "--bench")
    {
        ClarityAudioProcessor proc; const double sr = 48000; const int bs = 256;
        proc.setPlayConfigDetails (2, 2, sr, bs); proc.prepareToPlay (sr, bs);
        if (argc > 2) proc.setCurrentProgram (juce::String (argv[2]).getIntValue());
        applySettings (proc, juce::StringArray (argv + 3, std::max (0, argc - 3)));   // further arguments: parameterID=value
        juce::AudioBuffer<float> buf (2, bs); juce::MidiBuffer midi; juce::Random r;
        const int blocks = (int) (10 * sr / bs);
        const auto t0 = juce::Time::getMillisecondCounterHiRes();
        for (int b = 0; b < blocks; ++b) { for (int c = 0; c < 2; ++c) for (int i = 0; i < bs; ++i) buf.setSample (c, i, r.nextFloat() * 0.2f - 0.1f); proc.processBlock (buf, midi); }
        const double ms = juce::Time::getMillisecondCounterHiRes() - t0;
        std::printf ("10 s audio processed in %.0f ms -> %.1f %% of one core\n", ms, ms / 100.0);
        return 0;
    }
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
