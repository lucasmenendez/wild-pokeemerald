# PokePhone v1 — plan de implementación

Class: architectural
Base: main dcca5c134
Branch: feat/pokephone-ui
Owner decisions: Options B (Option Plus real); adquisición en v1; HUD solo tras obtener el phone; HUD oculto también en animaciones, evoluciones y objetos.

## Global Constraints

- No commits, no push, no tags. Todo queda en el árbol de trabajo; el controlador revisa y decide.
- No cambiar el layout de SaveBlock. No subir `BAG_KEYITEMS_COUNT`. `ITEMS_COUNT` sí puede crecer.
- Reutilizar assets del repo y de `docs/specs/pokephone-ui/`; sin arte externo.
- Cargar `opencode-gba-emerald` y sus referencias (`graphics-ui.md`, `engine.md`, `hardware.md`) antes de tocar código.
- 240 × 160, 8 px, 4bpp, presupuesto BG/OBJ/paleta documentado; no hardcodear direcciones.
- Build con Docker `devkitpro/devkitarm:20230928`, `make tools && make modern`; no afirmar que compila sin evidencia.
- Un subagente por tarea; no delegar; no editar archivos de otra tarea.
- La tarea de diseño no toca `src/`; la tarea de código no toca `docs/specs/` salvo lectura.
- El ZIP y la página DESIGN son documentación; no se commitean.

## Review Focus

