"""Generate the PokePhone design diagrams as editable SVG."""

import os

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "../../../.."))
OUT = os.path.join(ROOT, "docs/specs/pokephone-ui/diagrams")

BG = "#D9E8D9"
SURFACE = "#F8F6DF"
HEADER = "#183F3B"
PRIMARY = "#31755B"
SELECTED = "#A8D1AD"
ACCENT = "#77B39B"
SHADOW = "#B9C9B5"
BORDER = "#41675A"
TEXT = "#233B38"
MUTED = "#527165"
LIGHT = "#F3F8E9"
DANGER = "#B74E52"

FONT = "Menlo, monospace"


def head(w, h):
    return f'''<svg xmlns="http://www.w3.org/2000/svg" width="{w}" height="{h}" viewBox="0 0 {w} {h}">
<defs>
  <marker id="a" viewBox="0 0 10 10" refX="9" refY="5" markerWidth="7" markerHeight="7" orient="auto-start-reverse">
    <path d="M 0 0 L 10 5 L 0 10 z" fill="{MUTED}"/>
  </marker>
</defs>
<rect width="{w}" height="{h}" fill="{BG}"/>
<style>
  text {{ font-family: {FONT}; fill: {TEXT}; }}
  .t {{ font-size: 22px; font-weight: 700; }}
  .s {{ font-size: 15px; }}
  .m {{ font-size: 13px; fill: {MUTED}; }}
  .box {{ fill: {SURFACE}; stroke: {BORDER}; stroke-width: 2; rx: 6; }}
  .line {{ stroke: {MUTED}; stroke-width: 2; fill: none; marker-end: url(#a); }}
  .dash {{ stroke: {MUTED}; stroke-width: 2; fill: none; stroke-dasharray: 6 5; marker-end: url(#a); }}
</style>
'''


def box(x, y, w, h, title, sub="", sub2="", fill=None):
    extra = f' style="fill:{fill}"' if fill else ""
    out = f'<rect class="box" x="{x}" y="{y}" width="{w}" height="{h}"{extra}/>'
    out += f'<text class="t" x="{x + 16}" y="{y + 32}">{title}</text>'
    if sub:
        out += f'<text class="s" x="{x + 16}" y="{y + 56}">{sub}</text>'
    if sub2:
        out += f'<text class="m" x="{x + 16}" y="{y + 78}">{sub2}</text>'
    return out


def arrow(x1, y1, x2, y2, label="", lx=None, ly=None, dashed=False):
    cls = "dash" if dashed else "line"
    out = f'<line class="{cls}" x1="{x1}" y1="{y1}" x2="{x2}" y2="{y2}"/>'
    if label:
        lx = (x1 + x2) // 2 if lx is None else lx
        ly = (y1 + y2) // 2 if ly is None else ly
        out += f'<text class="m" x="{lx}" y="{ly}">{label}</text>'
    return out


def title(text, sub):
    return (f'<text class="t" x="40" y="52" font-size="28">{text}</text>'
            f'<text class="s" x="40" y="80">{sub}</text>')


