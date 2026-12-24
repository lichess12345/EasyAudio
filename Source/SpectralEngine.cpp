// CLEAN: STFT -> computeGains -> inverse STFT, plus Hole Fill. Signal flow of one frame: processFrame.
#include "SpectralEngine.h"
#include "SimdMath.h"
#include "Erb.h"
#include <algorithm>
#include <cmath>

namespace clarity
{

static inline float dbToGain (float db) noexcept { return std::pow (10.0f, db * 0.05f); }
static inline float clamp01 (float x) noexcept   { return std::min (1.0f, std::max (0.0f, x)); }

static inline float smoothstep (float e0, float e1, float x) noexcept
{
    const float t = clamp01 ((x - e0) / (e1 - e0));
    return t * t * (3.0f - 2.0f * t);
}

SpectralEngine::SpectralEngine() { prepare (44100.0, 512, 2); }

// Asymmetric window pair (Mauler & Martin 2007). K = fftSize, M = hop, synthesis length 2M = K/2.
//   analysis:  rising half of sqrt-Hann over [0, K-M), falling half of sqrt-Hann(2M) over [K-M, K)
//   synthesis: Hann(2M) / analysis over [K-2M, K-M), falling sqrt-Hann(2M) over [K-M, K), 0 before
// The product is a periodic Hann of length 2M at the end of the frame; at hop M it sums to 1.
void SpectralEngine::buildWindows()
{
    const int K = fftSize, M = hop, twoM = 2 * M;
    synthLen = twoM;
    constexpr double pi = 3.14159265358979323846;
    auto hann = [pi] (double n, double len) { return 0.5 - 0.5 * std::cos (2.0 * pi * n / len); };
    anaWin.assign ((size_t) K, 0.0f);
    synWin.assign ((size_t) K, 0.0f);
    for (int n = 0; n < K - M; ++n)
        anaWin[(size_t) n] = (float) std::sqrt (hann (n, 2.0 * (K - M)));
    for (int n = K - M; n < K; ++n)
        anaWin[(size_t) n] = (float) std::sqrt (hann (n - (K - twoM), twoM));
    for (int n = K - twoM; n < K; ++n)
    {
        const double prod = hann (n - (K - twoM), twoM);
        synWin[(size_t) n] = anaWin[(size_t) n] > 1e-9f ? (float) (prod / anaWin[(size_t) n]) : 0.0f;
    }
    double sum = 0.0, sum2 = 0.0;
    for (float w : anaWin) { sum += w; sum2 += (double) w * w; }
    magNorm = (float) (2.0 / sum);

    // Hole fill: a random-phase spectrum with the per-bin power of the analysed frame spreads its energy evenly
    // over the whole IFFT frame (variance sigma^2 * sum(a^2) / K for white input of variance sigma^2). Windowed
    // with a sine window over the last 2M samples (sin^2 + cos^2 = 1 at hop M: constant power, no hop-rate
    // ripple) and scaled by sqrt(K / sum(a^2)), the fill has the power of the spectrum it was built from.
    fillWin.assign ((size_t) K, 0.0f);
    const double fillScale = std::sqrt ((double) K / std::max (1e-12, sum2));
    for (int n = K - twoM; n < K; ++n)
        fillWin[(size_t) n] = (float) (fillScale * std::sin (pi * ((double) (n - (K - twoM)) + 0.5) / (double) twoM));
}

void SpectralEngine::prepare (double sampleRate, int /*maxBlockSize*/, int numChannels, int orderOffset)
{
    sr      = sampleRate > 0 ? sampleRate : 44100.0;
    numCh   = std::max (1, numChannels);
    mixGlide.prepare (sr);
    fftOrder = (sr > 60000.0 ? 12 : 11) + std::clamp (orderOffset, -2, 1);   // base ~43 ms window at any rate
    fftSize = 1 << fftOrder;
    hop     = fftSize / 4;
    numBins = fftSize / 2 + 1;

    fft = std::make_unique<RealFft> (fftOrder);

    buildWindows();

    inFifo.assign ((size_t) numCh, std::vector<float> ((size_t) fftSize, 0.0f));
    outFifo.assign ((size_t) numCh, std::vector<float> ((size_t) fftSize, 0.0f));
    fftBuf.assign ((size_t) numCh, std::vector<float> ((size_t) fftSize * 2, 0.0f));

    const auto nb = (size_t) numBins;
    mag.assign (nb, 0.0f);  magDb.assign (nb, -120.0f); prevMagDb.assign (nb, -120.0f);
    magHist.assign ((size_t) histLen, std::vector<float> (nb, 0.0f));
    harm.assign (nb, 0.0f); perc.assign (nb, 0.0f); envDb.assign (nb, -120.0f);
    persist.assign (nb, 0.0f); redSmooth.assign (nb, 0.0f); gains.assign (nb, 1.0f);
    prefix.assign (nb + 1, 0.0f); scratch.assign (64, 0.0f);
    binHz.resize (nb);
    for (size_t k = 0; k < nb; ++k)
        binHz[k] = (float) ((double) k * sr / (double) fftSize);

    // Hearing models. Bark (1.0): Zwicker / Traunmueller scale, Schroeder spreading.
    // ERB: Glasberg & Moore scale, rounded-exponential filters (1 + p g) exp (-p g). One ERB away p g = 4 on both sides
    // at low level; towards higher frequencies masking reaches further, 2.8 is the slope for a masker of about 75 dB SPL.
    audible.assign (nb, 1.0f);
    for (int m = 0; m < 2; ++m)
    {
        auto& e = ear[(size_t) m];
        e = {};
        e.binBand.resize (nb); e.fillLo.resize (nb); e.fillHi.resize (nb);
        for (size_t k = 0; k < nb; ++k)
        {
            const double f = binHz[k];
            const double z = m == 1 ? erb::number (f) : 13.0 * std::atan (0.00076 * f) + 3.5 * std::atan ((f / 7500.0) * (f / 7500.0));
            const int b = std::clamp ((int) z, 0, maxBands - 1);
            e.binBand[k] = b;
            e.bandBins[(size_t) b] += 1.0f;
            e.numBands = std::max (e.numBands, b + 1);
            // hole fill: averaged over one ERB (1.0: 1/6 octave), at least +-1 bin
            const double half = m == 1 ? 0.5 * erb::width (f) * (double) fftSize / sr : (double) k * (std::pow (2.0, 1.0 / 12.0) - 1.0);
            const int h = std::max (1, (int) std::lround (half));
            e.fillLo[k] = std::max (0, (int) k - h);
            e.fillHi[k] = std::min (numBins - 1, (int) k + h);
        }
        for (int i = 0; i < maxBands; ++i)
        {
            // Johnston: tonal maskers mask less towards high frequencies, 14.5 dB + 1 dB per Bark (24 Bark = 39 ERB)
            e.tonalOffsetDb[(size_t) i] = (float) (14.5 + (m == 1 ? 0.615 : 1.0) * i);
            for (int j = 0; j < maxBands; ++j)
            {
                double pw;   // maskee i, masker j
                if (m == 1)
                {
                    const double pg = std::abs (i - j) * (i > j ? 2.8 : 4.0);
                    pw = (1.0 + pg) * std::exp (-pg);
                }
                else
                {
                    const double dz = (double) (i - j) + 0.474;
                    pw = std::pow (10.0, (15.81 + 7.5 * dz - 17.5 * std::sqrt (1.0 + dz * dz)) / 10.0);
                }
                e.spread[(size_t) i][(size_t) j] = (float) pw;
            }
        }
    }

    // hole fill
    fillEnv.assign ((size_t) numCh, std::vector<float> (nb, 0.0f));
    fillRem.assign ((size_t) numCh, std::vector<float> (nb, 0.0f));
    fillPow.assign (nb, 0.0f); fillRemPow.assign (nb, 0.0f);
    fillPrefix.assign (nb + 1, 0.0); fillPrefix2.assign (nb + 1, 0.0);
    fillSpec.assign ((size_t) fftSize * 2, 0.0f);
    newShare.assign (nb, 0.0f); newPrefix.assign (nb + 1, 0.0); powerPrefix.assign (nb + 1, 0.0);
    redDb.assign (nb, 0.0f); fillD.assign (nb, 0.0f);
    fillPhase.assign (nb, 0);
    for (size_t i = 0; i < phCos.size(); ++i)
    {
        const double a = 2.0 * 3.14159265358979323846 * (double) i / (double) phCos.size();
        phCos[i] = (float) std::cos (a); phSin[i] = (float) std::sin (a);
    }

    for (auto& d : display) { d.numBins = numBins; d.sampleRate = sr; d.reductionDb.fill (0.0f); d.spectrumDb.fill (-120.0f); }
    reset();
}

void SpectralEngine::reset()
{
    for (auto& v : inFifo)  std::fill (v.begin(), v.end(), 0.0f);
    for (auto& v : outFifo) std::fill (v.begin(), v.end(), 0.0f);
    for (auto& v : magHist) std::fill (v.begin(), v.end(), 0.0f);
    std::fill (persist.begin(), persist.end(), 0.0f);
    std::fill (redSmooth.begin(), redSmooth.end(), 0.0f);
    std::fill (prevMagDb.begin(), prevMagDb.end(), -120.0f);
    for (auto& v : fillEnv) std::fill (v.begin(), v.end(), 0.0f);
    for (auto& v : fillRem) std::fill (v.begin(), v.end(), 0.0f);
    fillActive = false; rngState = 0x9E3779B9u;
    zoneDb.fill (-120.0f); hit = 0.0f;
    fifoPos = 0; hopCounter = 0; histPos = 0;
}

float SpectralEngine::bandWeight (float hz, const EngineParams& p) noexcept
{
    // Nodes sorted by frequency, amounts interpolated on a log2 axis.
    std::array<std::pair<float, float>, 4> n;
    for (int i = 0; i < 4; ++i) n[(size_t) i] = { std::log2 (std::max (20.0f, p.nodeHz[(size_t) i])), p.nodeAmt[(size_t) i] };
    std::sort (n.begin(), n.end(), [] (auto& a, auto& b) { return a.first < b.first; });

    const float x = std::log2 (std::max (1.0f, hz));
    float amt;
    if (x <= n[0].first)      amt = n[0].second;
    else if (x >= n[3].first) amt = n[3].second;
    else
    {
        int i = 0;
        while (i < 2 && x > n[(size_t) i + 1].first) ++i;
        const float span = std::max (1e-4f, n[(size_t) i + 1].first - n[(size_t) i].first);
        const float t = (x - n[(size_t) i].first) / span;
        amt = n[(size_t) i].second + t * (n[(size_t) i + 1].second - n[(size_t) i].second);
    }
    const float lowRoll = smoothstep (25.0f, 45.0f, hz);   // never touch sub-bass
    return std::clamp (1.0f + amt, 0.0f, 2.0f) * lowRoll;
}

void SpectralEngine::process (float* const* ch, int numChannels, int numSamples, const EngineParams& p)
{
    const int nc = std::min (numChannels, numCh);
    const float outGain = dbToGain (p.outputDb);
    for (int i = 0; i < numSamples; ++i)
    {
        const float mix = mixGlide.step (clamp01 (p.mix));
        for (int c = 0; c < nc; ++c)
        {
            const float x   = ch[c][i];
            // the sample synthLen ago is complete: later frames have no synthesis weight on it
            const auto rd = (size_t) ((fifoPos + fftSize - synthLen) % fftSize);
            const float dry = inFifo[(size_t) c][rd];
            const float wet = outFifo[(size_t) c][rd];
            outFifo[(size_t) c][rd] = 0.0f;
            inFifo[(size_t) c][(size_t) fifoPos]  = x;

            float y;
            if (p.bypass)
                y = dry;
            else
            {
                const float mixed = dry + mix * (wet - dry);
                y = (p.delta ? (dry - mixed) : mixed) * outGain;
            }
            ch[c][i] = y;
        }

        if (++fifoPos >= fftSize) fifoPos = 0;
        if (++hopCounter >= hop)
        {
            hopCounter = 0;
            processFrame (p);
        }
    }
}

void SpectralEngine::processFrame (const EngineParams& p)
{

    // Analysis
    for (int c = 0; c < numCh; ++c)
    {
        auto& b = fftBuf[(size_t) c];
        for (int n = 0; n < fftSize; ++n)
            b[(size_t) n] = inFifo[(size_t) c][(size_t) ((fifoPos + n) % fftSize)] * anaWin[(size_t) n];
        std::fill (b.begin() + fftSize, b.end(), 0.0f);
        fft->performRealOnlyForwardTransform (b.data(), true);
    }

    for (int k = 0; k < numBins; ++k)
    {
        float e = 0.0f;
        for (int c = 0; c < numCh; ++c)
        {
            const float re = fftBuf[(size_t) c][(size_t) (2 * k)];
            const float im = fftBuf[(size_t) c][(size_t) (2 * k + 1)];
            e += re * re + im * im;
        }
        mag[(size_t) k]   = std::sqrt (e / (float) numCh) * magNorm;
        magDb[(size_t) k] = 20.0f * std::log10 (mag[(size_t) k] + 1e-9f);
    }

    computeGains (p);

    // Hole fill (1.0.3). Off (0) = not computed at all: the output stays bit-exact to 1.0.2.
    const float fill = clamp01 (p.holeFill);
    if (fill > 0.0f)
    {
        if (! fillActive)   // fresh start: no stale envelope from an earlier use
        {
            for (auto& v : fillEnv) std::fill (v.begin(), v.end(), 0.0f);
            for (auto& v : fillRem) std::fill (v.begin(), v.end(), 0.0f);
            fillActive = true;
        }
        for (int k = 0; k < numBins; ++k)   // one random rotation per bin and frame, shared by the channels
        {
            fillD[(size_t) k] = 1.0f - std::min (1.0f, dbToGain (-redDb[(size_t) k]));   // removed amplitude fraction
            rngState ^= rngState << 13; rngState ^= rngState >> 17; rngState ^= rngState << 5;
            fillPhase[(size_t) k] = (uint16_t) (rngState >> 22);   // 0..1023
        }
        for (int c = 0; c < numCh; ++c)
            addHoleFill (c, fill, earFor (p));   // reads the unmodified analysis spectrum of channel c
    }
    else
        fillActive = false;

    // Resynthesis
    for (int c = 0; c < numCh; ++c)
    {
        auto& b = fftBuf[(size_t) c];
        for (int k = 0; k < numBins; ++k)
        {
            b[(size_t) (2 * k)]     *= gains[(size_t) k];
            b[(size_t) (2 * k + 1)] *= gains[(size_t) k];
        }
        fft->performRealOnlyInverseTransform (b.data());
        auto& o = outFifo[(size_t) c];
        for (int n = fftSize - synthLen; n < fftSize; ++n)   // synthesis window is zero before
            o[(size_t) ((fifoPos + n) % fftSize)] += b[(size_t) n] * synWin[(size_t) n];
    }
}

// Compares the level of each zone with its own recent average. Zones are wide, so shimmer (many small, independent
// movements) hardly moves them, while a kick, snare or pluck lifts at least one of them by several dB.
// Nothing above 6 kHz counts as a hit: hi-hats would keep the highs open and the shimmer in.
float SpectralEngine::hitProtection (float amount)
{
    static constexpr std::array<float, numZones + 1> edgeHz { 40.0f, 150.0f, 600.0f, 2000.0f, 6000.0f };
    constexpr float averageSec = 0.08f, holdSec = 0.03f;   // average before a hit, fade of the protection after it
    constexpr float startDb = 2.0f, fullDb = 6.0f;         // rise where the protection starts / is complete
    const float hopSec = (float) hop / (float) sr;
    const float average = std::exp (-hopSec / averageSec);

    float loudest = -120.0f;
    std::array<float, numZones> now {};
    for (size_t z = 0; z < numZones; ++z)
    {
        const auto first = (size_t) std::ceil (edgeHz[z] / binHz[1]);
        const auto last = std::min ((size_t) numBins, (size_t) std::ceil (edgeHz[z + 1] / binHz[1]));
        float power = 1e-12f;
        for (size_t k = first; k < last; ++k) power += mag[k] * mag[k];
        now[z] = 10.0f * std::log10 (power);
        loudest = std::max (loudest, now[z]);
    }

    float strongest = 0.0f;
    for (size_t z = 0; z < numZones; ++z)
    {
        if (now[z] > loudest - 40.0f && now[z] > -80.0f)   // ignore zones that are (nearly) empty
            strongest = std::max (strongest, clamp01 ((now[z] - zoneDb[z] - startDb) / (fullDb - startDb)));
        zoneDb[z] = now[z] + average * (zoneDb[z] - now[z]);
    }
    hit = std::max (strongest, hit * std::exp (-hopSec / holdSec));
    const float open = 1.0f - clamp01 (amount);
    return hit * (1.0f - open * open);
}

// Share of each bin's power that was not there before (0..1). The median over time still shows the sound before the
// hit, so power above it is new. Averaged over neighbouring bins: single bins jump too much and would sound watery.
void SpectralEngine::findNewEnergy()
{
    constexpr int reach = 4;
    newPrefix[0] = powerPrefix[0] = 0.0;
    for (size_t k = 0; k < (size_t) numBins; ++k)
    {
        const double power = (double) mag[k] * mag[k], before = (double) harm[k] * harm[k];
        newPrefix[k + 1] = newPrefix[k] + std::max (0.0, power - before);
        powerPrefix[k + 1] = powerPrefix[k] + power;
    }
    for (int k = 0; k < numBins; ++k)
    {
        const auto a = (size_t) std::max (0, k - reach), b = (size_t) std::min (numBins, k + reach + 1);
        newShare[(size_t) k] = clamp01 ((float) ((newPrefix[b] - newPrefix[a]) / (powerPrefix[b] - powerPrefix[a] + 1e-20)));
    }
}

// Gains of one frame. Each step below fills the arrays the next one reads.
void SpectralEngine::computeGains (const EngineParams& p)
{
    estimateTonesAndHits();                        // mag -> harm, perc
    smoothEnvelope (p);                            // magDb -> envDb

    // broadband onset (transient protection)
    const float onset = p.erbModel ? 0.0f : clamp01 ((risingLevel() - 2.0f) / 6.0f) * clamp01 (p.transient);   // 1.0: artifact part only
    const float hitAmount = p.erbModel ? hitProtection (p.transient) : 0.0f;                                // 1.1: both parts
    if (hitAmount > 0.0f) findNewEnergy();


    updateReduction (p, onset);                    // -> redSmooth: wanted reduction, smoothed over time
    publishGains (p, hitAmount);                   // -> gains, redDb and the display

    std::copy (magDb.begin(), magDb.end(), prevMagDb.begin());
}

// HPSS: a tone is steady over time, a hit is broad over frequency.
void SpectralEngine::estimateTonesAndHits()
{
    const size_t nb = (size_t) numBins;

    // --- harmonic estimate: median over time ---------------------------------
    auto& hist = magHist[(size_t) histPos];
    std::copy (mag.begin(), mag.end(), hist.begin());
    histPos = (histPos + 1) % histLen;
    const float* past[histLen];
    for (int h = 0; h < histLen; ++h) past[h] = magHist[(size_t) h].data();
    simd::median (past, histLen, harm.data(), nb);

    // --- percussive estimate: median over frequency (+-8 bins) ----------------
    constexpr int fr = 8;
    const float* beside[2 * fr + 1];
    for (int j = 0; j <= 2 * fr; ++j) beside[j] = mag.data() + j;
    simd::median (beside, 2 * fr + 1, perc.data() + fr, nb - 2 * fr);
    for (int k = 0; k < numBins; k = (k == fr - 1 ? numBins - fr : k + 1))   // fewer neighbours at both ends
    {
        const int a = std::max (0, k - fr), b = std::min (numBins - 1, k + fr);
        const int len = b - a + 1;
        for (int j = 0; j < len; ++j) scratch[(size_t) j] = mag[(size_t) (a + j)];
        std::nth_element (scratch.begin(), scratch.begin() + len / 2, scratch.begin() + len);
        perc[(size_t) k] = scratch[(size_t) len / 2];
    }
}

// Local average of the spectrum; what sticks out of it is a resonance.
void SpectralEngine::smoothEnvelope (const EngineParams& p)
{
    prefix[0] = 0.0f;
    for (size_t k = 0; k < (size_t) numBins; ++k) prefix[k + 1] = prefix[k] + magDb[k];
    // half width: 3.2 .. 0.75 ERB (1.0: 35 .. 8 % of the frequency - the same above 500 Hz, narrower in the bass)
    const float widthFrac = 0.35f + (0.08f - 0.35f) * clamp01 (p.resSelectivity);
    const float widthErb = (3.2f + (0.75f - 3.2f) * clamp01 (p.resSelectivity)) * (float) ((double) fftSize / sr);
    for (int k = 0; k < numBins; ++k)
    {
        const int w = std::max (3, (int) (p.erbModel ? widthErb * (float) erb::width (binHz[(size_t) k]) : (float) k * widthFrac));
        const int a = std::max (0, k - w), b = std::min (numBins - 1, k + w);
        envDb[(size_t) k] = (prefix[(size_t) b + 1] - prefix[(size_t) a]) / (float) (b - a + 1);
    }
}

// Mean rise of the level against the last frame in dB, all audible bins above 200 Hz.
float SpectralEngine::risingLevel() const
{
    float fluxSum = 0.0f; int fluxN = 0;
    for (size_t k = 0; k < (size_t) numBins; ++k)
        if (binHz[k] > 200.0f && magDb[k] > -80.0f) { fluxSum += std::max (0.0f, magDb[k] - prevMagDb[k]); ++fluxN; }
    return fluxN > 0 ? fluxSum / (float) fluxN : 0.0f;
}

// Wanted reduction per bin: artifact residual (neither tone nor hit) + resonances, soft knee, attack / release.
void SpectralEngine::updateReduction (const EngineParams& p, float onset)
{
    const float hopSec = (float) hop / (float) sr;
    const size_t nb = (size_t) numBins;

    // level gates relative to the loudest bin (quiet HF content of real masters sits far below -80 dBFS/bin)
    float frameMax = -140.0f;
    for (size_t k = 0; k < nb; ++k) frameMax = std::max (frameMax, magDb[k]);
    const float artGate = std::max (-135.0f, frameMax - 105.0f);
    const float resGate = std::max (-125.0f, frameMax - 90.0f);

    const float mH2 = p.harmonicMargin * p.harmonicMargin;
    const float mP2 = p.percussiveMargin * p.percussiveMargin;
    const float masking = clamp01 (p.masking);
    if (masking > 0.0f)
        computeAudibility (mH2, mP2, earFor (p));
    const float persistCoef = std::exp (-hopSec / 1.5f);   // only long-standing peaks count as "stationary"
    const float atk = std::exp (-hopSec / std::max (0.001f, p.attackMs * 0.001f));
    const float rel = std::exp (-hopSec / std::max (0.005f, p.releaseMs * 0.001f));
    const float knee = std::max (0.0f, p.kneeDb);
    const float range = std::max (1.0f, p.rangeDb);

    for (size_t k = 0; k < nb; ++k)
    {
        const float hz = binHz[k];
        const float w  = bandWeight (hz, p);
        float target = 0.0f;

        if (magDb[k] > artGate && w > 0.0f)
        {
            // Artifact residual (neither clearly harmonic nor percussive)
            const float H2 = harm[k] * harm[k], P2 = perc[k] * perc[k];
            const float mh = H2 / (H2 + mH2 * P2 + 1e-20f);
            const float mp = P2 / (P2 + mP2 * H2 + 1e-20f);
            const float resid = clamp01 (1.0f - mh - mp);
            // fluctuation: frame-to-frame change and deviation from the time median (catches slow "watery" movement)
            const float harmDb = 20.0f * std::log10 (harm[k] + 1e-9f);
            const float fl = std::max (clamp01 (std::abs (magDb[k] - prevMagDb[k]) / 9.0f),
                                       clamp01 (std::abs (magDb[k] - harmDb) / 9.0f));
            // Stationary residual (steady noise, reverb tails) is treated gently;
            // fluctuating residual (shimmer, "watery" codec hash) strongly.
            // Spikiness: shimmer "birdies" are narrow peaks above the local
            // frequency median; dense noise (cymbals, breath, reverb) is not.
            const float percDb = 20.0f * std::log10 (perc[k] + 1e-9f);
            // above ~4 kHz AI/codec shimmer is dense hash, not only narrow birdies -> spikiness matters less there
            const float hf  = smoothstep (3000.0f, 8000.0f, hz);
            const float spk = clamp01 ((magDb[k] - percDb - 2.0f) / 8.0f) * (1.0f - 0.7f * hf) + 0.7f * hf;
            const float stationaryPart = 0.35f * (1.0f - p.detail) * (0.3f + 0.7f * spk);
            const float movingPart     = (0.4f + 1.6f * p.detail) * fl * (0.2f + 0.8f * spk);
            const float score = clamp01 (resid * (stationaryPart + movingPart));
            float art = std::min (range, score * p.strength * range * 0.6f) * (1.0f - onset);
            if (masking > 0.0f)
                art *= 1.0f - masking * (1.0f - audible[k]);   // masked artifacts are not worth touching

            // Resonance excess above the local envelope
            const float excess = magDb[k] - envDb[k] - p.resThresholdDb;
            persist[k] = persist[k] * persistCoef + (1.0f - persistCoef) * (excess > 0.0f ? 1.0f : 0.0f);
            float res = 0.0f;
            if (excess > 0.0f && magDb[k] > resGate)
                res = std::min (range * 0.75f, p.resDepth * excess * (0.2f + 0.8f * persist[k]) * 1.5f);

            target = (art + res) * w;
            // soft knee
            if (knee > 0.0f)
                target = target < knee ? (target * target) / (2.0f * knee) : target - 0.5f * knee;
            target = std::min (target, range);
        }
        else
        {
            persist[k] *= persistCoef;
        }

        const float coef = target > redSmooth[k] ? atk : rel;
        redSmooth[k] = target + coef * (redSmooth[k] - target);
    }
}

// Light smoothing across frequency, then gains (+ brightness shelf). The display buffer is swapped at the end.
void SpectralEngine::publishGains (const EngineParams& p, float hitAmount)
{
    auto& disp = display[1 - displayIdx.load (std::memory_order_relaxed)];
    float maxRed = 0.0f;
    for (int k = 0; k < numBins; ++k)
    {
        const float r0 = redSmooth[(size_t) std::max (0, k - 1)];
        const float r2 = redSmooth[(size_t) std::min (numBins - 1, k + 1)];
        float r = 0.25f * r0 + 0.5f * redSmooth[(size_t) k] + 0.25f * r2;
        if (hitAmount > 0.0f && r > 0.0f)   // what was there before stays cleaned, what the hit adds passes
        {
            const float g2 = dbToGain (-2.0f * r);
            r += hitAmount * (-10.0f * std::log10 (g2 + (1.0f - g2) * newShare[(size_t) k]) - r);
        }
        const float shelf = p.brightDb * smoothstep (4000.0f, 10000.0f, binHz[(size_t) k]);
        gains[(size_t) k] = dbToGain (shelf - r);
        redDb[(size_t) k] = r;
        maxRed = std::max (maxRed, r);
        if (k < DisplayData::maxBins)
        {
            disp.reductionDb[(size_t) k] = r - shelf;
            disp.spectrumDb[(size_t) k]  = magDb[(size_t) k];
        }
    }
    disp.numBins = std::min (numBins, DisplayData::maxBins);
    disp.sampleRate = sr;
    displayIdx.store (1 - displayIdx.load (std::memory_order_relaxed), std::memory_order_release);
    displayVersion.fetch_add (1, std::memory_order_release);
    maxReductionDisplay.store (maxRed);
}

void SpectralEngine::addHoleFill (int c, float amount, const EarModel& e)
{
    // Per bin k of channel c (X = analysis spectrum, g = reduction gain without the brightness shelf):
    //   P  = |X|^2 and R = (1 - g)^2 |X|^2 (removed power), both averaged over 1 ERB (1.0 model: 1/6 octave),
    //   Pt, Rt = the same, smoothed over time (one pole, holeFillSmoothMs): steady, no gurgle of its own
    //   A  = amount * min ((1 - g) * sqrt (Pt), cap * sqrt (min (Rt, 4 R)))
    // (1 - g) keeps the fill out of bins that are not reduced; the cap (-12 dB of the removed energy) makes sure
    // it only fills holes and never rebuilds the artifact; min (Rt, 4 R) lets it stop when the removal stops.
    // Fill = A * (X / |X|) * exp (i psi_k): the random rotation psi_k is shared by both channels, so the fill
    // keeps the input's inter-channel phase per bin (mono stays mono, a side-only signal gets a side-only fill,
    // uncorrelated stereo gets an uncorrelated fill) while it is uncorrelated with the signal itself. Each channel
    // gets its own energy (energy-matched per channel).
    const auto& X = fftBuf[(size_t) c];
    auto& env = fillEnv[(size_t) c];
    auto& rem = fillRem[(size_t) c];
    const float a = std::exp (-((float) hop / (float) sr) / (holeFillSmoothMs * 0.001f));
    const float cap = dbToGain (holeFillCapDb);
    const size_t nb = (size_t) numBins;

    fillPrefix[0] = fillPrefix2[0] = 0.0;
    for (size_t k = 0; k < nb; ++k)
    {
        const float re = X[2 * k], im = X[2 * k + 1];
        const float pw = re * re + im * im;
        const float d = fillD[k];
        fillPow[k] = pw;
        fillRemPow[k] = d * d * pw;
        fillPrefix[k + 1]  = fillPrefix[k]  + (double) pw;
        fillPrefix2[k + 1] = fillPrefix2[k] + (double) fillRemPow[k];
    }

    auto& F = fillSpec;
    std::fill (F.begin(), F.end(), 0.0f);
    for (size_t k = 1; k + 1 < nb; ++k)   // DC and Nyquist stay empty (real bins)
    {
        const int lo = e.fillLo[k], hi = e.fillHi[k];
        const double inv = 1.0 / (double) (hi - lo + 1);
        const float pf = (float) std::max (0.0, (fillPrefix[(size_t) hi + 1]  - fillPrefix[(size_t) lo])  * inv);
        const float rf = (float) std::max (0.0, (fillPrefix2[(size_t) hi + 1] - fillPrefix2[(size_t) lo]) * inv);
        env[k] = pf + a * (env[k] - pf);
        rem[k] = rf + a * (rem[k] - rf);

        const float d = fillD[k];
        if (d <= 0.0f) continue;
        const float A = amount * std::min (d * std::sqrt (env[k]), cap * std::sqrt (std::min (rem[k], 4.0f * rf)));
        if (! (A > 0.0f)) continue;

        const float re = X[2 * k], im = X[2 * k + 1];
        const float m = std::sqrt (fillPow[k]);
        float ur = 1.0f, ui = 0.0f;
        if (m > 1e-20f) { ur = re / m; ui = im / m; }
        const float pc = phCos[fillPhase[k]], ps = phSin[fillPhase[k]];
        F[2 * k]     = A * (ur * pc - ui * ps);
        F[2 * k + 1] = A * (ur * ps + ui * pc);
    }

    fft->performRealOnlyInverseTransform (F.data());
    auto& o = outFifo[(size_t) c];
    for (int n = fftSize - synthLen; n < fftSize; ++n)
        o[(size_t) ((fifoPos + n) % fftSize)] += F[(size_t) n] * fillWin[(size_t) n];
}

void SpectralEngine::computeAudibility (float mH2, float mP2, const EarModel& e)
{
    // Split every bin into wanted (harmonic + percussive) and artifact power with the same HPSS
    // masks the reduction uses, then build the masking threshold of the wanted signal.
    std::array<double, maxBands> wanted {}, tonal {};
    const size_t nb = (size_t) numBins;
    for (size_t k = 0; k < nb; ++k)
    {
        const float H2 = harm[k] * harm[k], P2 = perc[k] * perc[k];
        const float mh = H2 / (H2 + mH2 * P2 + 1e-20f);
        const float mp = P2 / (P2 + mP2 * H2 + 1e-20f);
        const double pw = (double) mag[k] * mag[k];
        wanted[(size_t) e.binBand[k]] += pw * (mh + mp);
        tonal[(size_t) e.binBand[k]]  += pw * mh;
    }

    std::array<float, maxBands> thrPerBin {};
    for (int i = 0; i < e.numBands; ++i)
    {
        double c = 0.0;   // spread excitation at band i
        for (int j = 0; j < e.numBands; ++j)
            c += wanted[(size_t) j] * e.spread[(size_t) i][(size_t) j];
        // Johnston offset: tonal maskers mask less than noise-like maskers (5.5 dB)
        const double alpha = wanted[(size_t) i] > 0.0 ? std::clamp (tonal[(size_t) i] / wanted[(size_t) i], 0.0, 1.0) : 0.0;
        const double offsetDb = alpha * (double) e.tonalOffsetDb[(size_t) i] + (1.0 - alpha) * 5.5;
        thrPerBin[(size_t) i] = (float) (c * std::pow (10.0, -offsetDb / 10.0) / std::max (1.0f, e.bandBins[(size_t) i]));
    }

    for (size_t k = 0; k < nb; ++k)
    {
        const float H2 = harm[k] * harm[k], P2 = perc[k] * perc[k];
        const float mh = H2 / (H2 + mH2 * P2 + 1e-20f);
        const float mp = P2 / (P2 + mP2 * H2 + 1e-20f);
        const float artPow = mag[k] * mag[k] * clamp01 (1.0f - mh - mp);
        const float ratioDb = 10.0f * std::log10 ((artPow + 1e-24f) / (thrPerBin[(size_t) e.binBand[k]] + 1e-24f));
        audible[k] = smoothstep (-6.0f, 6.0f, ratioDb);   // masked below -6 dB, fully audible above +6 dB
    }
}

float SpectralEngine::reductionAt (float hz) const noexcept
{
    const auto& d = display[displayIdx.load (std::memory_order_acquire)];
    if (d.numBins < 2) return 0.0f;
    const float pos = hz / (float) (d.sampleRate * 0.5) * (float) (d.numBins - 1);
    const int i0 = std::clamp ((int) pos, 0, d.numBins - 2);
    const float t = std::clamp (pos - (float) i0, 0.0f, 1.0f);
    return d.reductionDb[(size_t) i0] + t * (d.reductionDb[(size_t) i0 + 1] - d.reductionDb[(size_t) i0]);
}

const DisplayData& SpectralEngine::getDisplay (int& version) const noexcept
{
    version = displayVersion.load (std::memory_order_acquire);
    return display[displayIdx.load (std::memory_order_acquire)];
}

} // namespace clarity
