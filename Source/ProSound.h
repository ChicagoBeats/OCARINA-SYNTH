#pragma once
// ProSound: shared reverb + output stage. Plain C++17, no JUCE dependency.
#include <algorithm>
#include <atomic>
#include <cmath>
#include <vector>

namespace prosound
{
constexpr float kTwoPi = 6.283185307f;

struct Line
{
    std::vector<float> b; int w = 0;
    void init (int n) { b.assign ((size_t) std::max (n, 4), 0.f); w = 0; }
    void push (float x) { b[(size_t) w] = x; if (++w >= (int) b.size()) w = 0; }
    float tap (float d) const   // d in samples, 1 <= d < size - 1
    {
        const int n = (int) b.size(); float p = (float) w - d; if (p < 0) p += (float) n;
        int i = (int) p; const float f = p - (float) i; if (i >= n) i -= n;
        const int j = i + 1 >= n ? 0 : i + 1;
        return b[(size_t) i] + (b[(size_t) j] - b[(size_t) i]) * f;
    }
};

// 8-line feedback delay network with input diffusion and slow modulation.
// Same calls as juce::Reverb, and matched to its levels, so existing presets keep their balance.
class Reverb
{
public:
    Reverb() { setSampleRate (44100.0); }

    void setSampleRate (double s)
    {
        sr = (float) s;
        static const float ms[8] = { 31.7f, 37.3f, 41.9f, 47.9f, 53.3f, 61.1f, 68.3f, 76.7f };
        static const float ap[4] = { 4.8f, 3.6f, 12.7f, 9.3f };
        for (int i = 0; i < 8; ++i) { len[i] = ms[i] * 0.001f * sr; line[i].init ((int) len[i] + 64); }
        for (int c = 0; c < 2; ++c)
            for (int k = 0; k < 4; ++k) { apLen[c][k] = ap[k] * (c ? 1.13f : 1.f) * 0.001f * sr; diff[c][k].init ((int) apLen[c][k] + 4); }
        smooth = 1.f - std::exp (-1.f / (0.02f * sr));
        hpCoef = 1.f - std::exp (-kTwoPi * 140.f / sr);
        reset(); update();
    }

    void reset()
    {
        for (auto& l : line) std::fill (l.b.begin(), l.b.end(), 0.f);
        for (auto& c : diff) for (auto& l : c) std::fill (l.b.begin(), l.b.end(), 0.f);
        for (auto& v : lp) v = 0.f;
        hpL = hpR = 0.f; phase = 0.f; wet = wetT; dry = dryT;
    }

    template <class P> void setParameters (const P& p)
    {
        room = p.roomSize; damp = p.damping; width = p.width; wetIn = p.wetLevel; dryIn = p.dryLevel; freeze = p.freezeMode >= 0.5f;
        update();
    }

    void processStereo (float* L, float* R, int n)
    {
        for (int i = 0; i < n; ++i)
        {
            const float inL = L[i], inR = R[i];
            float oL, oR; tick (inL, inR, oL, oR);
            const float w1 = 0.5f + 0.5f * width, w2 = 0.5f - 0.5f * width;
            L[i] = inL * dry + (oL * w1 + oR * w2) * wet;
            R[i] = inR * dry + (oR * w1 + oL * w2) * wet;
        }
    }

    void processMono (float* x, int n)
    {
        for (int i = 0; i < n; ++i)
        {
            const float in = x[i]; float oL, oR; tick (in, in, oL, oR);
            x[i] = in * dry + 0.5f * (oL + oR) * wet;
        }
    }

private:
    void update()
    {
        const float f = 0.7f + 0.28f * std::min (std::max (room, 0.f), 1.f);     // juce comb feedback
        const float rt60 = -3.f * 0.033f / std::log10 (f);
        for (int i = 0; i < 8; ++i) g[i] = freeze ? 1.f : std::pow (10.f, -3.f * len[i] / (rt60 * sr));
        dampCoef = freeze ? 1.f : 1.f - 0.75f * std::min (std::max (damp, 0.f), 1.f);
        const float meanG = g[3];
        const float target = 0.09f * std::sqrt (8.f / (1.f - f * f));             // juce wet gain
        wetT = wetIn * target * std::sqrt (std::max (1.f - meanG * meanG, 0.02f))
               * (25.7f - 12.f * std::min (std::max (room, 0.f), 1.f));                  // measured fit
        dryT = dryIn * 2.f;                                                       // juce dry scale
    }

