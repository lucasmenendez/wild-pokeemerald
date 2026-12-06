# Modern Emerald — Wild Encounter Selector (Wild PIN)

**Estado:** revisión 5, inglés temporal y localización futura  
**Fecha:** 2026-12-05  
**Repositorio:** `lucasmenendez/wild-pokeemerald` (fork de `resetes12/pokeemerald`)  
**Base:** `main` en `cbeb4f254bd91cee85a1dbe0ff7dd004bc43d63e`  
**Rama de implementación:** `feat/wild-pin`  
**PR:** `feat(wild-pin): add wild encounter selector`

---

## 1. Objetivo y alcance

Añadir un **Wild Encounter Selector / Wild PIN** a Modern Emerald para elegir una especie de la Pokédex nacional **001–386** y encontrarla en el siguiente combate salvaje elegible.

### Incluido

- Selector de especie con sprite frontal, nombre, número nacional y tipos.
- Nivel natural o personalizado 1–100.
- Modo `Once` o `Persistent`.
- Shiny natural o forzado.
- Activar y borrar el PIN.
- Acceso desde el menú START.
- Estado exclusivamente en RAM; sin cambios en el formato de guardado.
- Navegación completa con controles GBA.
- CI con ROM `.gba` y SHA-256 en releases automáticas mediante tags `v*` sobre `main`.
- **UI en inglés por ahora**, con todos los textos centralizados para una traducción futura.

### Fuera de alcance

- Minimapa, HUD, companion externo o editor de partidas.
- Especies nuevas, cambios de tablas de encuentros o de datos de especies.
- Traducción completa del juego o de la UI en esta entrega; se hará cuando se aporte la traducción.
- Compatibilidad con saves de la ROM española BPES; la base de trabajo es el código decompilado, no la ROM original.
- Cambios en SaveBlocks o en el formato de save.
- Encuentros especiales: errantes, legendarios estáticos, brotes, regalos, huevos, entrenadores, Safari y Battle Frontier.

### Idioma y localización

Decisión actual: **inglés temporal**. El baseline y la UI nueva se entregan en inglés; la traducción al español se aportará en el futuro y se aplicará como una fase separada.

Para no bloquear esa traducción:

- Todos los textos visibles nuevos deben estar centralizados en una tabla/archivo de textos (por ejemplo, `src/data/text/wild_override.h` o un `gText_*` dedicado), nunca como literales dispersos por la lógica.
- La lógica no debe concatenar frases específicas del idioma; usar placeholders y recursos del motor.
- Mantener los identificadores C, enums y nombres de archivo en inglés.
- Verificar desde ya que `charmap.txt` soporta `á`, `é`, `í`, `ó`, `ú`, `ñ`, `¿` y `¡`; la prueba real de renderizado se hará en la fase de traducción.
- La traducción futura debe cubrir baseline y UI nueva, y pasar W46/W47.
- La fuente de traducción y su licencia se registrarán en `UPSTREAM.md` cuando se aporten.

Terminología de UI actual (inglés):

| Concepto | Texto visible |
|---|---|
| Entrada del menú | `WILD PIN` |
| Especie | `SPECIES` |
| Nivel | `LEVEL` |
| Nivel natural | `NATURAL` |
| Modo | `MODE` |
| Modo de un uso | `ONCE` |
| Modo persistente | `PERSISTENT` |
| Shiny | `SHINY` |
| Shiny natural | `NATURAL` |
| Shiny forzado | `FORCED` |
| Activar | `ACTIVATE PIN` |
| Borrar | `CLEAR PIN` |
| Estado | `PIN ACTIVE` / `NO PIN` |
| Confirmación | `YES` / `NO` |
| Salto numérico | `JUMP` |
| Aviso de RAM | `THE PIN IS NOT SAVED. IT WILL BE LOST ON LOAD OR RESET.` |
| PIN consumido | `WILD PIN USED` |
| Error de valor | `INVALID VALUE` |

---

## 2. Flujo de trabajo Git obligatorio

Toda la funcionalidad debe desarrollarse en **una única rama** y entregarse en **una única PR** contra `main`.

```bash
git switch main
git pull --ff-only
git switch -c feat/wild-pin
```

