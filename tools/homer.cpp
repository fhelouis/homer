// FCP HOMER - riga di comando
//   homer render IN.wav OUT.wav [--preset NOME] [--<id> valore ...] [--bits 16|24|32] [--layout chiave]
//   homer params              elenco dei parametri (id, intervallo, partenza)
//   homer presets             elenco dei preset
//   homer loudness FILE.wav   loudness integrata BS.1770 (senza porta relativa) e picco
// Copyright (C) 2026 Feliciano Chiriaco - AGPL-3.0-only (vedi LICENSE.txt e NOTICE.txt)
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#include "homer/Homer.h"
#include "homer/Presets.h"
#include "homer/Wav.h"

using namespace homer;

static double loudness(const WavData& w, double* peakDb) {
    // blocchi di 400 ms, porta assoluta a -70 LUFS
    const Layout lay = layoutFor(int(w.ch.size()));
    const size_t B = size_t(w.sampleRate * 0.4), nb = B ? w.frames() / B : 0;
    std::vector<double> acc(nb, 0.0);
    double pk = 0;
    for (size_t c = 0; c < w.ch.size(); ++c) {
        Biquad a, b;
        designKWeighting(w.sampleRate, a, b);
        for (size_t i = 0; i < w.frames(); ++i) {
            const double v = b.process(a.process(w.ch[c][i]));
            pk = std::max(pk, double(std::fabs(w.ch[c][i])));
            if (i / B < nb) acc[i / B] += lay.weight[c] * v * v;
        }
    }
    double sum = 0;
    size_t used = 0;
    for (double e : acc) {
        const double ms = e / double(B);
        if (-0.691 + 10 * std::log10(ms + 1e-30) > -70) { sum += ms; ++used; }
    }
    if (peakDb) *peakDb = linToDb(pk);
    return used ? -0.691 + 10 * std::log10(sum / double(used)) : -INFINITY;
}

int main(int argc, char** argv) {
    if (argc < 2) {
        std::fprintf(stderr, "uso: homer render IN.wav OUT.wav [--preset NOME] [--id valore ...] [--bits 24]\n"
                             "     homer params | presets | loudness FILE.wav\n");
        return 2;
    }
    const std::string cmd = argv[1];
    if (cmd == "params") {
        for (int i = 0; i < kNumParams; ++i) {
            const ParamInfo& p = paramInfo(i);
            std::printf("%-12s %-16s %8g .. %-8g partenza %-6g %s\n", p.id, p.name, p.min, p.max, p.def, p.unit);
        }
        return 0;
    }
    if (cmd == "presets") {
        size_t n = 0;
        const Preset* ps = presets(n);
        for (size_t i = 0; i < n; ++i) std::printf("%-22s %s\n", ps[i].name, ps[i].description);
        return 0;
    }
    if (cmd == "loudness" && argc >= 3) {
        WavData w; std::string err;
        if (!readWav(argv[2], w, err)) { std::fprintf(stderr, "%s\n", err.c_str()); return 1; }
        double pk;
        const double l = loudness(w, &pk);
        std::printf("%.2f LUFS  picco %.2f dBFS  %zu canali  %.0f Hz\n", l, pk, w.ch.size(), w.sampleRate);
        return 0;
    }
    if (cmd == "render" && argc >= 4) {
        Params p;
        int bits = 0;
        std::string layoutKey;
        for (int i = 4; i < argc; ++i) {
            std::string a = argv[i];
            if (a.rfind("--", 0) != 0 || i + 1 >= argc) { std::fprintf(stderr, "argomento non valido: %s\n", a.c_str()); return 2; }
            std::string id = a.substr(2), v = argv[++i];
            if (id == "bits") bits = std::atoi(v.c_str());
            else if (id == "layout") layoutKey = v;
            else if (id == "preset") {
                if (!applyPreset(v, p)) { std::fprintf(stderr, "preset sconosciuto: %s (homer presets)\n", v.c_str()); return 2; }
            } else if (!p.set(id, std::atof(v.c_str()))) {
                std::fprintf(stderr, "parametro sconosciuto: %s (homer params)\n", id.c_str()); return 2;
            }
        }
        WavData w; std::string err;
        if (!readWav(argv[2], w, err)) { std::fprintf(stderr, "%s\n", err.c_str()); return 1; }
        const int nch = int(w.ch.size());
        const Layout lay = layoutKey.empty() ? layoutFor(nch) : layoutFromKey(layoutKey, nch);
        double pkIn;
        const double lin = loudness(w, &pkIn);
        render(w.ch, w.sampleRate, p, lay);
        double pkOut;
        const double lout = loudness(w, &pkOut);
        if (!bits) bits = w.isFloat ? 32 : (w.bits == 16 ? 16 : 24);
        if (!writeWav(argv[3], w, bits, err)) { std::fprintf(stderr, "%s\n", err.c_str()); return 1; }
        std::printf("%s (%s, %d canali): %.2f -> %.2f LUFS, picco %.2f -> %.2f dBFS\n", argv[3], lay.key, nch, lin, lout,
                    pkIn, pkOut);
        return 0;
    }
    std::fprintf(stderr, "comando sconosciuto\n");
    return 2;
}
