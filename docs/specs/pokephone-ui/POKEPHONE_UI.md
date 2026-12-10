# PokePhone — diseño visual y de jugador

**Producto:** Pokémon Modern Emerald (fork local) · GBA 240 × 160
**Alcance:** diseño del PokePhone, la app Options y el HUD.
**Estado:** especificación de diseño; la implementación vive en `src/pokephone.c`, `src/pokephone_options.c`, `src/pokephone_hud.c` y `src/pokepills.c`.
**Fecha:** 2026-12-06 · **Actualizado:** 2026-12-07 (flujo v2: app PokePills en Home con prompt propio; Options queda como toggle ON/OFF).

---

## 0. Revisión 5 — kit unificado (2026-12-09)

Esta revisión sustituye el arte, las paletas y el HUD de la v1. El layout de
las secciones siguientes sigue vigente; donde una tabla de color o de assets
contradiga esta sección, manda la revisión 5.

| Área | Runtime |
|---|---|
| Fuente | `pokephone_assets.zip` (SHA-256 `f0659ef0c2998bbfdd272d586663d7c8c9613fdd887edf91716e624affd67aac`) |
| Árbol | `graphics/pokephone/` (`README.md` + `CREDITS.md` + `source/`) |
| Paletas | **A** `interface.pal` para BG; **B** `icons.pal` para Home, HUD, item y pickup |
| Home | cuatro iconos 32 × 32 nuevos (24 × 24 centrado); **un solo banco OBJ 13** con B |
| Picker/Tutor | tileset 128 × 128 con A; layout, estados y flujo sin cambios |
| HUD | **240 × 12** visibles; 12 OBJ (7 × 32×16 + 1 × 16×16 + 4 × 8×8); barra con top 0, iconos centrados con 2 px; **un tag B**; dígitos B |
| Item/pickup | `item.png` 24 × 24 y `overworld.png` 16 × 16, B |
| Primitives | `include/pokephone_ui.h` + `src/pokephone_ui.c` (fill, chrome, panel, print, scrollbar, botones) |
| Options | pantalla nativa intacta; solo cambia su icono de acceso en Home |
| Validación | `scripts/validate-pokephone-assets.py` |

---

## 0.1 Resumen y decisiones

El PokePhone es un dispositivo del juego que se abre desde el menú START y muestra una lista de apps. La v1 incluye **PokePicker**, **PokePills**, **Tutor** y **Options** (cuatro apps; tres filas visibles y scroll para la cuarta; Options es siempre la última app). **PokePills** tiene su propia app/icono en el Home: A abre un prompt de confirmación **dentro del Home** (el teléfono no se cierra) y cura el equipo desde ahí. **Tutor** es la app de aprendizaje de movimientos: equipo 2 × 3 compacto, ficha con preview y lista alfabética del learnset completo; se detalla en `POKETUTOR_UI.md`. **Options** conserva el **Option Plus real** en modo PokePhone con la lista Main filtrada a `HUD` + `PokePills` + `CANCEL`, donde `PokePills` es un **toggle ON/OFF puro** del HUD y del uso; ya no usa píldoras.

| Decisión | Resultado |
|---|---|
| Formato | Pantalla completa 240 × 160; tapa el HUD y lo restaura al cerrar |
| Navegación | D-pad; A abre/confirma; B vuelve; START cierra; L/R pagina si hay más de 3 apps |
| Lista de apps | Vertical, sprite 32 × 32, nombre y foco; no cuadrícula |
| Apps v1 | `PokePicker`, `PokePills`, `Tutor`, `Options`; **Options es siempre la última app**; 3 filas visibles y scroll para la cuarta |
| Options | **Option Plus real** en modo PokePhone: fondo `#11121F`, topbar/panel/descripción, texto `option_menu_text_custom.gbapal`; Main filtrado a `HUD` + `PokePills` + `CANCEL`; sin preview; cambio inmediato |
| PokePills (Options) | Fila toggle ON/OFF entre `HUD` y `CANCEL`; ON habilita HUD + uso; OFF oculta el HUD y deshabilita el uso; sin confirmación ni uso aquí |
| PokePills (Home) | Segunda app con icono 32 × 32; A abre el prompt en el Home: OFF/sano/0 muestran mensaje sin consumir; dañado + píldoras pide A/B; A cura, consume 1 y `MUS_HEAL`; B cancela. 3 usos por ruta (`regionMapSectionId`); EWRAM |
| HUD | Barra 240 × 12; teléfono siempre; bola con pick activo; píldora + número (0–3) con PokePills ON; un tag B |
| HUD por defecto | Encendido; EWRAM; sin tocar la partida |
| HUD en menús | **Oculto** al abrir START, PC, mochila, equipo, resumen, PokePhone, PokePicker y cualquier otra interfaz; vuelve al cerrar |
| START | `PokePhone`, sin sufijo `+`; el indicador de pick es la bola del HUD |
| PokePicker | Conserva su UI; B en el panel raíz vuelve a Home; SUCCESS vuelve al campo |
| Assets | Sistema PokePicker para el teléfono; Option Plus para Options; icono Options provisto; sprites de item/overworld derivados del glifo del teléfono |