- HUD: 10 OAM (7 × 32×8 + 1 × 16×8 + 2 × 8×8), 32 tiles 4bpp, paleta OBJ asignada por tag/allocator; nunca hardcodear 0–7 ni 10–12.
- HUD oculto en START, PC, mochila, equipo, resumen, bolsa/equipo de combate, animaciones, evolución y objetos; visible en campo sin menús y en la selección de acción de combate.
- `CB2_ReturnToFieldWithOpenMenu` no debe mostrar el HUD antes del START.
- `gPokePhoneOwned` (flag guardada) ≠ `gPokePhoneHudEnabled` (EWRAM).
- PokePicker: 7 salidas; SUCCESS siempre campo; B raíz al teléfono cuando se lanzó desde Home.
- Options B: Option Plus real (#11121F, `option_menu_text_custom.gbapal`), Main filtrado a HUD+CANCEL, `savedCallback = CB2_OpenPokePhone`, HUD destruido antes.
- Adquisición: `ITEM_POKEPHONE` 398, `ITEMS_COUNT` 399, bolsillo clave existente, icono, OBJ event, mapa/script, flag.
- Tests P01–P22 y comparación de screenshots con `docs/specs/pokephone-ui/previews/`.

### Task 1 — Design package B, ZIP y DESIGN

**Objetivo:** alinear el paquete de diseño y Docmost con la decisión B (Option Plus real).

**Archivos:** `docs/specs/pokephone-ui/POKEPHONE_UI.md`, `tools/compose.py`, `tools/diagrams.py`, `README.md`, `CREDITS.md`, `REVIEW.md`, `assets/icons/*`, `previews/*`, `diagrams/*`, `docs/specs/pokephone-ui.zip`; Docmost DESIGN (`01a24d24-3b6a-7219-9cf5-7e31d849b854`) y PokePhone.

**Subtareas:**
1. Reescribir §4 del spec: Option Plus, `#11121F`, `option_menu_text_custom.gbapal`, topbar/panel/description, Main filtrado a HUD+CANCEL, `savedCallback`, HUD oculto, EWRAM.
2. Regenerar `03-options-on/off` y `options-native.svg` con el look Option Plus; actualizar `overview`, `assets-map`, README, REVIEW, CREDITS.
3. Crear los sprites de item/overworld del PokePhone (bolsa 24×24, overworld 16×16/32×32) desde el arte del teléfono; añadirlos a `assets/icons/` y al ZIP.
4. Regenerar `docs/specs/pokephone-ui.zip` sin `__pycache__`, `.DS_Store` ni `._*`.
5. Actualizar DESIGN y la sección Options de PokePhone en Docmost; indicar que el ZIP nuevo sustituye al adjunto antiguo (no hay upload MCP).
6. No tocar `src/`.

**Aceptación:** spec/previews/diagramas/zip coherentes con B; sprites de item/overworld presentes; DESIGN actualizado; sin cambios en `src/`.

### Task 2 — HUD foundation

**Objetivo:** HUD de 240 × 8 con visibilidad correcta y presupuesto real.

**Archivos:** `src/pokephone_hud.c/.h`, `include/pokephone_hud.h`, `include/constants/flags.h`, `src/graphics.c`, `graphics_file_rules.mk`, `src/start_menu.c` (hooks), `src/overworld.c`, `src/battle_main.c`, `graphics/pokephone/phone.png`, `hud.png`, `hud.pal`.

**Subtareas:**
1. Copiar `phone@8`, `hud-tiles`, `hud.pal` del paquete a `graphics/pokephone/`; reglas y `INCBIN`.
2. `FLAG_POKEPHONE_OWNED`; `gPokePhoneHudEnabled` EWRAM; inicialización explícita en `CB2_NewGame`/`CB2_ContinueSavedGame`.
3. Sprite manager: 7 × 32×8 + 1 × 16×8 + 2 × 8×8 = 10 OAM, 32 tiles, paleta OBJ por tag/allocator (no banco fijo); actualizar bola con `WildOverride_IsActive()`.
4. `PokePhoneHud_Tick` en `CB2_Overworld`/`BattleMainCB2`; wanted/active; recrear tras `ResetTasks`/`ResetSpriteData`.
5. Ocultar en START (`ShowStartMenu`/`HideStartMenu`), `gFieldCallback2 == FieldCB_ReturnToFieldOpenStartMenu`, `ArePlayerFieldControlsLocked`, fade, PC/mochila/equipo/resumen/bolsa combate; destruir sprites.
6. `Battle_IsWaitingForPlayerAction()` exportado; HUD visible solo en la selección de acción; oculto en animaciones, objetos, evolución y transiciones.
7. HUD solo con phone adquirido; apagado con `gPokePhoneHudEnabled = FALSE`; setter para tests.
8. Spike OAM/VRAM/paleta en campo y combate; build.

**Aceptación:** HUD visible en campo sin menús y selección de acción; oculto en todos los casos listados; sin fugas; 10 OAM; build.

### Task 3 — Item y datos del PokePhone (sin START; R11)

**Objetivo:** el PokePhone existe como objeto clave con datos, icono y textos; la entrada START y el gate ya están en Task 5.

**Archivos:** `include/constants/items.h`, `src/data/items.h`, `src/data/item_icon_table.h`, `graphics/items/icons/pokephone.png`, `src/graphics.c`/reglas, `src/strings.c`, `include/strings.h`.

**Subtareas:**
1. `ITEM_POKEPHONE` 398; `ITEMS_COUNT` 399; entrada de objeto clave, nombre, descripción, icono 24×24; no soltable; `ItemUseOutOfBattle_CannotUse`.
2. Item data/icon table/strings; usar el icono `docs/specs/pokephone-ui/assets/icons/pokephone-item.png`; probar con AddBagItem/debug en la bolsa de objetos clave.
3. No tocar `BAG_KEYITEMS_COUNT`; verificar hueco y save existente. No cambiar START/flag/object event (Task 5/4).

**Aceptación:** el item aparece en objetos clave con icono/nombre; no se puede tirar; no hay cambios de START; save/load OK.

### Task 4 — Object event, mapa y entrega

**Objetivo:** el jugador recibe el PokePhone en su habitación.

**Archivos:** `graphics/object_events/pics/pokephone/*`, `src/data/object_events/object_event_graphics_info.h`, `src/data/object_events/object_event_graphics.h`, `data/maps/LittlerootTown_BrendansHouse_2F/*`, `data/maps/LittlerootTown_MaysHouse_2F/*`, `data/scripts/*`.

**Subtareas:** `OBJ_EVENT_GFX_POKEPHONE`; sprite; objeto en la GameCube; script que da el item, setea el flag y muestra el mensaje; probar ambas casas/género; no tocar el save layout.

**Aceptación:** recoger el phone una vez, flag, START, HUD disponible, save/load.

### Task 5 — PokePhone Home

**Archivos:** `src/pokephone.c`, `include/pokephone.h`, `src/pokephone_text.c`, `src/graphics.c`, `graphics/pokephone/*`, `src/start_menu.c`.

**Subtareas:** `CB2_OpenPokePhone`, `Task_PokePhone`, `PokePhone_ExitToField`, `Cleanup`; BG0 PokePicker + BG1 texto; iconos 32×32 en bancos 13/14; lista 3 × 40 tile-aligned; foco/scroll/pie; lanzar PokePicker (target PHONE) y Options; Home al volver; B/START campo.

**Aceptación:** START → phone → Home; foco; cerrar; sin fugas; HUD sigue oculto.

### Task 6 — PokePicker return

**Archivos:** `src/pokepicker.c`, `include/pokepicker.h`, `src/pokephone.c`.

**Subtareas:** `PokePicker_SetReturnTarget`/`ExitToPhone`; campo en `struct PokePicker`; los 7 `PokePickerExitToField`; B/START raíz según target; SUCCESS siempre campo; el teléfono abre PokePicker con target PHONE y recibe Home.

**Aceptación:** Home → PokePicker → B raíz → Home; activar → SUCCESS → campo; sin entrada directa en START.

### Task 7 — Options B (Option Plus real)

**Archivos:** `src/options_plus_menu.c`, `src/option_menu.c`, `src/pokephone.c`, `include/*`, `src/graphics.c`.

**Subtareas:** modo PokePhone acotado; Main filtrado a HUD+CANCEL; `#11121F`/`option_menu_text_custom.gbapal`; `sOptions` con HUD EWRAM; `savedCallback = CB2_OpenPokePhone`; HUD destruido; no afectar `tx_rac_menu.c`; B/CANCEL Home.

**Aceptación:** Options nativo real; HUD ON/OFF; sin preview; vuelve a Home; sin regresión del Option normal.

### Task 8 — Tests, docs y gate

**Subtareas:** P01–P22; screenshots 1×/4×; actualizar DESIGN/PokePhone/HUD, CREDITS, README, UPSTREAM; build Docker; auditoría de gate; no commit/push.

**Aceptación:** suite manual y build verdes; save intacto; evidencia adjunta al ledger.

### Matriz P01–P22 (Task 8)

Cada caso se ejecuta sobre la ROM final. Las capturas van a `.delivery/pokephone-ui/task-8-evidence/`; `1×` = 240 × 160 y `4×` = nearest 960 × 640 cuando aplique. Un caso solo se marca PASS con evidencia o con una razón técnica registrada.

| ID | Caso | Resultado esperado |
|---|---|---|
| P01 | START sin teléfono | Sin `FLAG_POKEPHONE_OWNED`, START tiene 7 entradas y no muestra `PokePhone`; el HUD se oculta al abrirlo. |
| P02 | Adquisición | En la habitación del jugador (Brendan y May) el objeto está delante de la GameCube; A muestra el mensaje, da el item, suena la fanfarria, el objeto desaparece y `PokePhone` aparece en Key Items. Repetir la interacción no duplica. |
| P03 | Home | 240 × 160, cabecera 24, filas y = 24/64/104 (40 px, tile-aligned), pie 16; apps `PokePicker`, `Options` y `PokePills` (tercera fila); sin artefactos; comparar con `01-home`/`02-home-focus-options`. |
| P04 | Navegación Home | ↑/↓ mueve el foco con relleno + cursor; A abre cada app; B/START cierran al campo y restauran el HUD. |
| P05 | HUD en campo | Con teléfono, barra 240 × 8 con el teléfono; sin pick no hay bola; con pick activo aparece la bola. |
| P06 | HUD + START | START abierto: sin barra; al cerrar vuelve. |
| P07 | HUD + menús nativos | PC, mochila, equipo y resumen: sin barra; al cerrar vuelve. |
| P08 | HUD + PokePhone/PokePicker | Sin barra en Home, Options y PokePicker; al volver al campo vuelve. |
| P09 | HUD + combate | Barra en la selección de acción; oculta en animaciones, mochila de combate, equipo, evolución y uso de item; vuelve al terminar. |
| P10 | HUD ON/OFF | Options alterna al instante; ON/OFF en rojo/gris; OFF quita la barra en campo y combate; el ajuste persiste en la sesión y vuelve a ON al reiniciar. |
| P11 | Options visual | Option Plus real: fondo `#11121F`, topbar azul, panel/descripción blancos, solo `HUD` + `CANCEL`, sin preview, valores rojo/gris y descripción sincronizada. |
| P12 | Options entrada/salida | A/←/→ alternan `HUD`; ↑/↓ mueven el foco; B/`CANCEL` vuelven a Home; el HUD se destruye antes de abrir y no se dibuja encima. |
| P13 | Option Plus normal | START → Option: 18 filas, última `FRAME`, sin `HUD`/`CANCEL`; `tx_rac_menu` renderiza y no cambia. |
| P14 | PokePicker desde el teléfono | Home → PokePicker; B/START en la raíz (CONFIG y ACTIVE) vuelven a Home; SUCCESS vuelve al campo; no hay entrada directa `PokePicker` en START. |
| P15 | Pick + HUD | Pick activo muestra bola; `ONCE` se consume al iniciar el combate y la bola desaparece; `PERSISTENT` permanece; sin pick no hay bola. |
| P16 | Guardar/cargar | Tras recoger y guardar: reset + continuar conserva flag/item, START muestra `PokePhone` y el HUD se reconstruye ON; tamaño y formato del save intactos. |
| P17 | Reinicio sin partida | Nueva sesión: HUD ON pero oculto sin teléfono; START sin `PokePhone`; sin estado residual. |
| P18 | Nueva partida | Datos nuevos: sin PIN y sin HUD hasta recoger; la recogida activa START/HUD en la misma sesión. |
| P19 | Regresión de campo | Mapas, surf, pesca, Rock Smash, Sweet Scent, scripts y transiciones: HUD se oculta/muestra bien; sin corrupción de paletas/OAM ni bloqueo de input. |
| P20 | Recursos | 10 OAM, 32 tiles, paleta con tag; 50 aperturas/cierres y 20 ciclos de apps sin fugas ni corrupción; EWRAM/heap estables. |
| P21 | Emuladores | mGBA 0.10.5 standalone obligatorio; Steam Deck/EmuDeck si está disponible; documentar versión y ROM. Otros emuladores no se prometen. |
| P22 | Integridad de release | Dos builds limpias en Docker `devkitpro/devkitarm:20230928` dan el mismo SHA; `validate-rom.py` OK (BPEE, checksum); EWRAM/IWRAM/ROM dentro de límites; sin cambios de SaveBlock; sin `.sav`/ROM/ZIP en git. |
