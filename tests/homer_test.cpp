// FCP HOMER - prove del motore (make test)
// Copyright (C) 2026 Feliciano Chiriaco - AGPL-3.0-only (vedi LICENSE.txt e NOTICE.txt)
#include <chrono>
#include <cstdio>
#include <random>
#include <vector>

#include "homer/Homer.h"
#include "homer/Presets.h"

using namespace homer;
using Buf = std::vector<std::vector<float>>;

static int fails = 0;
static void check(bool ok, const char* what, double v = 0) {
    std::printf("%s  %-62s %g\n", ok ? "ok  " : "FAIL", what, v);
    if (!ok) ++fails;
}

static const double FS = 48000;

static std::vector<float> noise(size_t n, unsigned seed, double db) {
    std::mt19937 r(seed);
    std::normal_distribution<double> g(0, 1);
    std::vector<float> v(n);
    const double a = dbToLin(db);
    for (auto& x : v) x = float(a * g(r));
    return v;
}
// rumore rosa (filtro di Kellet) a circa db dBFS RMS
static std::vector<float> pink(size_t n, unsigned seed, double db) {
    auto w = noise(n, seed, 0);
    double b0 = 0, b1 = 0, b2 = 0, b3 = 0, b4 = 0, b5 = 0, b6 = 0, e = 0;
    std::vector<float> v(n);
    for (size_t i = 0; i < n; ++i) {
        double x = w[i];
        b0 = 0.99886 * b0 + x * 0.0555179; b1 = 0.99332 * b1 + x * 0.0750759; b2 = 0.96900 * b2 + x * 0.1538520;
        b3 = 0.86650 * b3 + x * 0.3104856; b4 = 0.55000 * b4 + x * 0.5329522; b5 = -0.7616 * b5 - x * 0.0168980;
        double y = b0 + b1 + b2 + b3 + b4 + b5 + b6 + x * 0.5362; b6 = x * 0.115926;
        v[i] = float(y); e += y * y;
    }
    const double g = dbToLin(db) / std::sqrt(e / double(n));
    for (auto& x : v) x = float(x * g);
    return v;
}
// livello (dB) di una sinusoide di frequenza f nel tratto [a, b) (Goertzel)
static double tone(const std::vector<float>& v, double f, size_t a, size_t b) {
    const double w = 2 * kPi * f / FS, c = 2 * std::cos(w);
    double s1 = 0, s2 = 0;
    for (size_t i = a; i < b; ++i) { double s = v[i] + c * s1 - s2; s2 = s1; s1 = s; }
    const double p = s1 * s1 + s2 * s2 - c * s1 * s2;
    return linToDb(2 * std::sqrt(std::max(p, 0.0)) / double(b - a));
}
static double bandDb(const std::vector<float>& v, double lo, double hi, size_t a, size_t b) {
    Biquad h1, h2, l1, l2;
    h1.setHighpass(FS, lo, M_SQRT1_2); h2 = h1; l1.setLowpass(FS, hi, M_SQRT1_2); l2 = l1;
    double e = 0;
    for (size_t i = 0; i < b; ++i) {
        double y = l2.process(l1.process(h2.process(h1.process(v[i]))));
        if (i >= a) e += y * y;
    }
    return powToDb(e / double(b - a));
}
static double kLoud(const Buf& ch, size_t a, size_t b) {
    double e = 0;
    for (auto& c : ch) {
        Biquad s, h;
        designKWeighting(FS, s, h);
        for (size_t i = 0; i < b; ++i) { double y = h.process(s.process(c[i])); if (i >= a) e += y * y; }
    }
    return -0.691 + powToDb(e / double(b - a));
}