---

## 1. Sistema de composición

### 1.1. Rejilla del PokePhone

| Banda | y | Alto | Uso |
|---|---:|---:|---|
| Cabecera | 0 | 24 | Fondo `header`, línea de acento inferior |
| Contenido | 24 | 120 | Lista de apps: 3 filas × 40 px |
| Pie | 144 | 16 | Ayudas de botones |
| Pantalla | 0 | 160 | 240 × 160 |

- Rejilla de **8 px**; margen lateral `x = 8`; ancho útil `224 px`.
- **Todo el layout BG está alineado a tile:** cabecera 24, filas 40 en 24/64/104 y pie 144. No hay tiles parciales ni offsets de 4 px.
- Título a `x = 8`, `y = 4`, `FONT_NORMAL`, color `light`.
- El panel de Options **no** usa esta rejilla: usa la de **Option Plus** (§4).

### 1.2. Paletas

- **PokePhone UI (BG):** `graphics/pokephone/interface.pal` (A, 16 colores) para el tileset, las filas y la barra.
- **Home (OBJ):** `graphics/pokephone/icons.pal` (B) en un único banco 13 para las cuatro apps.
- **HUD, item y pickup:** la misma B; el HUD usa un único tag `POKEPHONE_HUD_PALETTE_TAG` para barra, minis, píldora y dígitos.
- **Options:** **Option Plus**. Fondo `#11121F` (`sOptionMenuBg_Pal`), texto y topbar de `graphics/interface/option_menu_text_custom.gbapal`; panel y descripción blancos; topbar azul del color 15 (`#1073E6`); marco de ventana del jugador (`graphics/text_window/<frame>.png`).

| Token PokePhone | RGB | Uso |
|---|---|---|
| background | `#DEEFDE` | Fondo de pantalla |
| surface | `#FFF7DE` | Filas |
| header | `#183939` | Cabecera y pie |
| primary | `#31735A` | Acento |
| selected | `#ADD6AD` | Fila enfocada |
| shadow | `#BDCEB5` | Rejilla y separadores |
| text | `#183939` | Texto |
| border | `#42635A` | Bordes/etiquetas |
| light | `#FFFFFF` | Texto sobre oscuro |
| danger | `#B54A52` | Peligro |
| accent | `#73B59C` | Acento secundario |

Tokens de Options (Option Plus, `option_menu_text_custom.gbapal`):

| Token Options | RGB | Índice | Uso |
|---|---|---:|---|
| options-bg | `#11121F` | BG0 | Fondo de pantalla |
| options-topbar | `#1073E6` | 15 | Relleno de la topbar |
| options-white | `#FFFFFF` | 1 | Interior del panel y de la descripción |
| options-orange | `#FFB452` | 5 | Etiquetas (`HUD`, `CANCEL`) |
| options-red | `#FF3118` | 8 | Valor activo |
| options-gray | `#4A4A4A` | 2 | Valor inactivo y descripción |
| options-frame | marco del jugador | — | `graphics/text_window/<frame>.png` |

### 1.3. Tipografía

- `FONT_NORMAL` en Home, en el panel de Options y en la descripción.
- `FONT_SMALL` en la topbar de Options y en etiquetas auxiliares.
- Sin fuentes nuevas ni texto prerenderizado.

### 1.4. Foco

- Home: relleno `selected` **y** cursor; nunca solo color.
- Options: resaltado nativo de fila (`WIN0` + darken sobre BG0) y descripción sincronizada con el foco, como en Option Plus.

---

## 2. Recorrido del jugador

![Recorrido](diagrams/flow-user-journey.svg)