- **Rama:** `feat/wild-pin`.
- **PR:** `feat(wild-pin): add wild encounter selector`.
- **Base de la PR:** `main`.
- **No** se permite desarrollar directamente sobre `main` ni publicar releases desde la rama de feature.
- La PR puede abrirse como **draft** al terminar la fase 1 y actualizarse hasta el final, pero debe ser una sola PR.
- Commits convencionales, con scope `wild-pin`:
  - `feat(wild-pin): ...`
  - `fix(wild-pin): ...`
  - `test(wild-pin): ...`
  - `docs(wild-pin): ...`
  - `ci(wild-pin): ...`
- La PR debe incluir:
  - resumen de cambios y decisiones;
  - evidencia de `make modern`;
  - resultados W01–W43 (o justificación de los no aplicables);
  - hash SHA-256 del ROM de prueba;
  - riesgos y limitaciones conocidas.
- No se hace merge hasta que CI esté verde y la revisión esté resuelta.
- Sincronización con upstream mediante merge de `upstream/master`; no rebase destructivo sobre commits ya publicados.
- No se commitean `.plans/`, ROMs, `build/`, binarios de herramientas ni secretos.

---

## 3. Arquitectura y archivos

```text
include/wild_override.h          # tipos, enums y API pública
src/wild_override.c              # estado, validación, resolución, consumo y reset
src/wild_override_menu.c         # pantalla de configuración
src/wild_override_species.c      # lista de especies, preview y salto numérico
src/wild_encounter.c             # integración en rutas elegibles
src/start_menu.c                 # entrada WILD PIN
src/main_menu.c                  # reset al volver al título
src/new_game.c                   # reset en nueva partida
scripts/build.sh                 # build reproducible + validación + hash
scripts/validate-rom.py          # validación de cabecera GBA
Dockerfile.build                 # imagen de build con toolchain fijado
.github/workflows/build.yml      # build en PR/push
.github/workflows/release.yml    # release en tags v* sobre main
docs/WILD_ENCOUNTERS.md          # comportamiento y elegibilidad
docs/TESTING.md                  # matriz y evidencias
UPSTREAM.md                      # SHA base, toolchain y deltas locales
```

### API interna

```c
enum WildOverrideMode {
    WILD_OVERRIDE_ONCE,
    WILD_OVERRIDE_PERSISTENT,
};

enum WildOverrideShiny {
    WILD_OVERRIDE_SHINY_NATURAL,
    WILD_OVERRIDE_SHINY_FORCED,
};

#define WILD_OVERRIDE_NATURAL_LEVEL 0

struct WildOverrideConfig {
    u16 species;   /* species interna, no número nacional */
    u8 level;      /* 0 = natural, 1-100 = personalizado */
    u8 mode;
    u8 shiny;
};

struct WildOverrideState {
    struct WildOverrideConfig config;
    bool8 active;
    bool8 pending;  /* aplicado a la batalla actual, ONCE aún no consumido */
};

struct WildEncounterParams {
    u16 species;
    u8 level;
    bool8 forceShiny;
    bool8 overridden;
};

bool8 WildOverride_IsActive(void);
bool8 WildOverride_Validate(const struct WildOverrideConfig *config);
bool8 WildOverride_Activate(const struct WildOverrideConfig *config);
void  WildOverride_Clear(void);
void  WildOverride_GetConfig(struct WildOverrideConfig *config);
void  WildOverride_OnEncounterStarted(void);
void  WildOverride_Reset(void);

bool8 WildOverride_Resolve(u16 originalSpecies, u8 originalLevel,
                           bool8 eligible, struct WildEncounterParams *result);
```

Reglas de la API:

- `WildOverride_Resolve` **no consume PIN ni RNG**. Inicializa siempre `result`; si no hay PIN activo o `eligible == FALSE`, copia especie/nivel originales y deja `overridden = FALSE`.
- Si aplica el PIN, marca `pending` y devuelve `overridden = TRUE`.
- `WildOverride_OnEncounterStarted` consume `ONCE` solo si `pending == TRUE`; después limpia `pending`. `PERSISTENT` no se consume.
- `WildOverride_Reset` limpia configuración, `active` y `pending`.
- El estado vive en `EWRAM_DATA`; nunca se serializa en el save.

---

## 4. Orden de resolución en encuentros

El orden es parte del contrato y debe quedar cubierto por tests.

1. Elegir entrada de la tabla y especie/nivel originales.
2. Aplicar restricciones de encuentro:
   - probabilidad de encuentro;
   - Repel;
   - Keen Eye / habilidades de encuentro;
   - restricciones de mapa y modo.
