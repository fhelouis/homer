// FCP HOMER - pannello. Parla con il plugin attraverso window.homer (WebEditor del plugin):
//   pannello -> plugin: send({type:'set', id, value}) / {type:'begin'|'end', id} (gesti per l'automazione della DAW)
//                       {type:'ui', data} (memorie A-D e preset, salvati nello stato del plugin)
//   plugin -> pannello: onEvent({type:'params', values}) / {type:'meters', m} / {type:'ui', data} / {type:'layout', key, channels}
// Aperto da solo in un browser (senza window.homer) mostra una prova con misure finte.
// Copyright (C) 2026 Feliciano Chiriaco - AGPL-3.0-only
'use strict';

// ---------------------------------------------------------------- parametri (stessi id e intervalli di Homer.cpp)
const P = {
  active: { min: 0, max: 1, def: 1, steps: 2 },
  drive: { min: -20, max: 6, def: 0, unit: 'dB', centre: 0 },
  bass: { min: -10, max: 10, def: 0 },
  bassComp: { min: 0, max: 10, def: 0 },
  tune: { min: 1100, max: 22000, def: 3000, unit: 'Hz', log: true, invert: true },
  process: { min: 0, max: 10, def: 0 },
  lcFreq: { min: 2000, max: 20000, def: 2000, unit: 'Hz', log: true },
  intensity: { min: 0, max: 10, def: 0 },
  expander: { min: 0, max: 20, def: 0 },
  output: { min: -20, max: 6, def: 0, unit: 'dB', centre: 0 },
  adaptive: { min: 0, max: 100, def: 60, unit: '%' },
  listen: { min: 60, max: 100, def: 80, unit: 'dB SPL' },
  essGuard: { min: 0, max: 100, def: 100, unit: '%' },
  voiceGuard: { min: 0, max: 1, def: 1, steps: 2 },
  monoFreq: { min: 0, max: 400, def: 150, unit: 'Hz' },
  monoBass: { min: 0, max: 1, def: 0, steps: 2 },
  corrFloor: { min: -0.5, max: 0.9, def: 0.2 },
  match: { min: 0, max: 1, def: 1, steps: 2 },
  delta: { min: 0, max: 1, def: 0, steps: 2 },
  lfeMode: { min: 0, max: 1, def: 0, steps: 2 },
};
const V = {};
for (const k in P) V[k] = P[k].def;

// manopola (0..1) <-> valore
function toNorm(id, v) {
  const p = P[id];
  let n;
  if (p.log) n = Math.log(v / p.min) / Math.log(p.max / p.min);
  else if (p.centre !== undefined) n = v <= p.centre ? 0.5 * (v - p.min) / (p.centre - p.min) : 0.5 + 0.5 * (v - p.centre) / (p.max - p.centre);
  else n = (v - p.min) / (p.max - p.min);
  n = Math.min(1, Math.max(0, n));
  return p.invert ? 1 - n : n;
}
function fromNorm(id, n) {
  const p = P[id];
  n = Math.min(1, Math.max(0, n));
  if (p.invert) n = 1 - n;
  if (p.log) return p.min * Math.pow(p.max / p.min, n);
  if (p.centre !== undefined) return n <= 0.5 ? p.min + (p.centre - p.min) * n / 0.5 : p.centre + (p.max - p.centre) * (n - 0.5) / 0.5;
  return p.min + (p.max - p.min) * n;
}
function fmt(id, v) {
  const p = P[id];
  if (p.unit === 'Hz') return id === 'monoFreq' && v < 1 ? 'OFF' : v >= 1000 ? (v / 1000).toFixed(v >= 10000 ? 1 : 2) + ' kHz' : Math.round(v) + ' Hz';
  if (p.unit === 'dB') return (v > 0 ? '+' : '') + v.toFixed(1) + ' dB';
  if (p.unit === '%') return Math.round(v) + ' %';
  if (p.unit === 'dB SPL') return Math.round(v) + ' dB SPL';
  if (id === 'bass') return Math.abs(v) < 0.05 ? '0' : (v < 0 ? 'SOFT ' : 'TIGHT ') + Math.abs(v).toFixed(1);
  if (id === 'corrFloor') return (v > 0 ? '+' : '') + v.toFixed(2);
  if (['process', 'intensity', 'bassComp'].includes(id) && v < 0.05) return 'OFF';
  return v.toFixed(1);
}