    void tick (float inL, float inR, float& oL, float& oR)
    {
        wet += (wetT - wet) * smooth; dry += (dryT - dry) * smooth;
        hpL += (inL - hpL) * hpCoef; hpR += (inR - hpR) * hpCoef;
        float in[2] = { freeze ? 0.f : inL - hpL, freeze ? 0.f : inR - hpR };
        for (int c = 0; c < 2; ++c)
            for (int k = 0; k < 4; ++k)
            {
                const float d = diff[c][k].tap (apLen[c][k]), v = in[c] + 0.6f * d;
                diff[c][k].push (v); in[c] = d - 0.6f * v;
            }
        phase += 0.37f / sr; if (phase >= 1.f) phase -= 1.f;
        const float m = std::sin (kTwoPi * phase) * 0.00025f * sr, q = std::cos (kTwoPi * phase) * 0.00025f * sr;
        float s[8], sum = 0.f;
        for (int i = 0; i < 8; ++i)
        {
            const float mod = i == 1 ? m : i == 3 ? -m : i == 4 ? q : i == 6 ? -q : 0.f;
            const float d = line[i].tap (len[i] + mod);
            lp[i] += (d - lp[i]) * dampCoef;
            s[i] = lp[i] * g[i]; sum += s[i];
        }
        sum *= 0.25f;                                                             // Householder mix
        for (int i = 0; i < 8; ++i) line[i].push (s[i] - sum + in[i & 1] * 0.5f);
        oL = (s[0] - s[2] + s[4] - s[6]) + (s[1] - s[3] + s[5] - s[7]) * 0.5f;
        oR = (s[1] - s[5] + s[3] - s[7]) + (s[0] - s[4] + s[2] - s[6]) * 0.5f;
        oL *= 0.6f; oR *= 0.6f;
    }

    Line line[8], diff[2][4];
    float len[8] {}, apLen[2][4] {}, g[8] {}, lp[8] {};
    float sr = 44100.f, room = 0.5f, damp = 0.5f, width = 1.f, wetIn = 0.33f, dryIn = 0.4f, dampCoef = 0.6f;
    float wet = 0, dry = 0.8f, wetT = 0, dryT = 0.8f, smooth = 0.001f, hpCoef = 0.02f, hpL = 0, hpR = 0, phase = 0;
    bool freeze = false;
};

struct Biquad
{
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    float run (float x) { const float y = b0 * x + z1; z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y; return y; }
    void shelf (float sr, float hz, float db, bool high)
    {
        const float A = std::pow (10.f, db / 40.f), w = kTwoPi * hz / sr, c = std::cos (w);
        const float k = std::sin (w) * 0.7071068f * 2.f * std::sqrt (A), s = high ? -1.f : 1.f;
        const float a0 = (A + 1) + s * (A - 1) * c + k;
        b0 = A * ((A + 1) - s * (A - 1) * c + k) / a0;
        b1 = s * 2 * A * ((A - 1) - s * (A + 1) * c) / a0;
        b2 = A * ((A + 1) - s * (A - 1) * c - k) / a0;
        a1 = -s * 2 * ((A - 1) + s * (A + 1) * c) / a0;
        a2 = ((A + 1) + s * (A - 1) * c - k) / a0;
        z1 = z2 = 0;
    }
};

struct Settings
{
    float lowDb = 1.5f, airDb = 2.5f;   // tone
    float width = 0.18f;                // stereo spread (cancels in mono)
    float punch = 0.35f;                // attack emphasis, 0 = off
    float threshDb = -14.f;             // glue compressor, 2:1
    float driveDb = 3.f;                // loudness into the limiter
    float ceilingDb = -0.3f;
    float targetDb = -100.f;             // auto level (RMS dBFS), boost only; -100 = off
};

// Output stage: tone -> width -> punch -> glue compression -> lookahead limiter.
class Master
{
public:
    Settings set;

    void prepare (double s)
    {
        sr = (float) s;
        look = std::max (8, (int) (0.002f * sr));
        dl.assign ((size_t) look, 0.f); dr = dl; rel.assign ((size_t) look, 1.f);
        mq.assign ((size_t) look, 1.f); mi.assign ((size_t) look, 0);
        side.init ((int) (0.02f * sr) + 8);
        for (int c = 0; c < 2; ++c) { low[c].shelf (sr, 110.f, set.lowDb, false); air[c].shelf (sr, std::min (9000.f, sr * 0.4f), set.airDb, true); }
        auto co = [this] (float ms) { return 1.f - std::exp (-1.f / (ms * 0.001f * sr)); };
        fa = co (0.5f); fr = co (40.f); sa = co (25.f); sr_ = co (120.f); ca = co (12.f); cr = co (150.f); lr = co (80.f);
        hpm = co (1000.f / (kTwoPi * 250.f)); hps = co (1000.f / (kTwoPi * 120.f)); dc = 1.f - co (1000.f / (kTwoPi * 8.f));
        msCoef = co (60.f); forget = co (4000.f); down = co (15.f); up = co (120.f);
        reset();
    }

    void reset()
    {
        ms = learned = 0; level = 4.f;
        std::fill (dl.begin(), dl.end(), 0.f); std::fill (dr.begin(), dr.end(), 0.f); std::fill (rel.begin(), rel.end(), 1.f);
        std::fill (side.b.begin(), side.b.end(), 0.f);
        for (int c = 0; c < 2; ++c) { low[c].z1 = low[c].z2 = air[c].z1 = air[c].z2 = 0; x1[c] = y1[c] = 0; }
        fast = slow = comp = mlp = slp = phase = 0; held = 1; relSum = (double) look; pos = head = count = 0; t = 0;
    }

