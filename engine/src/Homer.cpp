// FCP HOMER - motore (vedi Homer.h)
// Copyright (C) 2026 Feliciano Chiriaco - AGPL-3.0-only (vedi LICENSE.txt e NOTICE.txt)
#include "homer/Homer.h"

#include <cstring>

namespace homer {

// ---------------------------------------------------------------- ISO 226:2003
double phonFromSpl(double f, double lp) {
    static const double F[29] = {20, 25, 31.5, 40, 50, 63, 80, 100, 125, 160, 200, 250, 315, 400, 500,
                                 630, 800, 1000, 1250, 1600, 2000, 2500, 3150, 4000, 5000, 6300, 8000, 10000, 12500};
    static const double AF[29] = {0.532, 0.506, 0.480, 0.455, 0.432, 0.409, 0.387, 0.367, 0.349, 0.330,
                                  0.315, 0.301, 0.288, 0.276, 0.267, 0.259, 0.253, 0.250, 0.246, 0.244,
                                  0.243, 0.243, 0.243, 0.242, 0.242, 0.245, 0.254, 0.271, 0.301};
    static const double LU[29] = {-31.6, -27.2, -23.0, -19.1, -15.9, -13.0, -10.3, -8.1, -6.2, -4.5,
                                  -3.1, -2.0, -1.1, -0.4, 0.0, 0.3, 0.5, 0.0, -2.7, -4.1,
                                  -1.0, 1.7, 2.5, 1.2, -2.1, -7.1, -11.2, -10.7, -3.1};
    static const double TF[29] = {78.5, 68.7, 59.5, 51.1, 44.0, 37.5, 31.5, 26.5, 22.1, 17.9,
                                  14.4, 11.4, 8.6, 6.2, 4.4, 3.0, 2.2, 2.4, 3.5, 1.7,
                                  -1.3, -4.2, -6.0, -5.4, -1.5, 6.0, 12.6, 13.9, 12.3};
    // interpolazione lineare in log-frequenza tra i punti della norma
    double af, lu, tf;
    if (f <= F[0]) { af = AF[0]; lu = LU[0]; tf = TF[0]; }
    else if (f >= F[28]) { af = AF[28]; lu = LU[28]; tf = TF[28]; }
    else {
        int i = 0;
        while (F[i + 1] < f) ++i;
        const double t = std::log(f / F[i]) / std::log(F[i + 1] / F[i]);
        af = AF[i] + t * (AF[i + 1] - AF[i]);
        lu = LU[i] + t * (LU[i + 1] - LU[i]);
        tf = TF[i] + t * (TF[i + 1] - TF[i]);
    }
    const double bf = std::pow(0.4 * std::pow(10.0, (lp + lu) / 10.0 - 9.0), af) -
                      std::pow(0.4 * std::pow(10.0, (tf + lu) / 10.0 - 9.0), af) + 0.005135;
    return 40.0 * std::log10(std::max(bf, 1e-9)) + 94.0;
}

// ---------------------------------------------------------------- parametri
static const ParamInfo kInfo[kNumParams] = {
    {"active", "Active", 0, 1, 1, "", 2, false},
    {"drive", "Drive", -20, 6, 0, "dB", 0, false},
    {"bass", "Bass", -10, 10, 0, "", 0, false},            // < 0 Soft, > 0 Tight
    {"bassComp", "Bass Comp", 0, 10, 0, "", 0, false},
    {"tune", "Tune", 1100, 22000, 3000, "Hz", 0, true},
    {"process", "Process", 0, 10, 0, "", 0, false},
    {"lcFreq", "LC Freq", 2000, 20000, 2000, "Hz", 0, true},
    {"intensity", "Intensity", 0, 10, 0, "", 0, false},
    {"expander", "Stereo Expander", 0, 20, 0, "", 0, false},
    {"output", "Output", -20, 6, 0, "dB", 0, false},
    {"adaptive", "Adaptive", 0, 100, 60, "%", 0, false},
    {"listen", "Listening Level", 60, 100, 80, "dB SPL", 0, false},
    {"essGuard", "Ess Guard", 0, 100, 100, "%", 0, false},
    {"voiceGuard", "Voice Guard", 0, 1, 1, "", 2, false},
    {"monoFreq", "Mono Freq", 0, 400, 150, "Hz", 0, false},
    {"monoBass", "Mono Bass", 0, 1, 0, "", 2, false},
    {"corrFloor", "Corr Floor", -0.5, 0.9, 0.2, "", 0, false},
    {"match", "Match", 0, 1, 1, "", 2, false},
    {"delta", "Delta", 0, 1, 0, "", 2, false},
    {"lfeMode", "LFE", 0, 1, 0, "", 2, false},  // 0 passa (solo Drive e Output), 1 processato in mono
};

const ParamInfo& paramInfo(int i) { return kInfo[std::max(0, std::min(kNumParams - 1, i))]; }
int paramIndex(const std::string& id) {
    for (int i = 0; i < kNumParams; ++i)
        if (id == kInfo[i].id) return i;
    return -1;
}
Params::Params() { for (int i = 0; i < kNumParams; ++i) v[i] = kInfo[i].def; }
bool Params::set(const std::string& id, double value) {
    int i = paramIndex(id);
    if (i < 0) return false;
    v[i] = clampd(value, kInfo[i].min, kInfo[i].max);
    return true;
}

// ---------------------------------------------------------------- formati
Layout layoutFor(int n) {
    Layout l;
    l.channels = n;
    l.weight.assign(size_t(std::max(n, 1)), 1.0);
    auto sur = [&](int i) { l.weight[size_t(i)] = 1.41; };
    switch (n) {
        case 1: l.format = Format::Mono; l.key = "mono"; l.monos = {0}; break;
        case 2: l.format = Format::Stereo; l.key = "stereo"; l.pairs = {{0, 1}}; break;
        case 4: l.format = Format::Quad; l.key = "quad"; l.pairs = {{0, 1}, {2, 3}}; sur(2); sur(3); break;
        case 6:  // L R C LFE Ls Rs
            l.format = Format::S51; l.key = "5.1"; l.pairs = {{0, 1}, {4, 5}}; l.monos = {2}; l.lfe = 3;
            sur(4); sur(5); break;
        case 8:  // L R C LFE + due coppie surround (laterali e posteriori, in qualsiasi ordine)
            l.format = Format::S71; l.key = "7.1"; l.pairs = {{0, 1}, {4, 5}, {6, 7}}; l.monos = {2}; l.lfe = 3;
            for (int i = 4; i < 8; ++i) sur(i);
            break;
        case 12:  // 7.1 + Ltf Rtf Ltr Rtr
            l.format = Format::S714; l.key = "7.1.4";
            l.pairs = {{0, 1}, {4, 5}, {6, 7}, {8, 9}, {10, 11}}; l.monos = {2}; l.lfe = 3;
            for (int i = 4; i < 8; ++i) sur(i);
            break;
        default:
            l.format = Format::Discrete; l.key = "discrete";
            for (int i = 0; i < n; ++i) l.monos.push_back(i);
    }
    if (l.lfe >= 0) l.weight[size_t(l.lfe)] = 0.0;
    return l;
}
// ---------------------------------------------------------------- ordine dei canali
const char* orderKey(int o) {
    static const char* k[kNumOrders] = {"smpte", "film", "dts", "aac"};
    return k[o >= 0 && o < kNumOrders ? o : 0];
}
const char* orderName(int o) {
    static const char* k[kNumOrders] = {"SMPTE / ITU", "Film / Pro Tools", "DTS", "AAC / MPEG"};
    return k[o >= 0 && o < kNumOrders ? o : 0];
}
int orderFromKey(const std::string& key) {
    for (int o = 0; o < kNumOrders; ++o) if (key == orderKey(o)) return o;
    return kOrderSmpte;
}
const int* orderPerm(int o, int n) {
    //                                     L  R  C  LFE Ls Rs Lrs Rrs Ltf Rtf Ltr Rtr
    static const int film51[6] = {0, 2, 1, 5, 3, 4};                              // L C R Ls Rs LFE
    static const int dts51[6] = {0, 1, 4, 5, 2, 3};                               // L R Ls Rs C LFE
    static const int aac51[6] = {1, 2, 0, 5, 3, 4};                               // C L R Ls Rs LFE
    static const int film71[12] = {0, 2, 1, 7, 3, 4, 5, 6, 8, 9, 10, 11};         // L C R Ls Rs Lrs Rrs LFE (+ alti)
    static const int dts71[12] = {0, 1, 4, 5, 2, 3, 6, 7, 8, 9, 10, 11};          // L R Ls Rs C LFE Lrs Rrs (+ alti)
    static const int aac71[12] = {1, 2, 0, 7, 3, 4, 5, 6, 8, 9, 10, 11};          // C L R Ls Rs Lrs Rrs LFE (+ alti)
    if (o <= kOrderSmpte || o >= kNumOrders) return nullptr;
    if (n == 6) return o == kOrderFilm ? film51 : o == kOrderDts ? dts51 : aac51;
    if (n == 8 || n == 12) return o == kOrderFilm ? film71 : o == kOrderDts ? dts71 : aac71;
    return nullptr;
}

Layout layoutFromKey(const std::string& key, int n) {
    static const std::pair<const char*, int> keys[] = {{"mono", 1}, {"stereo", 2}, {"quad", 4},
                                                       {"5.1", 6}, {"7.1", 8}, {"7.1.4", 12}};
    for (auto& k : keys)
        if (key == k.first && n == k.second) return layoutFor(n);
    Layout l = layoutFor(n);
    if (key == "discrete") {
        l.format = Format::Discrete; l.key = "discrete"; l.pairs.clear(); l.monos.clear(); l.lfe = -1;
        l.weight.assign(size_t(n), 1.0);
        for (int i = 0; i < n; ++i) l.monos.push_back(i);
    }
    return l;
}

// ---------------------------------------------------------------- forma della rete Tune
// misurata sul processore di riferimento (tools/aucompare, 2026-12-09) e interpolata in log(Tune):
// frequenza reale del passa-alto, Q, guadagno relativo. In alto (Tune oltre 8 kHz) diventa una banda d'aria
// stretta verso 18,7 kHz, in basso un passa-alto morbidissimo (Q 0,33) poco sopra il Tune.
struct TuneShape { double fc, q, g; };
static TuneShape tuneShape(double tune) {
    static const double T[11][4] = {{1100, 1430, 0.325, 1.00}, {1500, 1575, 0.325, 1.00}, {2200, 2530, 0.375, 0.975},
                                    {2800, 3500, 0.40, 0.95},  {4000, 5200, 0.40, 0.95},  {6000, 9150, 0.275, 1.67},
                                    {7000, 12600, 0.275, 2.22}, {8500, 15900, 0.35, 2.22}, {11000, 18400, 0.625, 2.22},
                                    {14000, 18550, 1.175, 2.22}, {22000, 18700, 1.225, 2.22}};
    if (tune <= T[0][0]) return {T[0][1] * tune / T[0][0], T[0][2], T[0][3]};
    for (int i = 1; i < 11; ++i)
        if (tune <= T[i][0]) {
            const double a = std::log(tune / T[i - 1][0]) / std::log(T[i][0] / T[i - 1][0]);
            return {std::exp(std::log(T[i - 1][1]) + a * std::log(T[i][1] / T[i - 1][1])), T[i - 1][2] + a * (T[i][2] - T[i - 1][2]),
                    T[i - 1][3] + a * (T[i][3] - T[i - 1][3])};
        }
    return {T[10][1], T[10][2], T[10][3]};
}

// ---------------------------------------------------------------- processore di una coppia (o di un canale)
class PairProcessor {
public:
    void prepare(double fs, bool stereo, bool lfePass) {
        fs_ = fs; nc_ = stereo ? 2 : 1; lfePass_ = lfePass;
        drive_.setTime(20, fs); gh_.setTime(20, fs); gb_.setTime(20, fs); gm_.setTime(20, fs);
        gl_.setTime(20, fs); k_.setTime(30, fs); mb_.setTime(20, fs);
        essAtt_ = timeCoef(1, fs); essRel_ = timeCoef(60, fs);
        sibEnv_.setTime(5, fs); voiEnv_.setTime(5, fs); base_ = timeCoef(2000, fs); baseFall_ = timeCoef(500, fs);
        compAtt_ = timeCoef(10, fs); compRel_ = timeCoef(150, fs);
        corrK_ = timeCoef(300, fs);
        static const double fc[5] = {80, 500, 1600, 4500, 11000};
        for (int b = 0; b < 5; ++b) bandBp_[b].setBandpass(fs, std::min(fc[b], 0.45 * fs), 1.0);
        sibBp_.setBandpass(fs, std::min(7000.0, 0.45 * fs), 0.7);
        voiBp_.setBandpass(fs, 900, 0.5);
        for (int c = 0; c < 2; ++c) {
            soft1_[c].setLowpass(fs, 80, 1.0);
            tightBp_[c].setLowpass(fs, 65, 0.4);  // Tight: passa-basso morbido sottratto (toglie i sub, nessun notch)
            mid_[c].setBandpass(fs, 500, 0.8);
        }
        tuneCur_ = lcCur_ = monoCur_ = -1;
        softFc_ = softQ_ = -1;
        reset();
    }
    void reset() {
        for (int c = 0; c < 2; ++c) {
            hp_[c].reset(); lc_[c].reset(); soft1_[c].reset(); soft2_[c].reset();
            tightHp_[c].reset(); tightBp_[c].reset(); mid_[c].reset();
        }
        sHp1_.reset(); sHp2_.reset();
        for (auto& b : bandBp_) b.reset();
        for (double& e : bandEnv_) e = 0;
        envN_ = 0; wInit_ = false;
        sibBp_.reset(); voiBp_.reset(); sibEnv_.y = voiEnv_.y = 0;
        baseline_ = 0; baseInit_ = false; essScale_ = 1; compEnv_ = 0;
        sLL_ = sRR_ = sLR_ = 0; widthScale_ = 1;
        for (double& w : wCur_) w = 1;
        drive_.snap(); gh_.snap(); gb_.snap(); gm_.snap(); gl_.snap(); k_.snap(); mb_.snap();
        sub_ = 0; ess_db_ = 0; gr_db_ = 0;
    }
    void setParams(const Params& p) {
        p_ = p;
        const double proc = p[pProcess] / 10.0;
        drive_.set(dbToLin(p[pDrive]));
        // rete Tune calibrata sulle misure del processore di riferimento (tools/aucompare, 2026-12-09):
        // passa-alto del 2o ordine molto morbido (forma in tuneShape), guadagno 0,16 per punto di Process fino a 5,
        // poi un po' piu' ripido: in cima +2,9 / +5,1 / +9,2 dB con Process 2,5 / 5 / 10 (Tune 2,8 kHz).
        auto procLaw = [](double h) { const double e = std::max(0.0, h - 5.0); return 0.16 * h + 0.0112 * e * e; };
        procGain_ = procLaw(p[pProcess]);
        // Intensity misurata sul riferimento: quasi nulla fino a meta', poi sale ripida (in cima +7,3 dB sopra LC)
        {
            static const double X[7] = {0, 1, 2.5, 5, 7.5, 9, 10}, G[7] = {0, 0, 0.02, 0.125, 0.52, 1.19, 1.275};
            const double v = clampd(p[pIntensity], 0, 10);
            int k = 1;
            while (k < 6 && v > X[k]) ++k;
            lcGain_ = G[k - 1] + (v - X[k - 1]) / (X[k] - X[k - 1]) * (G[k] - G[k - 1]);
        }
        // rete Bass calibrata sulle stesse misure, senza i buchi del riferimento (a Bass 0 e' neutra, nessun notch):
        //   SOFT: passa-basso sommato in fase, da 80 Hz Q 1 (a meta') a 100 Hz Q 0,6 (al massimo): +9,6 dB verso 50 Hz
        //   TIGHT: passa-basso a 65 Hz Q 0,4 sottratto: toglie i sub (-1,7 dB a 20-30 Hz) con una piccola spinta a 80-100 Hz
        const double ab = std::fabs(p[pBass]) / 10.0, pr = procLaw(p[pProcess]) / procLaw(5.0);
        (void)proc;
        bassSoft_ = p[pBass] < 0;
        if (bassSoft_) {
            const double fc = ab <= 0.5 ? 80.0 : 80.0 + 40.0 * (ab - 0.5), q = ab <= 0.5 ? 1.0 : 1.0 - 0.8 * (ab - 0.5);
            if (fc != softFc_ || q != softQ_) { softFc_ = fc; softQ_ = q; for (auto& f : soft1_) f.setLowpass(fs_, fc, q); }
            bassAmt_ = (ab <= 0.5 ? 1.3 * ab : 0.65 + 2.6 * (ab - 0.5)) * pr;
        } else bassAmt_ = -1.05 * ab * pr;
        midAmt_ = 0.0;  // l'avvallamento sotto Tune viene gia' dalla fase del passa-alto morbido, come nel riferimento
        {   // Stereo Expander misurato sul riferimento: Side +1 / +2,8 / +5,2 / +7 dB a 5 / 10 / 15 / 20
            static const double K[5] = {0, 0.117, 0.385, 0.823, 1.25};
            const double v = clampd(p[pExpander], 0, 20) / 5.0;
            const int k = std::min(3, int(v));
            kAmt_ = nc_ == 2 ? K[k] + (v - k) * (K[k + 1] - K[k]) : 0.0;
        }
        mb_.set(nc_ == 2 && p[pMonoBass] > 0.5 ? 1.0 : 0.0);
        // comp dei bassi: soglia da -8 a -30 dBFS, rapporto da 1,5:1 a 6:1, ginocchio 10 dB
        comp_ = p[pBassComp];
        compT_ = -8.0 - 2.2 * comp_;
        compR_ = 1.0 + 0.5 * comp_;
        const bool slow = p[pVoiceGuard] > 0.5;
        const double envMs = slow ? 3000 : 400, wMs = slow ? 1500 : 200;
        bandK_ = timeCoef(envMs, fs_);
        wK_ = timeCoef(wMs, fs_ / kSub);
        if (lfePass_) { procGain_ = lcGain_ = bassAmt_ = midAmt_ = kAmt_ = 0; }
        updateTargets();
    }
    // in sul posto: y = rete applicata (prima di Match e Output)
    void process(float* L, float* R, int n) {
        for (int i = 0; i < n; ++i) {
            if (sub_ == 0) subBlock();
            if (++sub_ == kSub) sub_ = 0;
            const double dr = drive_.next();
            double x[2];
            x[0] = double(L[i]) * dr;
            x[1] = nc_ == 2 ? double(R[i]) * dr : x[0];
            const double m = 0.5 * (x[0] + x[1]);
            // rilevatori (sulla somma mono: stessi pesi per i due canali)
            // all'avvio la media e' cumulativa (n / n+1) finche' non raggiunge la costante di tempo:
            // i pesi adattivi partono gia' giusti invece di salire dal silenzio (e Match non si tara su un suono che poi cambia)
            const double bk = envN_ < 1e7 ? std::min(bandK_, envN_ / (envN_ + 1.0)) : bandK_;
            envN_ += 1.0;
            for (int b = 0; b < 5; ++b) {
                const double v = bandBp_[b].process(m);
                bandEnv_[b] = v * v + bk * (bandEnv_[b] - v * v);
            }
            essStep(m);
            const double gh = gh_.next(), gb = gb_.next(), gm = gm_.next(), gl = gl_.next();
            double b[2], y[2];
            double peak = 0;
            for (int c = 0; c < nc_; ++c) {
                const double h = hp_[c].process(x[c]);
                const double l = lc_[c].process(x[c]);
                const double md = mid_[c].process(x[c]);
                const double s = soft1_[c].process(x[c]);
                const double t = tightBp_[c].process(x[c]);
                b[c] = bassSoft_ ? s : t;
                peak = std::max(peak, std::fabs(b[c]));
                y[c] = x[c] + essScale_ * (gh * h + gl * l) - gm * md;
            }
            const double cg = compGain(peak);
            for (int c = 0; c < nc_; ++c) y[c] += gb * cg * b[c];
            if (nc_ == 2) {
                const double M = 0.5 * (y[0] + y[1]), S = 0.5 * (y[0] - y[1]);
                const double sh = monoCur_ > 0 ? sHp2_.process(sHp1_.process(S)) : S;
                const double k = k_.next() * widthScale_, mb = mb_.next();
                const double S2 = (1.0 - mb) * (S + k * sh) + mb * (sh * (1.0 + k));
                y[0] = M + S2; y[1] = M - S2;
                sLL_ = y[0] * y[0] + corrK_ * (sLL_ - y[0] * y[0]);
                sRR_ = y[1] * y[1] + corrK_ * (sRR_ - y[1] * y[1]);
                sLR_ = y[0] * y[1] + corrK_ * (sLR_ - y[0] * y[1]);
                R[i] = float(y[1]);
            }
            L[i] = float(y[0]);
        }
    }
    double bassGrDb() const { return gr_db_; }
    double essDb() const { return ess_db_; }
    double corr() const { return corrNow(); }
    double widthScale() const { return widthScale_; }
    const double* weights() const { return wCur_; }

private:
    static constexpr int kSub = 32;
    double fs_ = 48000;
    int nc_ = 2, sub_ = 0;
    bool lfePass_ = false, bassSoft_ = false;
    Params p_;
    Smoothed drive_, gh_, gb_, gm_, gl_, k_, mb_;
    double procGain_ = 0, lcGain_ = 0, bassAmt_ = 0, midAmt_ = 0, kAmt_ = 0;
    Biquad hp_[2], lc_[2], soft1_[2], soft2_[2], tightHp_[2], tightBp_[2], mid_[2];
    Biquad sHp1_, sHp2_;
    double tuneCur_ = -1, lcCur_ = -1, monoCur_ = -1;
    // adattivo
    Biquad bandBp_[5];
    double bandEnv_[5] = {}, bandK_ = 0, wK_ = 0, wCur_[4] = {1, 1, 1, 1};
    int phonTick_ = 0;
    // sibilanti
    Biquad sibBp_, voiBp_;
    OnePole sibEnv_, voiEnv_;
    bool baseInit_ = false;
    double base_ = 0, baseFall_ = 0, baseline_ = 0, essScale_ = 1, essAtt_ = 0, essRel_ = 0, ess_db_ = 0;
    // compressore dei bassi
    double softFc_ = -1, softQ_ = -1, envN_ = 0, tuneG_ = 1;
    bool wInit_ = false;
    double comp_ = 0, compT_ = 0, compR_ = 1, compEnv_ = 0, compAtt_ = 0, compRel_ = 0, gr_db_ = 0;
    // correlazione
    double sLL_ = 0, sRR_ = 0, sLR_ = 0, corrK_ = 0, widthScale_ = 1;

