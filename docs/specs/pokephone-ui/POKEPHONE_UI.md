# PokePhone — diseño visual y de jugador

**Producto:** Pokémon Modern Emerald (fork local) · GBA 240 × 160
**Alcance:** diseño del PokePhone, la app Options y el HUD.
**Estado:** especificación de diseño; la implementación vive en `src/pokephone.c`, `src/pokephone_options.c` y `src/pokephone_hud.c`.
**Fecha:** 2026-12-06 · **Actualizado:** 2026-12-07 (Home tile-aligned: filas de 40 px en 24/64/104).

---

## 0. Resumen y decisiones

El PokePhone es un dispositivo del juego que se abre desde el menú START y muestra una lista de apps. La v1 incluye **PokePicker** (la app existente) y **Options**. PokePills se reserva como tercera fila. Options es el **Option Plus real** en modo PokePhone: topbar, panel y descripción del menú Option Plus, con la lista Main filtrada a `HUD` + `CANCEL` y sin preview.

| Decisión | Resultado |
|---|---|
| Formato | Pantalla completa 240 × 160; tapa el HUD y lo restaura al cerrar |
| Navegación | D-pad; A abre/confirma; B vuelve; START cierra; L/R pagina si hay más de 3 apps |
| Lista de apps | Vertical, sprite 32 × 32, nombre y foco; no cuadrícula |
| Apps v1 | `PokePicker`, `Options`; tercera fila libre para PokePills |
| Options | **Option Plus real** en modo PokePhone: fondo `#11121F`, topbar/panel/descripción, texto `option_menu_text_custom.gbapal`; Main filtrado a `HUD` + `CANCEL`; sin preview; cambio inmediato |
| HUD | Barra 240 × 8; teléfono siempre; bola con pick activo; sin números |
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

- **PokePhone Home y HUD:** `graphics/pokepicker/tiles.pal` (16 colores). Sin colores nuevos.
- **Options:** **Option Plus**. Fondo `#11121F` (`sOptionMenuBg_Pal`), texto y topbar de `graphics/interface/option_menu_text_custom.gbapal`; panel y descripción blancos; topbar azul del color 15 (`#1073E6`); marco de ventana del jugador (`graphics/text_window/<frame>.png`).

| Token PokePhone | RGB | Uso |
|---|---|---|
| background | `#D9E8D9` | Fondo de pantalla |
| surface | `#F8F6DF` | Filas |
| header | `#183F3B` | Cabecera y pie |
| primary | `#31755B` | Acento |
| selected | `#A8D1AD` | Fila enfocada |
| shadow | `#B9C9B5` | Rejilla y separadores |
| text | `#233B38` | Texto |
| muted | `#527165` | Etiquetas |
| light | `#F3F8E9` | Texto sobre oscuro |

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
5. Options: `HUD` se cambia con A o ←/→; se aplica al instante; B o `CANCEL` vuelven a Home. Antes de abrir, el teléfono destruye el HUD; `gMain.savedCallback` apunta a `CB2_OpenPokePhone`.
6. B o START en Home cierran el teléfono y devuelven al campo; el HUD vuelve si no hay otro menú abierto.

