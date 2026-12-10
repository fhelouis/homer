// FCP HOMER - prove del nucleo del plugin: ordine dei canali in ingresso/uscita, stato, audio senza email.
// Copyright (C) 2026 Feliciano Chiriaco - AGPL-3.0-only
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <unistd.h>
#include <string>
#include <vector>

#include "../plugin/core/Account.h"
#include "../plugin/core/HomerCore.h"

using namespace homer;
static int fails = 0;
static void check(bool ok, const char* what, double v = 0) {
    std::printf("%-5s %-62s %g\n", ok ? "ok" : "FAIL", what, v);
    if (!ok) ++fails;
}
static std::vector<std::vector<float>> noise(int ch, int n, unsigned seed) {
    std::vector<std::vector<float>> b(static_cast<size_t>(ch), std::vector<float>(static_cast<size_t>(n)));
    for (auto& c : b) for (auto& x : c) { seed = seed * 1664525u + 1013904223u; x = float((seed >> 8) / double(1 << 24) - 0.5) * 0.2f; }
    return b;
}
static void run(HomerCore& h, std::vector<std::vector<float>>& io, int block = 480) {
    const int ch = int(io.size()), n = int(io[0].size());
    std::vector<const float*> in(static_cast<size_t>(ch)); std::vector<float*> out(static_cast<size_t>(ch));
    for (int p = 0; p < n; p += block) {
        for (int c = 0; c < ch; ++c) { in[size_t(c)] = io[size_t(c)].data() + p; out[size_t(c)] = io[size_t(c)].data() + p; }
        h.process(in.data(), out.data(), ch, std::min(block, n - p));
    }
}
static double maxDiff(const std::vector<float>& a, const std::vector<float>& b) {
    double m = 0; for (size_t i = 0; i < a.size(); ++i) m = std::max(m, double(std::fabs(a[i] - b[i]))); return m;
}

int main() {
    std::string t = std::string(getenv("TMPDIR") ? getenv("TMPDIR") : "/tmp") + "/homer-plugin-test-XXXXXX";
    std::vector<char> tmpl(t.begin(), t.end()); tmpl.push_back(0);
    const char* dir = mkdtemp(tmpl.data());
    setenv("FCP_HOMER_DIR", dir, 1);
    setenv("FCP_REGISTER_URL", "http://127.0.0.1:9/exec", 1);
    std::printf("FCP HOMER - prove del nucleo del plugin\n");
    const int N = 48000;
    // 1. senza email: passa identico
    {
        account::refresh();
        HomerCore h("TEST");
        h.prepare(48000, 480, 2);
        h.handle("{\"type\":\"set\",\"id\":\"process\",\"value\":8}");
        auto b = noise(2, N, 1), ref = b;
        run(h, b);
        check(maxDiff(b[0], ref[0]) == 0 && maxDiff(b[1], ref[1]) == 0, "senza email l'audio passa identico");
    }
    account::Data d; d.email = "prova@example.com"; d.device = "abcd1234"; d.registered = true;
    account::save(d); account::refresh();
    // 2. con email: elabora come il motore
    {
        HomerCore h("TEST");  // come nella DAW: parametri del progetto prima di prepare
        h.handle("{\"type\":\"set\",\"id\":\"process\",\"value\":8}");
        h.prepare(48000, 480, 2);
        auto b = noise(2, N, 2), e = b;
        run(h, b);
        Params p; p.set("process", 8);
        render(e, 48000, p, layoutFor(2), 480);
        check(maxDiff(b[0], e[0]) < 1e-6 && maxDiff(b[1], e[1]) < 1e-6, "con email: uscita uguale al motore (stereo)", maxDiff(b[0], e[0]));
    }
    // 3. 5.1 in ordine Film in ingresso, SMPTE in uscita
    {
        HomerCore h("TEST");
        h.handle("{\"type\":\"set\",\"id\":\"process\",\"value\":6}");
        h.prepare(48000, 480, 6);
        h.handle("{\"type\":\"order\",\"in\":\"film\",\"out\":\"smpte\"}");
        auto smpte = noise(6, N, 3);
        // stesso segnale riordinato in Film: L C R Ls Rs LFE
        const int perm[6] = {0, 2, 1, 5, 3, 4};
        std::vector<std::vector<float>> film(6);
        for (int k = 0; k < 6; ++k) film[size_t(perm[k])] = smpte[size_t(k)];
        auto e = smpte;
        Params p; p.set("process", 6);
        render(e, 48000, p, layoutFor(6), 480);
        run(h, film);
        double m = 0; for (int k = 0; k < 6; ++k) m = std::max(m, maxDiff(film[size_t(k)], e[size_t(k)]));
        check(m < 1e-6, "5.1 Film in -> SMPTE out: canali al posto giusto", m);
        // ritorno: SMPTE in, DTS out
        HomerCore g("TEST");
        g.handle("{\"type\":\"set\",\"id\":\"process\",\"value\":6}");
        g.prepare(48000, 480, 6);
        g.handle("{\"type\":\"order\",\"in\":\"smpte\",\"out\":\"dts\"}");
        auto s2 = noise(6, N, 3);
        run(g, s2);
        const int dts[6] = {0, 1, 4, 5, 2, 3};
        m = 0; for (int k = 0; k < 6; ++k) m = std::max(m, maxDiff(s2[size_t(dts[k])], e[size_t(k)]));
        check(m < 1e-6, "5.1 SMPTE in -> DTS out: canali al posto giusto", m);
        // 3. stato: salva e ricarica
        h.handle("{\"type\":\"ui\",\"data\":{\"slot\":2,\"preset\":\"Mix Clarity\",\"scope\":false}}");
        const std::string st = h.saveState();
        HomerCore k("TEST");
        check(k.loadState(st) && k.param(pProcess) == 6 && k.inOrder() == kOrderFilm && k.saveState() == st, "stato salvato e ricaricato uguale");
    }
    // 4. 7.1.4 e 16 canali discreti: niente NaN
    for (int ch : {12, 16}) {
        HomerCore h("TEST");
        h.prepare(96000, 256, ch);
        h.handle("{\"type\":\"set\",\"id\":\"process\",\"value\":10}");
        h.handle("{\"type\":\"set\",\"id\":\"expander\",\"value\":20}");
        h.handle("{\"type\":\"order\",\"in\":\"aac\",\"out\":\"film\"}");
        auto b = noise(ch, 96000, 9);
        run(h, b, 256);
        bool ok = true; for (auto& c : b) for (float x : c) ok = ok && std::isfinite(x) && std::fabs(x) < 4;
        check(ok, ch == 12 ? "7.1.4 a 96 kHz con conversione d'ordine: uscita valida" : "16 canali discreti: uscita valida");
    }
    std::printf(fails ? "\n%d prove fallite\n" : "\ntutte le prove passate\n", fails);
    return fails ? 1 : 0;
}
