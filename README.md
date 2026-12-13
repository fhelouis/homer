# FCP HOMER

FCP HOMER, the psychoacoustic processor by Feliciano Chiriaco Plugins (AU / VST3, Mac; Windows and Linux VST3 Beta): bass, presence, air and stereo width with a few knobs, protected esses and voice, ISO 226 adaptive bands, loudness-matched A/B, up to 7.1.4. C++ engine, web interface.

Part of **Feliciano Chiriaco Plugins (FCP)** · https://felicianochiriaco.it/software-homer.html · all FCP software: **FCP Factory** (https://felicianochiriaco.it/software-factory.html).

## License
GNU AGPL-3.0-only (see `LICENSE.txt`), with the additional terms of AGPL §7 (see `NOTICE.txt`): visible attribution to Feliciano Chiriaco; the names and logos FCP and FCP HOMER are not licensed as trademarks.

## Notes
- This repository contains the source code only, published without the private development history.
- Private services (license server, download storage, tester lists) are not included; release scripts that use them are omitted.
- Third-party SDKs (Steinberg VST3 SDK, WebView2 and the others listed below) are not included: download them as described in the project notes.
- The project notes below are in Italian.

---


**Feliciano Chiriaco Plugins** · processore psicoacustico (smascheramento dei suoni coperti, bassi soft/tight,
alte "a bobina", allargamento stereo), ispirato ai classici processori hardware del genere ma con migliorie
misurate. Licenza AGPL-3.0-only (`LICENSE.txt`). Latenza zero.

Stato (10/12/2026): **versione 1.0.0 pubblicata** (felicianochiriaco.it/software-homer.html e FCP Factory):
plugin AU / VST3 per Mac (Apple Silicon e Intel, validatore VST3 47/47, auval), VST3 Beta per Windows 10/11 e Linux
(compilati con Zig, non ancora provati su sistemi veri), email obbligatoria, donazione suggerita 10 €, manuali IT/EN.

## Comandi

| Sezione | Comando | Cosa fa |
|---|---|---|
| INPUT | `drive` -20..+6 dB | livello che entra nella rete: più Drive, effetto più forte |
| LOW | `bass` -10..+10 | a sinistra SOFT (passa-basso morbido, bassi rotondi), a destra TIGHT (banda a 110 Hz, bassi asciutti); quantità × Process |
| LOW | `bassComp` 0..10 | compressore solo sul ramo dei bassi aggiunto (soglia da -8 a -30 dBFS, rapporto fino a 6:1, ginocchio 10 dB) |
| PROCESS | `tune` 22 kHz..1,1 kHz | sopra questa frequenza i dettagli vengono avanti (passa-alto 12 dB/ott in parallelo); verso destra più brillante |
| PROCESS | `process` 0..10 | quantità delle reti Tune e Bass (10 = +6 dB sopra Tune); sotto Tune le medie dominanti si fanno indietro |
| LC-EQ | `lcFreq` 2..20 kHz, `intensity` 0..10 | banda alta morbida con leggera risonanza, in parallelo (10 = +6 dB) |
| STEREO | `expander` 0..20 | Side ×(1 + valore/20) sopra Mono Freq; il Mid non cambia |
| OUTPUT | `output` -20..+6 dB | dopo Match |

## Migliorie (tutte misurate in `tests/homer_test.cpp`)

| Miglioria | Come funziona | Misura |
|---|---|---|
| **Match** (A/B a loudness pari) | loudness BS.1770 integrata di ingresso e uscita (blocchi di 100 ms, ultimi 30 s), stesso guadagno su tutti i canali | pink noise: uscita entro 0,3 LU; su un brano rap di prova entro 0,07 LU |
| **Delta** | si ascolta solo ciò che HOMER aggiunge | uscita = processato - ingresso (scarto 4e-9) |
| **Ess Guard** | rapporto 4-12 kHz / 200 Hz-3 kHz contro la sua media mobile: durante le sibilanti il ramo alto aggiunto si ritira; un acuto costante non viene toccato | Intensity 8: esse +0,06 dB (senza: +4,6 dB), alte fuori dalle esse +4,1 dB |
| **Voice Guard** | adattamento lento e Match che dopo 3 s si muove al massimo di 0,03 dB/s: quando entra il beat la voce non scende | calo della voce 0,22 dB (senza la regola su Match: 2,7 dB) |
| **Adaptive** (ISO 226) | 5 bande (80 Hz, 500 Hz, 1,6 kHz, 4,5 kHz, 11 kHz) convertite in phon al livello d'ascolto (`listen`) e confrontate con un bilanciamento tipico dei master: le quantità crescono dove la banda si sente debole, calano dove è piena; i bassi in eccesso alzano un po' le alte (mascheramento) | pesi nel pannello (scala LOW MID HI AIR) |
| **Mono safe** | l'Expander allarga solo il Side sopra `monoFreq`; `monoBass` rende mono i bassi; se la correlazione d'uscita scende sotto `corrFloor` l'allargamento si ritira da solo | somma L+R identica con Expander al massimo (scarto 1e-7); correlazione 0,45 con floor 0,4; Side sotto 60 Hz -31 dB con Mono Bass |
| **Multicanale** | mono, stereo, quad, 5.1, 7.1, 7.1.4: coppie simmetriche come lo stereo, centro in mono, LFE che passa (`lfeMode` 0) o processato (1); Match comune | coppia L/R del 5.1 identica allo stereo; LFE intatto |