1. El jugador recoge el PokePhone en su habitación; aparece `PokePhone` en START.
2. START → PokePhone: el teléfono se abre a pantalla completa y tapa el HUD.
3. Home: lista de apps; A abre la app enfocada.
4. PokePicker: se configura y activa; B en la raíz vuelve a Home; SUCCESS vuelve al campo.
5. Options: `HUD` se cambia con A o ←/→; se aplica al instante; B o `CANCEL` vuelven a Home. `PokePills` es solo ON/OFF (A, ← o →): ON habilita el HUD y el uso; OFF oculta el HUD y lo deshabilita. Antes de abrir, el teléfono destruye el HUD; `gMain.savedCallback` apunta a `CB2_OpenPokePhone`.
6. PokePills (Home): A sobre la segunda app abre un prompt en la ventana de mensajes del Home (el Home sigue abierto). OFF/sano/0 muestran un mensaje y no consumen; dañado + píldoras pide A/B; A cura, consume 1 y suena `MUS_HEAL`; B cierra el prompt sin cerrar el teléfono. Al salir al campo, el HUD muestra el contador actualizado.
7. B o START en Home cierran el teléfono y devuelven al campo; el HUD vuelve si no hay otro menú abierto.

```mermaid
flowchart TD
  FIELD[Campo] -->|START| SM[Menú START]
  SM -->|PokePhone| HOME[Home PokePhone]
  HOME -->|A PokePicker| PP[PokePicker]
  HOME -->|A PokePills| PROMPT[Prompt en el Home]
  HOME -->|A Options| OPT[Option Plus]
  PP -->|B en panel raíz| HOME
  PP -->|SUCCESS| FIELD
  OPT -->|A / ← → HUD| OPT
  OPT -->|A / ← → PokePills ON/OFF| OPT
  OPT -->|B / CANCEL| HOME
  PROMPT -->|A dañado: cura y consume| HOME
  PROMPT -->|B cancela| HOME
  PROMPT -->|OFF / sano / 0: mensaje| HOME
  HOME -->|B / START| FIELD
```

---

## 3. Home

![Home](previews/01-home.png)
![Home foco Options](previews/02-home-focus-options.png)
![Home 4×](previews/01-home@4x.png)

### 3.1. Coordenadas

| Región | x | y | w | h |
|---|---:|---:|---:|---:|
| Cabecera | 0 | 0 | 240 | 24 |
| Fila 1 | 8 | 24 | 224 | 40 |
| Fila 2 | 8 | 64 | 224 | 40 |
| Fila 3 | 8 | 104 | 224 | 40 |
| Scrollbar (si >3 apps) | 234 | 24 | 3 | 120 |
| Pie | 0 | 144 | 240 | 16 |

Fila:

| Elemento | x | y | Tamaño |
|---|---:|---:|---:|
| Cursor | 10 | fila + 16 | 8 × 8 |
| Icono de app | 24 | fila + 4 | 32 × 32 |
| Nombre | 64 | fila + 12 | `FONT_NORMAL` |
| Separador inferior | 8 | fila + 39 | 224 × 1 |

- Las filas son de 5 tiles (40 px) y empiezan en 24/64/104; el separador cae en el último tile de cada fila. El icono y el texto se centran dentro de la banda alineada.

- Icono de PokePicker: sprite 32 × 32 del stack de PokePicker.
- Icono de Options: **asset provisto** (`assets/icons/options@32.png` + `options.pal`), sin regenerarlo.
- Icono de PokePills: nuevo 32 × 32 (`assets/icons/pokepills@32.png` + `pokepills.pal`), banco OBJ 15, mismo lenguaje frame/fondo que Options con una cápsula.
- Icono de Tutor: disco TM/MO + flecha verde, 32 × 32, banco OBJ 12; el resto de bancos 13/14/15 se mantienen. Snapshot/restore 12–15.
- Orden: `PokePicker` → `PokePills` → `Tutor` → `Options`; **Options siempre la última**. 3 filas visibles; L/R o el scroll de D-pad alcanza la cuarta.
- Sin badges, sin sufijo `+`.
- Lista vacía: `No apps installed.` (solo defensivo).
- Capturas runtime de la build final en `docs/screenshots/poketutor/`; el diseño detallado del Tutor está en `POKETUTOR_UI.md`.

### 3.2. Prompt de PokePills en el Home

A sobre `PokePills` abre un prompt en la **ventana de mensajes del Home** (banda del pie, paleta message-box 15); el Home no se cierra.

| Estado | Mensaje | A | B |
|---|---|---|---|
| OFF | `PokePills are OFF. Turn them on in Options.` | cierra | cierra |
| Sano | `Party is healthy.` | cierra | cierra |
| 0 píldoras | `No PokePills left.` | cierra | cierra |
| Dañado + píldoras | `Use a PokePill? A YES B NO` | `HealPlayerParty()`, consume 1, `MUS_HEAL`, vuelve a Home | cancela |

