// Offline self-test for the Mid/Side EQ: phase modes, dynamic bell and constant latency.
#include "StereoTools.h"
#include <chrono>
#include <cstdio>
#include <functional>
#include <random>

using namespace clarity;

static constexpr double sr = 48000.0, twoPi = 6.283185307179586;
static constexpr int block = 256, firLength = 4096;
static int fails = 0;

static void check (bool ok, const char* what) { std::printf ("%s  %s\n", what, ok ? "OK" : "FAIL"); fails += ! ok; }

struct Signal { std::vector<float> l, r; };

// Runs n samples of input (i) -> { left, right } through a fresh stage
static Signal play (const StereoParams& p, int n, const std::function<std::pair<double, double> (int)>& input, bool live = false, int* latency = nullptr)
{
    StereoTools st; st.prepare (sr, block, live ? 1024 : firLength, live ? 64 : 256, live);
    if (latency != nullptr) *latency = st.getLatency();
    std::vector<float> l (block, 0.0f), r (block, 0.0f);
    for (int b = 0; b < 12; ++b) { std::fill (l.begin(), l.end(), 0.0f); std::fill (r.begin(), r.end(), 0.0f); st.process (l.data(), r.data(), block, p, true); }   // takes the design over
    Signal out;
    for (int pos = 0; pos < n; pos += block)
    {
        for (int i = 0; i < block; ++i) { const auto v = input (pos + i); l[(size_t) i] = (float) v.first; r[(size_t) i] = (float) v.second; }
        st.process (l.data(), r.data(), block, p, true);
        out.l.insert (out.l.end(), l.begin(), l.end()); out.r.insert (out.r.end(), r.begin(), r.end());
    }
    return out;
}

static double levelAt (const std::vector<float>& x, double hz, int from, int to)   // dB of a tone
{
    double re = 0, im = 0;
    for (int i = from; i < to; ++i) { re += x[(size_t) i] * std::cos (twoPi * hz * i / sr); im += x[(size_t) i] * std::sin (twoPi * hz * i / sr); }
    return 20.0 * std::log10 (2.0 * std::sqrt (re * re + im * im) / (to - from) + 1e-12);
}

static const char* names[4] = { "Linear ", "Minimum", "Analog ", "Mixed  " };

