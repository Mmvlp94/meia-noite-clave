#pragma once
// =============================================================================
//  Deteccao de tom por cromagrama (sem dependencia do JUCE, testavel isolado)
//   Thread de audio: soma mono -> passa-baixas 4,5 kHz -> decimacao (~11-12 kHz)
//                    -> anel sem trava (um escritor, um leitor).
//   Thread de analise: FFT de 8192 pontos (Hann, ~0,7 s) a cada ~90 ms,
//     picos espectrais acima da media local (ignora ruido de bateria),
//     frequencia refinada por interpolacao, afinacao global estimada
//     (sample desafinado nao engana), cromagrama de 12 notas acumulado com
//     memoria ajustavel, e correlacao com perfis de tom (Krumhansl-Kessler +
//     Temperley) para as 24 tonalidades maiores e menores.
//  O audio NAO e alterado.
// =============================================================================
#include <atomic>
#include <cstdint>
#include <array>
#include <cmath>
#include <complex>
#include <vector>
#include <algorithm>

namespace kd
{
    constexpr double kPi = 3.14159265358979323846;

    struct Biquad
    {
        double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
        void setLowpass (double sr, double f, double q)
        {
            const double w0 = 2.0 * kPi * f / sr;
            const double c = std::cos (w0), al = std::sin (w0) / (2.0 * q), a0 = 1.0 + al;
            b0 = (1.0 - c) * 0.5 / a0; b1 = (1.0 - c) / a0; b2 = b0;
            a1 = -2.0 * c / a0;        a2 = (1.0 - al) / a0;
        }
        void reset() { z1 = z2 = 0; }
        inline double process (double x)
        {
            const double y = b0 * x + z1;
            z1 = b1 * x - a1 * y + z2;
            z2 = b2 * x - a2 * y;
            return y;
        }
    };

    // FFT radix-2 iterativa (complexa, in-place)
    inline void fft (std::vector<std::complex<double>>& a)
    {
        const size_t n = a.size();
        for (size_t i = 1, j = 0; i < n; ++i)
        {
            size_t bit = n >> 1;
            for (; j & bit; bit >>= 1) j ^= bit;
            j ^= bit;
            if (i < j) std::swap (a[i], a[j]);
        }
        for (size_t len = 2; len <= n; len <<= 1)
        {
            const double ang = -2.0 * kPi / (double) len;
            const std::complex<double> wl (std::cos (ang), std::sin (ang));
            for (size_t i = 0; i < n; i += len)
            {
                std::complex<double> w (1.0, 0.0);
                for (size_t k = 0; k < len / 2; ++k)
                {
                    const auto u = a[i + k], v = a[i + k + len / 2] * w;
                    a[i + k] = u + v;
                    a[i + k + len / 2] = u - v;
                    w *= wl;
                }
            }
        }
    }

    class KeyAnalyzer
    {
    public:
        // ----- resultados (lidos pela tela) -----
        std::atomic<int>   tonic       { -1 };   // 0..11, -1 = ainda nao sabe
        std::atomic<bool>  minor       { false };
        std::atomic<float> confidence  { 0.0f }; // 0..1
        std::atomic<int>   altTonic    { -1 };   // segunda opcao
        std::atomic<bool>  altMinor    { false };
        std::atomic<float> tuningCents { 0.0f }; // afinacao estimada em relacao a La 440
        std::atomic<float> activity    { 0.0f }; // 0..1, tem musica tocando?
        std::array<std::atomic<float>, 12> chroma {};

        std::atomic<int>  memoryMode { 1 };     // 0 curta (~5 s), 1 media (~15 s), 2 longa (~60 s)
        std::atomic<bool> hold { false };       // trava o resultado
        std::atomic<bool> resetRequest { false };

        static constexpr int kFft = 8192;

        // chamado com o audio parado (prepareToPlay)
        void prepare (double sampleRate)
        {
            sr = sampleRate;
            decim = std::max (1, (int) std::lround (sr / 11025.0));
            dsr = sr / decim;
            aa1.setLowpass (sr, 4500.0, 0.54119610);
            aa2.setLowpass (sr, 4500.0, 1.30656296);
            aa1.reset(); aa2.reset();
            ring.assign (kRing, 0.0f);
            writeCount.store (0);
            phase = 0;
            hop = 1024;
            window.resize (kFft);
            for (int i = 0; i < kFft; ++i) window[(size_t) i] = 0.5 - 0.5 * std::cos (2.0 * kPi * i / (kFft - 1));
            buf.resize (kFft);
            mag.assign (kFft / 2 + 1, 0.0);
            prefix.assign (kFft / 2 + 2, 0.0);
            lastAnalyzed = 0;
            clearState();
        }