- El pie de navegación (`OPEN`/`CLOSE`) se sustituye por el mensaje mientras el prompt está activo; A/B se capturan antes de la navegación.
- B cierra el prompt, **no** el teléfono. Al usar con éxito se vuelve a Home; el contador del HUD se actualiza al cerrar el teléfono.
- `PokePills_TryUse` lleva además una comprobación defensiva de `gPokePillsEnabled`; OFF nunca consume.

### 3.3. Controles

| Botón | Acción |
|---|---|
| ↑ / ↓ | Mover el foco |
| A | Abrir la app (PokePills abre el prompt) |
| B | Cerrar el PokePhone (o el prompt de PokePills si está abierto) |
| START | Cerrar el PokePhone |
| L / R | Página de 3 (solo si hay más de 3 apps) |

---

## 4. Options — Option Plus real

![Options ON](previews/03-options-on.png)
![Options OFF](previews/04-options-off.png)

Options abre el **Option Plus real** en modo PokePhone: la misma pantalla del menú Option Plus (`src/options_plus_menu.c`), con la lista **Main filtrada a `HUD`, `PokePills` y `CANCEL`** y sin preview. No es el panel azul/vanilla anterior.

### 4.1. Layout

| Región | x | y | w | h |
|---|---:|---:|---:|---:|
| Fondo | 0 | 0 | 240 | 160 |
| Topbar | 0 | 0 | 240 | 16 |
| Panel | 16 | 24 | 208 | 80 |
| Etiqueta `HUD` | 24 | 25 | — | — |
| Valor `ON` | 120 | 24 | — | — |
| Valor `OFF` | 214 − ancho | 24 | — | — |
| Etiqueta `PokePills` | 24 | 41 | — | — |
| Valor `ON` / `OFF` | 120 / 214 − ancho | 40 | — | — |
| `CANCEL` | 24 | 57 | — | — |
| Descripción | 16 | 120 | 208 | 32 |

- **Fondo:** `#11121F` (`sOptionMenuBg_Pal`, `RGB(17, 18, 31)`).
- **Topbar:** ventana de 240 × 16 rellena con el color 15 de `option_menu_text_custom.gbapal` (`#1073E6`); texto `PokePhone Options` en `FONT_SMALL`, blanco con sombra gris. Sin pistas L/R: no hay otras páginas.
- **Panel y descripción:** interior blanco (`PIXEL_FILL(1)`), `FONT_NORMAL`.
- **Etiquetas:** `#FFB452` (índice 5). **Valor activo:** `#FF3118` (índice 8). **Inactivo:** `#4A4A4A` (índice 2). **Descripción:** `#4A4A4A`.
- **Marco:** el del jugador, `graphics/text_window/<frame>.png`; Option Plus lo dibuja en BG1 alrededor de topbar, panel y descripción.
- **Foco:** fila resaltada con la ventana hardware `WIN0` + darken sobre BG0, como Option Plus (`WIN_RANGE(16, 224)` y la fila del cursor). Filas de 16 px; todas las coordenadas de panel son múltiplos de 8.
- Sin preview, sin footer de teléfono, sin `CHECK`.
- **Fuente:** `FONT_NORMAL` en panel y descripción; `FONT_SMALL` en topbar.

### 4.2. Comportamiento

- Tres filas: `HUD`, `PokePills` y `CANCEL`. El Option Plus normal conserva sus 18 filas y `tx_rac_menu.c` no se toca.
- `HUD` y `PokePills` son independientes. ←/→ alterna el valor enfocado y aplica **al instante**; A sobre `HUD` o `PokePills` también alterna.
- ON: `ON` en rojo, `OFF` en gris. OFF: `ON` en gris, `OFF` en rojo.
- No hay check: el valor activo es el indicador.
- **PokePills es solo ON/OFF.** No usa píldoras ni abre confirmación en Options. ON habilita el contador del HUD y la app del Home; OFF oculta el contador y deshabilita el uso (la app muestra el mensaje OFF).
- La descripción explica el toggle: `ON shows the HUD counter and enables the Home app. OFF hides both.`
- El estado vive en **EWRAM**: `gPokePillsEnabled` (ON por defecto) y `gPokePillsRemaining` (3). No se escribe en la partida. `sOptions` guarda el estado de la sesión.
- **Ruta:** `gMapHeader.regionMapSectionId`. Cambiar de sección repone 3 píldoras; una casa u otro mapa de la misma sección no.
- B o `CANCEL` vuelven a **Home** del PokePhone. `Task_OptionMenuSave` → fade → `SetMainCallback2(gMain.savedCallback)`.
- El teléfono fija `gMain.savedCallback = CB2_OpenPokePhone` antes de lanzar Option Plus.
- **El HUD se destruye antes de abrir Options**; no se dibuja encima ni se recrea hasta volver al campo.
- No se toca `tx_rac_menu.c` ni el Option Plus fuera del modo PokePhone.