Altre prove: null bit per bit a valori di partenza (stereo e 5.1), Active spento = ingresso, parametri a caso a
44,1/48/96 kHz senza NaN, 60 s stereo calcolati in 0,2 s.

## Uso

```
make            # build/homer
make test       # prove del motore
build/homer render IN.wav OUT.wav --preset "Mix Clarity" [--process 5 --tune 4000 ...] [--bits 24]
build/homer params | presets | loudness FILE.wav
```

## Preset

- **Di fabbrica**: unica sorgente `presets.json` (21 preset in 6 gruppi: Mix bus, Mastering, Voce, Batteria e bassi,
  Strumenti, Restauro; descrizioni IT/EN). `make` lancia `tools/gen-presets.py`, che ne ricava
  `engine/include/homer/Presets.h` (motore e riga di comando) e `ui/presets-data.js` (pannello): non si toccano a mano.
  `fc: true` = tra i preferiti, nel sottomenu **Feliciano Chiriaco** (10 preset); gli altri nel menu generale per gruppo.
- **Dell'utente**: dal menu del preset (clic sul nome) si salva con un nome, si sostituisce (secondo clic su
  "Sostituisci?") e si elimina (× poi "Elimina?"; niente dialoghi del browser, che dentro le DAW spesso non esistono).
  Sono nel file condiviso `presets` (`H.store` / `H.storeSet` nel plugin, localStorage nel browser): gli stessi in tutte
  le istanze e in tutti i progetti. Le frecce scorrono Init, quelli di fabbrica e poi i tuoi.

## HOMER SCOPE

Seconda unità rack (si chiude con il tasto SCOPE nel piede: il pannello torna a una sola unità e si ingrandisce).
Selettore DISPLAY a quattro posizioni e sorgente IN / OUT / Δ DELTA:
- **STEREO**: goniometro M/S con persistenza del fosforo, correlazione negli ultimi 10 s, letture CORR e BALANCE;
- **WAVE**: forma d'onda dal vivo che scorre, 10 s, corsie L e R (con OUT l'ingresso resta in grigio dietro);
- **SPECTRO**: spettrogramma lungo, 60 s, fosforo ambra;
- **SONO**: sonogramma dal vivo, 10 s, più dettagliato, colori caldi.
File `ui/scope.js`. Riceve i campioni con l'evento `{type:'audio', sr, il, ir, ol, or}` (base64 di Float32);
nel browser una prova sintetica che segue Tune, Process ed Expander.

## Cartelle

- `engine/` motore C++17 senza dipendenze (`Homer.h/.cpp`, `Dsp.h`, `Presets.h`, `Wav.h/.cpp`)
- `tools/homer.cpp` riga di comando; `tests/homer_test.cpp` prove
- `ui/` pannello HTML in stile hardware vintage (alluminio spazzolato, manopole nere, levette, LED, VU a lancetta);
  si scala sempre intero nella finestra. Prova nel browser: configurazione `homer-ui` in `launch.json`
  (misure finte). Ponte verso il plugin: `window.homer` (vedi intestazione di `ui/app.js`).
- brand kit: `VIXER/brand/homer/` (`python3 -I brand/homer/genera-brand.py` da VIXER)

## Da fare

- Prove su Windows 10/11 e Linux veri (oggi le build sono controllate solo staticamente).
- Prove in Logic e Ableton oltre a REAPER.
- Versione di HOMER dentro PRECISION.