        // ---- thread de audio ----
        template <typename T>
        void pushStereo (const T* L, const T* R, int n)
        {
            uint64_t wc = writeCount.load (std::memory_order_relaxed);
            for (int i = 0; i < n; ++i)
            {
                const double y = aa2.process (aa1.process (0.5 * ((double) L[i] + (double) R[i])));
                if (++phase >= decim)
                {
                    phase = 0;
                    ring[(size_t) (wc & (kRing - 1))] = (float) y;
                    ++wc;
                }
            }
            writeCount.store (wc, std::memory_order_release);
        }

        // ---- thread de analise: retorna true se analisou um quadro ----
        bool analyzeIfReady()
        {
            if (resetRequest.exchange (false)) clearState();
            const uint64_t wc = writeCount.load (std::memory_order_acquire);
            if (wc < (uint64_t) kFft || wc - lastAnalyzed < (uint64_t) hop) return false;
            lastAnalyzed = wc;
            analyzeFrame (wc);
            return true;
        }

        double getDecimatedRate() const { return dsr; }

    private:
        static constexpr int kRing = 1 << 16;

        void clearState()
        {
            acc.fill (0); accEnergy = 0;
            tunS = tunC = 0;
            curT = -1; curMinor = false; candT = -1; candMinor = false; candCount = 0;
            tonic = -1; altTonic = -1; confidence = 0; activity = 0; tuningCents = 0;
            for (auto& c : chroma) c = 0.0f;
        }

        static const std::array<double, 12>& profile (bool isMinor)
        {
            // media de Krumhansl-Kessler e Temperley (Kostka-Payne), cada um normalizado
            static const std::array<double, 12> maj = makeProfile (
                { 6.35, 2.23, 3.48, 2.33, 4.38, 4.09, 2.52, 5.19, 2.39, 3.66, 2.29, 2.88 },
                { 0.748, 0.060, 0.488, 0.082, 0.670, 0.460, 0.096, 0.715, 0.104, 0.366, 0.057, 0.400 });
            static const std::array<double, 12> min = makeProfile (
                { 6.33, 2.68, 3.52, 5.38, 2.60, 3.53, 2.54, 4.75, 3.98, 2.69, 3.34, 3.17 },
                { 0.712, 0.084, 0.474, 0.618, 0.049, 0.460, 0.105, 0.747, 0.404, 0.067, 0.133, 0.330 });
            return isMinor ? min : maj;
        }

        static std::array<double, 12> zscore (const std::array<double, 12>& v)
        {
            double m = 0, s = 0;
            for (double x : v) m += x;
            m /= 12.0;
            for (double x : v) s += (x - m) * (x - m);
            s = std::sqrt (s / 12.0) + 1e-12;
            std::array<double, 12> o {};
            for (int i = 0; i < 12; ++i) o[(size_t) i] = (v[(size_t) i] - m) / s;
            return o;
        }

        static std::array<double, 12> makeProfile (std::array<double, 12> a, std::array<double, 12> b)
        {
            const auto za = zscore (a), zb = zscore (b);
            std::array<double, 12> o {};
            for (int i = 0; i < 12; ++i) o[(size_t) i] = 0.5 * (za[(size_t) i] + zb[(size_t) i]);
            return zscore (o);
        }