// ---------------------------------------------------------------- lingua: inglese di default, italiano a scelta (tasto EN/IT nel piede).
// I comandi restano in inglese; cambiano aiuto, menu, descrizioni dei preset e suggerimenti. Scelta nel file condiviso "lang".
let IT = false;
const HELP = {
  drive: ['Level into the processing network. More Drive, stronger effect.', 'Livello che entra nella rete di HOMER. Più Drive, effetto più forte.'],
  bass: ['Left SOFT: round, deep lows. Right TIGHT: dry, punchy lows. Amount set by Process.', 'A sinistra SOFT: bassi rotondi e profondi. A destra TIGHT: bassi asciutti e incisivi. Quantità data da Process.'],
  bassComp: ['Compressor on the added low end only: keeps the new bass steady.', 'Compressore solo sui bassi aggiunti: tiene fermi i bassi nuovi.'],
  tune: ['Turn right for brighter: the frequency above which detail is brought forward (22 kHz to 1.1 kHz).', 'Verso destra più brillante: la frequenza sopra la quale i dettagli vengono avanti (da 22 kHz a 1,1 kHz).'],
  process: ['Amount of the Tune and Bass networks mixed with the original. Below Tune the dominant mids step back.', 'Quantità delle reti Tune e Bass sommate all\'originale. Sotto Tune le medie dominanti si fanno indietro.'],
  lcFreq: ['Where the soft coil-style high band starts.', 'Dove comincia la banda alta morbida, in stile bobina.'],
  intensity: ['Amount of the LC high band. Esses stay as in the original (Ess Guard).', 'Quantità della banda alta LC. Le esse restano come nell\'originale (Ess Guard).'],
  expander: ['Widens the Side above Mono Freq. The mono sum never changes.', 'Allarga il Side sopra Mono Freq. La somma mono non cambia mai.'],
  output: ['Output level, after Match.', 'Livello d\'uscita, dopo Match.'],
  adaptive: ['Follows the ISO 226 equal-loudness curves: adds where a band is perceived weak, less where it is already full.', 'Segue le curve di uguale loudness ISO 226: aggiunge dove una banda si sente debole, meno dove è già piena.'],
  listen: ['Your monitoring level: at lower levels lows and highs are perceived weaker.', 'Il tuo livello d\'ascolto: più piano si ascolta, più bassi e alte si sentono deboli.'],
  essGuard: ['During sibilants the added highs step back: esses never get harsher.', 'Durante le sibilanti le alte aggiunte si ritirano: le esse non diventano mai più dure.'],
  voiceGuard: ['Nothing moves when the beat comes in: the voice never drops.', 'Niente si muove quando entra il beat: la voce non cala mai.'],
  monoFreq: ['Below this frequency the Expander never widens.', 'Sotto questa frequenza l\'Expander non allarga mai.'],
  monoBass: ['Makes the lows below Mono Freq mono.', 'Rende mono i bassi sotto Mono Freq.'],
  corrFloor: ['If the stereo correlation falls below this value the Expander pulls back by itself.', 'Se la correlazione stereo scende sotto questo valore l\'Expander si ritira da solo.'],
  match: ['Loudness-matched A/B: HOMER is as loud as the original, so you judge the sound, not the volume.', 'A/B a loudness pari: HOMER suona forte come l\'originale, così giudichi il suono e non il volume.'],
  delta: ['Listen only to what HOMER adds.', 'Ascolta solo ciò che HOMER aggiunge.'],
  active: ['On/off for A/B comparisons.', 'Acceso/spento per i confronti A/B.'],
  scopeView: ['DISPLAY: STEREO goniometer and correlation, WAVE 10 s waveform, SPECTRO 60 s spectrogram, SONO detailed 10 s sonogram.', 'DISPLAY: STEREO goniometro e correlazione, WAVE forma d\'onda di 10 s, SPECTRO spettrogramma di 60 s, SONO sonogramma dettagliato di 10 s.'],
  scopeSrc: ['What the scope shows: IN the original, OUT the processed signal, DELTA only what HOMER adds.', 'Cosa mostra lo scope: IN l\'originale, OUT il segnale processato, DELTA solo ciò che HOMER aggiunge.'],
  lfeMode: ['Surround formats: LFE passes untouched (OFF) or is processed (ON).', 'Formati surround: l\'LFE passa intatto (OFF) o viene processato (ON).'],
};
const help = id => (HELP[id] ? HELP[id][IT ? 1 : 0] : '');

// ---------------------------------------------------------------- preset
// Di fabbrica: FC_PRESETS (presets-data.js, generato da presets.json come Presets.h del motore).
// Dell'utente: lista [{name, values}] nel file condiviso "presets" (uguale per tutte le istanze del plugin).
const T = (en, it) => IT ? it : en;
let USER_PRESETS = [];
function allPresets() {  // ordine delle frecce: Init, fabbrica per gruppo, poi i tuoi
  const a = [{ name: 'Init', p: {} }];
  for (const g of FC_PRESETS) for (const it of g.items) a.push(it);
  for (const u of USER_PRESETS) a.push({ name: u.name, values: u.values, user: true });
  return a;
}

// ---------------------------------------------------------------- ponte con il plugin (o prova nel browser)
const H = window.homer || (() => {
  const ls = [];
  return { plugin: false, send: () => {}, onEvent: f => ls.push(f), _emit: e => ls.forEach(f => f(e)) };
})();
const UI = { slot: 0, slots: [null, null, null, null], preset: 'Init', scope: true, scopeView: 'spectro', scopeSrc: 'out' };
const send = m => { try { H.send(m); } catch (e) {} };
const saveUi = () => send({ type: 'ui', data: UI });
// file condiviso (preset dell'utente): nel plugin H.store / H.storeSet, nel browser localStorage
const store = async k => { try { return H.store ? await H.store(k) : localStorage.getItem('homer.' + k); } catch (e) { return null; } };
const storeSet = (k, v) => { try { if (H.storeSet) H.storeSet(k, v); else localStorage.setItem('homer.' + k, v); } catch (e) {} };
async function loadUserPresets() {
  try { const j = JSON.parse(await store('presets') || '[]'); USER_PRESETS = Array.isArray(j) ? j.filter(x => x && x.name && x.values) : []; } catch (e) { USER_PRESETS = []; }
}
const saveUserPresets = () => storeSet('presets', JSON.stringify(USER_PRESETS));

// ---------------------------------------------------------------- disegno
const SVGNS = 'http://www.w3.org/2000/svg';
const el = (t, c, html) => { const e = document.createElement(t); if (c) e.className = c; if (html != null) e.innerHTML = html; return e; };
const A0 = -135, A1 = 135;  // corsa della manopola in gradi
const widgets = {};

function knobSvg(size, labels) {
  const R = size / 2, pad = 20, W = size + pad * 2, c = W / 2;
  let s = `<svg width="${W}" height="${W}" viewBox="0 0 ${W} ${W}"><defs>
    <radialGradient id="sk${size}" cx="45%" cy="35%" r="70%"><stop offset="0" stop-color="#4a4d53"/><stop offset=".6" stop-color="#1c1d20"/><stop offset="1" stop-color="#0b0b0c"/></radialGradient>
    <radialGradient id="cp${size}" cx="40%" cy="30%" r="75%"><stop offset="0" stop-color="#5b5f66"/><stop offset=".55" stop-color="#232427"/><stop offset="1" stop-color="#0f1011"/></radialGradient></defs>`;
  // tacche incise sul pannello
  const nt = labels.ticks || 11;
  for (let i = 0; i < nt; i++) {
    const a = (A0 + (A1 - A0) * i / (nt - 1) - 90) * Math.PI / 180, major = !labels.minor || i % labels.minor === 0;
    const r1 = R + 5, r2 = R + (major ? 11 : 8);
    s += `<line x1="${c + r1 * Math.cos(a)}" y1="${c + r1 * Math.sin(a)}" x2="${c + r2 * Math.cos(a)}" y2="${c + r2 * Math.sin(a)}" stroke="#23252a" stroke-width="${major ? 1.6 : 1}" stroke-linecap="round"/>`;
  }
  for (const [pos, txt] of labels.text || []) {
    const a = (A0 + (A1 - A0) * pos - 90) * Math.PI / 180, r = R + 18;
    s += `<text x="${c + r * Math.cos(a)}" y="${c + r * Math.sin(a) + 3}" text-anchor="middle" font-size="${size > 70 ? 8.5 : 7.5}" font-weight="700" font-family="Helvetica Neue, Arial" fill="#23252a">${txt}</text>`;
  }
  // gonna zigrinata, cappello, indice
  s += `<circle cx="${c}" cy="${c + 2}" r="${R}" fill="rgba(0,0,0,.35)" filter="blur(2px)"/>`;
  s += `<g class="rot"><circle cx="${c}" cy="${c}" r="${R}" fill="url(#sk${size})"/>`;
  for (let i = 0; i < 60; i++) {
    const a = i * 6 * Math.PI / 180;
    s += `<line x1="${c + (R - 1) * Math.cos(a)}" y1="${c + (R - 1) * Math.sin(a)}" x2="${c + (R - 5) * Math.cos(a)}" y2="${c + (R - 5) * Math.sin(a)}" stroke="rgba(255,255,255,.08)" stroke-width="1.2"/>`;
  }
  s += `<circle cx="${c}" cy="${c}" r="${R * 0.72}" fill="url(#cp${size})" stroke="rgba(255,255,255,.12)" stroke-width="1"/>`;
  s += `<line x1="${c}" y1="${c - R * 0.2}" x2="${c}" y2="${c - R + 4}" stroke="#f3efe8" stroke-width="${size > 70 ? 3.5 : 2.5}" stroke-linecap="round"/></g></svg>`;
  return s;
}

