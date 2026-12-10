# FCP HOMER · brand kit (09/12/2026), nello stile dei plugin FCP (BODY, DHRON, HUMAN, SHAPEZ, PRECISION):
# simbolo disegnato a sinistra, logotipo a tratto continuo arrotondato, riga di famiglia "FELICIANO CHIRIACO PLUGINS".
# Simbolo: una maschera del teatro greco (Omero) che si toglie. La meta' sinistra e' disegnata piena, la meta' destra si
# scioglie in punti sempre piu' piccoli: e' lo "smascheramento" dei suoni coperti, il lavoro di HOMER. Dalla bocca escono
# tre barre di suono. Palette da hardware vintage: Brass -> Glow (ottone e valvola accesa), pannello Alu, fondo Graphite.
# uso (da VIXER): python3 -I brand/homer/genera-brand.py ; PNG: Electron ../brand/homer/genera-png.js (da FCP-VIXER-app)
import os, sys, math; D = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, os.path.dirname(D)); from _kit import svg, icon, build, CREAM
BRASS, GLOW, ALU, INK, NIGHT, MIST = '#D9A441', '#FF7F3A', '#C9CDD1', '#17181B', '#0E0F11', '#9A9FA5'
def GR(i='hmg', x=200): return (f'<linearGradient id="{i}" gradientUnits="userSpaceOnUse" x1="0" y1="0" x2="{x}" y2="{x}"><stop offset="0" stop-color="{BRASS}"/>'
                               f'<stop offset="1" stop-color="{GLOW}"/></linearGradient>')
# contorno della maschera: meta' sinistra (fronte -> mento), la destra e' la sua immagine allo specchio (x -> 200 - x)
HALF = 'M100 30C72 30 46 36 34 46C30 96 46 150 100 176'
def _bez(t, p):  # punto di una cubica
    (x0, y0), (x1, y1), (x2, y2), (x3, y3) = p; u = 1 - t
    return (u**3 * x0 + 3 * u * u * t * x1 + 3 * u * t * t * x2 + t**3 * x3, u**3 * y0 + 3 * u * u * t * y1 + 3 * u * t * t * y2 + t**3 * y3)
def sym(c, dot=None, bar=None):  # simbolo 200 x 200
    dot = dot or c; bar = bar or (GLOW if c.startswith('url') else c)
    s = f'<g fill="none" stroke="{c}" stroke-width="13" stroke-linecap="round" stroke-linejoin="round"><path d="{HALF}"/>'
    s += '<path d="M54 84Q68 72 84 84Q68 94 54 84Z"/></g>'                       # occhio sinistro pieno
    s += ''.join(f'<circle cx="{x}" cy="83" r="{r}" fill="{dot}"/>' for x, r in ((121, 6.2), (133, 5), (144, 3.8)))  # occhio destro che si scioglie
    # meta' destra: punti lungo il contorno, sempre piu' piccoli verso il mento
    segs = [((100, 30), (128, 30), (154, 36), (166, 46)), ((166, 46), (170, 96), (154, 150), (100, 176))]
    k = 0
    for si, sg in enumerate(segs):
        for j in range(1 if si else 0, 6 if si == 0 else 9):
            t = j / (5 if si == 0 else 8); x, y = _bez(t, sg); r = max(2.2, 7.2 - k * 0.42); k += 1
            s += f'<circle cx="{x:.1f}" cy="{y:.1f}" r="{r:.1f}" fill="{dot}"/>'
    s += f'<g stroke="{bar}" stroke-width="9" stroke-linecap="round"><path d="M86 124V140M100 116V148M114 124V140"/></g>'  # la voce
    return s
def word(c):  # HOMER, tratto 24, altezza 12..148
    return (f'<g fill="none" stroke="{c}" stroke-width="24" stroke-linecap="round" stroke-linejoin="round">'
            '<path d="M12 12V148M92 12V148M12 80H92"/>'                                  # H
            '<circle cx="200" cy="80" r="68"/>'                                          # O
            '<path d="M308 148V12L368 100L428 12V148"/>'                                 # M
            '<path d="M544 12H468V148H544M468 80H532"/>'                                 # E
            '<path d="M584 148V12H630A34 34 0 0 1 630 80H584M618 80L662 148"/></g>')     # R
FAM = '<text x="14" y="200" fill="{c}" font-family="Raleway, Inter, Helvetica, Arial, sans-serif" font-weight="700" font-size="18" letter-spacing="5">FELICIANO CHIRIACO PLUGINS</text>'
def logo(c, dot, w, fam, bg=None): return svg(990, 250, f'<g transform="translate(24 25)">{sym(c, dot)}</g><g transform="translate(270 30)">{word(w)}{FAM.format(c=fam)}</g>', bg, GR())
def panel(w=CREAM):  # titolo del pannello: simbolo + scritta, senza riga di famiglia
    return svg(930, 200, f'<g>{sym("url(#hmgP)", BRASS)}</g><g transform="translate(232 20)">{word(w)}</g>', None, GR('hmgP'))
files = {
 'homer-logo-dark.svg': logo('url(#hmg)', BRASS, CREAM, MIST, INK), 'homer-logo-light.svg': logo('url(#hmg)', BRASS, INK, '#55595F', CREAM),
 'homer-logo-mono-light.svg': logo(CREAM, CREAM, CREAM, CREAM), 'homer-logo-mono-dark.svg': logo(INK, INK, INK, INK),
 'homer-symbol.svg': svg(200, 200, sym('url(#hmg)', BRASS), None, GR()),
 'homer-logo-panel.svg': panel(),
 'homer-logo-panel-engraved.svg': panel(INK),   # inciso sul pannello in alluminio della grafica
 'homer-icon.svg': icon(INK, f'<g transform="translate(222 222) scale(2.9)">{sym("url(#hmg)", BRASS)}</g>', GR()),
}
build(D, 'homer', 'FCP HOMER', files, [('Brass', BRASS, 'accento HOMER, inizio della sfumatura'), ('Glow', GLOW, 'valvola accesa, LED, barre della voce'),
  ('Alu', ALU, 'pannello frontale della grafica'), ('Ink', INK, 'fondo, icona, incisioni'), ('Night', NIGHT, 'fondo della finestra'),
  ('Mist', MIST, 'testo secondario'), ('Cream', CREAM, 'testo')],
 'Simbolo: una maschera del teatro greco (Omero) che si toglie. La meta\' sinistra e\' piena, la destra si scioglie in punti sempre piu\' piccoli: '
 'lo smascheramento dei suoni coperti, cioe\' il lavoro di HOMER. Dalla bocca escono tre barre di suono (la voce resta davanti). '
 'Logotipo HOMER a tratto continuo arrotondato come BODY, DHRON, HUMAN e PRECISION; riga di famiglia Raleway 700 maiuscola. '
 'Sfumatura Brass -> Glow (ottone e valvola accesa): HOMER ha una grafica da hardware vintage, pannello in alluminio spazzolato, manopole grandi, '
 'levette e LED. Nel pannello: homer-logo-panel-engraved.svg (inciso in Ink sull\'alluminio). Icona macOS: griglia Apple.', ink=INK)