        void analyzeFrame (uint64_t wc)
        {
            // trecho mais recente com janela de Hann
            const uint64_t start = wc - (uint64_t) kFft;
            double e = 0;
            for (int i = 0; i < kFft; ++i)
            {
                const double x = ring[(size_t) ((start + (uint64_t) i) & (kRing - 1))];
                e += x * x;
                buf[(size_t) i] = std::complex<double> (x * window[(size_t) i], 0.0);
            }
            const double rms = std::sqrt (e / kFft);
            fft (buf);

            const int half = kFft / 2;
            double gmax = 1e-20;
            for (int k = 0; k <= half; ++k) { mag[(size_t) k] = std::abs (buf[(size_t) k]); gmax = std::max (gmax, mag[(size_t) k]); }
            prefix[0] = 0;
            for (int k = 0; k <= half; ++k) prefix[(size_t) k + 1] = prefix[(size_t) k] + mag[(size_t) k];

            const double binHz = dsr / kFft;
            const int kMin = std::max (2, (int) (50.0 / binHz)), kMax = std::min (half - 2, (int) (2500.0 / binHz));

            std::array<double, 12> frameC {};
            double frameW = 0, tS = 0, tC = 0;
            const double tuneOff = tuningCents.load() / 100.0;

            for (int k = kMin; k <= kMax; ++k)
            {
                const double b = mag[(size_t) k];
                if (! (b > mag[(size_t) k - 1] && b >= mag[(size_t) k + 1])) continue;
                if (b < gmax * 1e-3) continue; // -60 dB do pico do quadro

                const int w = std::max (3, (int) std::lround (k * 0.06)); // ~ +-1 semitom
                const int lo = std::max (0, k - w), hi = std::min (half, k + w);
                const double localMean = (prefix[(size_t) hi + 1] - prefix[(size_t) lo]) / (hi - lo + 1);
                if (b < 1.6 * localMean) continue;

                // refinamento da frequencia (parabola no log)
                const double la = std::log (mag[(size_t) k - 1] + 1e-20), lb = std::log (b + 1e-20), lc = std::log (mag[(size_t) k + 1] + 1e-20);
                const double den = la - 2 * lb + lc;
                const double p = std::abs (den) > 1e-12 ? std::clamp (0.5 * (la - lc) / den, -0.5, 0.5) : 0.0;
                const double f = (k + p) * binHz;
                const double peak = std::exp (lb - 0.25 * (la - lc) * p);

                const double weight = std::sqrt (std::max (0.0, peak - localMean));
                const double midiRaw = 69.0 + 12.0 * std::log2 (f / 440.0);

                // afinacao: media circular do desvio em relacao a 440
                const double d0 = midiRaw - std::round (midiRaw);
                tS += weight * std::sin (2.0 * kPi * d0);
                tC += weight * std::cos (2.0 * kPi * d0);

                const double midi = midiRaw - tuneOff;
                const double n = std::round (midi);
                const double d = midi - n;
                const double cw = std::cos (kPi * d);
                const int pc = ((int) n % 12 + 12) % 12;
                frameC[(size_t) pc] += weight * cw * cw;
                frameW += weight;
            }

            // memoria: constante de tempo em segundos
            static const double memSecs[3] = { 5.0, 15.0, 60.0 };
            const double frameSecs = hop / dsr;
            const double decay = std::exp (-frameSecs / memSecs[std::clamp (memoryMode.load(), 0, 2)]);

            const bool active = rms > 0.0015 && frameW > 0;
            activity = active ? std::min (1.0f, (float) (rms / 0.02)) : 0.0f;
            if (hold.load()) return;

            if (active)
            {
                double fmax = 1e-20;
                for (double c : frameC) fmax = std::max (fmax, c);
                for (int i = 0; i < 12; ++i) acc[(size_t) i] = acc[(size_t) i] * decay + frameC[(size_t) i] / fmax;
                accEnergy = accEnergy * decay + 1.0;

                tunS = tunS * 0.98 + tS;
                tunC = tunC * 0.98 + tC;
                tuningCents = (float) (std::atan2 (tunS, tunC) / (2.0 * kPi) * 100.0);
            }

            double amax = 1e-20;
            for (double c : acc) amax = std::max (amax, c);
            for (int i = 0; i < 12; ++i) chroma[(size_t) i] = (float) (acc[(size_t) i] / amax);

            if (accEnergy < 3.0) return; // ainda pouco material (~0,3 s)

            // correlacao com as 24 tonalidades
            const auto z = zscore (acc);
            double best = -2, second = -2;
            int bT = 0, sT = 0; bool bM = false, sM = false;
            for (int m = 0; m < 2; ++m)
            {
                const auto& prof = profile (m == 1);
                for (int t = 0; t < 12; ++t)
                {
                    double r = 0;
                    for (int i = 0; i < 12; ++i) r += z[(size_t) ((i + t) % 12)] * prof[(size_t) i];
                    r /= 12.0;
                    if (r > best) { second = best; sT = bT; sM = bM; best = r; bT = t; bM = m == 1; }
                    else if (r > second) { second = r; sT = t; sM = m == 1; }
                }
            }

            // histerese: so troca o tom depois de ~0,7 s apontando para o novo
            if (curT < 0) { curT = bT; curMinor = bM; }
            else if (bT != curT || bM != curMinor)
            {
                if (bT == candT && bM == candMinor) ++candCount; else { candT = bT; candMinor = bM; candCount = 1; }
                if (candCount >= 8) { curT = bT; curMinor = bM; candCount = 0; }
            }
            else candCount = 0;

            tonic = curT; minor = curMinor;
            if (curT == bT && curMinor == bM) { altTonic = sT; altMinor = sM; }
            else                              { altTonic = bT; altMinor = bM; }
            // confianca: distancia para a segunda opcao (normalmente o tom vizinho, a uma nota de diferenca)
            const double conf = std::clamp ((best - second - 0.02) / 0.15, 0.0, 1.0) * std::clamp ((best - 0.3) / 0.4, 0.0, 1.0)
                                * std::clamp (accEnergy / 20.0, 0.0, 1.0);
            confidence = (float) conf;
        }

        double sr = 0, dsr = 0;
        int decim = 1, phase = 0, hop = 1024;
        Biquad aa1, aa2;
        std::vector<float> ring;
        std::atomic<uint64_t> writeCount { 0 };
        uint64_t lastAnalyzed = 0;

        std::vector<double> window, mag, prefix;
        std::vector<std::complex<double>> buf;
        std::array<double, 12> acc {};
        double accEnergy = 0, tunS = 0, tunC = 0;
        int curT = -1, candT = -1, candCount = 0;
        bool curMinor = false, candMinor = false;
    };
}
