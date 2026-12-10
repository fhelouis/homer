// FCP HOMER - segnali di prova e misura della funzione di trasferimento (strumento di sviluppo).
//   measure gen DIR                 scrive pink_mono.wav (L=R) e pink_wide.wav (correlazione 0,5), 30 s, 48 kHz, -18 dBFS RMS
//   measure tf IN OUT [OUT2 ...]    risposta Mid e Side (dB, 1/3 d'ottava) di ogni uscita rispetto a IN, metodo di Welch
//   measure lvl IN OUT              differenza di livello RMS e correlazione L/R
// Copyright (C) 2026 Feliciano Chiriaco - AGPL-3.0-only
#include <cmath>
#include <complex>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "homer/Wav.h"

using cd = std::complex<double>;
static void fft(std::vector<cd>& a) {
    const size_t n = a.size();
    for (size_t i = 1, j = 0; i < n; ++i) { size_t b = n >> 1; for (; j & b; b >>= 1) j ^= b; j ^= b; if (i < j) std::swap(a[i], a[j]); }
    for (size_t len = 2; len <= n; len <<= 1) {
        const cd w = std::polar(1.0, -2 * M_PI / len);
        for (size_t i = 0; i < n; i += len) { cd x = 1; for (size_t j = 0; j < len / 2; ++j) { cd u = a[i + j], v = a[i + j + len / 2] * x; a[i + j] = u + v; a[i + j + len / 2] = u - v; x *= w; } }
    }
}
static homer::WavData load(const char* p) {
    homer::WavData w; std::string e;
    if (!homer::readWav(p, w, e)) { fprintf(stderr, "%s: %s\n", p, e.c_str()); exit(1); }
    if (w.ch.size() == 1) w.ch.push_back(w.ch[0]);
    return w;
}
static void pink(std::vector<double>& o, unsigned seed) {  // rumore rosa (Voss-McCartney semplificato con filtro di Kellet)
    double b0 = 0, b1 = 0, b2 = 0, b3 = 0, b4 = 0, b5 = 0, b6 = 0;
    uint32_t s = seed;
    for (auto& x : o) {
        s = s * 1664525u + 1013904223u;
        const double w = (s >> 8) / double(1 << 24) * 2 - 1;
        b0 = 0.99886 * b0 + w * 0.0555179; b1 = 0.99332 * b1 + w * 0.0750759; b2 = 0.96900 * b2 + w * 0.1538520;
        b3 = 0.86650 * b3 + w * 0.3104856; b4 = 0.55000 * b4 + w * 0.5329522; b5 = -0.7616 * b5 - w * 0.0168980;
        x = b0 + b1 + b2 + b3 + b4 + b5 + b6 + w * 0.5362; b6 = w * 0.115926;
    }
}
static void norm(std::vector<double>& v, double rmsDb) {
    double e = 0; for (double x : v) e += x * x;
    const double g = std::pow(10, rmsDb / 20) / std::sqrt(e / v.size());
    for (double& x : v) x *= g;
}

// funzione di trasferimento x -> y in bande da 1/3 d'ottava (H1 = Sxy / Sxx)
static std::vector<double> tf(const std::vector<double>& x, const std::vector<double>& y, double fs, std::vector<double>& fc) {
    const size_t N = 8192, hop = N / 2;
    std::vector<cd> sxy(N / 2 + 1), X(N), Y(N);
    std::vector<double> sxx(N / 2 + 1, 0), win(N);
    for (size_t i = 0; i < N; ++i) win[i] = 0.5 - 0.5 * std::cos(2 * M_PI * i / N);
    const size_t skip = (size_t)(fs * 1.0);  // il primo secondo (assestamento) non conta
    for (size_t p = skip; p + N <= std::min(x.size(), y.size()); p += hop) {
        for (size_t i = 0; i < N; ++i) { X[i] = x[p + i] * win[i]; Y[i] = y[p + i] * win[i]; }
        fft(X); fft(Y);
        for (size_t k = 0; k <= N / 2; ++k) { sxy[k] += std::conj(X[k]) * Y[k]; sxx[k] += std::norm(X[k]); }
    }
    std::vector<double> out;
    fc.clear();
    for (int b = -17; b <= 13; ++b) {  // 20 Hz .. 20 kHz
        const double f = 1000 * std::pow(2.0, b / 3.0), lo = f / std::pow(2.0, 1 / 6.0), hi = f * std::pow(2.0, 1 / 6.0);
        cd a = 0; double s = 0;
        for (size_t k = 1; k <= N / 2; ++k) { const double fk = k * fs / N; if (fk >= lo && fk < hi) { a += sxy[k]; s += sxx[k]; } }
        if (s <= 0) continue;
        fc.push_back(f); out.push_back(20 * std::log10(std::abs(a) / s + 1e-12));
    }
    return out;
}