### 4.3. Controles

| Botón | Acción |
|---|---|
| ↑ / ↓ | Mover entre `HUD`, `PokePills` y `CANCEL`; la descripción sigue al foco |
| A / ← / → | Alternar el valor enfocado (`HUD` o `PokePills` ON/OFF) |
| B / `CANCEL` | Guardar en EWRAM y volver a Home |

---

## 5. HUD

![HUD en combate](previews/05-hud-battle-pick.png)
![START abierto: HUD oculto](previews/06-field-start-hidden.png)
![HUD 4×](previews/07-hud-strip@4x.png)

### 5.1. Anatomía

| Región | x | y | w | h |
|---|---:|---:|---:|---:|
| Barra | 0 | 0 | 240 | 8 |
| Teléfono | 2 | 0 | 8 | 8 |
| Bola (pick activo) | 14 | 0 | 8 | 8 |
| Píldora PokePills | 26 | 0 | 8 | 8 |
| Número PokePills | 34 | 0 | 8 | 8 |

- Barra clara: `surface` con línea inferior `shadow`.
- Teléfono siempre; bola solo con pick activo (`ONCE` o `PERSISTENT`).
- Una sola píldora + un número (3→2→1→0), no tres iconos. Píldora normal para 1–3 y variante atenuada a 0; el dígito es el contador restante.
- La píldora y el número solo se dibujan con el HUD visible **y** `gPokePillsEnabled`. OFF oculta ambos.
- Actualización solo al cambiar el estado. 12 OAM: 7×32×8, 1×16×8, 4×8×8. 38 tiles de presupuesto (la implementación asigna 34 porque las animaciones de 1 tile reutilizan su ranura). Dos paletas OBJ etiquetadas: HUD y PokePills.
- El HUD no se dibuja en menús; no compite con cajas de texto ni con el START.

### 5.2. Visibilidad

| Contexto | HUD |
|---|---|
| Campo sin menús | Sí |
| Combate | Sí |
| Menú START | **No**; se oculta al abrirlo |
| PC, mochila, equipo, resumen | **No**; cualquier menú lo oculta |
| PokePhone / PokePicker | **No** |
| Intro, transiciones, guardado | **No** |
| HUD apagado | No; el campo recupera los 160 px |

- **Regla:** el HUD solo se dibuja cuando el jugador tiene control de campo sin ninguna interfaz abierta, o durante el combate. Al abrir START, PC, mochila, equipo, resumen, PokePhone o cualquier otro menú, el HUD se oculta; al cerrarlo, vuelve.
- Esto elimina el conflicto de z-order con el menú START: el HUD nunca se dibuja por encima de una interfaz.
- El `06-field-start-hidden.png` muestra el campo con START abierto y **sin** barra.
- El `05-hud-battle-pick.png` muestra la barra en combate.
- El `07-hud-strip@4x.png` es la anatomía de la barra; no es una pantalla de juego.

### 5.3. Estado y persistencia

- HUD por defecto **ON**; PokePills por defecto **ON**.
- `EWRAM`; no se toca el guardado. PokePills guarda el flag, las 3 píldoras y la sección actual; no hay campo nuevo en SaveBlock.
- Sobrevive a mapas, combates y carga de partida dentro de la sesión.
- Vuelve a ON y 3 píldoras al reiniciar la consola. Al cargar partida, `PokePills_Init()` repone ON/3 y la sección actual.
- Cambiar de `regionMapSectionId` repone 3 píldoras y actualiza el HUD; una casa en la misma sección no.

### 5.4. Variante

La barra clara es la decisión (pack HUD y paleta PokePicker). La variante oscura de capturas antiguas se obtiene con el tile `header` + línea `accent`; el layout no cambia.

---

## 6. Integración con PokePicker

- El menú START muestra `PokePhone`; la entrada directa `PokePicker` desaparece.
- No hay sufijo `+`: el indicador es la bola del HUD, visible solo sin menús.
- PokePicker conserva su UI y su estado de sesión.
- **B en el panel raíz** vuelve a Home del PokePhone.
- **SUCCESS** (cualquier tecla) cierra el teléfono y vuelve al campo.
- Al volver al campo, el HUD aparece si no hay otro menú abierto.