3. Aplicar el randomizador de Modern Emerald, si está activo.
4. Aplicar `WildOverride_Resolve` con `eligible` explícito.
5. Crear el Pokémon con la especie y nivel finales.
6. Si `overridden`, marcar `pending`.
7. En el inicio efectivo de la batalla, llamar a `WildOverride_OnEncounterStarted`.

### Corrección crítica respecto al randomizador

`CreateWildMon` aplica hoy el randomizador **dentro** de la función (`src/wild_encounter.c:459-465`). No basta con resolver el PIN antes de llamar a `CreateWildMon`, porque el randomizador volvería a sobrescribir la especie.

Diseño elegido: **randomizador primero, PIN después**.

Implementación preferida:

- Cambiar `CreateWildMon` para aceptar un flag de elegibilidad, por ejemplo:
  ```c
  static void CreateWildMon(u16 species, u8 level, bool8 eligible, u16 *finalSpecies);
  ```
- Dentro de `CreateWildMon`:
  1. aplicar el randomizador;
  2. si `eligible`, llamar a `WildOverride_Resolve`;
  3. crear el mon con la especie/nivel finales;
  4. devolver la especie final por `finalSpecies` si se necesita.
- Alternativa equivalente: extraer el randomizador a un helper y ejecutarlo antes de resolver en cada call site elegible.

No se permite que el randomizador vuelva a cambiar la especie después del PIN.

### Consumo de `ONCE`

- No consumir en `CreateWildMon` ni en `TryGenerateWildMon`.
- Consumir en el inicio efectivo de la batalla, llamando a `WildOverride_OnEncounterStarted()` solo en las rutas elegibles.
- `BattleSetup_StartWildBattle()` es compartida por Safari y Battle Pyramid (`src/battle_setup.c:432-439`); no se debe consumir allí sin comprobar elegibilidad.
- Si la resolución no marcó `overridden`, no se consume.
- Huir o derrotar al Pokémon consume `ONCE`, porque la batalla ya empezó.
- Encuentros rechazados por Repel/Keen Eye no consumen.

---

## 5. Elegibilidad por ruta

| Ruta / encuentro | ¿Aplica PIN? | Gating obligatorio |
|---|---:|---|
| Hierba / cueva / surf (`StandardWildEncounter`) | Sí | Excluir Safari, Battle Pyramid y Battle Pike |
| Pesca normal | Sí | Excluir si no es overworld normal |
| Pesca de Feebas | Sí | Igual que pesca normal |
| Rock Smash | Sí | Excluir Safari/Frontier si aplica |
| Sweet Scent | Sí | Excluir brotes; el resto es elegible |
| Altering Cave | Sí | Tratar como cueva normal |
| Brotes (`SetUpMassOutbreakEncounter`) | No | No resolver, no consumir |
| Errantes (`BattleSetup_StartRoamerBattle`) | No | No resolver, no consumir |
| Legendarios/estáticos/scripted wild | No | No resolver, no consumir |
| Entrenadores, regalos, huevos | No | No resolver, no consumir |
| Safari | No | `GetSafariZoneFlag()` |
| Battle Frontier: Pike/Pyramid | No | `InBattlePike()` / `InBattlePyramid()` / layout |
| Dobles salvajes | No aplica hoy | Verificar si una opción de Modern los añade |

Puntos de código relevantes:

- `src/wild_encounter.c:535`, `:544`, `:555`, `:928`: llamadas actuales a `CreateWildMon`.
- `src/wild_encounter.c:688-705`: hierba normal y brotes.
- `src/wild_encounter.c:724-737`: surf.
- `src/wild_encounter.c:764`: Rock Smash.
- `src/wild_encounter.c:903`: Sweet Scent.
- `src/wild_encounter.c:989`: pesca.
- `src/wild_encounter.c:644`, `:788`: Battle Pike.
- `src/wild_encounter.c:650`, `:805`: Battle Pyramid.
- `src/battle_setup.c:432-439`: Safari compartido con wild battle.

### Especie final en pesca

`FishingWildEncounter` registra `SetPokemonAnglerSpecies(species)` (`src/wild_encounter.c:988`) con el valor devuelto por `GenerateFishingWildMon`, que hoy es la especie original. Con PIN o randomizador, debe devolverse y registrarse la **especie final**.

---

## 6. Estado y ciclo de vida

### Configuración y estado activo

