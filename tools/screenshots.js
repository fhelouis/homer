// FCP HOMER - schermate dell'interfaccia per sito, Factory e annunci (IT ed EN), con segnale finto.
// Uso (dal Terminale): <Electron> tools/screenshots.js <cartella di uscita>
// Copyright (C) 2026 Feliciano Chiriaco - AGPL-3.0-only
const { app, BrowserWindow } = require('electron');
const path = require('path'), fs = require('fs');
const out = path.resolve(process.argv[process.argv.length - 1]);
const LANGS = (process.env.HOMER_LANGS || 'en').split(',');  // una lingua per avvio: HOMER_LANGS=it
// HOMER_SHOTS=main,stereo,wave,sono,io,presets,email,about,help,small (predefinito main): una schermata per voce
const SHOTS = (process.env.HOMER_SHOTS || 'main').split(',');
const STATE = {
  main: '',
  stereo: "SCOPE.setView('stereo');",
  wave: "SCOPE.setView('wave');",
  sono: "SCOPE.setView('sono');",
  io: "H._emit({type:'layout', key:'5.1', channels:6, inOrder:'film', outOrder:'smpte'}); document.getElementById('ioBtn').click();",
  presets: "document.getElementById('presetName').click();",
  email: "showEmailGate({cancelable:true});",
  about: "showAbout();",
  help: "showHelp('process'); document.querySelectorAll('.knob')[4]?.classList.add('hover');",
  small: "UI.scope=false; applyScopeUi();",
};
const ui = 'file://' + path.join(__dirname, '..', 'ui', 'index.html');
const wait = ms => new Promise(r => setTimeout(r, ms));
const anim = `(async () => {
  const P = { process: 6, tune: 4200, bass: 3.5, bassComp: 3, intensity: 5.5, lcFreq: 5000, expander: 8, drive: 0 };
  for (const k in P) setParam(k, P[k], false);
  document.getElementById('presetName').textContent = 'Mix Clarity';
  const sr = 48000; let ph = 0, b = [0,0,0,0,0,0,0];
  const pink = () => { const w = Math.random()*2-1; b[0]=.99886*b[0]+w*.0555179; b[1]=.99332*b[1]+w*.0750759; b[2]=.969*b[2]+w*.153852; b[3]=.8665*b[3]+w*.3104856; b[4]=.55*b[4]+w*.5329522; b[5]=-.7616*b[5]-w*.016898; const p=b[0]+b[1]+b[2]+b[3]+b[4]+b[5]+b[6]+w*.5362; b[6]=w*.115926; return p*.11; };
  const enc = a => { const u = new Uint8Array(a.buffer); let s=''; for (let i=0;i<u.length;i++) s+=String.fromCharCode(u[i]); return btoa(s); };
  for (let t = 0; t < 90; t++) {
    const n = 1600, il = new Float32Array(n), ir = new Float32Array(n), ol = new Float32Array(n), or = new Float32Array(n);
    for (let i = 0; i < n; i++) { ph += 2*Math.PI*110/sr; const env = 0.6+0.4*Math.sin(t/6); const x = pink()*env + 0.25*Math.sin(ph)*env, y = pink()*env + 0.25*Math.sin(ph)*env;
      il[i]=x; ir[i]=0.8*y+0.2*x; ol[i]=x*1.05; or[i]=y*1.05; }
    H._emit({ type: 'audio', sr, il: enc(il), ir: enc(ir), ol: enc(ol), or: enc(or) });
    const lv = -14 + 4*Math.sin(t/5);
    H._emit({ type: 'meters', m: { inPeakDb: lv-1, outPeakDb: lv, outRmsDb: lv-8, bassGrDb: -2.1, essDb: -1.2, corr: 0.62, widthScale: 1, matchDb: -1.4,
      wBass: 1.05, wMid: 0.92, wHi: 1.08, wAir: 1.12, overload: false, locked: false } });
    await new Promise(r => setTimeout(r, 33));
  }
})()`;
app.whenReady().then(async () => {
  fs.mkdirSync(out, { recursive: true });
  for (const lang of LANGS) {
    const w = new BrowserWindow({ width: 1116, height: 661, useContentSize: true, show: false, backgroundColor: '#141414', webPreferences: { offscreen: false } });
    await w.loadURL(ui);
    await w.webContents.executeJavaScript(`localStorage.setItem('homer.email','demo@example.com'); localStorage.setItem('homer.lang','${lang}'); sessionStorage.setItem('homer.nag','1'); localStorage.setItem('homer.ui', JSON.stringify({scope:true, scopeView:'spectro', scopeSrc:'out'}));`);
    await new Promise(r => { w.webContents.once('did-finish-load', r); w.webContents.reload(); });
    await wait(800);
    await w.webContents.executeJavaScript(anim);
    await wait(3600);
    for (const sh of SHOTS) {
      w.setContentSize(1116, sh === 'small' ? 438 : 661); await wait(300);
      if (STATE[sh]) { await w.webContents.executeJavaScript(STATE[sh] + ' void 0'); await w.webContents.executeJavaScript(anim); await wait(sh === 'main' ? 0 : 3300); }
      const img = await w.webContents.capturePage();
      fs.writeFileSync(path.join(out, sh === 'main' ? `homer-window-${lang}.jpg` : `homer-${sh}-${lang}.jpg`), img.toJPEG(88));
      await w.webContents.executeJavaScript("closeMenus && closeMenus(); document.querySelectorAll('.ovl').forEach(o => o.remove()); SCOPE.setView('spectro'); UI.scope=true; applyScopeUi(); void 0");
    }
    await w.webContents.executeJavaScript(`localStorage.clear(); sessionStorage.clear();`);
    w.destroy();
  }
  app.quit();
});