int main()
{
    char line[256];
    auto impulse = [] (int i) { return i == 0 ? std::pair<double, double> (1.0, 1.0) : std::pair<double, double> (0.0, 0.0); };
    int latency = 0;
    for (int mode = 0; mode < 4; ++mode)
    {
        StereoParams p; p.mid.phase = (EqPhase) mode;
        p.mid.hpOn = p.mid.bellOn = p.mid.lpOn = true; p.mid.lowCut = 90; p.mid.bellFreq = 1500; p.mid.bellGain = 8; p.mid.bellQ = 1.5f; p.mid.highCut = 9000;
        int lat = 0; const auto h = play (p, 8192, impulse, false, &lat).l;
        if (mode == 0) latency = lat;
        double worst = 0;
        for (double hz : { 70.0, 110.0, 300.0, 1000.0, 1500.0, 2500.0, 7000.0, 11000.0 })
        {
            const double got = levelAt (h, hz, 0, 8192) + 20 * std::log10 (8192 / 2.0);
            worst = std::max (worst, std::abs (got - 20 * std::log10 (p.mid.magnitude (hz))));
        }
        std::snprintf (line, sizeof line, "[1] %s response: worst error %.2f dB, latency %d", names[mode], worst, lat);
        check (worst < 0.3 && lat == latency, line);
    }
    for (int mode = 0; mode < 4; ++mode)   // a high pass in the bass: what comes before the hit?
    {
        StereoParams p; p.mid.phase = (EqPhase) mode; p.mid.hpOn = true; p.mid.lowCut = 80;
        const auto h = play (p, 8192, impulse).l;
        double before = 0, all = 0;
        for (int i = 0; i < 8192; ++i) { const double e = (double) h[(size_t) i] * h[(size_t) i]; all += e; if (i < latency - 48) before += e; }
        const double db = 10 * std::log10 (before / all + 1e-20);
        std::snprintf (line, sizeof line, "[2] %s high pass 80 Hz: energy more than 1 ms before the hit %.0f dB", names[mode], db);
        check (mode == 0 ? db > -40 : db < -70, line);
    }
    {
        StereoParams a; a.mid.bellOn = true; a.mid.bellFreq = 3000; a.mid.bellGain = 6; StereoParams b = a; b.mid.phase = EqPhase::Mixed;
        const auto x = play (a, 8192, impulse).l, y = play (b, 8192, impulse).l;
        check (x == y, "[3] Mixed above the split = Linear, bit for bit");
    }
    for (int mode = 0; mode < 5; ++mode)   // tone in the range of the bell: quiet - loud - quiet. A loud tone elsewhere must not matter.
    {
        const bool live = mode == 4;
        for (float gain : { -12.0f, 9.0f })
        {
            StereoParams p; p.mid.phase = (EqPhase) (mode % 4); p.mid.bellOn = p.mid.bellDynamic = true;
            p.mid.bellFreq = 1000; p.mid.bellGain = gain; p.mid.bellQ = 2; p.mid.bellThreshold = -30;
            const int part = 48000;
            const auto out = play (p, 3 * part, [&] (int i) { const double a = i / part == 1 ? 0.25 : 0.003, v = a * std::sin (twoPi * 1000 * i / sr); return std::make_pair (v, v); }, live).l;
            auto change = [&] (int k) { return levelAt (out, 1000, (k + 1) * part - 9600, (k + 1) * part) - 20 * std::log10 (k == 1 ? 0.25 : 0.003); };
            const auto other = play (p, part, [&] (int i) { const double v = 0.05 * std::sin (twoPi * 8000 * i / sr) + 0.003 * std::sin (twoPi * 1000 * i / sr); return std::make_pair (v, v); }, live).l;
            const double unaffected = levelAt (other, 1000, part - 9600, part) - 20 * std::log10 (0.003);
            std::snprintf (line, sizeof line, "[4] %s dynamic bell %+.0f dB: quiet %+.2f, loud %+.2f, quiet again %+.2f, loud tone at 8 kHz %+.2f dB",
                           live ? "LIVE   " : names[mode], gain, change (0), change (1), change (2), unaffected);
            check (std::abs (change (0)) < 0.1 && std::abs (change (1) - gain) < 0.3 && std::abs (change (2)) < 0.3 && std::abs (unaffected) < 0.3, line);
        }
    }
    {   // attack and release by hand: time until half of the way
        auto timeToHalf = [] (float attack, float release, bool goingBack)
        {
            StereoParams p; p.mid.bellOn = p.mid.bellDynamic = true; p.mid.bellFreq = 1000; p.mid.bellGain = -12; p.mid.bellQ = 1; p.mid.bellThreshold = -30;
            p.mid.bellAutoTimes = false; p.mid.bellAttackMs = attack; p.mid.bellReleaseMs = release;
            const int on = 24000, off = 72000; int lat = 0;
            const auto out = play (p, 168000, [&] (int i) { const double v = (i >= on && i < off ? 0.25 : 0.003) * std::sin (twoPi * 1000 * i / sr); return std::make_pair (v, v); }, false, &lat).l;
            const int start = lat + (goingBack ? off : on);
            const double level = goingBack ? 20 * std::log10 (0.003) : 20 * std::log10 (0.25);
            for (int t = goingBack ? 480 : 0; t < 90000; t += 48)
                if (const double g = levelAt (out, 1000, start + t, start + t + 96) - level; goingBack ? g > -6 : g < -6) return t * 1000.0 / sr;
            return 1e9;
        };
        const double a1 = timeToHalf (1, 100, false), a2 = timeToHalf (100, 100, false), r1 = timeToHalf (5, 20, true), r2 = timeToHalf (5, 500, true);
        std::snprintf (line, sizeof line, "[5] half of the way: attack 1 ms %.0f ms, 100 ms %.0f ms; release 20 ms %.0f ms, 500 ms %.0f ms", a1, a2, r1, r2);
        check (a1 <= 1.0 && a2 > 50 && a2 < 250 && r1 < 60 && r2 > 5 * r1, line);
    }
    for (int mode = 0; mode < 4; ++mode)   // the room signal of WIDTH has to pass the same side EQ, or it would cancel or colour
    {
        std::mt19937 rng (3); std::normal_distribution<double> nd (0.0, 0.1);
        std::vector<std::pair<double, double>> noise (96000); for (auto& v : noise) v = { nd (rng), nd (rng) };
        auto sideLevel = [&] (float gain, float width, bool dynamic, double lo, double hi)
        {
            StereoParams p; p.monoHz = 20; p.width = width; p.side.phase = (EqPhase) mode; p.side.bellOn = true; p.side.bellFreq = 120; p.side.bellGain = gain; p.side.bellQ = 1;
            p.side.bellDynamic = dynamic; p.side.bellThreshold = -80;
            const auto out = play (p, 96000, [&] (int i) { return noise[(size_t) i]; });
            std::vector<float> s (out.l.size()); for (size_t i = 0; i < s.size(); ++i) s[i] = 0.5f * (out.l[i] - out.r[i]);
            double e = 0; for (double hz = lo; hz < hi; hz += 2.0) e += std::pow (10.0, levelAt (s, hz, 24000, 96000) / 10); return 10 * std::log10 (e);
        };
        const double flat = sideLevel (0, 2, false, 100, 140), narrow = sideLevel (9, 1, false, 100, 140) - sideLevel (0, 1, false, 100, 140);
        const double still = sideLevel (9, 2, false, 100, 140) - flat, dyn = sideLevel (9, 2, true, 100, 140) - flat;
        std::snprintf (line, sizeof line, "[6] %s side bell +9 dB: width 100 %% %+.2f, width 200 %% %+.2f, dynamic %+.2f dB", names[mode], narrow, still, dyn);
        check (std::abs (narrow - still) < 0.4 && std::abs (dyn - still) < 0.4, line);
    }
    for (int mode : { 0, 3 }) for (bool dynamic : { false, true })   // cost of a redesign while a point is dragged
    {
        StereoTools st; st.prepare (sr, block, firLength, 256);
        StereoParams p; for (auto* e : { &p.mid, &p.side }) { e->phase = (EqPhase) mode; e->hpOn = e->bellOn = true; e->bellFreq = 120; e->bellGain = 6; e->bellDynamic = dynamic; }
        std::vector<float> l (block, 0.1f), r (block, 0.0f); double worst = 0, sum = 0;
        for (int b = 0; b < 200; ++b)
        {
            p.mid.bellFreq = 100.0f + (float) b * 0.2f;
            const auto t0 = std::chrono::steady_clock::now(); st.process (l.data(), r.data(), block, p, true);
            const double ms = std::chrono::duration<double, std::milli> (std::chrono::steady_clock::now() - t0).count(); worst = std::max (worst, ms); sum += ms;
        }
        std::printf ("[7] %s%s while a point moves: worst block %.2f ms, average %.2f ms (a block lasts %.1f ms)\n", names[mode], dynamic ? " dynamic" : "", worst, sum / 200, 1000.0 * block / sr);
    }
    std::printf (fails == 0 ? "ALL TESTS PASSED\n" : "%d TEST(S) FAILED\n", fails);
    return fails;
}