- El borrador de UI es independiente del PIN activo.
- Cancelar con B conserva el PIN anterior.
- `ACTIVATE PIN` valida y aplica; si es válido, cierra y vuelve al mundo.
- `CLEAR PIN` pide confirmación `YES`/`NO` y, si se confirma, elimina el PIN inmediatamente. La decisión de usabilidad **modifica el plan original**, que indicaba borrado inmediato sin confirmación.
- `PERSISTENT` sigue activo tras cada encuentro; `ONCE` se consume en la primera batalla modificada.
- El estado activo se muestra de forma inequívoca en la pantalla de configuración y en la etiqueta del menú START.

### Reset

- `WildOverride_Reset()` al arrancar y al volver al menú principal: `CB2_InitMainMenu` (`src/main_menu.c:783`).
- `WildOverride_Reset()` en nueva partida: `NewGameInitData` (`src/new_game.c:182`, llamado desde `src/overworld.c:1804`).
- Verificar que la carga de partida desde el menú principal pasa por el reset; si el flujo de debug la evita, añadir el hook correspondiente.
- Los save states del emulador pueden preservar EWRAM; es aceptable y debe documentarse.
- El PIN se pierde al cargar partida o reiniciar. Mostrar un aviso **una vez por sesión** al activar el PIN.

### Presupuesto de memoria y estrategia EWRAM

Medición real del baseline (HEAD `cbeb4f254`, GCC 13.2.0, `make modern`):

| Región | Usado | Total | Libre | Uso |
|---|---:|---:|---:|---:|
| EWRAM | 261.160 B | 262.144 B | **984 B** | 99,62% |
| IWRAM | 26.288 B | 32.768 B | 6.480 B | 80,22% |
| ROM | 23.196.744 B | 33.554.432 B | — | 69,13% |

El estado del PIN es pequeño (`struct WildOverrideState` ≈ 8–12 B), pero la UI del motor usa tareas, sprites y ventanas que también viven en EWRAM. **No se pueden añadir arrays grandes ni buffers nuevos sin justificarlo.**

Reglas obligatorias:

- Mantener `WildOverrideState` en EWRAM y por debajo de **32 B**.
- No añadir arrays globales nuevos en EWRAM. Reutilizar los pools existentes de tareas, sprites, ventanas y paletas.
- No ampliar `gTasks`, `gSprites` ni estructuras equivalentes sin una medición previa.
- Cargar solo el sprite visible y reutilizar una única paleta para la vista previa.
- Preferir stack/estado local para el borrador de UI; no duplicar el estado activo.
- Si el estado no cabe, evaluar IWRAM solo para datos pequeños y calientes; nunca para buffers gráficos.
- Compilar después de cada fase y registrar el margen real.
- Objetivo: **≥ 512 B libres en EWRAM** al terminar la feature. Mínimo absoluto: **≥ 256 B**. Si se baja del mínimo, parar y rediseñar antes de continuar.
- Añadir W44: “Presupuesto EWRAM” con el margen medido en el build final.

---

## 7. Interfaz

### Menú START

- Añadir `WILD PIN` como entrada directa del menú normal.
- `sCurrentStartMenuActions` tiene capacidad 9 (`src/start_menu.c:87`); el menú normal usa 8 acciones y añadir el PIN lo deja exactamente en 9.
- `AppendToList` no comprueba límites (`src/start_menu.c:1508-1512`). Añadir una comprobación/assert para evitar desbordes si upstream añade otra acción.
- Añadir también al menú DEBUG para no perder el acceso cuando `VAR_DEBUG_OPTIONS == 1`; el menú DEBUG usa 8 acciones y también cabe en 9.
- No habilitar el PIN en combate, scripts o zonas incompatibles. Al cerrar, restaurar el mundo y el control del jugador.
- La etiqueta `WILD PIN` debe cambiar de estado visible, por ejemplo `WILD PIN` / `WILD PIN ACTIVE`, sin depender solo del color.
- Todos los textos deben salir de una tabla centralizada para facilitar la traducción futura.

### Configuración

Campos:

| Campo | Valores |
|---|---|
| `SPECIES` | 001–386, sin requisitos de captura o desbloqueo |
| `LEVEL` | `NATURAL` o 1–100 |
| `MODE` | `ONCE` / `PERSISTENT` |
| `SHINY` | `NATURAL` / `FORCED` |
| `ACTIVATE PIN` | Valida, avisa si es la primera activación de la sesión y aplica |
| `CLEAR PIN` | Confirmación `YES`/`NO`; elimina el PIN |

