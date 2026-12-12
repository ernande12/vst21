#pragma once
#include <vector>
#include <cmath>
#include <algorithm>

// ---------------------------------------------------------------- escalas
inline const char* const kNotas[12] = { "C","C#","D","D#","E","F","F#","G","G#","A","A#","B" };
inline const char* const kEscalas[7] = { "Cromatica","Maior","Menor","Pent. Maior","Pent. Menor","Blues","Nota unica" };

inline const bool* scaleMask (int idx)
{
    static const bool m[7][12] = {
        { 1,1,1,1,1,1,1,1,1,1,1,1 },   // cromatica
        { 1,0,1,0,1,1,0,1,0,1,0,1 },   // maior
        { 1,0,1,1,0,1,0,1,1,0,1,0 },   // menor
        { 1,0,1,0,1,0,0,1,0,1,0,0 },   // pent maior
        { 1,0,0,1,0,1,0,1,0,0,1,0 },   // pent menor
        { 1,0,0,1,0,1,1,1,0,0,1,0 },   // blues
        { 1,0,0,0,0,0,0,0,0,0,0,0 }    // nota unica (robo monotono)
    };
    return m[std::max (0, std::min (6, idx))];
}
inline bool scaleIsMinorish (int idx) { return idx == 2 || idx == 4 || idx == 5; }

// ---------------------------------------------------------------- delay fixo
struct FixedDelay
{
    std::vector<float> b; int w = 0, n = 1, d = 0;
    void prepare (int delaySamples) { d = std::max (0, delaySamples); n = d + 1; b.assign ((size_t) n, 0.f); w = 0; }
    float process (float x)
    {
        b[(size_t) w] = x;
        int r = w - d; if (r < 0) r += n;
        w = (w + 1) % n;
        return b[(size_t) r];
    }
};

// ---------------------------------------------------------------- pitch shifter (2 taps com crossfade)
struct PitchShifter
{
    std::vector<float> buf; int size = 0, w = 0, win = 1; float phase = 0.f;

    void prepare (int windowSamples)
    {
        win = std::max (16, windowSamples);
        size = 2 * win + 8;
        buf.assign ((size_t) size, 0.f);
        w = 0; phase = 0.f;
    }

    inline float tap (float delay) const
    {
        float rp = (float) (w - 1) - delay;
        while (rp < 0.f) rp += (float) size;
        int i0 = (int) rp;
        const float f = rp - (float) i0;
        i0 %= size;
        const int i1 = (i0 + 1) % size;
        return buf[(size_t) i0] * (1.f - f) + buf[(size_t) i1] * f;
    }

    float process (float in, float ratio)
    {
        ratio = std::max (0.25f, std::min (4.f, ratio));
        buf[(size_t) w] = in;
        w = (w + 1) % size;
        phase += (1.f - ratio) / (float) win;
        phase -= std::floor (phase);
        float p2 = phase + 0.5f; p2 -= std::floor (p2);
        const float g1 = 0.5f - 0.5f * std::cos (6.28318530718f * phase);
        const float g2 = 1.f - g1;
        return g1 * tap (phase * (float) win) + g2 * tap (p2 * (float) win);
    }
};

// ---------------------------------------------------------------- detector de pitch (YIN simplificado)
class PitchDetector
{
public:
    float hz = 0.f;
    bool voiced = false;

    void prepare (double sampleRate)
    {
        dec = std::max (1, (int) std::lround (sampleRate / 22050.0));
        fsA = (float) (sampleRate / dec);
        tauMin = std::max (2, (int) (fsA / 900.f));
        tauMax = (int) (fsA / 70.f);
        n = Wa + tauMax;
        hist.assign ((size_t) n, 0.f);
        x.assign ((size_t) n, 0.f);
        cmnd.assign ((size_t) tauMax + 2, 1.f);
        wpos = 0; acc = 0.f; accN = 0; hop = 0; voiced = false; hz = 0.f;
    }

    // devolve true quando ha uma nova estimativa
    bool push (float s)
    {
        acc += s;
        if (++accN < dec) return false;
        hist[(size_t) wpos] = acc / (float) dec;
        acc = 0.f; accN = 0;
        wpos = (wpos + 1) % n;
        if (++hop < 128) return false;
        hop = 0;
        analyse();
        return true;
    }

private:
    static constexpr int Wa = 512;
    int dec = 2, tauMin = 24, tauMax = 315, n = 827, wpos = 0, accN = 0, hop = 0;
    float fsA = 22050.f, acc = 0.f;
    std::vector<float> hist, x, cmnd;

    void analyse()
    {
        for (int i = 0; i < n; ++i) x[(size_t) i] = hist[(size_t) ((wpos + i) % n)];

        float e = 0.f;
        for (int i = n - Wa; i < n; ++i) e += x[(size_t) i] * x[(size_t) i];
        if (std::sqrt (e / (float) Wa) < 0.004f) { voiced = false; return; }

        float run = 0.f;
        cmnd[0] = 1.f;
        const float* a = x.data() + tauMax;
        for (int t = 1; t <= tauMax; ++t)
        {
            const float* b = a - t;
            float d = 0.f;
            for (int j = 0; j < Wa; ++j) { const float df = a[j] - b[j]; d += df * df; }
            run += d;
            cmnd[(size_t) t] = run > 0.f ? d * (float) t / run : 1.f;
        }
        cmnd[(size_t) tauMax + 1] = 1.f;

        int best = -1;
        for (int t = tauMin; t <= tauMax; ++t)
            if (cmnd[(size_t) t] < 0.15f)
            {
                while (t + 1 <= tauMax && cmnd[(size_t) t + 1] < cmnd[(size_t) t]) ++t;
                best = t;
                break;
            }
        if (best < 0)
        {
            float m = 1.f;
            for (int t = tauMin; t <= tauMax; ++t)
                if (cmnd[(size_t) t] < m) { m = cmnd[(size_t) t]; best = t; }
            if (m > 0.3f) best = -1;
        }
        if (best < 0) { voiced = false; return; }

        float tr = (float) best;
        if (best > 1 && best < tauMax)
        {
            const float s0 = cmnd[(size_t) best - 1], s1 = cmnd[(size_t) best], s2 = cmnd[(size_t) best + 1];
            const float den = 2.f * (2.f * s1 - s2 - s0);
            if (std::abs (den) > 1.0e-9f) tr += (s2 - s0) / den;
        }
        hz = fsA / tr;
        voiced = (hz > 60.f && hz < 1000.f);
    }
};