```mermaid
flowchart TD
  FIELD[Campo] -->|START| SM[Menú START]
  SM -->|PokePhone| HOME[Home PokePhone]
  HOME -->|A PokePicker| PP[PokePicker]
  HOME -->|A Options| OPT[Option Plus]
  PP -->|B en panel raíz| HOME
  PP -->|SUCCESS| FIELD
  OPT -->|A / ← → HUD| OPT
  OPT -->|B / CANCEL| HOME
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
- 3 filas visibles; PokePills ocupará la tercera.
- Sin badges, sin sufijo `+`.
- Lista vacía: `No apps installed.` (solo defensivo).

### 3.2. Controles

| Botón | Acción |
|---|---|
| ↑ / ↓ | Mover el foco |
| A | Abrir la app |
| B | Cerrar el PokePhone |
| START | Cerrar el PokePhone |
| L / R | Página de 3 (solo si hay más de 3 apps) |

---

## 4. Options — Option Plus real

![Options ON](previews/03-options-on.png)
![Options OFF](previews/04-options-off.png)

Options abre el **Option Plus real** en modo PokePhone: la misma pantalla del menú Option Plus (`src/options_plus_menu.c`), con la lista **Main filtrada a `HUD` y `CANCEL`** y sin preview. No es el panel azul/vanilla anterior.

### 4.1. Layout

| Región | x | y | w | h |
|---|---:|---:|---:|---:|
| Fondo | 0 | 0 | 240 | 160 |
| Topbar | 0 | 0 | 240 | 16 |
| Panel | 16 | 24 | 208 | 80 |
| Etiqueta `HUD` | 24 | 25 | — | — |
| Valor `ON` | 120 | 24 | — | — |
| Valor `OFF` | 214 − ancho | 24 | — | — |
| `CANCEL` | 24 | 41 | — | — |
| Descripción | 16 | 120 | 208 | 32 |

- **Fondo:** `#11121F` (`sOptionMenuBg_Pal`, `RGB(17, 18, 31)`).
- **Topbar:** ventana de 240 × 16 rellena con el color 15 de `option_menu_text_custom.gbapal` (`#1073E6`); texto `PokePhone Options` en `FONT_SMALL`, blanco con sombra gris. Sin pistas L/R: no hay otras páginas.
- **Panel y descripción:** interior blanco (`PIXEL_FILL(1)`), `FONT_NORMAL`.
- **Etiquetas:** `#FFB452` (índice 5). **Valor activo:** `#FF3118` (índice 8). **Inactivo:** `#4A4A4A` (índice 2). **Descripción:** `#4A4A4A`.
- **Marco:** el del jugador, `graphics/text_window/<frame>.png`; Option Plus lo dibuja en BG1 alrededor de topbar, panel y descripción.
- **Foco:** fila resaltada con la ventana hardware `WIN0` + darken sobre BG0, como Option Plus (`WIN_RANGE(16, 224)` y la fila del cursor).
- Sin preview, sin footer de teléfono, sin `CHECK`.
- **Fuente:** `FONT_NORMAL` en panel y descripción; `FONT_SMALL` en topbar.

### 4.2. Comportamiento

- `HUD` es el único ajuste de la v1; `CANCEL` es la segunda fila.
- A o ←/→ alternan `HUD` y aplican **al instante**. Sin diálogo ni cambio de pantalla.
- ON: `ON` en rojo, `OFF` en gris. OFF: `ON` en gris, `OFF` en rojo.
- No hay check: el valor activo es el indicador.
- El ajuste vive en **EWRAM**; no se escribe en la partida. `sOptions` guarda el estado de la sesión y el valor de `gPokePhoneHudEnabled`.
- B o `CANCEL` vuelven a **Home** del PokePhone. `Task_OptionMenuSave` → fade → `SetMainCallback2(gMain.savedCallback)`.
- El teléfono fija `gMain.savedCallback = CB2_OpenPokePhone` antes de lanzar Option Plus.
- **El HUD se destruye antes de abrir Options**; no se dibuja encima ni se recrea hasta volver al campo.
- No se toca `tx_rac_menu.c` ni el Option Plus fuera del modo PokePhone.

### 4.3. Controles

| Botón | Acción |
|---|---|
| ↑ / ↓ | Mover entre `HUD` y `CANCEL`; la descripción sigue al foco |
| A / ← / → | Alternar el valor de `HUD` |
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

- Barra clara: `surface` con línea inferior `shadow`.
- Teléfono siempre; bola solo con pick activo (`ONCE` o `PERSISTENT`).
- Sin números ni especies; el detalle vive en PokePicker.
- Actualización solo al cambiar el estado.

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

- Por defecto **ON**.
- `EWRAM`; no se toca el guardado.
- Sobrevive a mapas, combates y carga de partida dentro de la sesión.
- Vuelve a ON al reiniciar la consola.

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
| Tileset Home | `graphics/pokepicker/tiles.png` + `.pal` | 128 × 128 | Cabecera, fondo, filas, cursor |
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

- Options **no** usa el icono grande en su pantalla; el icono provisto es el de la lista de apps.
- El icono provisto conserva su propia paleta (`options.pal`).
- Option Plus usa el fondo `#11121F`, la paleta `option_menu_text_custom.gbapal` y el marco del jugador; el azul de la topbar es el color 15 de esa paleta.
- Los sprites de item y overworld se derivan por escala nearest del glifo `phone@8`, sin arte externo.