    double corrNow() const {
        const double d = std::sqrt(sLL_ * sRR_);
        return d > 1e-14 ? sLR_ / d : 1.0;
    }
    void updateTargets() {
        gh_.set(procGain_ * tuneG_ * wCur_[2]);
        gl_.set(lcGain_ * wCur_[3]);
        gb_.set(bassAmt_ * wCur_[0]);
        gm_.set(midAmt_ * wCur_[1]);
        k_.set(kAmt_);
    }
    // ogni 32 campioni: frequenze smussate, pesi adattivi, ritiro dello stereo
    void subBlock() {
        const double ny = 0.45 * fs_, a = std::exp(-double(kSub) / (0.040 * fs_));
        auto glide = [&](double& cur, double tgt) {
            if (cur <= 0) { cur = tgt; return true; }
            const double nv = std::exp(std::log(tgt) + a * (std::log(cur) - std::log(tgt)));
            const bool ch = std::fabs(nv / cur - 1.0) > 1e-5;
            cur = std::fabs(nv / tgt - 1.0) < 1e-6 ? tgt : nv;
            return ch;
        };
        if (glide(tuneCur_, p_[pTune])) {
            const TuneShape t = tuneShape(tuneCur_);
            for (auto& f : hp_) f.setHighpass(fs_, std::min(t.fc, ny), t.q);
            tuneG_ = t.g / 0.95;  // 1 a Tune 2,8 kHz, dove e' tarata la legge di Process
            gh_.set(procGain_ * tuneG_ * wCur_[2]);
        }
        if (glide(lcCur_, std::min(p_[pLcFreq], ny)))
            // passa-alto risonante "a bobina": Q 0,8 a 2,5 kHz che si apre a 0,6 verso 3,6 kHz e oltre (come il riferimento)
            for (auto& f : lc_) f.setHighpass(fs_, lcCur_, clampd(0.8 - 0.2 * std::log(lcCur_ / 2500.0) / std::log(3600.0 / 2500.0), 0.6, 0.8));
        const double mf = p_[pMonoFreq];
        if (mf > 0) {
            if (glide(monoCur_, mf)) { sHp1_.setHighpass(fs_, monoCur_, M_SQRT1_2); sHp2_.b0 = sHp1_.b0; sHp2_.b1 = sHp1_.b1; sHp2_.b2 = sHp1_.b2; sHp2_.a1 = sHp1_.a1; sHp2_.a2 = sHp1_.a2; }
        } else monoCur_ = -1;
        // pesi adattivi (ogni 4 sotto-blocchi)
        if (++phonTick_ >= 4) { phonTick_ = 0; adapt(); }
        // Corr Floor: l'allargamento si ritira se la correlazione in uscita scende sotto la soglia
        if (nc_ == 2) {
            if (kAmt_ > 0 && corrNow() < p_[pCorrFloor]) widthScale_ = std::max(0.0, widthScale_ - kSub / (0.1 * fs_));
            else if (kAmt_ <= 0 || corrNow() > p_[pCorrFloor] + 0.05)
                widthScale_ = std::min(1.0, widthScale_ + kSub / (1.0 * fs_));
        }
    }
    void adapt() {
        static const double fc[5] = {80, 500, 1600, 4500, 11000};
        static const double T[5] = {6, 2, 0, -4, -10};  // bilanciamento tipico dei master (dB rispetto ai 1,6 kHz)
        const double a = p_[pAdaptive] / 100.0;
        double w[4] = {1, 1, 1, 1};
        const double off = 18.0 + p_[pListen];  // dB SPL di un segnale a 0 dBFS di potenza
        double spl[5];
        for (int b = 0; b < 5; ++b) spl[b] = powToDb(bandEnv_[b]) + off;
        const double ref = spl[2];
        if (a > 0 && ref > 25.0 && !lfePass_) {
            double D[5];
            for (int b = 0; b < 5; ++b) {
                const double bal = ref + T[b];
                const double d1 = phonFromSpl(fc[b], bal) - phonFromSpl(fc[b], std::max(spl[b], -20.0));
                // piu' piano dei 83 dB SPL di riferimento: bassi e altissime si sentono meno
                const double gapNow = phonFromSpl(fc[2], ref) - phonFromSpl(fc[b], bal);
                const double gap83 = phonFromSpl(fc[2], 83.0) - phonFromSpl(fc[b], 83.0 + T[b]);
                D[b] = clampd(d1 + (gapNow - gap83), -30, 30);
            }
            auto f = [](double d) { return clampd(1.0 + d / 10.0, 0.25, 2.0); };
            w[0] = f(D[0]);
            w[1] = clampd(1.0 - D[1] / 10.0, 0.0, 2.0);             // medie piene: piu' taglio
            w[2] = f(D[3] + 0.3 * std::max(0.0, -D[0]));             // bassi in eccesso coprono le alte
            w[3] = f(D[4]);
            for (double& v : w) v = 1.0 + a * (v - 1.0);
        } else if (a <= 0 || lfePass_) {
            // fermo: pesi a 1 (Adaptive spento)
        } else {
            for (int i = 0; i < 4; ++i) w[i] = wCur_[i];  // silenzio: si tengono i pesi
        }
        const bool snap = !wInit_ && a > 0 && ref > 25.0 && !lfePass_;
        if (snap) wInit_ = true;
        const double k = snap ? 0.0 : std::pow(wK_, 4.0);
        for (int i = 0; i < 4; ++i) {
            wCur_[i] = w[i] + k * (wCur_[i] - w[i]);
            if (std::fabs(wCur_[i] - w[i]) < 1e-9) wCur_[i] = w[i];
        }
        updateTargets();
    }
    inline void essStep(double m) {
        const double guard = p_[pEssGuard] / 100.0;
        const double s = sibBp_.process(m), v = voiBp_.process(m);
        const double se = sibEnv_.process(s * s), ve = voiEnv_.process(v * v);
        double tgt = 1.0;
        if (guard > 0 && se > 1e-8) {
            const double r = powToDb(se) - powToDb(ve + 1e-14);
            // media mobile del rapporto: un suono acuto costante diventa la norma e non viene ritirato
            if (!baseInit_) { baseline_ = r; baseInit_ = true; }
            baseline_ = r + (r > baseline_ ? base_ : baseFall_) * (baseline_ - r);
            const double excess = r - baseline_ - 4.0;
            if (excess > 0) tgt = clampd(1.0 - guard * excess / 8.0, 0.0, 1.0);
        }
        const double k = tgt < essScale_ ? essAtt_ : essRel_;
        essScale_ = tgt + k * (essScale_ - tgt);
        ess_db_ = -linToDb(std::max(essScale_, 1e-3));  // ritiro del ramo alto aggiunto (dB)
    }
    inline double compGain(double peak) {
        if (comp_ <= 0) { gr_db_ = 0; return 1.0; }
        const double k = peak > compEnv_ ? compAtt_ : compRel_;
        compEnv_ = peak + k * (compEnv_ - peak);
        const double l = linToDb(compEnv_), W = 10.0, over = l - compT_;
        double gr = 0;
        if (2 * over <= -W) gr = 0;
        else if (2 * std::fabs(over) <= W) gr = (1.0 / compR_ - 1.0) * (over + W / 2) * (over + W / 2) / (2 * W);
        else gr = (1.0 / compR_ - 1.0) * over;
        gr_db_ = -gr;
        return dbToLin(gr);
    }
};

// ---------------------------------------------------------------- motore multicanale
Engine::Engine() = default;
Engine::~Engine() = default;

void Engine::prepare(double sampleRate, const Layout& layout, int maxBlock) {
    fs_ = sampleRate; lay_ = layout; maxBlock_ = std::max(1, maxBlock);
    procs_.clear();
    procCh_[0].clear(); procCh_[1].clear();
    for (auto& pr : lay_.pairs) {
        procs_.emplace_back(new PairProcessor());
        procs_.back()->prepare(fs_, true, false);
        procCh_[0].push_back(pr.first); procCh_[1].push_back(pr.second);
    }
    for (int c : lay_.monos) {
        procs_.emplace_back(new PairProcessor());
        procs_.back()->prepare(fs_, false, false);
        procCh_[0].push_back(c); procCh_[1].push_back(-1);
    }
    if (lay_.lfe >= 0) {
        procs_.emplace_back(new PairProcessor());
        procs_.back()->prepare(fs_, false, p_[pLfeMode] < 0.5);
        procCh_[0].push_back(lay_.lfe); procCh_[1].push_back(-1);
    }
    for (int c = 0; c < std::min(lay_.channels, 16); ++c) {
        designKWeighting(fs_, kIn_[c][0], kIn_[c][1]);
        designKWeighting(fs_, kOut_[c][0], kOut_[c][1]);
    }
    chunkLen_ = std::max(1, int(fs_ * 0.1));
    match_.setTime(400, fs_);
    active_.setTime(10, fs_);
    dry_.assign(size_t(lay_.channels) * size_t(maxBlock_), 0.f);
    setParams(p_);
    reset();
}

bool Engine::shapeChanged(const Params& p) const {
    static const int shape[] = {pDrive, pBass, pBassComp, pTune, pProcess, pLcFreq, pIntensity, pExpander,
                                pAdaptive, pListen, pMonoFreq, pMonoBass, pEssGuard, pVoiceGuard, pLfeMode};
    for (int i : shape)
        if (p[i] != lastShape_[i]) return true;
    return false;
}

void Engine::setParams(const Params& p) {
    const bool lfeChanged = p[pLfeMode] != p_[pLfeMode];
    p_ = p;
    if (shapeChanged(p)) { chunks_ = 0; lastShape_ = p; }
    neutral_ = p[pProcess] <= 0 && p[pIntensity] <= 0 && (p[pExpander] <= 0 || lay_.pairs.empty()) &&
               (p[pMonoBass] < 0.5 || lay_.pairs.empty()) && p[pDrive] == 0;
    if (lfeChanged && lay_.lfe >= 0 && !procs_.empty()) procs_.back()->prepare(fs_, false, p[pLfeMode] < 0.5);
    for (auto& pr : procs_) pr->setParams(p);
    active_.set(p[pActive] > 0.5 ? 1.0 : 0.0);
}

void Engine::reset() {
    for (auto& pr : procs_) pr->reset();
    for (auto& a : kIn_) for (auto& b : a) b.reset();
    for (auto& a : kOut_) for (auto& b : a) b.reset();
    accIn_ = accOut_ = sumIn_ = sumOut_ = 0;
    chunkPos_ = chunks_ = 0;
    held_ = 1.0;
    match_.cur = match_.tgt = 1.0;
    active_.snap();
}

void Engine::process(float* const* ch, int n) {
    const int nch = lay_.channels;
    int done = 0;
    m_.inPeakDb = m_.outPeakDb = -240; m_.overload = false;
    while (done < n) {
        const int len = std::min(n - done, maxBlock_);
        double inPk = 0, outPk = 0;
        for (int c = 0; c < nch; ++c) {
            float* d = &dry_[size_t(c) * size_t(maxBlock_)];
            std::memcpy(d, ch[c] + done, sizeof(float) * size_t(len));
            for (int i = 0; i < len; ++i) inPk = std::max(inPk, double(std::fabs(d[i])));
        }
        for (size_t k = 0; k < procs_.size(); ++k) {
            const int a = procCh_[0][k], b = procCh_[1][k];
            procs_[k]->process(ch[a] + done, b >= 0 ? ch[b] + done : nullptr, len);
        }
        // Match: loudness integrata (BS.1770, blocchi di 100 ms) di ingresso e rete, stesso guadagno su tutti i canali
        const double outG = dbToLin(p_[pOutput]), drv = dbToLin(p_[pDrive]);
        const bool delta = p_[pDelta] > 0.5, matchOn = p_[pMatch] > 0.5;
        for (int i = 0; i < len; ++i) {
            double ei = 0, eo = 0;
            for (int c = 0; c < std::min(nch, 16); ++c) {
                const double w = lay_.weight[size_t(c)];
                if (w <= 0) continue;
                const double xi = kIn_[c][1].process(kIn_[c][0].process(dry_[size_t(c) * size_t(maxBlock_) + size_t(i)]));
                const double xo = kOut_[c][1].process(kOut_[c][0].process(ch[c][done + i]));
                ei += w * xi * xi; eo += w * xo * xo;
            }
            accIn_ += ei; accOut_ += eo;
            if (++chunkPos_ >= chunkLen_) {
                const double mi = accIn_ / chunkLen_, mo = accOut_ / chunkLen_;
                if (mi > 1e-7 && mo > 1e-12) {  // porta assoluta a circa -70 LUFS
                    chunks_ = std::min(chunks_ + 1, 300);  // media sugli ultimi 30 s al massimo
                    const double al = 1.0 / chunks_;
                    sumIn_ += al * (mi - sumIn_); sumOut_ += al * (mo - sumOut_);
                    const double t = clampd(std::sqrt(sumIn_ / sumOut_), 0.25, 4.0);
                    // Voice Guard: dopo i primi 3 s da una modifica Match scende al massimo di 0,03 dB/s,
                    // cosi' quando entra il beat (e HOMER aggiunge di piu') la voce non viene abbassata;
                    // a salire invece segue subito (alzare non fa mai calare la voce)
                    if (p_[pVoiceGuard] > 0.5 && chunks_ > 30 && held_ > 0) {
                        const double step = std::pow(10.0, 0.003 / 20.0);
                        held_ = std::max(t, held_ / step);
                    } else held_ = t;
                }
                accIn_ = accOut_ = 0; chunkPos_ = 0;
            }
            double tgt = 1.0;
            if (matchOn && !neutral_ && chunks_ > 0 && held_ > 0) tgt = held_;
            match_.set(tgt);
            const double mg = match_.next(), act = active_.next();
            for (int c = 0; c < nch; ++c) {
                const double x = dry_[size_t(c) * size_t(maxBlock_) + size_t(i)];
                const double y = ch[c][done + i];
                const double wet = delta ? (y - x * drv) * outG : y * mg * outG;
                const double o = act >= 1.0 ? wet : act <= 0.0 ? x : act * wet + (1.0 - act) * x;
                ch[c][done + i] = float(o);
                outPk = std::max(outPk, std::fabs(o));
            }
        }
        m_.inPeakDb = std::max(m_.inPeakDb, linToDb(inPk));
        m_.outPeakDb = std::max(m_.outPeakDb, linToDb(outPk));
        if (outPk > 1.0) m_.overload = true;
        done += len;
    }
    m_.matchDb = linToDb(match_.cur);
    m_.bassGrDb = m_.essDb = 0;
    for (auto& pr : procs_) { m_.bassGrDb = std::max(m_.bassGrDb, pr->bassGrDb()); m_.essDb = std::max(m_.essDb, pr->essDb()); }
    if (!procs_.empty()) {
        const PairProcessor& f = *procs_.front();
        m_.corr = f.corr(); m_.widthScale = f.widthScale();
        const double* w = f.weights();
        m_.wBass = w[0]; m_.wMid = w[1]; m_.wHi = w[2]; m_.wAir = w[3];
    }
}

void render(std::vector<std::vector<float>>& ch, double sampleRate, const Params& p, const Layout& lay, int block,
            std::vector<Meters>* mpb) {
    Engine e;
    e.setParams(p);
    e.prepare(sampleRate, lay, block);
    const size_t frames = ch.empty() ? 0 : ch[0].size();
    std::vector<float*> ptr(ch.size());
    for (size_t pos = 0; pos < frames; pos += size_t(block)) {
        const int n = int(std::min(frames - pos, size_t(block)));
        for (size_t c = 0; c < ch.size(); ++c) ptr[c] = ch[c].data() + pos;
        e.process(ptr.data(), n);
        if (mpb) mpb->push_back(e.meters());
    }
}

}  // namespace homer
