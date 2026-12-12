// FCP HOMER - processore psicoacustico (smascheramento, bassi soft/tight, alte LC, allargamento stereo).
// Copyright (C) 2026 Feliciano Chiriaco - AGPL-3.0-only (vedi LICENSE.txt e NOTICE.txt)
//
// Catena per ogni coppia (o canale mono), latenza zero:
//   ingresso x Drive -> somma in parallelo all'originale di
//     Tune   (passa-alto 12 dB/ott molto morbido poco sopra Tune, quantita' Process): alte e medio-alte piu' presenti,
//            appena sotto Tune un leggero calo naturale del filtro (le medie "dominanti" si fanno indietro);
//            con Tune oltre 8 kHz diventa una banda d'aria verso 18,7 kHz
//     Bass   (Soft: passa-basso risonante sommato, +9,6 dB verso 50 Hz al massimo; Tight: sub tolti senza notch),
//            quantita' Bass x Process, con il suo compressore (Bass Comp) che agisce solo sul ramo aggiunto
//     LC     (passa-alto risonante "a bobina" dalla frequenza LC, quantita' Intensity)
//   Curve e leggi delle manopole tarate su misure del processore analogico di riferimento (tools/aucompare).
//   -> Stereo Expander M/S (solo il Side sopra Mono Freq; il Mid e la somma mono non cambiano mai)
//   -> Match (compensazione di loudness BS.1770 integrata) -> Output.
// Migliorie rispetto ai processori classici del genere:
//   Adaptive    le quantita' seguono le curve di uguale loudness ISO 226 al livello d'ascolto: si aggiunge dove la banda
//               e' percepita in difetto rispetto a un bilanciamento tipico, meno dove e' gia' piena;
//   Ess Guard   durante le sibilanti il ramo alto aggiunto si ritira: le esse restano come nell'originale, mai piu' dure;
//   Voice Guard niente parti che cambiano con l'entrata del beat (adattamento lento, Match integrato): la voce non cala;
//   Mono safe   il Side si allarga solo sopra Mono Freq, Mono Bass rende mono i bassi, la correlazione non scende
//               sotto Corr Floor (l'allargamento si ritira da solo); la somma L+R resta identica;
//   Match/Delta A/B a loudness pari e ascolto della sola differenza aggiunta;
//   multicanale mono, stereo, quad, 5.1, 7.1, 7.1.4 (coppie simmetriche, centro in mono, LFE a scelta), Match comune.
#pragma once
#include <memory>
#include <string>
#include <vector>

#include "homer/Dsp.h"