- Abrir con la configuración activa o con los defaults: nivel natural, `ONCE`, shiny natural.
- `B` cancela cambios no confirmados.
- Mostrar banner/estado activo con texto, no solo color.
- `ACTIVATE PIN` cierra y vuelve al mundo con confirmación breve.
- `CLEAR PIN` no debe ejecutarse por un toque accidental.
- Textos en inglés por ahora, pero centralizados y sin literales dispersos.

### Selector de especies

- Lista en orden nacional 001–386.
- Seis filas visibles.
- Vista previa frontal **estática**; se carga solo el sprite visible.
- Si `SHINY = FORCED`, la vista previa usa la paleta shiny.
- Número nacional, nombre y tipos.
- Reutilizar nombres, sprites y tablas de conversión del motor.
- No asumir que ID interno y número nacional coinciden.
- Excluir huevos, huecos, identificadores especiales y entradas no válidas.
- Permitir las 386 especies aunque no se hayan visto.

Controles:

| Botón | Acción |
|---|---|
| D-pad arriba/abajo | Navegar |
| D-pad izquierda/derecha | Cambiar valores |
| Mantener dirección | Acelerar la navegación |
| L/R | Página anterior/siguiente |
| SELECT | Salto numérico |
| A | Confirmar |
| B | Regresar sin confirmar |
| START | Abrir el menú normal en exploración |

Salto numérico:

- Rango 001–386, edición dígito a dígito.
- Entrada fuera de rango: mostrar error y conservar el valor anterior; no hacer wrap-around.
- A posiciona la lista; B cancela.
- Mostrar el nombre de la especie seleccionada.

### Ciclo de vida gráfico

- Reservar ventanas y tareas; cargar solo el sprite visible.
- Liberar recursos del sprite anterior al cambiar.
- Actualizar textos y paletas.
- Restaurar callbacks al salir.
- Verificar límites de OAM, VRAM, paletas y heap.
- Manejar fallo de asignación sin bloquear el juego.
- Usar fundidos/transiciones del motor.

---

## 8. Shiny

### Natural

- Conservar la probabilidad y los modificadores existentes.
- No alterar el PID ni el OT.

### Forzado

- Reutilizar `FLAG_FORCE_SHINY`, ya soportado en `CreateBoxMon` (`src/pokemon.c:5070-5077`).
- Guardar el estado previo del flag, activarlo solo durante la creación del Pokémon y restaurarlo siempre.
- Mantener la naturaleza; el mecanismo existente ya la preserva.
- No cambiar el ID del entrenador ni re-rollear el PID después.
- Evitar bucles sin límite.
- Revisar interacciones con Synchronize y Cute Charm.

### Cadenas de Sweet Scent y pesca

Decisión: **Forced manda; la cadena sigue contando, pero no hace reroll** porque el Pokémon ya es shiny.

- Las cadenas actuales solo recrean el mon si aún no es shiny (`src/wild_encounter.c:853-897` y `936-981`).
- Con `FORCED`, no debe ejecutarse el reroll.
- La racha se incrementa igual que hoy.
- Verificar que la recreación, si ocurre, conserva la especie final del PIN.
- Probar `FORCED` + cadena de Sweet Scent y `FORCED` + cadena de pesca.

---

## 9. Nivel, Repel y dificultad

- `NATURAL` conserva el nivel calculado por `ChooseWildMonLevel`, incluido el escalado de dificultad Hard por medallas (`src/wild_encounter.c:284-350`).
- `CUSTOM` usa exactamente el nivel 1–100 elegido, sin escalado adicional.
- El Repel se evalúa con el **nivel original**, antes del override, tal como indica el plan.
- Consecuencia aceptada: un PIN de nivel 1 puede aparecer en una zona con Repel si el encuentro original superaba el umbral. Documentarlo en `docs/WILD_ENCOUNTERS.md`.

---

## 10. Build reproducible

- Compilar solo con `make tools` + `make modern`; salida `pokeemerald_modern.gba`. En un checkout limpio, `make modern` por sí solo falla porque los host tools aún no existen.
- Toolchain **verificado**: `devkitpro/devkitarm:20230928` = devkitARM release 62 / GCC 13.2.0.
  - Digest del manifiesto multi-arquitectura: `sha256:3e5feba25d62be549866a72a8469c224c46e556a6ffec61d5d2952029d6060cb`.
  - El GCC 16.1.0 instalado en local **no sirve**: falla con `-Wincompatible-pointer-types` en `src/data/battle_anim.h`. No usarlo para builds de release.