function knob(id, name, size, labels, extra) {
  const w = el('div', 'kw' + (size < 70 ? ' small' : ''));
  w.innerHTML = knobSvg(size, labels) + `<div class="klabel">${name}</div><div class="kval"></div>`;
  if (extra) w.append(extra);
  const rot = w.querySelector('.rot'), val = w.querySelector('.kval'), svg = w.querySelector('svg');
  const c = (size + 40) / 2;
  const draw = () => {
    const a = A0 + (A1 - A0) * toNorm(id, V[id]);
    rot.setAttribute('transform', `rotate(${a} ${c} ${c})`);
    if (!val.querySelector('input')) val.textContent = fmt(id, V[id]);
  };
  let drag = null;
  svg.addEventListener('pointerdown', e => {
    svg.setPointerCapture(e.pointerId);
    drag = { y: e.clientY, n: toNorm(id, V[id]) };
    send({ type: 'begin', id }); tip(e, id);
  });
  svg.addEventListener('pointermove', e => {
    if (!drag) return;
    const sens = e.shiftKey || e.metaKey ? 0.0008 : 0.004;
    const n = drag.n + (drag.y - e.clientY) * sens;
    drag.y = e.clientY; drag.n = Math.min(1, Math.max(0, n));
    setParam(id, fromNorm(id, drag.n), true); tip(e, id);
  });
  const up = () => { if (drag) { drag = null; send({ type: 'end', id }); tip(null); } };
  svg.addEventListener('pointerup', up); svg.addEventListener('pointercancel', up);
  svg.addEventListener('dblclick', () => { send({ type: 'begin', id }); setParam(id, P[id].def, true); send({ type: 'end', id }); });
  svg.addEventListener('wheel', e => {
    e.preventDefault();
    const n = toNorm(id, V[id]) - Math.sign(e.deltaY) * (e.shiftKey || e.metaKey ? 0.002 : 0.012);
    send({ type: 'begin', id }); setParam(id, fromNorm(id, n), true); send({ type: 'end', id });
  }, { passive: false });
  w.addEventListener('mouseenter', () => showHelp(id)); w.addEventListener('mouseleave', () => showHelp(null));
  // clic sul valore: si scrive il numero (Invio conferma, Esc annulla)
  val.title = T('Click to type a value', 'Clic per scrivere il valore');
  val.addEventListener('click', () => editValue(id, val));
  widgets[id] = draw;
  draw();
  return w;
}

// testo scritto -> valore: "2.8k", "2800", "2,8 kHz", "-3 dB", "soft 4", "tight 2", "off"
function parseValue(id, text) {
  let t = String(text).trim().toLowerCase().replace(',', '.');
  const p = P[id];
  if (t === 'off') return id === 'monoFreq' ? 0 : p.min;
  let sign = 1;
  if (id === 'bass') { if (t.startsWith('soft')) { sign = -1; t = t.slice(4); } else if (t.startsWith('tight')) t = t.slice(5); }
  const m = t.match(/^\s*([-+]?\d*\.?\d+)\s*(k)?/);
  if (!m) return null;
  let v = parseFloat(m[1]) * sign;
  if (m[2] || (p.unit === 'Hz' && /khz/.test(t))) v *= 1000;
  else if (p.unit === 'Hz' && p.max >= 10000 && v > 0 && v < 30) v *= 1000;  // "2.8" per Tune = 2,8 kHz
  return isFinite(v) ? v : null;
}
function editValue(id, val) {
  if (val.querySelector('input')) return;
  const inp = document.createElement('input');
  inp.className = 'kedit'; inp.spellcheck = false;
  const v = V[id], p = P[id];
  inp.value = p.unit === 'Hz' && v >= 1000 ? (v / 1000).toFixed(2).replace(/\.?0+$/, '') + 'k' : String(Math.round(v * 100) / 100);
  val.textContent = ''; val.append(inp); inp.focus(); inp.select();
  let done = false;
  const finish = ok => {
    if (done) return; done = true;
    const x = ok ? parseValue(id, inp.value) : null;
    inp.remove();
    if (x !== null) { send({ type: 'begin', id }); setParam(id, x, true); send({ type: 'end', id }); }
    if (widgets[id]) widgets[id]();
  };
  inp.addEventListener('keydown', e => { e.stopPropagation(); if (e.key === 'Enter') finish(true); else if (e.key === 'Escape') finish(false); });
  inp.addEventListener('blur', () => finish(true));
}