namespace homer {

// Parametri: l'ordine e gli id sono fissi (id dei parametri AU/VST3). Nuovi parametri solo in fondo.
enum ParamId {
    pActive, pDrive, pBass, pBassComp, pTune, pProcess, pLcFreq, pIntensity, pExpander, pOutput,
    pAdaptive, pListen, pEssGuard, pVoiceGuard, pMonoFreq, pMonoBass, pCorrFloor, pMatch, pDelta, pLfeMode,
    kNumParams
};

struct ParamInfo {
    const char* id;     // id stabile ("process")
    const char* name;   // nome mostrato ("Process")
    double min, max, def;
    const char* unit;   // "dB", "Hz", "%", ""...
    int steps;          // 0 continuo, altrimenti numero di valori (interruttori: 2)
    bool log;           // manopola logaritmica (frequenze)
};
const ParamInfo& paramInfo(int i);
int paramIndex(const std::string& id);  // -1 se non c'e'

struct Params {
    double v[kNumParams];
    Params();  // valori di partenza: nessun effetto sul segnale
    double& operator[](int i) { return v[i]; }
    double operator[](int i) const { return v[i]; }
    bool set(const std::string& id, double value);  // false se l'id non c'e'; valore limitato all'intervallo
};

// Formati dei canali (ordine dell'host e dei file WAV)
enum class Format { Mono, Stereo, Quad, S51, S71, S714, Discrete };
struct Layout {
    Format format = Format::Stereo;
    int channels = 2;
    std::vector<std::pair<int, int>> pairs;  // coppie simmetriche (sinistro, destro)
    std::vector<int> monos;                  // canali trattati in mono (centro, o tutti nei formati sconosciuti)
    int lfe = -1;
    std::vector<double> weight;              // pesi BS.1770 (LFE 0, surround 1,41)
    const char* key = "stereo";
};
// Ordine dei canali ("protocollo multicanale") in ingresso e in uscita. Dentro HOMER l'ordine e' sempre SMPTE/ITU
// (L R C LFE Ls Rs [Lrs Rrs] [Ltf Rtf Ltr Rtr]); gli altri si convertono all'entrata e all'uscita.
enum ChannelOrder { kOrderSmpte, kOrderFilm, kOrderDts, kOrderAac, kNumOrders };
const char* orderKey(int order);            // "smpte" "film" "dts" "aac"
const char* orderName(int order);           // nome per i menu
int orderFromKey(const std::string& key);   // kOrderSmpte se sconosciuto
// perm[k] = posizione, nell'ordine esterno, del canale k di HOMER; nullptr = stesso ordine (stereo, quad, discreti)
const int* orderPerm(int order, int channels);

Layout layoutFor(int channels);                  // 1 2 4 6 8 12 -> mono stereo quad 5.1 7.1 7.1.4; altri: discreti
Layout layoutFromKey(const std::string& key, int channels);

struct Meters {
    double inPeakDb = -240, outPeakDb = -240;  // massimo del blocco su tutti i canali
    double bassGrDb = 0;                       // riduzione del compressore dei bassi (massimo delle coppie)
    double essDb = 0;                          // ritiro del ramo alto per le sibilanti (dB >= 0)
    double corr = 1;                           // correlazione della coppia frontale in uscita
    double widthScale = 1;                     // 1 = allargamento pieno, 0 = ritirato da Corr Floor
    double matchDb = 0;                        // guadagno di Match applicato
    double wBass = 1, wMid = 1, wHi = 1, wAir = 1;  // pesi adattivi (1 = come il valore delle manopole)
    bool overload = false;                     // uscita oltre 0 dBFS
};

class PairProcessor;

class Engine {
public:
    Engine();
    ~Engine();
    // alloca: fuori dal thread audio
    void prepare(double sampleRate, const Layout& layout, int maxBlock);
    void setParams(const Params& p);  // senza allocazioni
    void reset();
    void process(float* const* ch, int n);  // sul posto, ch[0..channels-1]
    int latency() const { return 0; }
    const Layout& layout() const { return lay_; }
    const Params& params() const { return p_; }
    Meters meters() const { return m_; }

private:
    Layout lay_;
    Params p_;
    double fs_ = 48000;
    std::vector<std::unique_ptr<PairProcessor>> procs_;
    std::vector<int> procCh_[2];  // canali di ogni processore (destro = -1 per i mono)
    // Match comune a tutti i canali
    Biquad kIn_[16][2], kOut_[16][2];
    double accIn_ = 0, accOut_ = 0, sumIn_ = 0, sumOut_ = 0;
    int chunkLen_ = 4800, chunkPos_ = 0, chunks_ = 0;
    double held_ = 1.0;  // guadagno di Match (limitato in velocita' con Voice Guard)
    Smoothed match_, active_;
    bool neutral_ = true;
    Params lastShape_;
    std::vector<float> dry_;  // ingresso (per Active e Delta), canali x maxBlock
    int maxBlock_ = 0;
    Meters m_;
    bool shapeChanged(const Params& p) const;
};

// Render offline di buffer non interlacciati (un vettore per canale), a blocchi come in un host
void render(std::vector<std::vector<float>>& ch, double sampleRate, const Params& p, const Layout& lay,
            int block = 512, std::vector<Meters>* metersPerBlock = nullptr);

}  // namespace homer