- No usar `latest`. `Dockerfile.build` ya existe y es multi-stage:
  - etapa `toolchain`: imagen devkitARM fijada por digest;
  - etapa final: `debian:bookworm-slim@sha256:e67eeead736ff7bbe258ef088bff683635c561b1fcfefad0806c1df4ab49ce0e`, con `build-essential`, `libpng-dev`, `pkg-config`, `git` y `python3`;
  - copia `/opt/devkitpro/devkitARM` desde la etapa anterior;
  - `CMD` ejecuta `make tools` y después `make modern`.
- `scripts/build.sh`:
  - build limpio;
  - ejecutar **primero** `make tools`;
  - ejecutar `make modern`;
  - comprobar que el ROM existe y no está vacío;
  - ejecutar `scripts/validate-rom.py`;
  - copiar a `dist/modern-emerald-wild-<version>.gba`;
  - generar `.sha256`.
- `scripts/validate-rom.py`:
  - tamaño real esperado de 32 MB, no solo `0xC0`;
  - game code `BPEE`;
  - byte fijo `0x96` en `0xB2`;
  - checksum de cabecera.
- Reproducibilidad verificada en baseline: dos builds limpios independientes produjeron el mismo SHA-256, `3dd70bfe02178f5347168b0d9817e5e86b8216023884bc37753a9c0352ff2615`. Repetir la comprobación con la feature.
- `UPSTREAM.md` debe registrar SHA base, versión, compilador y modificaciones locales.

---

## 11. CI/CD

### Build

- Disparar en push a `main` y `feat/wild-pin`, y en PR a `main`.
- Permisos `contents: read`.
- Concurrency con cancelación.
- Checkout con submódulos si aplica; `persist-credentials: false`.
- Construir la imagen con `TOOLCHAIN_IMAGE`.
- Ejecutar el build dentro del contenedor.
- Subir `dist/` como artefacto con retención limitada.
- Reemplazar el workflow upstream que compila `followers` con agbcc.

### Release

- Disparar solo en tags `v*`.
- Permisos `contents: write` únicamente en el job de publicación.
- Verificar que el commit del tag pertenece al historial de `main` (`git merge-base --is-ancestor`).
- Validar SemVer `vX.Y.Z` con sufijos opcionales.
- Compilar y validar antes de publicar.
- Publicar `.gba` y `.sha256`.
- No publicar si el build o la validación fallan.
- Si la release ya existe, no sobrescribirla automáticamente: decidir explícitamente si se completan assets faltantes o se aborta con warning.
- Separar build (lectura) de publicación (escritura) si es viable.
- Proteger `main` y tags; habilitar Actions en el fork.
- La ROM contiene material protegido: respetar derechos de distribución.

---

## 12. Pruebas

### Casos base W01–W30

Se mantienen los casos del plan original: selección de especie, Deoxys, especies no descubiertas, Once/Persistent, Clear, niveles natural/1/100, shiny forzado, cancelar, cambio de mapa, reinicio/carga, captura, huir, derrotar, Repel, randomizador, entrenador, legendario estático, encuentro rechazado, valores inválidos, todos los terrenos elegibles, Safari/brotes/errantes/scripts, ausencia de PIN, navegación repetida, guardado, tags y build fallido. La UI se entrega en inglés, con textos centralizados para la traducción futura.

### Casos añadidos W31–W45

| ID | Caso | Resultado esperado |
|---|---|---|
| W31 | PIN + randomizador | La especie final es la del PIN |
| W32 | Shiny forzado + cadena Sweet Scent | Shiny válido, sin reroll, cadena incrementada |
| W33 | Shiny forzado + cadena de pesca | Shiny válido, especie final correcta |
| W34 | Repel + PIN nivel 1 | Se aplica el PIN; el Repel usó el nivel original |
| W35 | Safari / Pyramid / Pike / brote | Sin modificación y sin consumir Once |
| W36 | Pesca con PIN | El registro de pesca guarda la especie final |
| W37 | Menú START con todas las flags | No desborda `sCurrentStartMenuActions` |
| W38 | Salto numérico inválido | Error, conserva valor anterior, sin wrap |
| W39 | Clear PIN y cancelar confirmación | El PIN sigue activo |
| W40 | Guardar/cargar con PIN activo | PIN eliminado; aviso mostrado una vez |
| W41 | Hard + nivel natural/personalizado | Natural escala; personalizado es exacto |
| W42 | Altering Cave | Elegible como cueva |
| W43 | Menú DEBUG | `WILD PIN` accesible sin desbordar |
| W44 | Presupuesto EWRAM | ≥ 512 B libres (mínimo 256 B) y sin arrays nuevos no justificados |
| W45 | Build reproducible | Dos builds limpios con `Dockerfile.build` producen el mismo SHA-256 |