---

## 7. Assets

### 7.1. Reutilizados

| Asset | Ruta | Tamaño | Uso |
|---|---|---|---|
| Tileset Home | `graphics/pokephone/tiles.png` + `interface.pal` | 128 × 128 | Cabecera, fondo, filas, cursor |
| Botón A/B | `graphics/ui_menu/a_button.png`, `b_button.png` | 8 × 8 | Pie |
| Fuente normal | `graphics/fonts/latin_normal.png` | 256 × 512 | Home, panel y descripción de Options |
| Fuente small | `graphics/fonts/latin_small.png` | 256 × 512 | Etiquetas y topbar de Options |
| Paleta Option Plus | `graphics/interface/option_menu_text_custom.gbapal` | 16 colores | Topbar azul, etiquetas, valores y descripción |
| Fondo Option Plus | `sOptionMenuBg_Pal` en `src/options_plus_menu.c` | 1 color | Fondo `#11121F` |
| Marco nativo | `graphics/text_window/<frame>.png` | 24 × 24 | Topbar, panel y descripción de Options |
| Bola | `graphics/battle_interface/ball_caught_indicator.png` | 8 × 8 | Bola del HUD |

### 7.2. Provistos / nuevos

| Asset | Ruta | Tamaño | Origen |
|---|---|---|---|
| Icono Options | `assets/icons/options@32.png` + `options.pal` | 32 × 32 | **Provisto por el proyecto** (`~/Downloads/options-icon/options.png`); no se regenera |
| Icono PokePicker | `assets/icons/pokepicker.png` + `.pal` | 32 × 32 | Stack de PokePicker |
| Icono teléfono | `assets/icons/phone@8.png` | 8 × 8 | Nuevo, paleta UI |
| Icono de bolsa PokePhone | `assets/icons/pokephone-item.png` | 24 × 24 | Nuevo, escala 3× del glifo `phone@8` |
| Sprite overworld | `assets/icons/pokephone-overworld.png` | 16 × 16 | Nuevo, escala 2× del glifo `phone@8` |
| Preview overworld 2× | `assets/icons/pokephone-overworld@2x.png` | 32 × 32 | Copia nearest 2× del sprite 16 × 16 |
| Paleta de sprites | `assets/icons/pokephone-sprites.pal` | 16 colores | Copia de `tiles.pal`; mismos índices |
| Tiles HUD | `assets/hud/hud-tiles.png` | 32 × 8 (4 tiles) | Nuevo, paleta UI |
| Paleta HUD | `assets/hud/hud.pal` | 16 colores | Copia de `tiles.pal` |
| Strip HUD | `assets/hud/preview-on-*.png` | 240 × 8 | Composición del HUD |
| Píldora normal / atenuada | `graphics/pokephone/pill.png`, `pill-dim.png` | 8 × 8 | Nuevo, desde el pack `pill-assets` (mockups) |
| Dígitos PokePills | `graphics/pokephone/digits.png` | 32 × 8 (4 glyphs) | Nuevo, fuente 5×7 en la paleta PokePills |
| Paleta PokePills | `graphics/pokephone/pill.pal` | 16 colores | Nueva, OBJ tag 30009 |
| Icono PokePills (Home) | `graphics/pokephone/pokepills.png` + `pokepills.pal` (`assets/icons/pokepills@32.png` + `.pal`) | 32 × 32 | Nuevo, frame/fondo + cápsula con la paleta de la píldora; banco OBJ 15 |

- Options **no** usa el icono grande en su pantalla; el icono provisto es el de la lista de apps.
- El icono provisto conserva su propia paleta (`options.pal`).
- Option Plus usa el fondo `#11121F`, la paleta `option_menu_text_custom.gbapal` y el marco del jugador; el azul de la topbar es el color 15 de esa paleta.
- Los sprites de item y overworld se derivan por escala nearest del glifo `phone@8`, sin arte externo.
- PokePills se reconstruyó desde el pack `pill-assets` (mockups) como sprites 8×8 limpios y una paleta de 16 colores; el pack original no se usa directamente en el juego.

---

## 8. Previews y diagramas

### 8.1. Previews