def layout_grid():
    W, H = 1320, 1060
    s = head(W, H) + title("PokePhone · rejilla de composición",
                           "240 × 160 nativo · rejilla de 8 px · bandas y márgenes del sistema PokePicker")
    x0, y0, k = 60, 120, 5

    def X(v): return x0 + v * k
    def Y(v): return y0 + v * k

    s += f'<rect x="{X(0)}" y="{Y(0)}" width="{240*k}" height="{160*k}" fill="{SURFACE}" stroke="{BORDER}" stroke-width="3"/>'
    for v in range(0, 241, 8):
        s += f'<line x1="{X(v)}" y1="{Y(0)}" x2="{X(v)}" y2="{Y(160)}" stroke="{SHADOW}" stroke-width="1" opacity="0.7"/>'
    for v in range(0, 161, 8):
        s += f'<line x1="{X(0)}" y1="{Y(v)}" x2="{X(240)}" y2="{Y(v)}" stroke="{SHADOW}" stroke-width="1" opacity="0.7"/>'
    s += f'<rect x="{X(0)}" y="{Y(0)}" width="{240*k}" height="{24*k}" fill="{HEADER}" opacity="0.92"/>'
    s += f'<rect x="{X(0)}" y="{Y(144)}" width="{240*k}" height="{16*k}" fill="{HEADER}" opacity="0.92"/>'
    s += f'<text x="{X(8)}" y="{Y(16)}" fill="{LIGHT}" font-size="20">HEADER 0–23 · 24 px</text>'
    s += f'<text x="{X(8)}" y="{Y(155)}" fill="{LIGHT}" font-size="18">FOOTER 144–159 · 16 px</text>'
    for i, y in enumerate((24, 64, 104)):
        s += f'<rect x="{X(8)}" y="{Y(y)}" width="{224*k}" height="{40*k}" fill="{SELECTED if i == 0 else SURFACE}" stroke="{BORDER}" stroke-width="1"/>'
        s += f'<rect x="{X(24)}" y="{Y(y+4)}" width="{32*k}" height="{32*k}" fill="{PRIMARY}" opacity="0.30" stroke="{BORDER}" stroke-width="1"/>'
        s += f'<text x="{X(64)}" y="{Y(y+24)}" class="t">APP {i+1}</text>'
        s += f'<text x="{X(8)}" y="{Y(y+36)}" class="m">y={y} · 40 px</text>'
    s += f'<text x="{X(150)}" y="{Y(30)}" class="m">x=8 · 224 px útil</text>'
    s += f'<text x="{X(150)}" y="{Y(64)}" class="m">icono 32×32 · x=24 · y=+4</text>'
    s += f'<text x="{X(150)}" y="{Y(100)}" class="m">texto x=64 · cursor x=10 · y=+12/+16</text>'
    s += f'<line x1="{X(8)}" y1="{Y(160)}" x2="{X(8)}" y2="{Y(168)}" stroke="{DANGER}" stroke-width="2"/>'
    s += f'<line x1="{X(232)}" y1="{Y(160)}" x2="{X(232)}" y2="{Y(168)}" stroke="{DANGER}" stroke-width="2"/>'
    s += f'<text x="{X(8)}" y="{Y(176)}" class="m">margen 8</text>'
    s += f'<text x="{X(196)}" y="{Y(176)}" class="m">margen 8</text>'
    s += '</svg>'
    open(os.path.join(OUT, "layout-grid.svg"), "w").write(s)


def journey():
    W, H = 1200, 700
    s = head(W, H) + title("PokePhone · recorrido del jugador",
                           "Abrir, elegir app, ajustar HUD y volver al campo · sin callejones sin salida")
    s += box(50, 250, 210, 90, "Campo", "HUD visible")
    s += box(330, 250, 210, 90, "Menú START", "PokePhone (sin sufijo)")
    s += box(610, 250, 210, 90, "Home", "3 apps · foco")
    s += box(900, 60, 250, 100, "PokePicker", "App existente", "B raíz → Home")
    s += box(900, 250, 250, 100, "Options", "HUD + PokePills", "ON/OFF al instante")
    s += box(900, 440, 250, 100, "PokePills", "Prompt en el Home", "A cura · B cancela")

    s += arrow(260, 295, 330, 295, "START", 285, 287)
    s += arrow(540, 295, 610, 295, "PokePhone", 560, 287)
    s += arrow(715, 270, 950, 160, "A")
    s += arrow(715, 295, 950, 300, "A")
    s += arrow(715, 320, 950, 450, "A")

    s += f'<text class="m" x="50" y="560">Vuelta: B en PokePicker (raíz) → Home · SUCCESS en PokePicker → campo · B/CANCEL en Options → Home · A/B en el prompt → Home · B/START en Home → campo.</text>'
    s += f'<text class="m" x="50" y="610">El teléfono ocupa 240×160 y tapa el HUD; con START, PC o cualquier menú abierto el HUD se oculta.</text>'
    s += f'<text class="m" x="50" y="634">Options guarda en EWRAM al cambiar: sin confirmación y sin cambio de pantalla. PokePills es solo ON/OFF.</text>'
    s += f'<text class="m" x="50" y="658">El prompt de PokePills se dibuja en la ventana de mensajes del Home; B lo cierra sin cerrar el teléfono.</text>'
    s += '</svg>'
    open(os.path.join(OUT, "flow-user-journey.svg"), "w").write(s)