int main(int argc, char** argv) {
    if (argc < 3) { fprintf(stderr, "uso: measure gen DIR | tf IN OUT... | lvl IN OUT\n"); return 2; }
    const std::string mode = argv[1];
    if (mode == "gen") {
        const double fs = 48000; const size_t n = (size_t)(fs * 30);
        std::vector<double> a(n), b(n);
        pink(a, 1); pink(b, 2);
        for (int wide = 0; wide < 2; ++wide) {
            homer::WavData w; w.sampleRate = fs; w.ch.assign(2, std::vector<float>(n));
            std::vector<double> L(n), R(n);
            // larga: L = a + 0,58 b, R = a - 0,58 b -> correlazione circa 0,5
            for (size_t i = 0; i < n; ++i) { L[i] = a[i] + (wide ? 0.58 * b[i] : 0); R[i] = a[i] - (wide ? 0.58 * b[i] : 0); }
            norm(L, -18); norm(R, -18);
            for (size_t i = 0; i < n; ++i) { w.ch[0][i] = (float)L[i]; w.ch[1][i] = (float)R[i]; }
            std::string e;
            homer::writeWav(std::string(argv[2]) + (wide ? "/pink_wide.wav" : "/pink_mono.wav"), w, 32, e);
        }
        return 0;
    }
    const homer::WavData in = load(argv[2]);
    const size_t n = in.frames();
    auto ms = [&](const homer::WavData& w, bool side) { std::vector<double> v(w.frames()); for (size_t i = 0; i < v.size(); ++i) v[i] = 0.5 * (w.ch[0][i] + (side ? -w.ch[1][i] : w.ch[1][i])); return v; };
    if (mode == "seg") {  // differenza RMS uscita - ingresso secondo per secondo
        const homer::WavData out = load(argv[3]);
        const size_t S = (size_t)in.sampleRate;
        for (size_t p = 0; p + S <= n; p += S) {
            double ei = 0, eo = 0;
            for (size_t i = p; i < p + S; ++i) for (int c = 0; c < 2; ++c) { ei += in.ch[c][i] * in.ch[c][i]; eo += out.ch[c][i] * out.ch[c][i]; }
            printf("%+.2f ", 10 * std::log10(eo / ei));
        }
        printf("\n");
        return 0;
    }
    if (mode == "lvl") {
        const homer::WavData out = load(argv[3]);
        double ei = 0, eo = 0, lr = 0, ll = 0, rr = 0;
        for (size_t i = 0; i < n; ++i) { for (int c = 0; c < 2; ++c) { ei += in.ch[c][i] * in.ch[c][i]; eo += out.ch[c][i] * out.ch[c][i]; } lr += out.ch[0][i] * out.ch[1][i]; ll += out.ch[0][i] * out.ch[0][i]; rr += out.ch[1][i] * out.ch[1][i]; }
        printf("livello %+.2f dB  correlazione %.3f\n", 10 * std::log10(eo / ei), lr / std::sqrt(ll * rr + 1e-30));
        return 0;
    }
    const auto mi = ms(in, false), si = ms(in, true);
    double es = 0; for (double v : si) es += v * v;
    const bool hasSide = es > 1e-9 * n;
    std::vector<std::vector<double>> M, S; std::vector<double> fc;
    for (int a = 3; a < argc; ++a) {
        const homer::WavData o = load(argv[a]);
        M.push_back(tf(mi, ms(o, false), in.sampleRate, fc));
        if (hasSide) S.push_back(tf(si, ms(o, true), in.sampleRate, fc));
    }
    printf("   Hz");
    for (int a = 3; a < argc; ++a) printf(hasSide ? "   M%-2d   S%-2d" : "   M%-2d", a - 2, a - 2);
    printf("\n");
    for (size_t b = 0; b < fc.size(); ++b) {
        printf("%5.0f", fc[b]);
        for (size_t k = 0; k < M.size(); ++k) { printf(" %+6.2f", M[k][b]); if (hasSide) printf(" %+6.2f", S[k][b]); }
        printf("\n");
    }
    return 0;
}