| Archivo | Estado |
|---|---|
| `01-home.png` / `@4x` | Home con 3 apps; foco PokePicker; icono PokePills nuevo |
| `02-home-focus-options.png` / `@4x` | Home, foco Options |
| `03-options-on.png` / `@4x` | Option Plus en modo PokePhone, `HUD ON` y `PokePills ON`; foco en PokePills (solo toggle) |
| `04-options-off.png` / `@4x` | `HUD OFF` y `PokePills OFF`; foco en PokePills y descripción OFF |
| `05-hud-battle-pick.png` / `@4x` | HUD en combate; teléfono + bola + píldora + 3 |
| `06-field-start-hidden.png` / `@4x` | START abierto; HUD oculto (regla) |
| `07-hud-strip.png` / `@4x` | Anatomía de la barra; 240 × 8 y 960 × 32, con píldora + número |
| `08-home-pokepills-prompt.png` / `@4x` | Prompt `Use a PokePill?` en la ventana de mensajes del Home (PokePills enfocada) |
| `overview.png` | Contacto 2 × 3 con las seis pantallas |

- 1× = 240 × 160; `@4x` = 960 × 640 nearest.
- `06` parte de una captura real del proyecto; conserva la entrada `PokePicker` del START de la build de referencia. En el producto final la entrada es `PokePhone`.
- La captura de combate conserva el atajo `Run? L+R+0`, ajeno al HUD.
- No hay captura de PC; la regla de ocultar cubre PC, mochila, equipo y resumen.

### 8.2. Referencias

- `assets/reference/start-menu.png`: campo con START, captura del proyecto.
- `assets/reference/pick-evidence.png`: combate con Pikachu, captura del proyecto.
- `assets/reference/pick-success.png`: pantalla SUCCESS de PokePicker.
- `assets/icons/pokepicker.png` + `pokepicker.pal`: icono de app del stack.
- `assets/icons/options@32.png` + `options.pal`: icono provisto.
- `assets/icons/pokepills@32.png` + `pokepills.pal`: icono PokePills del Home (generado por `tools/pills.py`).
- `assets/icons/pokephone-item.png`, `pokephone-overworld.png` + `@2x`, `pokephone-sprites.pal`: sprites de item/overworld derivados de `phone@8`.

### 8.3. Diagramas

| Archivo | Contenido |
|---|---|
| `diagrams/layout-grid.svg` | Rejilla del Home: bandas, filas y márgenes |
| `diagrams/options-native.svg` | Option Plus: fondo, topbar, panel (HUD/PokePills/CANCEL), descripción y valores |
| `diagrams/flow-user-journey.svg` | Recorrido del jugador |
| `diagrams/flow-ui-states.svg` | Estados y transiciones |
| `diagrams/assets-map.svg` | Asset → región de pantalla (incluye píldora/dígitos/paleta) |

---

## 9. Copy deck

| Contexto | Texto |
|---|---|
| START | `PokePhone` |
| Home · título | `PokePhone` |
| Home · apps | `PokePicker`, `Options`, `PokePills` |
| Home · pie | `OPEN` / `CLOSE` |
| Home · vacío | `No apps installed.` |
| PokePills · prompt OFF | `PokePills are OFF. Turn them on in Options.` |
| PokePills · prompt sano | `Party is healthy. A/B close` |
| PokePills · prompt 0 | `No PokePills left. A/B close` |
| PokePills · prompt confirmar | `Use a PokePill? A YES B NO` |
| Options · topbar | `PokePhone Options` |
| Options · filas | `HUD`, `PokePills`, `CANCEL` |
| Options · valores | `ON` / `OFF` |
| Options · descripción HUD ON | `Show the PokePhone HUD.` |
| Options · descripción HUD OFF | `Hide the PokePhone HUD.` |
| Options · descripción PokePills ON | `ON shows the HUD counter and enables the Home app. OFF hides both.` |
| Options · descripción PokePills OFF | `OFF hides the HUD and disables it. Turn it on to use the Home app.` |

Todo el copy vive en un módulo de textos; no se hardcodea en la lógica. Inglés ahora, preparado para español.

---

## 10. Accesibilidad y legibilidad

- Home: contraste `text` sobre `surface`, `light` sobre `header`.
- Options: etiquetas naranjas y valor activo rojo sobre panel blanco; el foco se refuerza con el resaltado de fila y la descripción, no solo con color.
- Iconos a 1×; sin escalado.
- El HUD no se dibuja en menús; no compite con cajas de texto ni con el START.

---

## 11. Casos límite