def states():
    W, H = 1200, 700
    s = head(W, H) + title("PokePhone · estados de UI",
                           "Máquina de estados de la pantalla y retorno al campo")
    s += box(40, 300, 210, 100, "FIELD", "campo / combate")
    s += box(400, 300, 240, 100, "PHONE_HOME", "lista · foco · scroll")
    s += box(760, 100, 260, 100, "POKEPICKER", "app existente")
    s += box(760, 330, 260, 100, "PILLS_PROMPT", "OFF/sano/0 · confirmar")
    s += box(760, 480, 260, 100, "PHONE_OPTIONS", "HUD + PokePills ON/OFF")

    s += arrow(250, 340, 400, 340, "START", 300, 332)
    s += arrow(400, 390, 250, 390, "B/START", 270, 382, dashed=True)
    s += arrow(520, 300, 760, 200, "A", 700, 235)
    s += arrow(780, 200, 640, 300, "B raíz", 700, 270)
    s += arrow(520, 340, 760, 370, "A PokePills", 660, 338)
    s += arrow(760, 400, 640, 360, "A/B", 660, 400, dashed=True)
    s += arrow(520, 400, 760, 500, "A", 700, 465)
    s += arrow(780, 500, 640, 400, "B", 700, 435)
    s += f'<path class="dash" d="M 890 100 L 890 95 L 155 95 L 155 300"/>'
    s += f'<text class="m" x="500" y="88">SUCCESS</text>'

    s += f'<text class="m" x="50" y="640">PokePicker conserva su máquina de estados; el teléfono solo cambia la salida raíz. El prompt PokePills no cierra el Home.</text>'
    s += '</svg>'
    open(os.path.join(OUT, "flow-ui-states.svg"), "w").write(s)



def options_native():
    W, H = 1320, 1160
    s = head(W, H) + title("Options · Option Plus",
                           "240 × 160 · fondo #11121F, topbar azul, panel y descripción blancos; Main filtrado a HUD + PokePills + CANCEL")
    x0, y0, k = 60, 120, 5

    def X(v): return x0 + v * k
    def Y(v): return y0 + v * k

    s += f'<rect x="{X(0)}" y="{Y(0)}" width="{240*k}" height="{160*k}" fill="#11121F" stroke="{BORDER}" stroke-width="3"/>'

    def frame_box(x, y, w, h, fill):
        s = f'<rect x="{X(x)}" y="{Y(y)}" width="{w*k}" height="{h*k}" fill="#293131"/>'
        s += f'<rect x="{X(x+1)}" y="{Y(y+1)}" width="{(w-2)*k}" height="{(h-2)*k}" fill="#8B8BCD"/>'
        s += f'<rect x="{X(x+2)}" y="{Y(y+2)}" width="{(w-4)*k}" height="{(h-4)*k}" fill="#DED5DE"/>'
        s += f'<rect x="{X(x+8)}" y="{Y(y+8)}" width="{(w-16)*k}" height="{(h-16)*k}" fill="{fill}"/>'
        return s

    # Topbar: 240x16 filled with custom palette colour 15 (#1073E6).
    s += f'<rect x="{X(0)}" y="{Y(0)}" width="{240*k}" height="{16*k}" fill="#1073E6"/>'
    s += f'<rect x="{X(8)}" y="{Y(0)}" width="{224*k}" height="{2*k}" fill="#293131"/>'
    s += f'<rect x="{X(8)}" y="{Y(14)}" width="{224*k}" height="{2*k}" fill="#4A4A6A"/>'
    s += f'<text x="{X(79)}" y="{Y(13)}" fill="#FFFFFF" font-size="20">PokePhone Options</text>'

    # Options panel 8,24 224x88 and description 8,112 224x48.
    s += frame_box(8, 24, 224, 88, "#FFFFFF")
    s += frame_box(8, 112, 224, 48, "#FFFFFF")
    s += f'<rect x="{X(16)}" y="{Y(48)}" width="{208*k}" height="{16*k}" fill="#000000" opacity="0.16"/>'
    s += f'<text x="{X(24)}" y="{Y(46)}" fill="#FFB452" font-size="20">HUD</text>'
    s += f'<text x="{X(120)}" y="{Y(46)}" fill="#FF3118" font-size="20">ON</text>'
    s += f'<text x="{X(190)}" y="{Y(46)}" fill="#4A4A4A" font-size="20">OFF</text>'
    s += f'<text x="{X(24)}" y="{Y(62)}" fill="#FFB452" font-size="20">PokePills</text>'
    s += f'<text x="{X(120)}" y="{Y(62)}" fill="#FF3118" font-size="20">ON</text>'
    s += f'<text x="{X(190)}" y="{Y(62)}" fill="#4A4A4A" font-size="20">OFF</text>'
    s += f'<text x="{X(24)}" y="{Y(78)}" fill="#FFB452" font-size="20">CANCEL</text>'
    s += f'<text x="{X(24)}" y="{Y(137)}" fill="#4A4A4A" font-size="18">ON shows the HUD counter and enables</text>'
    s += f'<text x="{X(24)}" y="{Y(151)}" fill="#4A4A4A" font-size="18">the Home app. OFF hides both.</text>'
    s += f'<text x="{X(8)}" y="{Y(180)}" class="m">Fondo #11121F · option_menu_text_custom.gbapal · topbar #1073E6 (color 15) · panel y descripción blancos.</text>'
    s += f'<text x="{X(8)}" y="{Y(190)}" class="m">Topbar 0,0 240×16 (FONT_SMALL) · panel 16,24 208×80 · HUD 24,25 · PokePills 24,41 · CANCEL 24,57 · descripción 24,121 (FONT_NORMAL).</text>'
    s += f'<text x="{X(8)}" y="{Y(200)}" class="m">Highlight WIN0 16..224 sobre la fila enfocada; marco del jugador; sin preview y sin footer de teléfono.</text>'
    s += f'<text x="{X(8)}" y="{Y(212)}" class="m">PokePills es solo ON/OFF (A/←/→): ON habilita HUD y uso; OFF oculta el HUD y deshabilita el uso. El uso vive en la app PokePills del Home.</text>'
    s += '</svg>'
    open(os.path.join(OUT, "options-native.svg"), "w").write(s)


