# PokeTutor — diseño e implementación

**Producto:** Pokémon Modern Emerald (fork local) · GBA 240 × 160
**Alcance:** cuarta app del PokePhone Home y escena Tutor (equipo + ficha de movimientos).
**Estado:** implementado en `src/poketutor.c`, `include/poketutor.h`, `src/poketutor_text.c`, `include/poketutor_text.h`; integrado en `src/pokephone.c` y `graphics/pokephone/tutor.*`.
**Fecha:** 2026-12-07 · **Base:** `feat/pokepills` @ `742b14755` (PR #5).

---

## 0. Decisiones cerradas

| Decisión | Resultado |
|---|---|
| Home | `PokePicker → PokePills → Tutor → Options`; Options siempre la última; 4 apps, 3 filas visibles y scroll para la cuarta |
| Icono Home | Disco TM/MO azul con flecha verde, 32 × 32; **banco OBJ 12**; snapshot/restore 12–15 (el Home usa 12, 13, 14 y 15) |
| Equipo | 2 × 3 tarjetas de 104 × 40 (13 × 5 tiles); tarjetas compactadas; vacíos, huevos y debilitados ocultos; iconos **32 × 32 nativos** |
| Ficha | Panel izquierdo `(1,3,13,15)` y derecho `(15,3,14,15)`; seis filas de 16 px; etiquetas de tipo nativas 32 × 16; ✓ conocido, × MO no obtenida; A aprende, B vuelve |
| Preview | **32 × 32** (50 % afín sobre el front de 64 × 64), con la especie/forma, OT y personalidad reales del mon |
| Contador | **Sin contador**; la barra de scroll y la línea de estado comunican la posición |
| Learnset | **Completo**: todos los niveles de la especie actual y sus pre-evoluciones + MT/MO + tutor + huevo; formas incluidas; sin movimientos de evento (no hay tabla en el fork) |
| Orden | **Alfabético** por nombre, tras deduplicar |
| MO | **Cualquier** movimiento de MO sin la MO en la bolsa queda bloqueado, venga de level-up, MT/MO, tutor o huevo |
| Flujo | Primitivas nativas + pantalla nativa de sustitución; MT/MO no se consumen; MO exige posesión; olvidar MO permitido; refresco con cursor/scroll |

---

## 1. Rejilla

| Banda | y | Alto | Uso |
|---|---:|---:|---|
| Cabecera | 0 | 24 | `Tutor`; `TEAM` en la pantalla de equipo |
| Contenido | 24 | 120 | Equipo o ficha |
| Pie | 144 | 16 | Ayudas A/B |

- Todo alineado a 8 px; 240 × 160.
- **Equipo:** tarjetas 13 × 5 tiles en x = 1/16, y = 3/8/13. Icono 32 × 32 a la izquierda (x local 4–36); ventana de texto de 8 × 5 tiles a la derecha (64 px) con nombre y `Lv.N`; elipsis si el nombre no cabe.
- **Ficha izquierda:** nombre/nivel 16 px; preview 32 × 32 centrado en (32, 54); tipos 32 × 16 a la derecha; `CURRENT` 8 px; cuatro filas de 16 px con movimiento + etiqueta de tipo. 16 + 32 + 8 + 64 = 120 px.
- **Ficha derecha:** `MOVES` 8 px; seis filas de 16 px (96 px); estado 16 px. 8 + 96 + 16 = 120 px. Barra de scroll de 1 tile; columna de marca (✓/×) de 1 tile.
- **Filas:** nombre elipsizado a 46 px; etiqueta de tipo 32 × 16 a x = 192; marca a x = 208; scrollbar a x = 216.
- **Estado:** nombre completo del movimiento enfocado + `Can learn` / `Already known` / `HM required`; si no cabe en una línea, dos líneas de 8 px con la fuente narrow.

## 2. Paletas y recursos

- **Home:** iconos en bancos OBJ 12 (Tutor), 13 (PokePicker), 14 (Options), 15 (PokePills); snapshot/restore 12–15.
- **Ficha:** preview en el slot OBJ 0/1; tipos en bancos 10–12 con `gMoveTypes_Gfx`/`gMoveTypes_Pal`; texto en la paleta BG 15.
- **Equipo:** iconos de mon cargados con `LoadMonIconPalette` desde el slot 8; al entrar en la ficha se destruyen y se **recargan las paletas de tipo 10–12** (el asignador de sprites no conoce las paletas cargadas en crudo).
- **Snapshot:** bancos OBJ 0, 1 y 8–15 al abrir; restauración al salir para no contaminar el campo.
- Reutiliza `graphics/pokepicker/tiles.png`, fuentes, tiles de scrollbar/cursor/check y botones A/B.

## 3. Datos

Para el mon seleccionado:

1. **Level-up completo:** `GetLevelUpMovesBySpecies` para la especie actual y cada pre-evolución (`GetPreEvolution`), todos los niveles. Respeta `tx_Mode_Modern_Moves` y `tx_Random_Moves`.
2. **MT/MO:** para `i = 0..NUM_TECHNICAL_MACHINES + NUM_HIDDEN_MACHINES - 1`, si `CanMonLearnTMHM(mon, i)`, añade `ItemIdToBattleMoveId(ITEM_TM01 + i)`.
3. **Tutor:** para `i = 0..TUTOR_MOVE_COUNT - 1`, si `CanLearnTutorMove(species, i)`, añade `gTutorMoves[i]`.
4. **Huevo:** `GetEggMovesSpecies(species, ...)`.

- Deduplicar por ID; ignorar `MOVE_NONE`/inválidos; buffer EWRAM de 200; orden alfabético con `StringCompare(gMoveNames…)`.
- Estado por fila: `KNOWN` (`MonKnowsMove`), `HM_LOCKED` (`IsMoveHm` + `!CheckBagHasItem(BattleMoveIdToItemId(move), 1)`), `AVAILABLE`.
- Las MO bloqueadas aplican a **todas** las fuentes.
- Las formas usan el ID de especie del mon; los learnsets actuales del fork tienen entradas por forma.

## 4. Aprendizaje

- A sobre `AVAILABLE` → `GiveMoveToMon`.
- Hueco libre: amistad de MT/MO (`FRIENDSHIP_EVENT_LEARN_TMHM`), mensaje `gText_PkmnLearnedMove3`, fanfarria `MUS_LEVEL_UP`, refresco.
- Cuatro movimientos: diálogo Sí/No nativo + `ShowSelectMovePokemonSummaryScreen`; al volver, `GetMoveSlotToReplace()`; cancelar (`MAX_MON_MOVES`) no cambia nada; si hay slot, `RemoveMonPPBonus` + `SetMonMoveSlot` + mensaje/fanfarria.
- No se consume ninguna MT/MO. Olvidar MO ya está permitido por la pantalla de sustitución de este fork; no se añade un flag global.
- Amistad: se aplica `FRIENDSHIP_EVENT_LEARN_TMHM` cuando la fila tiene fuente MT/MO, aunque el movimiento también sea de level-up; el flujo nativo solo la aplica al usar el objeto. Se acepta como decisión de diseño (el Move Tutor del motor también da amistad).
- Al volver se reconstruye la ficha conservando `listScroll`/`listRow`; el movimiento aprendido pasa a `KNOWN`.
- B cancela; el mon y la bolsa no cambian.

## 5. Controles

| Contexto | Botones |
|---|---|
| Equipo | D-pad mueve por la rejilla 2 × 3 (sin saltos horizontales en los bordes); A abre la ficha; B/START vuelve al Home/campo |
| Ficha | Arriba/abajo mueve el cursor por la lista; L/R pagina ±6; A aprende; B vuelve al equipo; START sale |
| Diálogo | A/B elige Sí/No; B cancela |
| Aprendido | A/B/START vuelve a la ficha |

## 6. Estados y textos

- Todos los textos visibles en `src/poketutor_text.c` / `include/poketutor_text.h` (inglés; preparado para la futura traducción).
- Textos: `Tutor`, `TEAM`, `MOVES`, `CURRENT`, `Lv.`, `Can learn`, `Already known`, `HM required`, `No Pokémon available`, `No moves`, prompt de sustitución, `×`, ayudas A/B.
- El prompt nativo `gText_PkmnNeedsToReplaceMove` usa saltos de página; el diálogo estático usa una versión de dos líneas con el mismo significado y luego el Sí/No nativo.

## 7. Residuos conocidos

- `CURRENT`/`MOVES` viven en ventanas de 1 tile con `FONT_SMALL_NARROW`; el texto queda muy justo (se lee, pero sin margen). Si se quiere aire, hay que rediseñar la banda.
- El icono del Home usa el `tutor-32x32.png` exacto del pack transparente subido; sus 4bpp/gbapal coinciden byte a byte con los archivos provistos.
- No hay tabla de movimientos de evento: solo se cubren los de huevo.
- El preview de formas usa la especie/OT/personalidad reales; las formas sin entrada de learnset muestran lo que tengan sus tablas.
- Pruebas de emulador realizadas: Home 4 apps/scroll, equipo 0/1/2/6 mons (vacío con `No Pokémon available`), un debilitado oculto y compactado, navegación de la rejilla, ficha, cursor/scroll, HM ×, prompt/cancelar, sustitución completa + summary + modal + refresco, vuelta al campo. Quedan huevos, MODERN/randomizer, formas, save/load y Steam Deck.

## 8. Capturas

`docs/screenshots/poketutor/` contiene las capturas 1×/4× de la build final
(ROM, SHA, emulador y save en su `README.md`).