| Caso | Comportamiento |
|---|---|
| START abierto | HUD oculto; vuelve al cerrar |
| PC / mochila / equipo / resumen | HUD oculto; vuelve al cerrar |
| PokePhone / PokePicker | HUD oculto |
| HUD OFF | Sin barra en campo y combate |
| Pick activo | Bola en el HUD cuando es visible; oculta con menús |
| Pick consumido | La bola desaparece al consumirse el ONCE |
| Options OFF | `ON` gris, `OFF` rojo |
| HUD antes de Options | Destruido; no se dibuja sobre Option Plus |
| Salida de Options | B/`CANCEL` guardan EWRAM y vuelven a Home vía `savedCallback` |
| Prompt PokePills | A/B lo cierran; B no cierra el teléfono |
| Uso con PokePills OFF | Mensaje OFF; `TryUse` también lo rechaza; no consume |
| Uso con equipo sano / 0 | Mensaje; no consume |
| 4.ª app | Scroll y scrollbar; no cambia el layout |
| Guardar/cargar | El HUD se reconstruye; el ajuste EWRAM se mantiene |
| Reinicio | HUD vuelve a ON |

---

## 12. Criterios de aceptación

**Visuales**

- [ ] Home 240 × 160, rejilla de 8 px, cabecera 24 y pie 16.
- [ ] Home con la paleta PokePicker; Options con Option Plus (`#11121F`, topbar azul, panel y descripción blancos, marco del jugador).
- [ ] Home con 3 apps (PokePicker/Options/PokePills) y el icono PokePills 32 × 32 en la tercera fila.
- [ ] Options sin preview y con valores rojo/gris; `HUD` + `PokePills` + `CANCEL`; descripción sincronizada; PokePills solo ON/OFF.
- [ ] Icono de Options provisto, no generado; icono PokePills nuevo desde la paleta de la píldora.
- [ ] HUD de 240 × 12 con teléfono, bola, píldora y número 0–3.
- [ ] PokePills normal 1–3 y atenuada a 0; número legible a 1×/4×.
- [ ] Texto sin recortes; copy centralizado.

**De jugador**

- [ ] Abrir el teléfono en ≤ 2 entradas; alternar HUD en ≤ 3.
- [ ] HUD oculto con START, PC y cualquier menú; visible en campo sin menús y en combate.
- [ ] La bola aparece y desaparece con el pick.
- [ ] PokePills cura HP/PP/estado, consume 1, no consume si el equipo está sano o quedan 0, y repone 3 al cambiar de `regionMapSectionId`.
- [ ] PokePills ON/OFF oculta/muestra el contador del HUD y habilita/deshabilita el uso; OFF nunca consume.
- [ ] La app PokePills del Home abre el prompt sin cerrar el teléfono; B solo cierra el prompt.
- [ ] Options aplica al instante y B/`CANCEL` vuelven a Home; el HUD se destruye antes de abrirlo.
- [ ] El HUD vuelve a ON al reiniciar; no toca el guardado (PokePills también EWRAM).
- [ ] B en la raíz de PokePicker vuelve a Home; SUCCESS vuelve al campo.

---

## 13. Fuera de alcance

- Implementación, código, ramas, commits y ROM.
- Apps adicionales más allá de PokePicker, Options y PokePills.
- Cambios internos de PokePicker más allá de entrada y retorno.
- Formato de guardado.
- Localización distinta del inglés.

---

## 14. Reproducir el paquete

```bash
cd docs/specs/pokephone-ui
python3 tools/pills.py      # píldora/dígitos/paleta + icono Home PokePills (docs y graphics/pokephone)
python3 tools/assets.py     # teléfono, sprites de item/overworld, tiles y strips del HUD
python3 tools/compose.py    # previews 240×160 y @4x
python3 tools/diagrams.py   # SVG
```

Requiere ImageMagick (`magick`) y Python 3. No hay dependencias de Python. Los iconos y tiles se exportan como PNG indexado; los previews de pantalla en color.

---

## 15. Referencias

- `docs/specs/pokepicker-ui-design.md` (§3.1 sistema de diseño, §4 assets).
- `src/options_plus_menu.c` (Option Plus: layout, paleta custom, topbar, panel, descripción y guardado).
- `src/option_menu.c` (entrada; deriva a Option Plus con `useOptionPlusMenu`).
- `graphics/interface/option_menu_text_custom.gbapal`, `graphics/text_window/<frame>.png`.
- `graphics/fonts/latin_normal.png`, `latin_small.png`.
- `src/start_menu.c`, `src/menu.c` (START en la fila 1).
- PokePicker en Docmost: flujo y `sprite.zip`.
- Icono de Options provisto: `~/Downloads/options-icon/options.png` + `options.pal`.