int main() {
    const size_t N = size_t(FS * 12);
    std::printf("FCP HOMER - prove del motore\n");

    // 1. null: valori di partenza = uscita identica all'ingresso (stereo e 5.1)
    {
        Buf in = {noise(N / 4, 1, -12), noise(N / 4, 2, -12)}, out = in;
        render(out, FS, Params(), layoutFor(2));
        bool same = true;
        for (int c = 0; c < 2; ++c) for (size_t i = 0; i < in[c].size(); ++i) same = same && in[c][i] == out[c][i];
        check(same, "null stereo a valori di partenza (bit per bit)");
        Buf m(6);
        for (int c = 0; c < 6; ++c) m[c] = noise(N / 4, 10 + c, -15);
        Buf mo = m;
        render(mo, FS, Params(), layoutFor(6));
        bool s6 = true;
        for (int c = 0; c < 6; ++c) s6 = s6 && m[c] == mo[c];
        check(s6, "null 5.1 a valori di partenza (bit per bit)");
    }

    // 2. risposta della rete: Process 10, Tune 3 kHz, niente adattivo ne' Match
    {
        Params p; p.set("process", 10); p.set("tune", 3000); p.set("adaptive", 0); p.set("match", 0);
        size_t n = size_t(FS * 2);
        auto sine = [&](double f) { std::vector<float> v(n); for (size_t i = 0; i < n; ++i) v[i] = float(0.1 * std::sin(2 * kPi * f * double(i) / FS)); return v; };
        double g8 = 0, g15 = 0, g100 = 0;
        for (double f : {8000.0, 1500.0, 100.0}) {
            Buf b = {sine(f), sine(f)};
            render(b, FS, p, layoutFor(2));
            double g = tone(b[0], f, n / 2, n) - tone(sine(f), f, n / 2, n);
            if (f == 8000) g8 = g; else if (f == 1500) g15 = g; else g100 = g;
        }
        check(g8 > 6.0 && g8 < 7.2, "Process 10: +6..7,2 dB sopra Tune (8 kHz, riferimento +6,6)", g8);
        check(g15 < 0.0 && g15 > -2.5, "Process 10: medie sotto Tune leggermente indietro (1,5 kHz)", g15);
        check(std::fabs(g100) < 0.5, "Process 10, Bass 0: bassi quasi fermi (100 Hz)", g100);
    }

    // 3. Match: loudness d'uscita = ingresso (A/B onesto)
    {
        Params p; p.set("process", 8); p.set("intensity", 6); p.set("lcFreq", 6000); p.set("bass", 5); p.set("drive", 3);
        Buf b = {pink(N, 3, -18), pink(N, 4, -18)}, in = b;
        render(b, FS, p, layoutFor(2));
        const double d = kLoud(b, size_t(FS * 4), N) - kLoud(in, size_t(FS * 4), N);
        check(std::fabs(d) < 0.3, "Match: loudness uscita - ingresso dopo 4 s (LU)", d);
        p.set("match", 0);
        Buf c = in;
        render(c, FS, p, layoutFor(2));
        const double d2 = kLoud(c, size_t(FS * 4), N) - kLoud(in, size_t(FS * 4), N);
        check(d2 > 2.0, "senza Match lo stesso suono e' piu' forte (LU)", d2);
    }

    // 4. stereo sicuro in mono: L+R identico, correlazione sopra Corr Floor
    {
        const size_t n = size_t(FS * 6);
        auto common = pink(n, 5, -20), a = pink(n, 6, -24), b2 = pink(n, 7, -24);
        Buf in(2, std::vector<float>(n));
        for (size_t i = 0; i < n; ++i) { in[0][i] = common[i] + a[i]; in[1][i] = common[i] + b2[i]; }
        Params p0; p0.set("process", 4); p0.set("match", 0);
        Params p1 = p0; p1.set("expander", 20); p1.set("corrFloor", 0.4);
        Buf o0 = in, o1 = in;
        render(o0, FS, p0, layoutFor(2));
        render(o1, FS, p1, layoutFor(2));
        double md = 0;
        for (size_t i = 0; i < n; ++i) md = std::max(md, std::fabs(double(o0[0][i] + o0[1][i]) - double(o1[0][i] + o1[1][i])));
        check(md < 1e-5, "Expander al massimo: somma mono L+R invariata (scarto massimo)", md);
        double ll = 0, rr = 0, lr = 0;
        for (size_t i = n / 2; i < n; ++i) { ll += double(o1[0][i]) * o1[0][i]; rr += double(o1[1][i]) * o1[1][i]; lr += double(o1[0][i]) * o1[1][i]; }
        const double corr = lr / std::sqrt(ll * rr);
        check(corr > 0.3, "Corr Floor 0,4: correlazione in uscita non crolla", corr);
        // Mono Bass: Side sotto 150 Hz tolto
        Params p2 = p0; p2.set("monoBass", 1);
        Buf o2 = in;
        render(o2, FS, p2, layoutFor(2));
        std::vector<float> sIn(n), sOut(n);
        for (size_t i = 0; i < n; ++i) { sIn[i] = 0.5f * (in[0][i] - in[1][i]); sOut[i] = 0.5f * (o2[0][i] - o2[1][i]); }
        const double red = bandDb(sOut, 25, 60, n / 2, n) - bandDb(sIn, 25, 60, n / 2, n);
        check(red < -12, "Mono Bass: Side sotto i 60 Hz ridotto (dB)", red);
    }

    // 5. Ess Guard: le sibilanti non diventano piu' dure, le alte normali si aprono
    {
        const size_t n = size_t(FS * 8);
        std::vector<float> v(n);
        auto hiss = noise(n, 8, 0), air = noise(n, 9, 0);
        Biquad hs1, hs2, ha1, ha2;
        hs1.setBandpass(FS, 7000, 1.2); hs2 = hs1; ha1.setBandpass(FS, 9000, 1.0); ha2 = ha1;
        std::vector<char> sib(n, 0);
        for (size_t i = 0; i < n; ++i) {
            const double t = double(i) / FS;
            const bool s = std::fmod(t, 1.0) > 0.6 && std::fmod(t, 1.0) < 0.75;
            sib[i] = s;
            double voice = 0.08 * std::sin(2 * kPi * 220 * t) + 0.05 * std::sin(2 * kPi * 1000 * t) + 0.03 * std::sin(2 * kPi * 2500 * t);
            double h = hs2.process(hs1.process(hiss[i])) * (s ? 0.35 : 0.0);
            double a = ha2.process(ha1.process(air[i])) * 0.01;
            v[i] = float((s ? 0.3 : 1.0) * voice + h + a);
        }
        auto run = [&](double guard) {
            Params p; p.set("intensity", 9); p.set("lcFreq", 4000); p.set("essGuard", guard); p.set("adaptive", 0); p.set("match", 0);
            Buf b = {v, v};
            render(b, FS, p, layoutFor(2));
            return b[0];
        };
        auto hiGain = [&](const std::vector<float>& o, bool inSib) {
            Biquad a1, a2, b1, b2; a1.setHighpass(FS, 5000, M_SQRT1_2); a2 = a1; b1 = a1; b2 = a1;
            double ei = 0, eo = 0;
            for (size_t i = 0; i < n; ++i) {
                double xi = a2.process(a1.process(v[i])), xo = b2.process(b1.process(o[i]));
                if (i > size_t(FS * 2) && sib[i] == inSib) { ei += xi * xi; eo += xo * xo; }
            }
            return powToDb(eo) - powToDb(ei);
        };
        auto og = run(100), on = run(0);
        const double sGuard = hiGain(og, true), sOff = hiGain(on, true), airG = hiGain(og, false);
        check(sOff > 4.0, "senza Ess Guard le sibilanti salgono (dB sopra 5 kHz)", sOff);
        check(sGuard < 2.0, "con Ess Guard le sibilanti restano quasi come l'originale (dB)", sGuard);
        check(airG > 3.0, "con Ess Guard le alte fuori dalle esse si aprono comunque (dB)", airG);
    }

    // 6. Voice Guard: la voce non cala quando entra il beat (Match acceso)
    {
        const size_t n = size_t(FS * 16);
        std::vector<float> v(n);
        for (size_t i = 0; i < n; ++i) {
            const double t = double(i) / FS;
            double voice = 0.05 * std::sin(2 * kPi * 1000 * t) + 0.04 * std::sin(2 * kPi * 2500 * t);
            double beat = 0;
            if (t >= 6) {
                const double ph = std::fmod(t, 0.5);
                beat = 0.45 * std::sin(2 * kPi * 50 * t) * std::exp(-ph * 3) + 0.4 * std::sin(2 * kPi * (60 + 120 * std::exp(-ph * 30)) * ph) * std::exp(-ph * 12);
            }
            v[i] = float(voice + beat);
        }
        size_t nPre = 0;
        (void)nPre;
        auto drop = [&](Params p) {
            Buf b = {v, v};
            render(b, FS, p, layoutFor(2));
            auto lev = [&](const std::vector<float>& x, size_t a, size_t bb) { return 0.5 * (tone(x, 1000, a, bb) + tone(x, 2500, a, bb)); };
            const double pre = lev(b[0], size_t(FS * 4), size_t(FS * 6)) - lev(v, size_t(FS * 4), size_t(FS * 6));
            const double post = lev(b[0], size_t(FS * 8), n) - lev(v, size_t(FS * 8), n);
            return pre - post;  // > 0: la voce cala
        };
        Params p;
        applyPreset("Mix Clarity", p);
        p.set("bass", 8); p.set("process", 7);
        const double d = drop(p);
        Params q = p; q.set("match", 0);
        Params r = q; r.set("adaptive", 0);
        std::printf("      (diagnosi: senza Match %.2f dB, senza Match ne' adattivo %.2f dB)\n", drop(q), drop(r));
        check(d < 0.5, "Voice Guard: calo della voce quando entra il beat (dB)", d);
    }

    // 7. multicanale: coppie come lo stereo, LFE che passa, centro processato
    {
        const size_t n = size_t(FS * 3);
        Buf m(6);
        for (int c = 0; c < 6; ++c) m[c] = pink(n, 20 + unsigned(c), -20);
        Params p; p.set("process", 6); p.set("intensity", 4); p.set("expander", 6); p.set("match", 0); p.set("drive", -2);
        Buf mo = m;
        render(mo, FS, p, layoutFor(6));
        Buf st = {m[0], m[1]};
        render(st, FS, p, layoutFor(2));
        double dmax = 0;
        for (size_t i = 0; i < n; ++i) dmax = std::max({dmax, std::fabs(double(st[0][i] - mo[0][i])), std::fabs(double(st[1][i] - mo[1][i]))});
        check(dmax < 1e-6, "5.1: coppia L/R identica allo stereo", dmax);
        double lfe = 0;
        const double g = dbToLin(-2);
        for (size_t i = 0; i < n; ++i) lfe = std::max(lfe, std::fabs(double(mo[3][i]) - g * m[3][i]));
        check(lfe < 1e-5, "5.1: LFE passa (solo Drive e Output)", lfe);
        const double cDiff = bandDb(mo[2], 5000, 15000, n / 2, n) - bandDb(m[2], 5000, 15000, n / 2, n);
        check(cDiff > 1.0, "5.1: centro processato in mono (dB sopra 5 kHz, -2 se non processato)", cDiff);
        Buf q(12);
        for (int c = 0; c < 12; ++c) q[c] = pink(n / 3, 40 + unsigned(c), -22);
        p.set("match", 1);
        render(q, FS, p, layoutFor(12));
        bool fin = true;
        for (auto& c : q) for (float x : c) fin = fin && std::isfinite(x);
        check(fin, "7.1.4 con Match: uscita valida");
    }

    // 8. compressore dei bassi
    {
        const size_t n = size_t(FS * 3);
        std::vector<float> v(n);
        for (size_t i = 0; i < n; ++i) v[i] = float(0.5 * std::sin(2 * kPi * 60 * double(i) / FS));
        Params p; p.set("process", 10); p.set("bass", 10); p.set("match", 0);
        Buf a = {v, v}, b = {v, v};
        render(a, FS, p, layoutFor(2));
        p.set("bassComp", 8);
        std::vector<Meters> ms;
        render(b, FS, p, layoutFor(2), 512, &ms);
        const double la = tone(a[0], 60, n / 2, n), lb = tone(b[0], 60, n / 2, n);
        check(lb < la - 1.0, "Bass Comp 8: il ramo dei bassi aggiunto si abbassa (dB)", lb - la);
        check(ms.back().bassGrDb > 3.0, "Bass Comp 8: riduzione misurata (dB)", ms.back().bassGrDb);
    }

    // 9. stabilita': parametri a caso, frequenze diverse
    {
        std::mt19937 r(77);
        bool ok = true;
        double worst = 0;
        for (double fs : {44100.0, 48000.0, 96000.0}) {
            for (int k = 0; k < 6; ++k) {
                Params p;
                for (int i = 0; i < kNumParams; ++i) {
                    const ParamInfo& pi = paramInfo(i);
                    p[i] = pi.min + (pi.max - pi.min) * std::uniform_real_distribution<double>(0, 1)(r);
                    if (pi.steps == 2) p[i] = p[i] > (pi.min + pi.max) / 2 ? 1 : 0;
                }
                p[pDelta] = 0; p[pActive] = 1;
                Buf b = {pink(size_t(fs), 90 + unsigned(k), -14), pink(size_t(fs), 91 + unsigned(k), -14)};
                render(b, fs, p, layoutFor(2), 333);
                for (auto& c : b) for (float x : c) { ok = ok && std::isfinite(x); worst = std::max(worst, double(std::fabs(x))); }
            }
        }
        check(ok && worst < 16.0, "parametri a caso a 44,1/48/96 kHz: niente NaN, picco limitato", worst);
    }

    // 10. Active e Delta
    {
        const size_t n = size_t(FS * 2);
        Buf in = {pink(n, 60, -18), pink(n, 61, -18)};
        Params p; p.set("process", 6); p.set("active", 0);
        Buf b = in;
        render(b, FS, p, layoutFor(2));
        check(b == in, "Active spento: uscita = ingresso");
        p.set("active", 1); p.set("delta", 1); p.set("match", 0);
        Buf d = in, w = in;
        render(d, FS, p, layoutFor(2));
        p.set("delta", 0);
        render(w, FS, p, layoutFor(2));
        double e = 0;
        for (size_t i = 0; i < n; ++i) e = std::max(e, std::fabs(double(w[0][i]) - in[0][i] - d[0][i]));
        check(e < 1e-5, "Delta = uscita - ingresso (solo cio' che HOMER aggiunge)", e);
    }

    // 11. velocita'
    {
        const size_t n = size_t(FS * 60);
        Buf b = {pink(n, 70, -16), pink(n, 71, -16)};
        Params p; applyPreset("Mix Clarity", p);
        auto t0 = std::chrono::steady_clock::now();
        render(b, FS, p, layoutFor(2));
        const double s = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        check(s < 3.0, "60 s stereo a 48 kHz: secondi di calcolo", s);
    }

    std::printf(fails ? "\n%d prove fallite\n" : "\ntutte le prove passate\n", fails);
    return fails ? 1 : 0;
}