    int latency() const { return look - 1; }
    void relearn() { fresh = true; }   // call when the preset changes (any thread)

    // R may be null or equal to L for mono
    void process (float* L, float* R, int n)
    {
        if (dl.empty()) return;
        const bool stereo = R != nullptr && R != L;
        const float ceil = std::pow (10.f, set.ceilingDb / 20.f), drive = std::pow (10.f, set.driveDb / 20.f);
        if (fresh.exchange (false)) learned = 0;
        const bool levelling = set.targetDb > -99.f;
        const float target = std::pow (10.f, set.targetDb / 20.f);
        for (int i = 0; i < n; ++i)
        {
            float x[2] = { L[i], stereo ? R[i] : L[i] };
            for (int c = 0; c < 2; ++c)
            {
                if (! std::isfinite (x[c])) x[c] = 0.f;
                const float y = x[c] - x1[c] + dc * y1[c]; x1[c] = x[c]; y1[c] = y;
                x[c] = air[c].run (low[c].run (y));
            }
            if (levelling)
            {
                ms += (0.5f * (x[0] * x[0] + x[1] * x[1]) - ms) * msCoef;
                const float rms = std::sqrt (ms);
                if (rms > 0.004f)                                          // ignore silence and tails
                    learned = rms > learned ? rms : learned + (rms - learned) * forget;
                const float want = learned > 0 ? std::min (10.f, std::max (1.f, target / learned)) : 4.f;
                level += (want - level) * (want < level ? down : up);
                x[0] *= level; x[1] *= level;
            }
            float m = 0.5f * (x[0] + x[1]), s = 0.5f * (x[0] - x[1]);
            mlp += (m - mlp) * hpm; side.push (m - mlp);
            phase += 0.23f / sr; if (phase >= 1.f) phase -= 1.f;
            if (stereo) s += set.width * side.tap ((0.011f + 0.0015f * std::sin (kTwoPi * phase)) * sr);
            slp += (s - slp) * hps; s -= slp;                                      // keep the bass centred
            x[0] = m + s; x[1] = m - s;

            float pk = std::max (std::fabs (x[0]), std::fabs (x[1]));
            fast += (pk - fast) * (pk > fast ? fa : fr);
            slow += (pk - slow) * (pk > slow ? sa : sr_);
            const float spike = 1.f + set.punch * std::min (1.f, std::max (0.f, fast / (slow + 1e-4f) - 1.f));
            pk *= spike;
            comp += (pk - comp) * (pk > comp ? ca : cr);
            const float over = 20.f * std::log10 (comp + 1e-9f) - set.threshDb;
            const float cg = over > 0 ? std::pow (10.f, -over * 0.5f / 20.f) : 1.f;
            const float gain = spike * cg * drive;
            x[0] *= gain; x[1] *= gain;

            // limiter: sliding minimum, then release, then average over the lookahead
            const float peak = std::max (std::fabs (x[0]), std::fabs (x[1]));
            const float need = peak > ceil ? ceil / peak : 1.f;
            while (count > 0 && mq[(size_t) ((head + count - 1) % look)] >= need) --count;
            if (count > 0 && mi[(size_t) head] <= t - look) { head = (head + 1) % look; --count; }
            mq[(size_t) ((head + count) % look)] = need; mi[(size_t) ((head + count) % look)] = t; ++count; ++t;
            const float mn = mq[(size_t) head];
            held = mn < held ? mn : held + (mn - held) * lr;
            relSum += (double) held - (double) rel[(size_t) pos]; rel[(size_t) pos] = held;
            dl[(size_t) pos] = x[0]; dr[(size_t) pos] = x[1];
            pos = (pos + 1) % look;
            const float lg = (float) (relSum / (double) look);
            L[i] = std::min (ceil, std::max (-ceil, dl[(size_t) pos] * lg));
            if (stereo) R[i] = std::min (ceil, std::max (-ceil, dr[(size_t) pos] * lg));
        }
    }

private:
    Biquad low[2], air[2]; Line side;
    std::atomic<bool> fresh { false };
    float ms = 0, learned = 0, level = 4.f, msCoef = 0, forget = 0, down = 0, up = 0;
    std::vector<float> dl, dr, rel, mq; std::vector<long long> mi;
    float sr = 44100, fa = 0, fr = 0, sa = 0, sr_ = 0, ca = 0, cr = 0, lr = 0, hpm = 0, hps = 0, dc = 0.999f;
    float x1[2] {}, y1[2] {}, fast = 0, slow = 0, comp = 0, mlp = 0, slp = 0, phase = 0, held = 1;
    double relSum = 0; long long t = 0; int look = 0, pos = 0, head = 0, count = 0;
};
}