### Fase futura de localización (fuera de esta entrega)

Cuando se aporte la traducción del juego:

- W46: baseline en español sin textos ingleses visibles.
- W47: UI nueva en español, acentos y etiquetas largas correctas.
- Sustituir la tabla centralizada de textos sin tocar la lógica.

### Matriz manual

- mGBA standalone.
- mGBA en Steam Deck/EmuDeck.
- Núcleo mGBA en RetroArch.
- Android y hardware real: opcionales.
- Documentar versión de emulador y ROM probada.
- Probar primera/última especie, nombres largos, paletas, navegación rápida, cambios repetidos de pantalla, ciclos de combate y agotamiento de recursos.

---

## 13. Fases de implementación

Todas las fases se desarrollan en `feat/wild-pin` y se entregan en la misma PR.

1. **Fase 0 — Preparación**
   - Crear rama desde `main`.
   - Confirmar SHA base y toolchain.
   - Build limpio de referencia con `Dockerfile.build` y comparar SHA-256.
   - Crear `UPSTREAM.md`.
   - Sustituir el workflow upstream por el build moderno.

2. **Fase 1 — Núcleo y presupuesto de memoria**
   - Implementar estado, validación, `WildOverride_Resolve`, `WildOverride_OnEncounterStarted` y reset.
   - POC interna con especie fija, sin UI.
   - Medir EWRAM/IWRAM con el estado y una tarea mínima; registrar el margen y validar W44.
   - Tests unitarios de funciones puras donde sea viable.

3. **Fase 2 — Integración de encuentros**
   - Refactorizar el orden randomizador → PIN.
   - Añadir gating de elegibilidad.
   - Integrar hierba, cueva, surf, pesca, Feebas, Rock Smash y Sweet Scent.
   - Implementar consumo de `ONCE` en inicio real de batalla.
   - Excluir Safari, Pyramid, Pike, brotes, errantes y estáticos.
   - Corregir la especie final de pesca.

4. **Fase 3 — Menú y configuración**
   - Añadir `WILD PIN` a START normal y DEBUG.
   - Pantalla de configuración en inglés: `SPECIES`, `LEVEL`, `MODE`, `SHINY`, `ACTIVATE PIN` y `CLEAR PIN` con confirmación.
   - Aviso de RAM una vez por sesión.
   - Mensaje breve tras consumir `ONCE`.
   - Textos centralizados para la traducción futura.

5. **Fase 4 — Selector**
   - Lista de 386 especies.
   - Preview estática; paleta shiny si `FORCED`.
   - Navegación con aceleración.
   - Salto numérico.
   - Ciclo de vida de ventanas, sprites y paletas.
   - Textos centralizados y sin literales dispersos.

6. **Fase 5 — Shiny y cadenas**
   - Reutilizar `FLAG_FORCE_SHINY` con set/restore seguro.
   - Verificar Synchronize/Cute Charm.
   - Ajustar interacción con cadenas de Sweet Scent y pesca.

7. **Fase 6 — Regresión y pruebas**
   - W01–W45.
   - mGBA, Steam Deck y RetroArch.
   - Memoria (EWRAM/IWRAM), guardado/carga y recursos gráficos.
   - Reproducibilidad final con dos builds limpios.

8. **Fase 7 — Documentación y release**
   - `docs/WILD_ENCOUNTERS.md`, `docs/TESTING.md`, `UPSTREAM.md`.
   - Revisar PR y CI.
   - Tag `v1.0.0` solo después del merge a `main`.
   - Verificar release con `.gba` y `.sha256`.

9. **Fase futura — Localización**
   - Recibir la traducción del juego y su licencia.
   - Sustituir la tabla centralizada de textos.
   - Verificar acentos, anchos y W46/W47.
   - Entregar en una PR separada.

---

## 14. Criterios de aceptación