function toggle(id, name, up = 'ON', dn = 'OFF', compact = false) {
  const t = el('div', 'tg' + (compact ? ' compact' : ''));
  t.innerHTML = compact ? `<div class="base"><div class="bat"></div></div><span class="tl">${compact === 'led' ? '<i class="led sm"></i>' : ''}${name}</span>`
    : `<span class="up">${up}</span><div class="base"><div class="bat"></div></div><span class="dn">${dn}</span><span class="tl">${name}</span>`;
  const draw = () => { t.classList.toggle('off', V[id] < 0.5); const l = t.querySelector('.led'); if (l) l.classList.toggle('on', V[id] > 0.5); };
  t.addEventListener('click', () => { send({ type: 'begin', id }); setParam(id, V[id] > 0.5 ? 0 : 1, true); send({ type: 'end', id }); });
  t.addEventListener('mouseenter', () => showHelp(id)); t.addEventListener('mouseleave', () => showHelp(null));
  widgets[id] = draw;
  draw();
  return t;
}

const sect = (title, ...kids) => { const s = el('div', 'sect'); s.append(el('div', 'stitle', title)); const k = el('div', 'knobs'); k.append(...kids); s.append(k); return s; };
const ten = { ticks: 11, text: [[0, '0'], [0.2, '2'], [0.4, '4'], [0.6, '6'], [0.8, '8'], [1, '10']] };
const dbScale = { ticks: 11, text: [[0, '-20'], [0.25, '-10'], [0.5, '0'], [1, '+6']] };

function build() {
  const main = document.getElementById('main');
  const grLed = el('i', 'led'), ovlLed = el('i', 'led red');
  grLed.id = 'grLed'; ovlLed.id = 'ovlLed';
  const grBox = el('div', 'extra'); grBox.append(grLed, el('span', 'engr', 'GR'));
  const ovBox = el('div', 'extra'); ovBox.append(ovlLed, el('span', 'engr', 'OVL'));
  main.append(
    sect('INPUT', knob('drive', 'DRIVE', 74, dbScale)),
    sect('LOW', knob('bass', 'BASS', 74, { ticks: 11, text: [[0, 'SOFT'], [0.5, '0'], [1, 'TIGHT']] }),
                knob('bassComp', 'COMP', 56, { ticks: 11, text: [[0, 'OFF'], [1, '10']] }, grBox)),
    sect('PROCESS', knob('tune', 'TUNE', 74, { ticks: 11, text: [[0, '22k'], [0.5, '5k'], [1, '1.1k']] }),
                    knob('process', 'PROCESS', 74, ten)),
    sect('LC-EQ', knob('lcFreq', 'LC FREQ', 74, { ticks: 11, text: [[0, '2k'], [0.5, '6.3k'], [1, '20k']] }),
                  knob('intensity', 'INTENSITY', 74, ten)),
    sect('STEREO', knob('expander', 'EXPANDER', 74, { ticks: 11, text: [[0, '0'], [0.25, '5'], [0.5, '10'], [0.75, '15'], [1, '20']] })),
    sect('OUTPUT', knob('output', 'OUTPUT', 74, dbScale, ovBox)),
  );
  document.getElementById('sw-active').append(toggle('active', 'ACTIVE', 'ON', 'OFF', true));
  const g = document.getElementById('guard');
  g.append(el('div', 'gt', 'HOMER GUARD'));
  const row = el('div', 'grow');
  row.append(
    knob('adaptive', 'ADAPTIVE', 46, { ticks: 6, text: [[0, '0'], [1, '100']] }),
    knob('listen', 'LISTEN', 46, { ticks: 5, text: [[0, '60'], [1, '100']] }),
    knob('essGuard', 'ESS GUARD', 46, { ticks: 6, text: [[0, '0'], [1, '100']] }),
    knob('monoFreq', 'MONO FREQ', 46, { ticks: 5, text: [[0, 'OFF'], [1, '400']] }),
    knob('corrFloor', 'CORR FLOOR', 46, { ticks: 5, text: [[0, '-.5'], [1, '.9']] }),
  );
  g.append(row);
  const tgs = el('div', 'tgs');
  tgs.append(...[['voiceGuard', 'VOICE'], ['monoBass', 'MONO BASS'], ['match', 'MATCH'], ['delta', 'DELTA'], ['lfeMode', 'LFE']].map(([id, n]) => toggle(id, n, 'ON', 'OFF', 'led')));
  g.append(tgs);
  // memorie A-D
  const mem = document.getElementById('mem');
  ['A', 'B', 'C', 'D'].forEach((n, i) => {
    const b = el('button', 'mbtn', `${n}<i></i>`);
    b.onclick = () => selectSlot(i);
    mem.append(b);
  });
  // preset
  document.querySelectorAll('.arrow').forEach(a => a.onclick = () => stepPreset(+a.dataset.step));
  document.getElementById('presetName').onclick = presetMenu;
  // ladder dei pesi adattivi
  const lad = document.getElementById('ladder');
  ['LOW', 'MID', 'HI', 'AIR'].forEach(n => {
    const c = el('div', 'col');
    for (let i = 0; i < 9; i++) c.append(el('i', i === 4 ? 'mid' : ''));
    c.append(el('b', '', n));
    lad.append(c);
  });
  // selettore del VU
  const vs = document.getElementById('vusel');
  [['OUT', 'out'], ['BASS GR', 'gr'], ['ESS', 'ess']].forEach(([t, k]) => {
    const b = el('button', k === VU.mode ? 'on' : '', t);
    b.onclick = () => { VU.mode = k; vs.querySelectorAll('button').forEach(x => x.classList.toggle('on', x === b)); };
    vs.append(b);
  });
  // meter IN/OUT: 32 LED da -48 a +3 dBFS (giallo da -9, rosso da 0), picco con tenuta di 1,5 s
  const lv = document.getElementById('levels');
  for (const n of ['IN', 'OUT']) {
    const r = el('div', 'lrow2'); r.append(el('b', '', n));
    const sg = el('div', 'seg');
    for (let i = 0; i < 32; i++) { const db = LV_DB(i); sg.append(el('i', db >= 0 ? 'r' : db >= -9 ? 'y' : '')); }
    r.append(sg, el('em', '', '-inf')); lv.append(r);
  }
  const sc = el('div', 'lscale'); sc.innerHTML = '<span>-48</span><span>-36</span><span>-24</span><span>-12</span><span>-6</span><span>0</span>'; lv.append(sc);
  refreshSlots();
}
const LV_DB = i => -48 + 51 * i / 31;
const LV = { in: { v: -90, hold: -90, t: 0 }, out: { v: -90, hold: -90, t: 0 } };