---

## 8. Previews y diagramas

### 8.1. Previews

| Archivo | Estado |
|---|---|
| `01-home.png` / `@4x` | Home, foco PokePicker; icono Options provisto |
| `02-home-focus-options.png` / `@4x` | Home, foco Options |
| `03-options-on.png` / `@4x` | Option Plus en modo PokePhone, `HUD ON`; sin preview |
| `04-options-off.png` / `@4x` | Option Plus en modo PokePhone, `HUD OFF` |
| `05-hud-battle-pick.png` / `@4x` | HUD en combate; teléfono + bola |
| `06-field-start-hidden.png` / `@4x` | START abierto; HUD oculto (regla) |
| `07-hud-strip.png` / `@4x` | Anatomía de la barra; 240 × 8 y 960 × 32 |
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
- `assets/icons/pokephone-item.png`, `pokephone-overworld.png` + `@2x`, `pokephone-sprites.pal`: sprites de item/overworld derivados de `phone@8`.

### 8.3. Diagramas

| Archivo | Contenido |
|---|---|
| `diagrams/layout-grid.svg` | Rejilla del Home: bandas, filas y márgenes |
| `diagrams/options-native.svg` | Option Plus: fondo, topbar, panel, descripción y valores |
| `diagrams/flow-user-journey.svg` | Recorrido del jugador |
| `diagrams/flow-ui-states.svg` | Estados y transiciones |
| `diagrams/assets-map.svg` | Asset → región de pantalla |

---

## 9. Copy deck

| Contexto | Texto |
|---|---|
| START | `PokePhone` |
| Home · título | `PokePhone` |
| Home · apps | `PokePicker`, `Options` |
| Home · pie | `OPEN` / `CLOSE` |
| Home · vacío | `No apps installed.` |
| Options · topbar | `PokePhone Options` |
| Options · fila | `HUD` |
| Options · valores | `ON` / `OFF` |
| Options · salida | `CANCEL` |
| Options · descripción ON | `Show the PokePhone HUD.` |
| Options · descripción OFF | `Hide the PokePhone HUD.` |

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
| 4.ª app | Scroll y scrollbar; no cambia el layout |
| Guardar/cargar | El HUD se reconstruye; el ajuste EWRAM se mantiene |
| Reinicio | HUD vuelve a ON |

---

## 12. Criterios de aceptación

**Visuales**

- [ ] Home 240 × 160, rejilla de 8 px, cabecera 24 y pie 16.
- [ ] Home con la paleta PokePicker; Options con Option Plus (`#11121F`, topbar azul, panel y descripción blancos, marco del jugador).
- [ ] Options sin preview y con valores rojo/gris; `HUD` + `CANCEL`; descripción sincronizada.
- [ ] Icono de Options provisto, no generado.
- [ ] HUD de 240 × 8 con teléfono y bola.
- [ ] Texto sin recortes; copy centralizado.

**De jugador**

- [ ] Abrir el teléfono en ≤ 2 entradas; alternar HUD en ≤ 3.
- [ ] HUD oculto con START, PC y cualquier menú; visible en campo sin menús y en combate.
- [ ] La bola aparece y desaparece con el pick.
- [ ] Options aplica al instante y B/`CANCEL` vuelven a Home; el HUD se destruye antes de abrirlo.
- [ ] El HUD vuelve a ON al reiniciar; no toca el guardado.
- [ ] B en la raíz de PokePicker vuelve a Home; SUCCESS vuelve al campo.

---

## 13. Fuera de alcance

- Implementación, código, ramas, commits y ROM.
- PokePills y apps adicionales.
- Cambios internos de PokePicker más allá de entrada y retorno.
- Formato de guardado.
- Localización distinta del inglés.

---

## 14. Reproducir el paquete

```bash
cd docs/specs/pokephone-ui
python3 tools/assets.py      # teléfono, sprites de item/overworld, tiles y strips del HUD
python3 tools/compose.py     # previews 240×160 y @4x
python3 tools/diagrams.py    # SVG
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
