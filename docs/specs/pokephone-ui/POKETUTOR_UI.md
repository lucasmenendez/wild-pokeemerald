# PokeTutor — diseño e implementación

**Producto:** Pokémon Modern Emerald (fork local) · GBA 240 × 160
**Alcance:** cuarta app del PokePhone Home y escena Tutor (equipo + ficha de movimientos).
**Estado:** implementado en `src/poketutor.c`, `include/poketutor.h`, `src/poketutor_text.c`, `include/poketutor_text.h`; integrado en `src/pokephone.c` y `graphics/pokephone/tutor.*`.
**Fecha:** 2026-12-09 · **Base:** `feat/pokepills` @ `742b14755` (PR #5); entrega en `feat/poketutor` (PR #6).

---

## 0. Decisiones cerradas

| Decisión | Resultado |
|---|---|
| Home | `PokePicker → PokePills → Tutor → Options`; Options siempre la última; 4 apps, 3 filas visibles y scroll para la cuarta |
| Icono Home | Disco TM/MO azul con flecha verde, 32 × 32; **banco OBJ 12**; snapshot/restore 12–15. Es el `tutor-32x32.png` exacto del pack transparente |
| Equipo | 2 × 3 tarjetas de 104 × 40 (13 × 5 tiles); tarjetas compactadas; vacíos, huevos y debilitados ocultos; iconos **32 × 32 nativos**; las ventanas de tarjetas no usadas se limpian |
| Ficha | Dos columnas con **borde estilo PokePicker**; nombre/nivel en la cabecera; preview 32 × 32 y tipos en la izquierda; lista alfabética de seis filas en la derecha; sin cabecera `MOVES`, sin etiqueta `CURRENT` y **sin barra de estado inferior** |
| Indicadores | ✓ conocido y × MO no obtenida; son los **únicos** indicadores de disponibilidad |
| Scrollbar | Integrada en el borde derecho (x = 28), altura completa del panel (top 3, track 4–15, cap 16), **un solo thumb** |
| Cursor | Fill de la fila interior completa (x = 16..27, 2 tiles), incluida la columna de la flecha |
| Preview | 32 × 32 (50 % afín) con la especie/forma, OT y personalidad reales del mon |
| Learnset | Completo: todos los niveles de la especie actual y sus pre-evoluciones + MT/MO + tutor + huevo; formas incluidas; sin movimientos de evento (no hay tabla en el fork) |
| Orden | **Alfabético** por nombre, tras deduplicar |
| MO | **Cualquier** movimiento de MO sin la MO en la bolsa queda bloqueado, venga de level-up, MT/MO, tutor o huevo |
| Nombres largos | Una sola línea; si no caben en 48/56 px se recortan con el glifo nativo `…` (`Tutor_PrintEllipsized`), igual que los apodos del equipo |
| Flujo | Primitivas nativas + pantalla nativa de sustitución; MT/MO no se consumen; MO exige posesión; olvidar MO permitido; refresco con cursor/scroll |

---

## 1. Rejilla

| Banda | y | Alto | Uso |
|---|---:|---:|---|
| Cabecera | 0 | 24 | `Tutor`; a la derecha `TEAM` (equipo) o `Nombre Lv.N` (ficha) |
| Contenido | 24 | 120 | Paneles con borde, filas 3–16; fila 17 de separación |
| Pie | 144 | 16 | Ayudas A/B |

- Todo alineado a 8 px; 240 × 160.
- **Equipo:** tarjetas 13 × 5 tiles en x = 1/16, y = 3/8/13. Icono 32 × 32 a la izquierda; ventana de texto 8 × 5 tiles (64 px) con nombre y `Lv.N`; elipsis si no cabe. Las seis ventanas de tarjeta existen en el set de pantalla, pero las que superan `teamCount` se limpian explícitamente para no mostrar texto residual de la ficha.
- **Ficha izquierda:** panel `(1,3,13,14)` con borde y esquinas; preview 32 × 32 centrado en (40, 48); dos etiquetas de tipo 32 × 16 apiladas a x = 72 (y = 40/56; una sola centrada a y = 48); cuatro filas de 16 px de movimientos actuales con etiqueta a x = 88. El nombre/nivel vive en la cabecera.
- **Ficha derecha:** panel `(15,3,14,14)` con borde; borde superior fila 3, seis filas de 16 px (4–15), borde inferior fila 16, separación fila 17. La scrollbar ocupa x = 28 (la columna del borde derecho), con top/track/cap de altura completa.
- **Fila de la lista:** flecha x = 16, nombre x = 17..22 (48 px), etiqueta de tipo centrada en x = 200 (184..216), marca en x = 27, scrollbar x = 28. Fill seleccionado x = 16..27, 2 tiles.
- **Nombres:** el nombre de la fila usa `FONT_SMALL_NARROW`; si no cabe en 48 px se recorta con `…`. Los movimientos actuales usan 56 px y el mismo criterio. La cabecera recorta nombre+nivel a 184 px.

## 2. Paletas y recursos

- **Home:** bancos OBJ 12 (Tutor), 13 (PokePicker), 14 (Options), 15 (PokePills); snapshot/restore 12–15.
- **Ficha:** preview en el slot OBJ 0/1; tipos en bancos 10–12 con `gMoveTypes_Gfx`/`gMoveTypes_Pal`; texto en la paleta BG 15.
- **Equipo:** iconos de mon cargados con `LoadMonIconPalette` desde el slot 8; al entrar en la ficha se destruyen y se **recargan las paletas de tipo 10–12**.
- **BG1:** la escena asigna un **tilemap buffer propio** (`BG_SCREEN_SIZE`) y lo limpia en cada transición equipo ↔ ficha ↔ modal; `RemoveWindow` deja las entradas del tilemap anteriores y por eso no basta con quitar ventanas. Antes de publicar las ventanas nuevas se **blanquean sus tiles en VRAM**, y durante el intercambio se ocultan BG1 y los OBJ (`Tutor_HideForeground` / `Tutor_ShowForeground` + `BuildOamBuffer`): así ningún frame intermedio muestra glifos ni etiquetas de la pantalla anterior.
- Reutiliza `graphics/pokephone/tiles.png` + `interface.pal`, fuentes, tiles de borde/esquina/scrollbar/cursor/check y botones A/B.

## 3. Datos

Para el mon seleccionado:

1. **Level-up completo:** `GetLevelUpMovesBySpecies` para la especie actual y cada pre-evolución (`GetPreEvolution`), todos los niveles. Respeta `tx_Mode_Modern_Moves` y `tx_Random_Moves`.
2. **MT/MO:** para `i = 0..NUM_TECHNICAL_MACHINES + NUM_HIDDEN_MACHINES - 1`, si `CanMonLearnTMHM(mon, i)`, añade `ItemIdToBattleMoveId(ITEM_TM01 + i)`.
3. **Tutor:** para `i = 0..TUTOR_MOVE_COUNT - 1`, si `CanLearnTutorMove(species, i)`, añade `gTutorMoves[i]`.
4. **Huevo:** `GetEggMovesSpecies(species, ...)`.

- Deduplicar por ID; ignorar `MOVE_NONE`/inválidos; buffer EWRAM de 200; orden alfabético con `StringCompare(gMoveNames…)`.
- Estado por fila: `KNOWN` (`MonKnowsMove`), `HM_LOCKED` (`IsMoveHm` + `!CheckBagHasItem(BattleMoveIdToItemId(move), 1)`), `AVAILABLE`.
- Las MO bloqueadas aplican a **todas** las fuentes.
- Las formas usan el ID de especie del mon.

## 4. Aprendizaje

- A sobre `AVAILABLE` → `GiveMoveToMon`.
- Hueco libre: amistad de MT/MO (`FRIENDSHIP_EVENT_LEARN_TMHM`), mensaje `gText_PkmnLearnedMove3`, fanfarria `MUS_LEVEL_UP`, refresco.
- Cuatro movimientos: diálogo Sí/No nativo + `ShowSelectMovePokemonSummaryScreen`; al volver, `GetMoveSlotToReplace()`; cancelar (`MAX_MON_MOVES`) no cambia nada; si hay slot, `RemoveMonPPBonus` + `SetMonMoveSlot` + mensaje/fanfarria.
- No se consume ninguna MT/MO. Olvidar MO ya está permitido por la pantalla de sustitución de este fork; no se añade un flag global.
- Al volver se reconstruye la ficha conservando `listScroll`/`listRow`; el movimiento aprendido pasa a `KNOWN`.
- La amistad de MT/MO se aplica cuando la fila tiene fuente MT/MO, aunque también sea de level-up; el flujo nativo solo la aplica al usar el objeto. Se acepta como decisión de diseño.
- B cancela; el mon y la bolsa no cambian.

## 5. Controles

| Contexto | Botones |
|---|---|
| Equipo | D-pad mueve por la rejilla 2 × 3; A abre la ficha; B/START vuelve al Home/campo |
| Ficha | Arriba/abajo mueve el cursor; L/R pagina ±6; A aprende; B vuelve al equipo; START sale |
| Diálogo | A/B elige Sí/No; B cancela |
| Aprendido | A/B/START vuelve a la ficha |

## 6. Estados y textos

- Todos los textos visibles en `src/poketutor_text.c` / `include/poketutor_text.h` (inglés; preparado para la futura traducción).
- Textos: `Tutor`, `TEAM`, `Lv.`, `No Pokémon available`, `No moves`, prompt de sustitución, `×`, ayudas A/B. `No moves` se centra en el área de la lista solo cuando no hay movimientos; no hay barra inferior.
- El prompt nativo `gText_PkmnNeedsToReplaceMove` usa saltos de página; el diálogo estático usa una versión de dos líneas con el mismo significado y luego el Sí/No nativo.

## 7. Residuos conocidos

- El icono del Home es el `tutor-32x32.png` exacto del pack transparente subido; sus 4bpp/gbapal coinciden byte a byte con los archivos provistos.
- No hay tabla de movimientos de evento: solo se cubren los de huevo.
- El preview de formas usa la especie/OT/personalidad reales; las formas sin entrada de learnset muestran lo que tengan sus tablas.
- Pruebas de emulador realizadas: Home 4 apps/scroll, equipo 0/1/2/6 (vacío, uno, seis con un debilitado oculto y compactado), navegación, ficha, cursor, scrollbar, HM ×, nombres largos recortados con `…`, prompt/cancelar y todos los cambios de pantalla sin texto ni sprites residuales (captura frame a frame), sustitución completa + summary + modal + refresco, vuelta al campo. Quedan huevos, MODERN/randomizer, formas, save/load y Steam Deck.

## 8. Capturas

`docs/screenshots/poketutor/` contiene las capturas 1×/4× de la build final
(ROM, SHA, emulador y save en su `README.md`).
