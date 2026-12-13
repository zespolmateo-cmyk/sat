#include "Crossover.h"

namespace msp
{
    void Crossover::LPCascade::set (double rate, float f, int s)
    {
        if (std::abs (f - freq) < 1.0e-3f && s == slope) return;
        freq = f; slope = s;
        switch (s)
        {
            case 0:  numStages = 1; st[0].setLowPass1 (rate, f); break;                                    // 6 dB
            case 1:  numStages = 2; st[0].setLowPass1 (rate, f); st[1].setLowPass1 (rate, f); break;       // LR2 12 dB
            case 2:  numStages = 2; st[0].setLowPass (rate, f, 0.70710678); st[1].setLowPass (rate, f, 0.70710678); break;  // LR4 24 dB
            default: numStages = 4;                                                                         // LR8 48 dB
                     st[0].setLowPass (rate, f, 0.54119610); st[1].setLowPass (rate, f, 1.30656296);
                     st[2].setLowPass (rate, f, 0.54119610); st[3].setLowPass (rate, f, 1.30656296); break;
        }
    }

    void Crossover::prepare (double sampleRate, int maxBlock)
    {
        fs = sampleRate;
        firLength = fs <= 50000.0 ? 2048 : (fs <= 100000.0 ? 4096 : 8192);

        juce::dsp::ProcessSpec spec { fs, (juce::uint32) juce::jmax (1, maxBlock), 2 };
        for (int k = 0; k < kMaxXovers; ++k)
        {
            conv[k].prepare (spec);
            firBuf[k].setSize (2, juce::jmax (1, maxBlock));
            loadLinearPhaseFilter (k, kDefaultXover[k], 2);
        }
        delayBuf.setSize (2, firLength + juce::jmax (1, maxBlock) + 8);
        reset();
    }

    void Crossover::reset()
    {
        for (auto& pair : lp)
            for (auto& c : pair)
                for (auto& b : c.st) b.reset();
        for (auto& c : conv) c.reset();
        delayBuf.clear();
        delayPos = 0;
    }

    void Crossover::designLowPassFir (std::vector<float>& ir, int N, double rate, float freq, int slope)
    {
        // zerofazowa odpowiedź amplitudowa LR (taki sam kształt jak w trybie IIR), okno Blackmana
        const int order = juce::roundToInt (std::log2 ((double) N));
        juce::dsp::FFT fft (order);
        std::vector<float> data ((size_t) N * 2, 0.0f);
        const int bwOrder = slope == 0 ? 1 : (slope == 1 ? 1 : (slope == 2 ? 2 : 4));
        for (int k = 0; k <= N / 2; ++k)
        {
            const double f = (double) k * rate / (double) N;
            const double r = f / (double) freq;
            const double mag = slope == 0 ? 1.0 / std::sqrt (1.0 + r * r) : 1.0 / (1.0 + std::pow (r, 2.0 * bwOrder));
            data[(size_t) (2 * k)] = (float) mag;
            data[(size_t) (2 * k + 1)] = 0.0f;
        }
        fft.performRealOnlyInverseTransform (data.data());

        ir.assign ((size_t) N, 0.0f);
        double sum = 0.0;
        for (int n = 0; n < N; ++n)
        {
            const int src = (n + N / 2) % N;                     // przesunięcie: środek w N/2
            const double w = 0.42 - 0.5 * std::cos (2.0 * juce::MathConstants<double>::pi * n / (N - 1))
                           + 0.08 * std::cos (4.0 * juce::MathConstants<double>::pi * n / (N - 1));
            ir[(size_t) n] = (float) (data[(size_t) src] * w);
            sum += ir[(size_t) n];
        }
        if (std::abs (sum) > 1.0e-9)
            for (auto& v : ir) v = (float) (v / sum);              // wzmocnienie DC = 1
    }

    void Crossover::loadLinearPhaseFilter (int index, float freq, int slope)
    {
        std::vector<float> ir;
        designLowPassFir (ir, firLength, fs, freq, slope);
        juce::AudioBuffer<float> buf (1, firLength);
        buf.copyFrom (0, 0, ir.data(), firLength);
        conv[index].loadImpulseResponse (std::move (buf), fs, juce::dsp::Convolution::Stereo::no,
                                         juce::dsp::Convolution::Trim::no, juce::dsp::Convolution::Normalise::no);
    }

    void Crossover::process (const float* inL, const float* inR, int n, int numBands, const float* freqs, const int* slopes,
                             float* const* bandsL, float* const* bandsR) noexcept
    {
        numBands = juce::jlimit (1, kMaxBands, numBands);
        const int nx = numBands - 1;

        if (! linear)
        {
            for (int k = 0; k < nx; ++k)
            {
                lp[k][0].set (fs, freqs[k], slopes[k]);
                lp[k][1].set (fs, freqs[k], slopes[k]);
            }

            for (int i = 0; i < n; ++i)
            {
                const float x[2] = { inL[i], inR[i] };
                for (int ch = 0; ch < 2; ++ch)
                {
                    float* const* out = ch == 0 ? bandsL : bandsR;
                    float prev = 0.0f;
                    for (int k = 0; k < nx; ++k)
                    {
                        const float l = lp[k][ch].process (x[ch]);
                        out[k][i] = l - prev;
                        prev = l;
                    }
                    out[nx][i] = x[ch] - prev;
                }
            }
            return;
        }

        // ---- liniowa faza: splot z FIR + opóźnione wejście ---------------------------------
        const int half = firLength / 2;
        const int dlen = delayBuf.getNumSamples();
        for (int k = 0; k < nx; ++k)
        {
            firBuf[k].copyFrom (0, 0, inL, n);
            firBuf[k].copyFrom (1, 0, inR, n);
            juce::dsp::AudioBlock<float> block (firBuf[k].getArrayOfWritePointers(), 2, (size_t) n);
            juce::dsp::ProcessContextReplacing<float> ctx (block);
            conv[k].process (ctx);
        }

        for (int i = 0; i < n; ++i)
        {
            const float x[2] = { inL[i], inR[i] };
            delayBuf.setSample (0, delayPos, x[0]);
            delayBuf.setSample (1, delayPos, x[1]);
            int rp = delayPos - half;
            if (rp < 0) rp += dlen;
            delayPos = (delayPos + 1) % dlen;

            for (int ch = 0; ch < 2; ++ch)
            {
                float* const* out = ch == 0 ? bandsL : bandsR;
                float prev = 0.0f;
                for (int k = 0; k < nx; ++k)
                {
                    const float l = firBuf[k].getSample (ch, i);
                    out[k][i] = l - prev;
                    prev = l;
                }
                out[nx][i] = delayBuf.getSample (ch, rp) - prev;
            }
        }
    }
}