// ---------------------------------------------------------------- stato
function setParam(id, v, fromUser) {
  const p = P[id];
  v = Math.min(p.max, Math.max(p.min, v));
  if (p.steps === 2) v = v > 0.5 ? 1 : 0;
  V[id] = v;
  if (widgets[id]) widgets[id]();
  if (id === 'active') document.getElementById('powerLed').classList.toggle('on', v > 0.5);
  if (fromUser) { send({ type: 'set', id, value: v }); markPresetEdited(); }
}
function markPresetEdited() { showPresetName(true); }
function applyValues(vals, fromUser = true) {
  for (const k in P) {
    const v = vals[k] !== undefined ? vals[k] : P[k].def;
    if (k === 'active' || k === 'match' || k === 'delta') continue;  // il confronto A/B non cambia con i preset
    if (fromUser) send({ type: 'begin', id: k });
    setParam(k, v, fromUser);
    if (fromUser) send({ type: 'end', id: k });
  }
}
function showPresetName(edited) { document.getElementById('presetName').textContent = UI.preset + (edited ? ' *' : ''); }
function loadPreset(pr) {
  applyValues(pr.values || pr.p || {});
  UI.preset = pr.name; showPresetName(); saveUi();
}
function stepPreset(d) {
  const a = allPresets(), i = Math.max(0, a.findIndex(p => p.name === UI.preset));
  loadPreset(a[(i + d + a.length) % a.length]);
}
const esc = t => String(t).replace(/[&<>"]/g, c => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;' }[c]));
function closeMenus() { document.querySelectorAll('.menu,.sub').forEach(m => m.remove()); }
function placeAt(m, x, y, alt) {  // dentro la finestra; se non c'e' posto a destra va a sinistra
  document.body.append(m);
  if (x + m.offsetWidth > innerWidth - 6) x = alt !== undefined ? alt - m.offsetWidth : innerWidth - 6 - m.offsetWidth;
  if (y + m.offsetHeight > innerHeight - 6) y = Math.max(6, innerHeight - 6 - m.offsetHeight);
  m.style.left = Math.max(6, x) + 'px'; m.style.top = Math.max(6, y) + 'px';
}
function presetMenu() {
  closeMenus();
  const m = el('div', 'menu'), cur = UI.preset;
  const item = (html, cls, onClick) => { const d = el('div', 'mi ' + (cls || ''), html); if (onClick) d.onclick = e => { e.stopPropagation(); onClick(); }; return d; };
  const presetItem = pr => item(esc(pr.name) + (pr.d ? `<small>${esc(pr.d[IT ? 1 : 0])}</small>` : ''), pr.name === cur ? 'cur' : '', () => { closeMenus(); loadPreset(pr); });
  const fly = (row, fill) => {  // sottomenu al passaggio del mouse
    row.classList.add('fly');
    row.addEventListener('mouseenter', () => {
      document.querySelectorAll('.sub').forEach(x => x.remove()); m.querySelectorAll('.mi.open').forEach(x => x.classList.remove('open'));
      row.classList.add('open');
      const sb = el('div', 'sub'); fill(sb);
      const r = row.getBoundingClientRect(); placeAt(sb, r.right + 2, r.top - 6, r.left - 2);
    });
  };
  m.addEventListener('mouseover', e => { const r = e.target.closest('.mi'); if (r && !r.classList.contains('fly')) { document.querySelectorAll('.sub').forEach(x => x.remove()); m.querySelectorAll('.mi.open').forEach(x => x.classList.remove('open')); } });
  m.append(item('Init<small>' + T('Neutral: no effect on the signal', 'Neutro: nessun effetto sul segnale') + '</small>', cur === 'Init' ? 'cur' : '', () => { closeMenus(); loadPreset({ name: 'Init', p: {} }); }));
  m.append(el('div', 'msep'));
  // Feliciano Chiriaco: i preferiti, divisi per gruppo
  const fc = item('<b>Feliciano Chiriaco</b>', 'fc');
  fly(fc, sb => { for (const g of FC_PRESETS) { const best = g.items.filter(x => x.fc); if (!best.length) continue; sb.append(el('div', 'mh', esc(g.name[IT ? 1 : 0]))); best.forEach(pr => sb.append(presetItem(pr))); } });
  m.append(fc, el('div', 'msep'));
  // menu generale: gli altri preset per gruppo
  for (const g of FC_PRESETS) {
    const rest = g.items.filter(x => !x.fc); if (!rest.length) continue;
    const row = item(esc(g.name[IT ? 1 : 0]));
    fly(row, sb => rest.forEach(pr => sb.append(presetItem(pr))));
    m.append(row);
  }
  m.append(el('div', 'msep'));
  // i tuoi preset
  const mine = item(T('My presets', 'I miei preset') + (USER_PRESETS.length ? `<span class="cnt">${USER_PRESETS.length}</span>` : ''));
  fly(mine, sb => {
    if (!USER_PRESETS.length) sb.append(el('div', 'mempty', T('No presets saved yet', 'Nessun preset salvato')));
    USER_PRESETS.forEach((u, i) => {
      const r = item(esc(u.name), u.name === cur ? 'cur' : '', () => { closeMenus(); loadPreset(u); });
      const x = el('em', 'del', '×'); x.title = T('Delete this preset', 'Elimina questo preset');
      x.onclick = e => {  // secondo clic per confermare (i dialoghi del browser non sempre esistono dentro la DAW)
        e.stopPropagation();
        if (!x.classList.contains('ask')) { x.classList.add('ask'); x.textContent = T('Delete?', 'Elimina?'); return; }
        USER_PRESETS.splice(i, 1); saveUserPresets(); presetMenu();
      };
      r.append(x); sb.append(r);
    });
  });
  m.append(mine);
  // salva le impostazioni attuali come preset
  const sv = el('div', 'msave');
  sv.innerHTML = `<input maxlength="40" placeholder="${T('Name of the new preset', 'Nome del nuovo preset')}"><button>${T('Save', 'Salva')}</button>`;
  const inp = sv.querySelector('input');
  inp.value = UI.preset !== 'Init' && USER_PRESETS.some(u => u.name === UI.preset) ? UI.preset : '';
  const doSave = () => {
    const n = inp.value.trim(); if (!n) { inp.focus(); return; }
    if (n === 'Init' || allPresets().some(p => !p.user && p.name === n)) { inp.value = ''; inp.placeholder = T('Name used by a factory preset', 'Nome usato da un preset di fabbrica'); inp.focus(); return; }
    const k = USER_PRESETS.findIndex(x => x.name === n);
    const btn = sv.querySelector('button');
    if (k >= 0 && btn.dataset.ask !== n) { btn.dataset.ask = n; btn.textContent = T('Replace?', 'Sostituisci?'); return; }
    const pr = { name: n, values: snapshot().values };
    if (k >= 0) USER_PRESETS[k] = pr; else USER_PRESETS.push(pr);
    USER_PRESETS.sort((a, b) => a.name.localeCompare(b.name));
    saveUserPresets(); UI.preset = n; showPresetName(); saveUi(); closeMenus();
  };
  sv.querySelector('button').onclick = e => { e.stopPropagation(); doSave(); };
  inp.oninput = () => { const b = sv.querySelector('button'); delete b.dataset.ask; b.textContent = T('Save', 'Salva'); };
  inp.onkeydown = e => { e.stopPropagation(); if (e.key === 'Enter') doSave(); if (e.key === 'Escape') closeMenus(); };
  sv.onclick = e => e.stopPropagation();
  m.append(sv);
  const r = document.getElementById('presetName').getBoundingClientRect();
  placeAt(m, r.left, r.bottom + 6);
}
document.addEventListener('pointerdown', e => { if (!(e.target.closest && e.target.closest('.menu,.sub,#presetName'))) closeMenus(); });
function snapshot() { const s = {}; for (const k in P) if (!['active', 'match', 'delta'].includes(k)) s[k] = V[k]; return { values: s, preset: UI.preset }; }
function selectSlot(i) {
  if (i === UI.slot) return;
  UI.slots[UI.slot] = snapshot();  // la memoria attuale si salva da sola
  UI.slot = i;
  const s = UI.slots[i];
  if (s) { applyValues(s.values); UI.preset = s.preset || 'Init'; showPresetName(); }
  refreshSlots(); saveUi();
}
function refreshSlots() { document.querySelectorAll('.mbtn').forEach((b, i) => b.classList.toggle('on', i === UI.slot)); }

// ---------------------------------------------------------------- aiuto e valore durante il trascinamento
const tipEl = document.getElementById('tip');
function tip(e, id) {
  if (!e) { tipEl.classList.remove('show'); return; }
  tipEl.textContent = fmt(id, V[id]);
  tipEl.style.left = e.clientX + 16 + 'px'; tipEl.style.top = e.clientY - 10 + 'px';
  tipEl.classList.add('show');
}
function showHelp(id) { document.getElementById('help').textContent = id ? help(id) : ' '; }

// ---------------------------------------------------------------- VU a lancetta retroilluminato
const VU = { mode: 'out', pos: 0, ctx: null };
function vuDraw(dt) {
  const cv = document.getElementById('vu'), g = VU.ctx || (VU.ctx = cv.getContext('2d'));
  const W = cv.width, Hh = cv.height;
  const bg = g.createRadialGradient(W / 2, Hh * 1.1, 20, W / 2, Hh, W * 0.8);
  bg.addColorStop(0, '#ffe6b8'); bg.addColorStop(0.6, '#f3c87e'); bg.addColorStop(1, '#a8752f');
  g.fillStyle = bg; g.fillRect(0, 0, W, Hh);
  const cx = W / 2, cy = Hh + 40, r = Hh * 0.98;
  const scale = VU.mode === 'out' ? [[-20, '20'], [-10, '10'], [-7, '7'], [-5, '5'], [-3, '3'], [-1, '1'], [0, '0'], [1, '1'], [3, '+3']]
    : [[0, '0'], [-2, '2'], [-4, '4'], [-6, '6'], [-9, '9'], [-12, '12'], [-20, '20']];
  const ang = v => VU.mode === 'out' ? -0.85 + 1.7 * Math.pow((v + 20) / 23, 1.6) : 0.85 - 1.7 * Math.pow(-v / 20, 0.6);
  g.strokeStyle = '#2a1a0c'; g.fillStyle = '#2a1a0c'; g.lineWidth = 2;
  g.beginPath(); g.arc(cx, cy, r, -Math.PI / 2 - 0.85, -Math.PI / 2 + 0.85); g.stroke();
  if (VU.mode === 'out') { g.strokeStyle = '#c0281c'; g.lineWidth = 6; g.beginPath(); g.arc(cx, cy, r - 4, -Math.PI / 2 + ang(0), -Math.PI / 2 + 0.85); g.stroke(); }
  g.font = '700 20px Helvetica Neue, Arial'; g.textAlign = 'center';
  for (const [v, t] of scale) {
    const a = ang(v) - Math.PI / 2;
    g.strokeStyle = VU.mode === 'out' && v > 0 ? '#c0281c' : '#2a1a0c'; g.lineWidth = 3;
    g.beginPath(); g.moveTo(cx + r * Math.cos(a), cy + r * Math.sin(a)); g.lineTo(cx + (r + 16) * Math.cos(a), cy + (r + 16) * Math.sin(a)); g.stroke();
    g.fillStyle = VU.mode === 'out' && v > 0 ? '#c0281c' : '#2a1a0c';
    g.fillText(t, cx + (r + 34) * Math.cos(a), cy + (r + 34) * Math.sin(a) + 7);
  }
  g.fillStyle = '#2a1a0c'; g.font = '800 26px Helvetica Neue, Arial';
  g.fillText(VU.mode === 'out' ? 'VU' : VU.mode === 'gr' ? 'BASS GR' : 'ESS GUARD', cx, Hh - 62);
  g.font = '700 14px Helvetica Neue, Arial'; g.fillText('HOMER', cx, Hh - 38);
  // lancetta con balistica (300 ms)
  const m = METERS;
  const target = VU.mode === 'out' ? Math.max(-20, Math.min(3, m.outRmsDb + 18)) : -Math.min(20, VU.mode === 'gr' ? m.bassGrDb : m.essDb);
  VU.pos += (target - VU.pos) * Math.min(1, dt / 0.3);
  const a = ang(VU.pos) - Math.PI / 2;
  g.strokeStyle = '#111'; g.lineWidth = 3;
  g.beginPath(); g.moveTo(cx + 40 * Math.cos(a), cy + 40 * Math.sin(a)); g.lineTo(cx + (r + 10) * Math.cos(a), cy + (r + 10) * Math.sin(a)); g.stroke();
  // vetro
  const gl = g.createLinearGradient(0, 0, 0, Hh); gl.addColorStop(0, 'rgba(255,255,255,.28)'); gl.addColorStop(0.35, 'rgba(255,255,255,0)');
  g.fillStyle = gl; g.fillRect(0, 0, W, Hh);
}

// ---------------------------------------------------------------- misure
const METERS = { inPeakDb: -90, outRmsDb: -60, outPeakDb: -60, bassGrDb: 0, essDb: 0, corr: 1, widthScale: 1, matchDb: 0, wBass: 1, wMid: 1, wHi: 1, wAir: 1, overload: false };
function showMeters() {
  document.getElementById('grLed').classList.toggle('on', METERS.bassGrDb > 0.5);
  const ov = document.getElementById('ovlLed');
  if (METERS.overload) { ov.classList.add('on'); clearTimeout(ov._t); ov._t = setTimeout(() => ov.classList.remove('on'), 600); }
  const w = [METERS.wBass, METERS.wMid, METERS.wHi, METERS.wAir];
  document.querySelectorAll('.ladder .col').forEach((c, i) => {
    const lit = Math.round(Math.min(9, Math.max(1, 1 + (w[i] - 0.25) / 1.75 * 8)));  // 0,25 .. 2 -> 1 .. 9
    c.querySelectorAll('i').forEach((s, k) => s.classList.toggle('on', k < lit));
  });
  const now = performance.now();
  document.querySelectorAll('.lrow2').forEach((row, k) => {
    const L = k ? LV.out : LV.in, db = k ? METERS.outPeakDb : METERS.inPeakDb;
    L.v = db > L.v ? db : L.v - 0.6;  // ricaduta di circa 36 dB/s
    if (db >= L.hold || now - L.t > 1500) { L.hold = db; L.t = now; }
    const hi = L.hold;
    row.querySelectorAll('i').forEach((s, i) => { s.classList.toggle('on', LV_DB(i) <= L.v); s.classList.toggle('hold', i > 0 && LV_DB(i) <= hi && LV_DB(i + 1) > hi && LV_DB(i) > L.v); });
    row.querySelector('em').textContent = hi < -89 ? '-inf' : (hi > 0 ? '+' : '') + hi.toFixed(1);
  });
  const d = document.getElementById('corrDot');
  d.style.left = (5 + (METERS.corr + 1) / 2 * 90) + '%';
  d.classList.toggle('bad', METERS.widthScale < 0.95);
  document.getElementById('matchRead').textContent = 'MATCH ' + (V.match > 0.5 ? (METERS.matchDb > 0 ? '+' : '') + METERS.matchDb.toFixed(1) + ' dB' : 'OFF');
}

let last = performance.now();
function frame(t) {
  requestAnimationFrame(frame);  // prima di tutto: il ciclo continua anche se una vista da' errore
  const dt = Math.min(0.1, Math.max(0, (t - last) / 1000)); last = t;
  if (!H.plugin) { fakeMeters(t / 1000); if (UI.scope) scopePush(...demoAudio(dt, V)); }
  vuDraw(dt); showMeters();
  if (UI.scope) scDraw();
}
function fakeMeters(s) {  // prova nel browser
  const beat = Math.pow(Math.max(0, Math.sin(s * Math.PI * 2 * 1.5)), 8);
  METERS.outRmsDb = -20 + 4 * beat + Math.sin(s * 1.3) * 1.5 + V.output;
  METERS.inPeakDb = -12 + 7 * beat + Math.sin(s * 2.1) * 1.2 + V.drive * 0;
  METERS.outPeakDb = METERS.inPeakDb + 0.8 + V.output;
  METERS.bassGrDb = V.bassComp * 0.8 * beat * (V.process / 10) * Math.abs(V.bass) / 10 * 4;
  METERS.essDb = (s % 2 > 1.6 ? 6 : 0) * V.essGuard / 100 * (V.intensity > 0 ? 1 : 0);
  METERS.corr = Math.max(-1, 0.75 - V.expander * 0.03 + Math.sin(s * 0.7) * 0.05);
  METERS.widthScale = METERS.corr < V.corrFloor ? 0.8 : 1;
  METERS.matchDb = -(V.process * 0.35 + V.intensity * 0.2 + V.drive);
  const a = V.adaptive / 100;
  METERS.wBass = 1 + a * 0.4 * Math.sin(s * 0.4); METERS.wMid = 1 - a * 0.2; METERS.wHi = 1 + a * 0.5 * beat; METERS.wAir = 1 + a * 0.3;
}

// ---------------------------------------------------------------- eventi del plugin
H.onEvent(ev => {
  if (!ev || !ev.type) return;
  if (ev.type === 'params') { for (const k in ev.values) if (P[k]) setParam(k, ev.values[k], false); }
  else if (ev.type === 'meters') Object.assign(METERS, ev.m);
  else if (ev.type === 'audio') { if (UI.scope) scopePush(ev.il, ev.ir, ev.ol, ev.or, ev.sr); }
  else if (ev.type === 'ui' && ev.data) {
    Object.assign(UI, ev.data);
    UI.preset = UI.preset || 'Init'; showPresetName();
    refreshSlots(); applyScopeUi();
  } else if (ev.type === 'layout') { Object.assign(IO, ev); showIo(); }
});

// ---------------------------------------------------------------- formato e ordine dei canali (protocollo multicanale)
// Dentro HOMER l'ordine e' SMPTE/ITU; IN e OUT dicono in che ordine arrivano e devono uscire i canali.
const IO = { key: 'stereo', channels: 2, inOrder: 'smpte', outOrder: 'smpte',
  orders: [{ key: 'smpte', name: 'SMPTE / ITU' }, { key: 'film', name: 'Film / Pro Tools' }, { key: 'dts', name: 'DTS' }, { key: 'aac', name: 'AAC / MPEG' }] };
const ORDER_SEQ = {
  smpte: ['L R C LFE Ls Rs', 'L R C LFE Ls Rs Lrs Rrs'], film: ['L C R Ls Rs LFE', 'L C R Ls Rs Lrs Rrs LFE'],
  dts: ['L R Ls Rs C LFE', 'L R Ls Rs C LFE Lrs Rrs'], aac: ['C L R Ls Rs LFE', 'C L R Ls Rs Lrs Rrs LFE'] };
const ORDER_SHORT = { smpte: 'SMPTE', film: 'FILM', dts: 'DTS', aac: 'AAC' };
function showIo() {
  const multi = [6, 8, 12].includes(IO.channels);
  document.getElementById('ver').textContent = 'HOMER 1.0 · ' + String(IO.key || '').toUpperCase();
  const b = document.getElementById('ioBtn');
  b.textContent = multi ? `IN ${ORDER_SHORT[IO.inOrder] || 'SMPTE'} · OUT ${ORDER_SHORT[IO.outOrder] || 'SMPTE'}` : 'I/O ' + (IO.channels === 1 ? 'MONO' : IO.channels === 2 ? 'STEREO' : IO.channels + ' CH');
  b.classList.toggle('on', multi && (IO.inOrder !== 'smpte' || IO.outOrder !== 'smpte'));
  b.title = T('Multichannel format: channel order at the input and at the output (5.1, 7.1, 7.1.4)', 'Formato multicanale: ordine dei canali in ingresso e in uscita (5.1, 7.1, 7.1.4)');
}
function ioMenu(e) {
  closeMenus();
  const m = el('div', 'menu io');
  const multi = [6, 8, 12].includes(IO.channels);
  m.append(el('div', 'mh', T('Channels: ', 'Canali: ') + IO.channels + ' · ' + String(IO.key).toUpperCase()));
  if (!multi) m.append(el('div', 'mempty', T('The channel order matters with 5.1, 7.1 and 7.1.4 tracks. Mono, stereo and quad need no choice.',
    'L\'ordine dei canali conta con tracce 5.1, 7.1 e 7.1.4. Mono, stereo e quad non richiedono scelte.')));
  const seq = k => ORDER_SEQ[k][IO.channels === 6 ? 0 : 1] + (IO.channels === 12 ? ' Ltf Rtf Ltr Rtr' : '');
  const cols = el('div', 'iocols'); m.append(cols);
  for (const [side, label] of [['inOrder', T('INPUT order', 'Ordine INGRESSO')], ['outOrder', T('OUTPUT order', 'Ordine USCITA')]]) {
    const col = el('div', 'iocol'); cols.append(col);
    col.append(el('div', 'mh', label));
    for (const o of IO.orders) {
      const it = el('div', 'mi' + (IO[side] === o.key ? ' cur' : '') + (multi ? '' : ' dis'), `${IO[side] === o.key ? '● ' : ''}${o.name}<small>${multi ? seq(o.key) : ''}</small>`);
      if (multi) it.onclick = () => {
        IO[side] = o.key; showIo();
        send({ type: 'order', in: IO.inOrder, out: IO.outOrder });
        closeMenus();
      };
      col.append(it);
    }
  }
  const r = e.currentTarget.getBoundingClientRect();
  placeAt(m, r.left, r.top - 8);
  m.style.top = Math.max(6, r.top - m.offsetHeight - 6) + 'px';
}
document.getElementById('ioBtn').onclick = ioMenu;

// ---------------------------------------------------------------- scala: il rack sta sempre intero nella finestra
function fit() {
  const st = document.getElementById('stage');
  const s = Math.min(st.clientWidth / 1240, st.clientHeight / (UI.scope ? 734 : 486));
  document.getElementById('rack').style.transform = `translate(-50%, -50%) scale(${s})`;
}
window.addEventListener('resize', fit);
if (window.ResizeObserver) new ResizeObserver(fit).observe(document.getElementById('stage'));
document.addEventListener('keydown', e => {
  if (e.target.tagName === 'INPUT') return;
  if (e.key === ' ' || e.key === 'b') { e.preventDefault(); send({ type: 'begin', id: 'active' }); setParam('active', V.active > 0.5 ? 0 : 1, true); send({ type: 'end', id: 'active' }); }
});

// ---------------------------------------------------------------- unita' SCOPE (si chiude per un pannello piu' piccolo)
let SCOPE = null;
function applyScopeUi() {
  if (!SCOPE) return;
  document.getElementById('rack').classList.toggle('noscope', !UI.scope);
  document.getElementById('scopeBtn').classList.toggle('on', !!UI.scope);
  SCOPE.setView(UI.scopeView || 'spectro'); SCOPE.setSrc(UI.scopeSrc || 'out');
  fit();
}
function buildScope() {
  SCOPE = scBuild();
  const b = document.getElementById('scopeBtn');
  b.onclick = () => { UI.scope = !UI.scope; applyScopeUi(); saveUi(); };
  const sh = (sel, id) => { const e = document.getElementById(sel); e.addEventListener('mouseenter', () => showHelp(id)); e.addEventListener('mouseleave', () => showHelp(null)); };
  sh('scopeSel', 'scopeView'); sh('scopeSrc', 'scopeSrc');
  applyScopeUi();
}

function applyLang() {
  document.querySelectorAll('.mbtn').forEach((b, i) => b.title = T('Memory ', 'Memoria ') + 'ABCD'[i] + T(': saved automatically when you switch', ': si salva da sola quando passi a un\'altra'));
  document.getElementById('scopeBtn').title = T('Show or hide the HOMER SCOPE unit: stereo, waveform, spectrogram, sonogram', 'Mostra o nasconde l\'unità HOMER SCOPE: stereo, forma d\'onda, spettrogramma, sonogramma');
  document.getElementById('presetName').title = T('Presets: click for the menu, save your own', 'Preset: clic per il menu, salva i tuoi');
  const lb = document.getElementById('langBtn');
  lb.innerHTML = `<b class="${IT ? '' : 'on'}">EN</b> <b class="${IT ? 'on' : ''}">IT</b>`;
  lb.title = T('Language of help and menus', 'Lingua di aiuto e menu');
  document.documentElement.lang = IT ? 'it' : 'en';
  closeMenus(); showHelp(null); showIo();
}
async function loadLang() { const l = await store('lang'); IT = l === 'it'; applyLang(); }
document.getElementById('langBtn').onclick = () => { IT = !IT; storeSet('lang', IT ? 'it' : 'en'); applyLang(); };

build();
buildScope();
applyLang();
loadLang();
fit();
loadUserPresets();
requestAnimationFrame(frame);