- [ ] Toda la funcionalidad está en `feat/wild-pin` y en una única PR `feat(wild-pin): add wild encounter selector`.
- [ ] `main` no recibe commits directos de la feature.
- [ ] UI nueva en inglés temporal, con todos los textos centralizados para la traducción futura.
- [ ] Build limpio y reproducible con toolchain fijado.
- [ ] `Dockerfile.build` compila desde cero con devkitARM r62 fijado por digest; dos builds limpios dan el mismo SHA-256.
- [ ] Presupuesto EWRAM verificado: ≥ 512 B libres (mínimo absoluto 256 B) y sin arrays nuevos no justificados.
- [ ] `WILD PIN` accesible desde el menú START normal y DEBUG sin desbordar.
- [ ] Las 386 especies son seleccionables desde el inicio.
- [ ] Sprite, nombre, número y tipos correctos.
- [ ] Nivel natural/personalizado y `ONCE`/`PERSISTENT` funcionan.
- [ ] Shiny forzado funciona y las cadenas se comportan como se decidió.
- [ ] El PIN prevalece sobre el randomizador.
- [ ] Safari, Pyramid, Pike, brotes, errantes y estáticos quedan intactos.
- [ ] Encuentros rechazados no consumen `ONCE`.
- [ ] La pesca registra la especie final.
- [ ] El formato de guardado no cambia.
- [ ] W01–W45 documentados; mGBA y Steam Deck superados.
- [ ] La PR incluye evidencia de build, tests y SHA-256.
- [ ] Tags `v*` válidos sobre `main` generan release con `.gba` y `.sha256`.
- [ ] Un build fallido no genera release.

---

## 15. Riesgos y decisiones pendientes

- **Traducción futura**: el usuario aportará una traducción del juego más adelante. Hasta entonces, baseline y UI nueva quedan en inglés.
- La traducción del baseline es mucho mayor que Wild PIN: se entregará en una PR/subproyecto separado.
- Para facilitar la traducción, no dispersar literales: centralizar todos los textos nuevos y usar placeholders.
- Verificar en la fase de localización el ancho de textos como `PERSISTENT`, `SHINY` o los avisos largos en ventanas de 240×160.
- Verificar en la fase de localización el renderizado de `á`, `é`, `í`, `ó`, `ú`, `ñ`, `¿` y `¡`.
- Toolchain resuelto: `devkitpro/devkitarm:20230928` (r62/GCC 13.2.0) y `debian:bookworm-slim` fijados por digest. Si se exige reproducibilidad bit a bit de los host tools, fijar también versiones de paquetes Debian o usar un snapshot.
- **EWRAM al 99,62%**: el estado del PIN cabe, pero la UI y los recursos gráficos deben reutilizar pools existentes. Medir el margen en la fase 1 y no bajar de 256 B libres.
- El GCC 16.1.0 local no es compatible con este código; los builds de desarrollo y release deben usar r62 (Docker o una instalación local equivalente).
- Confirmar si alguna opción de Modern Emerald añade dobles salvajes; hoy no se han encontrado.
- Verificar el mensaje post-batalla para `ONCE`: si el motor no permite inyectarlo sin script, mostrar el aviso en START y documentar la limitación.
- Verificar el comportamiento de `FLAG_FORCE_SHINY` si otro script lo deja activo; la implementación debe guardar/restaurar su estado.
- Revisar el límite del menú START si upstream añade nuevas acciones.
- No prometer compatibilidad con PkHex/PKSM ni con saves de Esmeralda original.
- La ROM completa contiene material protegido; la publicación debe respetar derechos.

---

## 16. Referencias

- Historial: este documento es la revisión 5; las revisiones anteriores se conservan en el historial de la conversación y en el zip de origen.
- Upstream: <https://github.com/resetes12/pokeemerald>
- Base hispana de referencia para la fase futura: <https://github.com/ivaantxo/Pokeemerald-Base-Hispana>
- `charmap.txt` para acentos y signos españoles (fase de localización).
- `INSTALL.md`, `Makefile`, `README.md`.
- `src/wild_encounter.c`, `src/start_menu.c`, `src/main_menu.c`, `src/new_game.c`, `src/overworld.c`.
- `src/pokemon.c`, `src/tx_randomizer_and_challenges.c`.
- `include/pokemon.h`, `include/constants/species.h`, `include/constants/pokedex.h`.
- `pret/pokeemerald`, mGBA.
- Bocetos: `.plans/initial/modern-emerald-wild-plan/images/`.