def assets_map():
    W, H = 1200, 1180
    s = head(W, H) + title("PokePhone · mapa de assets",
                           "Qué recurso del repositorio alimenta cada región de la pantalla")
    left = [
        ("graphics/pokepicker/tiles.png", "Tileset UI · 16 colores", "Home: cabecera, fondo, filas, bordes, cursor"),
        ("graphics/ui_menu/a_button.png", "8×8", "Footer A"),
        ("graphics/ui_menu/b_button.png", "8×8", "Footer B"),
        ("graphics/fonts/latin_normal.png", "FONT_NORMAL", "Home y panel/descripción de Options"),
        ("graphics/fonts/latin_small.png", "FONT_SMALL", "Home auxiliar y topbar de Options"),
        ("graphics/interface/option_menu_text_custom.gbapal", "16 colores", "Options: naranja/rojo/gris/blanco/azul"),
        ("graphics/text_window/&lt;frame&gt;.png", "24×24", "Options: marco nativo del jugador"),
        ("graphics/battle_interface/ball_caught_indicator.png", "8×8", "Icono de pick en el HUD"),
        ("assets/icons/pokepicker.png", "32×32 · stack", "Icono de app PokePicker"),
        ("assets/icons/options@32.png", "32×32 · provisto", "Icono de app Options"),
        ("graphics/pokephone/pokepills.png", "32×32 · nuevo", "Icono de app PokePills (Home)"),
        ("assets/icons/phone@8.png", "8×8 · nuevo", "Icono de teléfono del HUD"),
        ("assets/icons/pokephone-item.png", "24×24 · nuevo", "Icono de bolsa del objeto PokePhone"),
        ("assets/icons/pokephone-overworld.png", "16×16 · nuevo", "Sprite overworld del PokePhone"),
        ("assets/hud/hud-tiles.png", "4 tiles · nuevo", "Barra, teléfono y bola"),
        ("graphics/pokephone/pill.png / pill-dim.png", "8×8 · nuevo", "PokePills: píldora normal / atenuada a 0"),
        ("graphics/pokephone/digits.png", "32×8 · nuevo", "PokePills: dígitos 0–3 en el HUD"),
        ("graphics/pokephone/pill.pal", "16 colores · nuevo", "Paleta OBJ etiquetada de píldora y dígitos"),
    ]
    for i, (a, b, c) in enumerate(left):
        y = 120 + i * 56
        s += f'<rect x="40" y="{y}" width="500" height="44" class="box"/>'
        s += f'<text class="m" x="54" y="{y+19}">{a}</text>'
        s += f'<text class="m" x="54" y="{y+36}">{b}</text>'
        s += f'<line x1="540" y1="{y+22}" x2="620" y2="{y+22}" class="line"/>'
        s += f'<text class="s" x="635" y="{y+27}">{c}</text>'
    s += f'<text class="m" x="40" y="1120">Options es Option Plus: fondo #11121F, topbar azul y paleta custom; el marco es el del jugador.</text>'
    s += f'<text class="m" x="40" y="1145">El icono de app Options está provisto; item y overworld derivan del glifo phone@8. PokePills añade su icono, pill/pill-dim/digits y paleta.</text>'
    s += '</svg>'
    open(os.path.join(OUT, "assets-map.svg"), "w").write(s)


if __name__ == "__main__":
    os.makedirs(OUT, exist_ok=True)
    layout_grid()
    options_native()
    journey()
    states()
    assets_map()
    print("diagrams written")
