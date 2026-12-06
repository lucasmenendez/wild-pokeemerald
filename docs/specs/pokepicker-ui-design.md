# PokePicker — plan de implementación del rediseño

Class: architectural

**Proyecto:** [lucasmenendez/wild-pokeemerald](https://github.com/lucasmenendez/wild-pokeemerald) · Modern Emerald (GBA)  
**Base de trabajo:** [PR #1](https://github.com/lucasmenendez/wild-pokeemerald/pull/1), rama `feat/wild-pin`  
**Fecha:** 2026-12-06 · **Estado:** propuesta de implementación, no código ejecutado  
**Idioma de la UI:** inglés, preparado para español. **Resolución:** 240 × 160 px.

## 0. Resumen y decisiones

Rediseñar el selector de encuentros salvajes existente como una pantalla de juego integrada, llamada **PokePicker**. El término visible `PIN` se sustituye por `PICK`. El subsistema `WildOverride` conserva su API, reglas, estado RAM y comportamiento de encuentros; PokePicker es su capa de presentación.

| Decisión | Resultado |
|---|---|
| Nombre del producto | `PokePicker` (entrada normal); `PokePicker+` cuando hay pick activo, sujeto a verificación de ancho |
| Entrada sin pick | `CONFIG`: crear un pick |
| Entrada con pick | `ACTIVE`: consultar el pick real y desactivarlo, sin edición directa |
| Especies | Pokédex nacional 001–386, sin requisitos de captura o desbloqueo |
| Navegación | D-pad arriba/abajo una especie; izquierda/derecha una página de seis; L/R atajos existentes no anunciados |
| Salto | SELECT abre los tres dígitos; A posiciona la lista, no elige la especie |
| Activación | Solo desde CONFIG, con advertencia de RAM la primera vez, éxito y vuelta al campo |
| Desactivación | Confirmación YES/NO (NO inicialmente), regreso a CONFIG conservando como borrador los valores del pick que se acaba de borrar |
| Assets | Exclusivamente recursos ya presentes en el propio repositorio y composición gráfica original de PokePicker. Sin importar Worped, Mudskip, RavePossum ni código de otras ramas externas |
| Alcance | UI, entrada START, textos, gestión de recursos, documentación y pruebas; no cambios en el comportamiento de encuentros |

La última decisión implica que los nuevos fondos, paneles, indicadores y tilemaps serán una composición propia usando la paleta propuesta y primitivas/recursos existentes. No se descargan packs gráficos externos. Los PNG de este paquete son referencias visuales, **no** assets GBA listos para compilar.

![Vista general de los diez mockups](preview/overview.png)

## 1. Baseline auditado

Referencias leídas directamente de `feat/wild-pin` (los SHA de abajo son **blobs**, no commits):

| Archivo | Blob SHA | Responsabilidad actual |
|---|---|---|
| [`src/wild_override_menu.c`](https://github.com/lucasmenendez/wild-pokeemerald/blob/feat/wild-pin/src/wild_override_menu.c) | `af30d1ad094deb394e1c4fa224e64ea6f5d42cf1` | Overlay, tarea, ventanas, estado de UI, navegación y preview |
| [`src/wild_override_text.c`](https://github.com/lucasmenendez/wild-pokeemerald/blob/feat/wild-pin/src/wild_override_text.c) | `992c2279a3ebbadb7bb9990481dd9b8538a8a633` | Textos centralizados en inglés |
| [`include/wild_override.h`](https://github.com/lucasmenendez/wild-pokeemerald/blob/feat/wild-pin/include/wild_override.h) | `0d06345fe8846a64de1d501957d19ef2729cd27b` | API y configuración del override |
| [`src/start_menu.c`](https://github.com/lucasmenendez/wild-pokeemerald/blob/feat/wild-pin/src/start_menu.c) | `370dfcec597f71f47e9521492eb6cd35b74d92da` | Entrada normal/debug y callback de apertura |
| [`src/graphics.c`](https://github.com/lucasmenendez/wild-pokeemerald/blob/feat/wild-pin/src/graphics.c) | `c50a1deabb624e17d7a359b292b418c6c1ab0a62` | Definiciones de gráficos compartidos |
| [`graphics_file_rules.mk`](https://github.com/lucasmenendez/wild-pokeemerald/blob/feat/wild-pin/graphics_file_rules.mk) | `d3074d1e0d3e4b4fdf08eb53a8af1439d513a20f` | Generación de gráficos y paletas |
| [`src/pokemon_summary_screen.c`](https://github.com/lucasmenendez/wild-pokeemerald/blob/feat/wild-pin/src/pokemon_summary_screen.c) | `902cbd3c86ff3282fba7c7cf287e1f2d688b4c25` | Referencia local de iconos de tipos y controles |
| [`docs/WILD_ENCOUNTERS.md`](https://github.com/lucasmenendez/wild-pokeemerald/blob/feat/wild-pin/docs/WILD_ENCOUNTERS.md) | `519c1eeed77529fa10e7cd0b69ec9fcc9ea778ce` | Contrato funcional vigente |
| [`docs/TESTING.md`](https://github.com/lucasmenendez/wild-pokeemerald/blob/feat/wild-pin/docs/TESTING.md) | `8e15172cb965a15d92ff2fb286c6effbc747d91e` | Matriz de pruebas y estado de regresión |
| [`UPSTREAM.md`](https://github.com/lucasmenendez/wild-pokeemerald/blob/feat/wild-pin/UPSTREAM.md) | `0980e0844e62ea923a42d439b19c40542d214548` | SHA base, toolchain y deltas locales |

Revalidar los SHA o registrar el nuevo HEAD al empezar. La UI actual es un overlay de BG0 con `WindowTemplate` de 28 × 18 tiles, origen (1,1), paleta 15, `baseBlock=1`. `DrawWildPinMenu` rellena la ventana y copia a VRAM; `Task_WildPinMenu` delega en los handlers de cada estado. `WildOverride_ShowMenu` reserva memoria, construye una lista de números nacionales válidos y empieza siempre en CONFIG. `DestroyPreview` libera el sprite; el cierre restaura OBJ palette 0, borra la ventana y desbloquea el campo.

Los mockups requieren un canvas completo de 30 × 20 tiles; **no** se pueden implementar sustituyendo únicamente las coordenadas del texto en la ventana existente. La decisión propuesta es una pantalla dedicada, con ownership gráfico explícito y retorno por el ciclo de vida de campo del motor. Validar primero la vía exacta de transición usada por las interfaces nativas de este fork. No ejecutar el overlay y la nueva pantalla simultáneamente.

### 1.1. Invariantes del subsistema

- `WildOverrideConfig.species` es un ID interno, no el número de Pokédex; convertir en el límite UI.
- `level = 0` representa NATURAL; niveles explícitos 1–100.
- ONCE consume solo al inicio de una batalla elegible modificada; PERSISTENT no se consume automáticamente.
- SHINY NATURAL conserva el cálculo existente; FORCED conserva la implementación actual.
- Randomizador antes de override; Repel antes del override; conservar los gates de encuentros especiales.
- La configuración vive en RAM. No alterar SaveBlocks, RNG, tablas de encuentros, integración de pesca o reset.
- No añadir filtros, buscador alfabético, animaciones de combate, captura automática ni nuevas especies.

## 2. Arquitectura y navegación

```mermaid
flowchart TD
  FIELD[Overworld] --> START[START menu]
  START --> OPEN[PokePicker]
  OPEN --> Q{WildOverride_IsActive?}
  Q -->|No| CONFIG[CONFIG]
  Q -->|Sí| ACTIVE[ACTIVE]
  CONFIG -->|A en Species| SPECIES[SPECIES]
  SPECIES -->|SELECT| JUMP[JUMP]
  JUMP -->|A válido / B| SPECIES
  JUMP -->|Número inválido| JUMP
  SPECIES -->|A acepta / B cancela| CONFIG
  CONFIG -->|A en Activate| VALID{Configuración válida?}
  VALID -->|No| CONFIG
  VALID -->|Sí| FIRST{Primera activación?}
  FIRST -->|Sí| WARNING[WARNING]
  WARNING -->|No / B| CONFIG
  WARNING -->|Yes| APPLY[WildOverride_Activate]
  FIRST -->|No| APPLY
  APPLY -->|OK| SUCCESS[SUCCESS]
  APPLY -->|Error| CONFIG
  SUCCESS -->|A / B / START| FIELD
  ACTIVE -->|A| CONFIRM[CONFIRM_DEACTIVATE]
  CONFIRM -->|No / B| ACTIVE
  CONFIRM -->|Yes| CLEAR[WildOverride_Clear]
  CLEAR --> CONFIG
  CONFIG -->|B / START| FIELD
  ACTIVE -->|B / START| FIELD
  SPECIES -->|START| FIELD
  JUMP -->|START| FIELD
  WARNING -->|START| FIELD
  CONFIRM -->|START| FIELD
```

### 2.1. Estado de UI y separación de datos

```mermaid
flowchart LR
  INPUT[JOY_NEW / JOY_REPEAT] --> UI[Task / callback de PokePicker]
  UI --> STATE[Estado UI: pantalla, foco, borrador, lista, dígitos]
  STATE --> RENDER[Renderizado de BG, texto, sprites]
  UI -->|Validate / Activate / Clear| CORE[WildOverride]
  CORE -->|IsActive / GetConfig| UI
  CORE --> RAM[Configuración activa y pending en RAM]
  CORE --> ENCOUNTER[Motor de encuentros existente]
  ASSETS[Assets del repositorio] --> RENDER
```

Estado recomendado (nombres y representación propuestos; adaptar al estilo C del repositorio):

```c
enum PokePickerScreen {
    POKE_PICKER_CONFIG,
    POKE_PICKER_SPECIES,
    POKE_PICKER_JUMP,
    POKE_PICKER_ACTIVE,
    POKE_PICKER_CONFIRM_DEACTIVATE,
    POKE_PICKER_WARNING,           // first-time activation warning
    POKE_PICKER_MESSAGE,           // SUCCESS, INVALID VALUE, error fallback
};

enum PokePickerConfigRow {
    POKE_PICKER_ROW_SPECIES,
    POKE_PICKER_ROW_LEVEL,
    POKE_PICKER_ROW_MODE,
    POKE_PICKER_ROW_SHINY,
    POKE_PICKER_ROW_ACTIVATE,
    POKE_PICKER_ROW_COUNT,
};
```

`PokePickerMenu` contiene `struct WildOverrideConfig draft`, snapshot de `activeConfig` cuando procede, pantalla, foco, scroll, fila, latch de paginado, lista de números nacionales, dígitos, posición, elección YES/NO, dirty flags, error, IDs de ventanas, sprites, tareas y recursos gráficos de su propiedad. Inicializar IDs a sus sentinelas; no usar `0` como ID inválido si es un ID real.

`POKE_PICKER_MESSAGE` cubre SUCCESS tras una activación válida, `INVALID VALUE` tras un salto o una validación fallida y cualquier notificación no interactiva. `messageReturn` decide el destino al cerrar. No existe un estado separado de confirmación de activación: la primera activación usa `POKE_PICKER_WARNING`; las siguientes van de CONFIG a Validate/Activate y después a MESSAGE.

- CONFIG y SPECIES editan exclusivamente el borrador. El cursor provisional de SPECIES no cambia `draft.species` hasta A.
- ACTIVE lee `WildOverride_IsActive()` y `WildOverride_GetConfig()` al abrir; no mostrar datos provisionales. Si no está activo, ir a CONFIG.
- SUCCESS lee el resultado realmente activado, no una propuesta fallida.
- Al confirmar desactivación, copiar config activa a `draft` **antes** de llamar a `WildOverride_Clear`, actualizar estado y volver a CONFIG. Si se cierra sin activar, el borrador se descarta; al abrir sin pick de nuevo se recuperan los defaults actuales (Bulbasaur, NATURAL, ONCE, NATURAL).
- No añadir persistencia del borrador ni duplicar el estado de encuentros.

```mermaid
sequenceDiagram
  participant P as Jugador
  participant U as PokePicker
  participant W as WildOverride
  P->>U: START → PokePicker
  U->>W: IsActive()
  alt Hay pick activo
    U->>W: GetConfig()
    U-->>P: ACTIVE (solo lectura)
    P->>U: A: Deactivate
    U-->>P: Confirmación (NO)
    alt YES
      U->>U: Copiar configuración a draft
      U->>W: Clear()
      U-->>P: CONFIG
    else NO o B
      U-->>P: ACTIVE intacta
    end
  else No hay pick
    U-->>P: CONFIG
    P->>U: Selección y parámetros
    P->>U: A: Activate
    U->>W: Validate(draft)
    opt Primera activación
      U-->>P: Aviso de RAM
      P->>U: YES (si NO, no aplicar)
    end
    U->>W: Activate(draft)
    U-->>P: SUCCESS solo si TRUE
    P->>U: A / B / START
    U-->>P: Volver al campo
  end
```

## 3. Especificación visual

### 3.1. Sistema de diseño

Estética inspirada en PokéNav/Pokédex de Modern Emerald; fondo verde claro, paneles crema, cabecera y barra inferior oscuras; selección verde, desactivación roja. La identidad se construye con un radar sencillo de diseño propio, sin depender de un pack externo.

| Token | RGB888 de diseño | Uso |
|---|---|---|
| `header` | `#183F3B` | Cabecera y footer |
| `primary` | `#31755B` | Acción principal, confirmación |
| `accent` | `#77B39B` | Divisor, radar |
| `background` | `#D9E8D9` | Fondo |
| `surface` | `#F8F6DF` | Tarjetas y filas |
| `selected` | `#A8D1AD` | Foco actual |
| `text` | `#233B38` | Texto principal |
| `muted` | `#527165` | Etiquetas |
| `border` | `#41675A` | Contornos |
| `danger` | `#B74E52` | Desactivar, error |
| `danger_border` | `#82363B` | Contorno de acción destructiva |
| `light` | `#F3F8E9` | Texto sobre oscuro |

Paleta conceptual, no fichero `.pal` definitivo. Cuantizar RGB888 a BGR555 y asignar como máximo 16 índices por banco 4bpp incluyendo índice 0. Colores secundarios del mockup (radar, sombras, filas alternas, modal) pueden requerir otro banco de paleta o aproximarse a los anteriores. Mantener el contraste y la semántica. No aplicar cuantización a los sprites Pokémon o iconos de tipos compartidos.

Componentes: cabecera de 24 px, footer de 20 px, panel de especie de 80 × 108 px, fila de configuración, selector de valor, lista de seis filas, cursor triangular, barra de scroll, acción primaria/peligro, badge de estado, selector numérico, diálogo YES/NO. Todos los componentes se deben construir con tiles reutilizables, rellenos de ventanas y texto dinámico. Los rectángulos de 14–15 px de las filas son áreas de texto, no una exigencia de alinear cada límite a un tile; BG tilemap se alinea a 8 px y las posiciones internas de texto pueden ser en píxeles.

- Usar las fuentes del motor (`FONT_NORMAL`, `FONT_SMALL`), `GetStringWidth` o API equivalente para centrar/ajustar; el lettering de los mockups es una aproximación bitmap original, no la fuente final del juego.
- No usar escalado fraccional, antialias ni texto prerenderizado en los tiles.
- **Reutilización preferente de assets**: si el proyecto ya dispone de un sprite o icono de UI (botones A/B/SELECT/D-pad, cursores, marcos, iconos de estado o de tipo), reutilizarlo antes de dibujar uno nuevo. Aplica a toda la UI del juego, no solo a PokePicker. Documentar la ruta de origen y no duplicar arte externo.
- El foco debe distinguirse por cursor + relleno/contorno, no únicamente color. Las acciones no enfocadas no muestran cursor.
- Vista previa frontal de la especie a 48 × 48 px (escala 0,75 del sprite nativo de 64 × 64, sin deformar ni inventar arte), centrada en la ficha; así las especies grandes no pisan el número ni el nombre.
- Etiquetas de tipo de 32 × 16 px usando `graphics/types/` (reutilización nativa), ocultar el segundo cuando coincida o no exista.
- Las coordenadas de las siguientes tablas son de pantalla completa, origen superior izquierdo. Transformar a coordenadas locales de cada ventana cuando se use el sistema de texto.

### 3.2. Entrada START

Conservar la posición actual de la opción, en los menús normal y debug donde ya está disponible. Renombrar `WILD PIN` a `PokePicker`, y `WILD PIN+` a `PokePicker+`. No cambiar elegibilidad. Medir ambas etiquetas con `FONT_NORMAL` y el ancho efectivo de `AddStartMenuWindow`; si no caben, adaptar el ancho/posición del menú de forma controlada sin ocultar el mapa o recortar otros textos. Alternativa si el signo `+` no cabe: indicador gráfico pequeño dentro de la fila. El nombre no debe truncarse. No se requiere rediseño del menú START general.

### 3.3. CONFIG — sin pick activo

![CONFIG](mockups/01-config.png)
![CONFIG con foco en nivel](mockups/02-config-level.png)

| Región | x | y | w | h |
|---|---:|---:|---:|---:|
| Cabecera | 0 | 0 | 240 | 24 |
| Ficha | 8 | 28 | 80 | 108 |
| Species | 96 | 28 | 136 | 24 |
| Level | 96 | 56 | 136 | 14 |
| Mode | 96 | 72 | 136 | 14 |
| Shiny | 96 | 88 | 136 | 14 |
| Activate Pick | 96 | 108 | 136 | 28 |
| Footer | 0 | 140 | 240 | 20 |

Cabecera `PokePicker` + `NO PICK`. Tarjeta de especie siempre muestra el borrador actual. Foco inicial SPECIES. Fila de especie abre el selector con A. Nivel, modo y shiny cambian con izquierda/derecha. Activación única acción final; no ofrecer DEACTIVATE aquí. Up/down recorren cinco focos de forma circular (mantener navegación actual). A sobre un selector horizontal no confirma nada; izquierda/derecha son los controles de cambio. Footer `A SELECT`, `< > CHANGE`, `B BACK`.

Nivel mantiene semántica de la implementación: derecha desde NATURAL → 1, incrementa hasta 100 y se detiene; izquierda desde NATURAL → 100, decrementa y de 1 → NATURAL; mantener key repeat. ONCE/PERSISTENT y NATURAL/FORCED alternan con pulsaciones discretas. B o START cierran sin aplicar cambios.

### 3.4. SPECIES — selector nacional

![SPECIES](mockups/03-species.png)

| Región | x | y | w | h |
|---|---:|---:|---:|---:|
| Cabecera | 0 | 0 | 240 | 24 |
| Rango visible y flechas | 8 | 28 | 128 | 12 |
| Lista | 8 | 42 | 128 | 94 |
| Scroll | 139 | 44 | 3 | 90 |
| Ficha | 152 | 28 | 80 | 108 |
| Footer | 0 | 140 | 240 | 20 |

Seis filas con número y nombre; el rango superior se deriva del primer y último número válidos visibles, no de un contador de páginas fijo. El encabezado `001/386` representa número nacional enfocado / límite nacional, no índice interno. Scroll proporcional a `speciesScroll / maxScroll`, con thumb mínimo de 8 px. Tratar lista vacía o con ≤6 elementos sin división por cero.

| Control | Acción |
|---|---|
| ↑ / ↓ | Una especie, con key repeat; mantener límites del algoritmo actual |
| ← / → | Página anterior/siguiente de seis, circular; conservar latch al mantener pulsado |
| L / R | Atajo existente, no mostrado en la interfaz |
| SELECT | Abrir JUMP con los dígitos del número enfocado |
| A | Confirmar especie del borrador, volver a CONFIG (no activa el pick) |
| B | Volver a CONFIG sin cambiar la especie anterior |
| START | Cerrar PokePicker sin activar |

Reutilizar `BuildSpeciesList`, `GetIndexFromSpecies`, `MoveSpeciesCursor`, `PageSpeciesList`, `GetVisibleSpeciesNatNum`, `pageWrapLatch`. La última ventana se ancla a `maxScroll = max(0, total - 6)` y puede solaparse con la penúltima, conforme al código vigente. No forzar bloques fijos de seis que cambien la experiencia actual. Los rangos 001–006, 381–386 son ejemplos con lista completa. No suponer que los IDs internos son contiguos. El preview debe actualizarse al cambiar el número enfocado y no cargar sprites cuando solo cambia el indicador de foco de configuración.

### 3.5. JUMP — salto de número

![JUMP válido](mockups/04-jump.png)
![JUMP inválido](mockups/05-jump-invalid.png)

Panel x24 y32 w192 h100, tres celdas de 28 × 32 px en x72,106,140 y62. Dígito enfocado resaltado con flechas arriba/abajo. Nombre de especie actualizado inmediatamente, rango 001–386. Arriba/abajo incrementa/decrementa dígito circular 0–9; izquierda/derecha cambia posición circular 0–2; repetir según comportamiento vigente. Validar con `IsJumpNatNumValid`, que debe comprobar existencia en la lista, no solo el rango. A en número válido centra/posiciona la lista según `ConfirmJump` actual y vuelve a SPECIES. B recupera el cursor previo. START cierra.

Cambio de UX: número inválido (`000`, `387`, `999`, huecos si los hubiera) muestra `INVALID NUMBER` en la misma pantalla, sin transición a una página vacía de error; A inválida conserva dígitos y foco y emite `PlaySE(SE_FAILURE)`. `SE_FAILURE` es el efecto usado por la Pokédex y otras pantallas del fork para errores de selección. No editar el borrador hasta confirmar en SPECIES.

### 3.6. WARNING — primera activación de la sesión

![WARNING](mockups/06-warning.png)

Diálogo x32 y48 w176 h72 sobre CONFIG (compacto, 2026-12-06). Sin título y sin selector YES/NO: cuerpo `PICK IS NOT SAVED.` / `LOST ON LOAD OR RESET.` en y=20/36. **A** confirma y activa; **B** cancela, vuelve a CONFIG y deja el aviso pendiente; **START** sale. El footer muestra `A CONFIRM` / `B CANCEL`. El fondo de los paneles se sustituye por el fondo de la pantalla para que el modal no flote sobre marcos vacíos. Solo marcar aviso aceptado cuando la activación tiene éxito. Si `WildOverride_Activate` devuelve FALSE, no mostrar SUCCESS y no perder borrador.

### 3.7. SUCCESS — activación realizada

![SUCCESS](mockups/07-success.png)

Panel compacto x32 y48 w176 h72, título `PICK ACTIVATED!` en y=8 y nombre de especie en y=36. Mostrar solo tras `WildOverride_Activate` exitoso. Cualquier botón (`PRESS ANY KEY` en el footer) cierra y devuelve control al jugador. No abrir ACTIVE automáticamente tras el éxito; ACTIVE aparece al volver a entrar por START. El mensaje es informativo, no implica que se vaya a forzar un encuentro inmediatamente ni que un encuentro no elegible vaya a ser sustituido.

### 3.8. ACTIVE — gestión del pick existente

![ACTIVE Once](mockups/08-active-once.png)
![ACTIVE Persistent](mockups/09-active-persistent.png)

Se abre si `WildOverride_IsActive()` es TRUE. Mismo layout general de CONFIG, tarjeta de especie en x8 y28 w80 h108. Panel derecho: cabecera x96 y28 w136 h20 en texto claro sobre el relleno verde (`NEXT ENCOUNTER` o `ELIGIBLE ENCOUNTERS`); tres filas x96 y52/68/84 w136 h14 (nivel, modo, shiny); botón rojo x96 y104 w136 h24 (`DEACTIVATE PICK`). No hay línea de estado: se eliminó porque se solapaba con el botón (2026-12-06). Evitar “all encounters” sin matiz: el override solo afecta a encuentros elegibles.

Solo lectura: no hay flechas de edición ni cambio de especie. Único foco `DEACTIVATE PICK`. A abre diálogo, B/START devuelve al campo sin tocar el pick. Después de un ONCE consumido, la siguiente apertura muestra CONFIG. El nombre, tipo, nivel, modo y shiny corresponden al pick real; una configuración FORCED puede mostrar el sprite normal como preview de especie (no promete forma shiny exacta); preview shiny sería mejora opcional fuera de alcance.

### 3.9. CONFIRM_DEACTIVATE — confirmación destructiva

![CONFIRM_DEACTIVATE](mockups/10-deactivate.png)

Mismo componente compacto que WARNING (x32 y48 w176 h72, 2026-12-06); fondo ACTIVE, título `DEACTIVATE PICK?` en y=8, cuerpo `WILD ENCOUNTERS WILL\nRETURN TO NORMAL.` en y=28/44. Sin selector YES/NO: **A** invoca `WildOverride_Clear()` una sola vez, copia antes la configuración activa al borrador y vuelve a CONFIG; **B** vuelve a ACTIVE sin mutación; **START** cierra sin desactivar. El footer muestra `A CONFIRM` / `B CANCEL`. B nunca desactiva.

Decisión de modal: renderizar el diálogo con panel opaco, sin dimming de fondo. El blending por hardware interactúa con el lifecycle de fade-in/out y con el sprite de preview; la prioridad es legibilidad y restauración limpia. Si más adelante se quiere fondo oscurecido, se implementará como tilemap BG pre-renderizado que se carga y restaura con el modal, no con blending dinámico.

## 4. Inventario de assets: solo el repositorio propio

Los enlaces apuntan a la rama auditada. Los archivos PNG fuente están en el repositorio, los `.4bpp`, `.gbapal`, `.lz` se generan mediante el build donde corresponda. No confundir profundidad del PNG indexado con formato 4bpp final de GBA. No duplicar PNG compartidos en una carpeta nueva salvo justificación técnica.

### 4.1. Reutilización directa o a través del motor

| Asset / ruta | Formato comprobado o referencia | Uso | Estrategia |
|---|---|---|---|
| [`graphics/pokemon/bulbasaur/front.png`](https://github.com/lucasmenendez/wild-pokeemerald/blob/feat/wild-pin/graphics/pokemon/bulbasaur/front.png) y familia `graphics/pokemon/` | Bulbasaur 64 × 64, PNG indexado 4-bit; blob `846545a26824102fdf6752c33b548f0a41805f84` | CONFIG, SPECIES, ACTIVE | `CreateMonPicSprite_HandleDeoxys` y tablas del juego; no copiar por especie. Sprite real utilizado en los mockups |
| [`graphics/types/grass.png`](https://github.com/lucasmenendez/wild-pokeemerald/blob/feat/wild-pin/graphics/types/grass.png) | 32 × 16, PNG indexado 4-bit; blob `4432a52e68f7a6b7eb43f9f1eb042a4fc5e23685` | Etiqueta Grass | `gMoveTypes_Gfx` y paleta correspondiente; utilizado en los mockups |
| [`graphics/types/poison.png`](https://github.com/lucasmenendez/wild-pokeemerald/blob/feat/wild-pin/graphics/types/poison.png) | 32 × 16, PNG indexado 4-bit; blob `502dfae3770bcddd5e2a969402bf3b0e8d69aec6` | Etiqueta Poison | Mismo recurso compartido; utilizado en los mockups |
| [`graphics/types/`](https://github.com/lucasmenendez/wild-pokeemerald/tree/feat/wild-pin/graphics/types) | Lista build `types`: normal fight flying poison ground rock bug ghost steel mystery fire water grass electric psychic ice dragon dark fairy | Etiquetas dinámicas del resto de tipos | Reutilizar tabla de animaciones y mapeo de paletas de summary, no hardcodear el ID de sprite igual al tipo sin validarlo |
| [`graphics/types/move_types_1.pal`](https://github.com/lucasmenendez/wild-pokeemerald/blob/feat/wild-pin/graphics/types/move_types_1.pal), [`move_types_2.pal`](https://github.com/lucasmenendez/wild-pokeemerald/blob/feat/wild-pin/graphics/types/move_types_2.pal), [`move_types_3.pal`](https://github.com/lucasmenendez/wild-pokeemerald/blob/feat/wild-pin/graphics/types/move_types_3.pal) | JASC-PAL de 16 entradas cada una, archivos verificados | Colores de etiquetas | Usar `gMoveTypes_Pal` (3 bancos), conservar los índices originales |
| [`graphics/summary_screen/a_button.png`](https://github.com/lucasmenendez/wild-pokeemerald/blob/feat/wild-pin/graphics/summary_screen/a_button.png) | 16 × 16, indexado 4-bit, 16 entradas; blob `4607ca9da26c52a0147d04ed6ca11b8b79632c46` | Icono A en ayuda | Opcional si cabe junto a texto; usar el recurso nativo, no importarlo |
| [`graphics/summary_screen/b_button.png`](https://github.com/lucasmenendez/wild-pokeemerald/blob/feat/wild-pin/graphics/summary_screen/b_button.png) | 16 × 16, indexado 4-bit, 16 entradas; blob `32ce28e04a317c1f208ee363e9b52d9fdbafd0e9` | Icono B en ayuda | Igual que A; los mockups usan texto para maximizar legibilidad |
| Fuente y diálogo del motor | `FONT_NORMAL`, `FONT_SMALL`, `LoadMessageBoxAndBorderGfx`, `DrawStdWindowFrame` comprobados en menú actual | Texto, fallback, confirmaciones | Usar APIs del motor, no importar fuentes |
| Sonidos del motor | `PlaySE(SE_SELECT)` existente | Navegación, selección | Reutilizar; seleccionar un efecto de error existente al implementar |

Regla de gráficos de tipos comprobada en `graphics_file_rules.mk`:

```makefile
$(TYPESGFXDIR)/move_types.4bpp: $(types:%=$(TYPESGFXDIR)/%.4bpp) $(contest_types:%=$(TYPESGFXDIR)/contest_%.4bpp)
	@cat $^ >$@
```

El build concatena tres `.gbapal` y `src/graphics.c` incorpora `gMoveTypes_Gfx` y `gMoveTypes_Pal` como recursos comprimidos. **No existe un `graphics/types/move_types.png` monolítico** en la ruta probada. `src/pokemon_summary_screen.c` usa `StartSpriteAnim(sprite, typeId)` y `sMoveTypeToOamPaletteNum[typeId]`, cargando tres bancos OBJ a partir de 13. Reutilizar el contrato de animaciones/mapeo, pero no la asignación fija de bancos sin comprobar el ownership de la nueva pantalla. Si los helpers son privados, extraer una tabla/helper común pequeña o implementar un adaptador local con tests; no copiar toda la pantalla de resumen.

**Corrección requerida:** la implementación actual usa `GetTypeBySpecies(species, 0)` para `type1`, lo cual devuelve el **segundo** tipo: la función trata cualquier `typeNum != 1` como `types[1]`. Corregir a `GetTypeBySpecies(species, 1)` para type1 y `GetTypeBySpecies(species, 2)` para type2, igual que el resumen nativo. Validar con Bulbasaur (Grass/Poison), una especie monotipo (por ejemplo Pikachu: Electric/Electric, ocultar el segundo) y una especie con `tx_Random_Type` activo.

### 4.2. Tilesets locales que pueden servir para composición

| Asset | Comprobación | Decisión |
|---|---|---|
| [`graphics/pokedex/hgss/HGSS_tileset_menu_list.png`](https://github.com/lucasmenendez/wild-pokeemerald/blob/feat/wild-pin/graphics/pokedex/hgss/HGSS_tileset_menu_list.png) | 128 × 104, indexado, 16 entradas; blob `9492805e848cb3d1a91405acb1330e5c9a2f8a69` | Primera referencia para filas, marcos y selección. Inspeccionar tiles individuales y extraer solo si encajan visualmente; no reutilizar el tilemap de Pokédex completo |
| [`graphics/pokedex/hgss/HGSS_tileset_interface.png`](https://github.com/lucasmenendez/wild-pokeemerald/blob/feat/wild-pin/graphics/pokedex/hgss/HGSS_tileset_interface.png) | 32 × 512, indexado 4-bit, 16 entradas; blob `8b4e944417a75af8c2212ae3953af20e4cd3b25d` | Candidato para flechas e indicadores. Validar el contenido visual y el orden de tiles antes de usar |
| [`graphics/summary_screen/tiles.png`](https://github.com/lucasmenendez/wild-pokeemerald/blob/feat/wild-pin/graphics/summary_screen/tiles.png) | 128 × 120, indexado, 256 entradas; blob `a54f28335c687f532e8ebd987009c231f411e58a` | Referencia secundaria de paneles; no importar completo a un único banco. Solo extraer/recolorear piezas justificadas |
| `gPokedexPlusHGSS_*_Pal`, `gPokedexPlusHGSS_*_Gfx` | Referencias existentes en `src/graphics.c` | Revisar paletas y modo oscuro nativos. No cargar recursos innecesarios; PokePicker no adquiere dependencia funcional de la Pokédex |

No se han inspeccionado visualmente cada tile de estos tres tilesets ni convertido los nuevos gráficos con `gbagfx`; por tanto, son candidatos locales y no requisitos para reutilizar un tile concreto. El diseño no depende de ellos: los paneles rectangulares, selección y radar pueden componerse con primitivas propias. Si el origen de algún gráfico compartido requiere créditos, mantener los créditos del proyecto; estar en el repo no constituye una nueva garantía de licencia.

### 4.3. Recursos propios a componer (propuesta)

```text
graphics/pokepicker/
├── tiles.png             # tiles indexados 8×8: rellenos, marcos, selección, cursor, botones, scrollbar
├── tiles.pal             # paleta(s) de UI; si se separan, documentar cada banco
├── radar.png             # diseño propio, opcional como parte de tiles.png
├── status_icons.png      # estado, check, warning; opcional como parte del tileset
├── config.bin            # mapa BG (32×32 si el motor lo requiere)
├── species.bin
├── jump.bin
├── active.bin
├── success.bin
├── dialog.bin            # si se usa tilemap separado para modales
└── CREDITS.md            # rutas y origen interno, autores/créditos existentes
```

Se trata de rutas propuestas, no archivos ya existentes. Preferir un tileset común y un mapa generado mediante código/plantilla cuando simplifique el build; no crear `.bin` redundantes si las ventanas resuelven ese layout. `controls.png`, `type_icons.png` y sprites de Pokémon **no** deben duplicar los recursos compartidos. PNG fuente indexado; conversión mediante las reglas reales del proyecto (ver `graphics_file_rules.mk`). Los tilemaps deben conservar la numeración y banco de paleta; no se puede tratar la captura RGB de un mockup como un tileset.

## 5. Implementación técnica

### 5.1. Archivos y nombres

| Archivo | Trabajo |
|---|---|
| `src/wild_override_menu.c` | Refactor a `src/pokepicker.c` (o mantener ruta temporalmente para un diff menor); máquina de estados, lifecycle, renderer e inputs |
| `include/wild_override_menu.h` | Renombrar a `include/pokepicker.h`; API de entrada/salida de UI, p. ej. `PokePicker_Show` |
| `src/wild_override_text.c`, `include/wild_override_text.h` | Renombrar a `pokepicker_text.*`, sustituir labels y centralizar ayuda y errores |
| `src/start_menu.c` | Actualizar inclusión, etiqueta, callback e indicador de estado, conservar restricciones |
| `graphics/pokepicker/` | Recursos propios de interfaz, sin dependencias externas |
| `src/graphics.c` / cabeceras | Solo nuevas definiciones si el estilo del repositorio lo exige; evitar exponer recursos privados innecesariamente |
| `graphics_file_rules.mk` | Reglas de conversión únicamente si las genéricas no bastan |
| `docs/WILD_ENCOUNTERS.md`, `docs/TESTING.md`, `UPSTREAM.md` | Actualizar nombre, estados, controles, assets y evidencia |
| `src/wild_override.c`, `include/wild_override.h`, `src/wild_encounter.c` | Sin cambios funcionales; conservar `WildOverride_*` |

Antes de renombrar, localizar todos los call sites con `rg 'WildPin|WildOverride_ShowMenu|WildOverride_DestroyMenu|WILD_PIN|wild_override_(menu|text)'`. No renombrar el subsistema de encuentros ni sus flags por un cambio de marca. Mantener el historial Git mediante `git mv` y separar el commit mecánico de la nueva UI. Comprobar archivos generados, reglas y referencias debug.

### 5.2. Render y ciclo de vida

Propuesta: pantalla dedicada de modo tiled (no framebuffer) mediante el patrón nativo de entrada/salida de menús del fork. La API exacta de callbacks se toma de las pantallas nativas al implementar, no se presupone que una función de Expansion exista aquí. Evitar tocar directamente registros de BG/OBJ de overworld mientras el mapa sigue renderizando.

```mermaid
flowchart TD
  ENTER[Callback START] --> LOCK[Adquirir transición de campo / lock]
  LOCK --> FADE[Fade out y desactivar render de campo según patrón nativo]
  FADE --> ALLOC[Reservar estado / lista / ventanas]
  ALLOC --> OK{Recursos válidos?}
  OK -->|No| CLEAN[Liberar solo recursos propios adquiridos]
  OK -->|Sí| INIT[Configurar BG, paletas, tilemaps, sprites y callbacks]
  INIT --> CHOOSE[CONFIG o ACTIVE]
  CHOOSE --> RUN[Fade in; task de input y render dirty]
  RUN -->|Salida| OUT[Fade out / bloquear input]
  OUT --> CLEAN
  CLEAN --> RESTORE[Restaurar callback y recursos de campo]
  RESTORE --> FIELD[Overworld y controles restaurados]
```

1. Revisar patrón de las pantallas locales `src/pokedex.c`, `src/pokemon_summary_screen.c`, `src/start_menu.c` y funciones de retorno de campo del fork; elegir el retorno al mundo (no reabrir START) preservando mapa, posición, seguidor, música y tareas.
2. Sustituir `HideStartMenuWindow` + relock + overlay por transición coherente; no llamar a `UnfreezeObjectEvents` desde dos rutas ni liberar el lock antes de restaurar el campo. Mantener compatibilidad con debug.
3. Planificar BG para tiles estáticos y ventanas de texto dinámico, con modal como ventana/capa o redraw de padre. Usar mapa visible 30×20 dentro de mapa de 32×32 cuando corresponda. Definir charblock/screenblock/prioridades evitando solapamiento entre mapas, tiles de ventana y gráficos.
4. Cargar paletas BG y OBJ a slots propios, incluyendo 3 bancos de tipos si se usa el recurso compartido. Nunca asumir que OBJ slot 0 está libre en una pantalla que conserva sprites de overworld. En pantalla dedicada, usar el patrón de alloc de paletas del motor; si algún recurso exige slot fijo, reservarlo explícitamente.
5. Usar `CreateMonPicSprite_HandleDeoxys` y `FreeAndDestroyMonPicSprite` como en baseline. Generalizar `UpdatePreview` para recibir especie y centro según pantalla: CONFIG/ACTIVE centro aproximado (48,75), SPECIES (192,75). Al cambiar especie, destruir sprite anterior una vez y recrear; si falla, mostrar nombre y tipos sin bloquear navegación. No crear sprite por frame. No deformar o recortar sprites grandes.
6. Crear hasta dos sprites de tipo con dimensiones 32×16 y mapeo de paletas correcto, anclados en ficha; ocultar o destruir al salir de pantalla o en modal cuando proceda. El sprite frontal se mantiene cuando solo cambia foco de nivel/modo/shiny.
7. Gestionar dirty flags por región (layout, texto, lista, preview, cursor, modal); procesar input solo cuando termine fade y tras inicialización. Transferir cambios mediante APIs de copia a VRAM/VBlank, no DMA arbitrario fuera de las condiciones del motor.
8. Destroy/exit idempotente: bloquear nuevos inputs, liberar sprites/tags/ventanas/tareas/buffers propios en orden inverso, restablecer callbacks y devolver control al campo. Manejar fallo de alloc, ventana, sprite o tarea; no dejar menú semiabierto. No liberar tags compartidos usados por otra pantalla.

No imponer una reescritura total si el patrón nativo permite un overlay aislado seguro con el mismo canvas. El criterio de aceptación es que la pantalla ocupe 240×160, tenga ownership de los recursos y regrese sin corrupción. La alternativa overlay requiere una prueba específica de coexistencia BG/OBJ; no asumir que el `savedObjPalette[16]` actual es suficiente para tres bancos de tipos y gráficos adicionales.

### 5.2.1. Decisiones de transición, tipos y paletas

Estas decisiones son obligatorias para el implementador:

- **Fade único:** añadir el callback de PokePicker a la lista de excepciones de `HandleStartMenuInput` (`src/start_menu.c:669-676`) para que no se ejecute el `FadeScreen` externo. PokePicker posee su propio fade; no debe haber dos fades solapados. Alternativa equivalente: quitar el `FadeScreen` externo y dejar que el callback gestione toda la transición.
- **Limpieza de campo:** usar el patrón nativo de Pokedex/OptionMenu: tras cerrar START, llamar a `CleanupOverworldWindowsAndTilemaps()` antes de configurar los BG de PokePicker; al salir, restaurar el campo con `CB2_ReturnToFieldWithOpenMenu` o el mecanismo equivalente. No mezclar la limpieza de overlay (`ClearStdWindowAndFrame` + `RemoveWindow`) con la de pantalla dedicada.
- **Iconos de tipo:** duplicar `sMoveTypeToOamPaletteNum` como tabla local de `pokepicker.c` (igual que hacen `pokemon_summary_screen.c` y `pokedex_plus_hgss.c`). Cargar `gMoveTypes_Gfx` (4bpp concatenado) y `gMoveTypes_Pal` (3 bancos de 16 entradas). Reservar bancos OBJ explícitos: 0 para el sprite del Pokémon y 10/11/12 para los tipos, evitando 13/14/15 del summary. Documentar la asignación final en un comentario del código.
- **Paletas OBJ:** guardar y restaurar todos los bancos usados (0 y 10/11/12) al entrar y salir; no asumir que los bancos del overworld son estables. El índice 0 de OBJ sigue siendo transparente.

### 5.3. Presupuesto gráfico preliminar

- GBA: 240×160, 30×20 tiles visibles; mapa estándar 32×32 × 2 bytes = 2048 B por BG tilemap.
- Tile 4bpp = 32 B. Una superficie completa con 600 tiles únicos sería 19 200 B; **no** reservar ese tamaño para cada pantalla. Deduplicar tiles estáticos y compartir el tileset.
- Objetivo de tileset común inicial: ≤128 tiles = ≤4096 B descomprimidos, excluyendo ventanas de texto, mapas y sprites. No es una medición.
- Sprite de 64×64 a 4bpp: 2048 B por frame; dos tipos 32×16: 512 B de datos si se cargan únicamente dos iconos. Si se carga el sheet completo de tipos/contest, el consumo es mayor; medir el recurso que realmente se carga.
- Paletas: hasta 16 bancos BG y 16 OBJ (16 entradas cada uno en 4bpp); índice 0 de OBJ transparente. Reservar bancos del UI, sprite frontal y tipos sin colisiones; comprobar colores de texto y ventanas.
- La lista actual reserva `(386+1)*sizeof(u16)` = 774 B, más estado y ventanas. Mantener caché de lista y liberar al cerrar.
- Registrar consumo EWRAM/IWRAM, VRAM BG/OBJ, OAM, DMA y tamaño ROM de build antes/después; usar mapa del linker, inspección de mGBA y logging de recursos de debug. No afirmar compatibilidad hasta probarlo.

### 5.4. Puntos de refactor

| Baseline | Objetivo |
|---|---|
| `Task_WildPinMenu` | `Task_PokePicker` o callback equivalente, estados y bloqueo de fade |
| `DrawWildPinMenu` | Dispatcher de pantalla + invalidación de regiones |
| `DrawConfigScreen` / `HandleConfigInput` | Layout nuevo, cinco filas, eliminar clear de CONFIG |
| `DrawSpeciesScreen` / `HandleSpeciesInput` | Layout 6 filas + ficha + paginado visible, conservar algoritmos |
| `DrawJumpScreen` / `HandleJumpInput` | Layout de dígitos, nombre e error in-place |
| `DrawConfirmScreen` / `HandleConfirmInput` | Diálogo común con contexto de retorno CONFIG/ACTIVE |
| `DrawMessageScreen` / `HandleMessageInput` | SUCCESS específico y fallback de error recuperable |
| `AttemptActivate` | Comprobar resultado de `WildOverride_Activate`, advertencia inicial, no escribir antes de YES |
| `OpenSpeciesScreen`, `ConfirmJump`, `PageSpeciesList`, `MoveSpeciesCursor` | Mantener invariantes del baseline |
| `UpdatePreview`, `DestroyPreview` | Reutilizar lógica con centro configurable y tipos corregidos si procede |
| Nuevo `DrawActiveScreen`, `HandleActiveInput` | Solo lectura, acción de desactivar |
| `WildOverride_ShowMenu`, `WildOverride_DestroyMenu` | Migrar a ciclo de vida de UI PokePicker; conservar API del core separada |

**Bug de baseline a corregir:** `AttemptActivate` y el handler de confirmación de WARNING llaman a `WildOverride_Activate(&config)` sin comprobar el `bool8` de retorno. El refactor debe comprobar el resultado y, si es FALSE, mostrar `INVALID VALUE` en MESSAGE conservando el borrador; nunca mostrar SUCCESS ni un estado ficticio.

### 5.5. Localización y textos

Mantener `const u8 gText_*[] = _("...")`, nombres y placeholders en un módulo único. No imprimir cadenas hardcodeadas desde lógica. Revisar `charmap.txt` y widths de las fuentes para signos `<`, `>`, `+`, números y futura traducción. No codificar nombres de especies/tipos en listas manuales. Usar las tablas del juego y las APIs correctas de nombres y tipos. Reservar margen para `PERSISTENT`, nombres largos, textos de advertencia y español. Texto final en inglés:

| Contexto | Textos |
|---|---|
| Marca/estado | `PokePicker`, `PokePicker+`, `NO PICK`, `ACTIVE PICK` |
| CONFIG | `SPECIES`, `CHANGE SPECIES`, `LEVEL`, `MODE`, `SHINY`, `NATURAL`, `ONCE`, `PERSISTENT`, `FORCED`, `ACTIVATE PICK` |
| SPECIES | `SELECT SPECIES`, `SELECT JUMP`, `A PICK`, `B BACK`, `UP/DN MOVE`, `< > PAGE` |
| JUMP | `JUMP TO SPECIES`, `NATIONAL DEX: 001-386`, `INVALID NUMBER`, `A CONFIRM`, `B CANCEL` |
| WARNING | `TEMPORARY PICK`, `PICK IS NOT SAVED.`, `LOST ON LOAD OR RESET.`, `ACTIVATE ANYWAY?` |
| SUCCESS | `PICK ACTIVATED!`, `READY FOR NEXT ENCOUNTER`, `A/B RETURN TO FIELD` |
| ACTIVE | `NEXT ENCOUNTER`, `ELIGIBLE ENCOUNTERS`, `WAITING FOR BATTLE`, `UNTIL DEACTIVATED`, `DEACTIVATE PICK` |
| Diálogo | `DEACTIVATE PICK?`, `WILD ENCOUNTERS WILL RETURN TO NORMAL.`, `YES`, `NO` |
| Error general | `INVALID VALUE` (o mensaje específico localizado), sin página vacía innecesaria |

Usar `Pick` en textos visibles; se puede conservar `WildOverride` en nombres técnicos y documentación histórica. No añadir notificación de consumo si el baseline no la tiene; actualizar textos de consumo existentes solo si se localizan en el código.

## 6. Plan por fases

```mermaid
flowchart LR
  A[1 Baseline y rename] --> B[2 Spike de pantalla y recursos]
  B --> C[3 Componentes y CONFIG]
  C --> D[4 SPECIES y JUMP]
  D --> E[5 ACTIVE y confirmaciones]
  E --> F[6 Regresión / mGBA]
  F --> G[7 Docs y PR]
```

| Fase | Entregable | Condición de cierre |
|---|---|---|
| 1. Baseline | Registrar HEAD, build actual, localizar call sites, rename de marca | ROM base compilada; PokePicker visible sin truncado |
| 2. Spike gráfico | Pantalla dedicada vacía, lifecycle y retorno, asignación BG/OBJ, prueba de fuentes/preview/tipos | Abrir/cerrar repetidamente sin corrupción; presupuesto inicial y mapeo de tipos verificados |
| 3. Componentes | Tiles/paleta propia, cabecera/footer, tarjeta, filas, botones, CONFIG | Layout y controles coinciden con mockup, no hay mutación antes de activar |
| 4. Selector | SPECIES, páginas, preview, JUMP y error in-place | 001, 386, cambio de página y wrap, saltos válidos/invalidos, cancelación |
| 5. Estados | ACTIVE, diálogos, SUCCESS, manejo de fallos | Entrada según estado; YES/NO correctos; desactivar conserva borrador; éxito solo tras activación |
| 6. Pruebas | Matriz UI + regresión de encuentros, estrés de recursos, build | CI verde, ejecución mGBA, capturas reales, resultados documentados |
| 7. Entrega | Actualizar documentación, créditos, evidencia de diseño, PR | No cambios en SaveBlocks/encounters, revisión y pruebas completadas |

Flujo Git: trabajar sobre la rama de la PR existente si sigue abierta; si ya fue integrada, crear una rama específica `feat/pokepicker-ui` desde la base acordada (no asumir estado de merge). Mantener commits revisables (`refactor(pokepicker)`, `feat(pokepicker)`, `test(pokepicker)`, `docs(pokepicker)`). No publicar ROM ni cambiar el pipeline de releases como parte del rediseño. No hacer merge hasta completar revisión y pruebas.

## 7. Pruebas y criterios de aceptación

Ejecutar el build reproducible ya documentado:

```sh
docker build -f Dockerfile.build -t wild-build:repo .
docker run --rm -v "$PWD:/workspace" wild-build:repo
```

Mantener toolchain fijada de `UPSTREAM.md`, CI existente y `scripts/validate-rom.py`. Usar mGBA para validar entrada, estados, tipos, regresiones y capturas reales. No considerar los PNG de diseño evidencia de ejecución.

| ID | Caso | Resultado esperado |
|---|---|---|
| PP01 | Abrir START normal y debug, inactivo/activo | Nombre correcto, indicador activo, sin truncados ni entradas nuevas en zonas incompatibles |
| PP02 | Entrada sin pick | CONFIG con defaults, sin botón de desactivar |
| PP03 | Editar cualquier campo y B/START | No hay override aplicado |
| PP04 | Nivel NATURAL → 1 → 100 → NATURAL (derecha) y a la inversa (izquierda), mantener dirección | Circular en ambos sentidos, sin bloqueo en 100 |
| PP05 | ONCE/PERSISTENT y NATURAL/FORCED | Valores y foco correctos, sin cambiar el core |
| PP06 | SPECIES 001, 386 y nombres largos | Nombre, número, sprite, tipos correctos, sin solapes |
| PP07 | Arriba/abajo y límite inicial/final | Mover una especie y mantener límites del baseline |
| PP08 | ←/→, L/R, wrap en ambos sentidos, hold | Seis filas, rango y scroll correctos, sin loop rápido por hold al wrap |
| PP09 | JUMP 001, 150, 386 | Cursor posicionado en lista; A posterior elige borrador |
| PP10 | JUMP 000, 387, 999 | Error inline, sin cerrar ni modificar especie |
| PP11 | B desde SPECIES/JUMP, START desde ambos | Cancelación preserva selección previa; START sale sin activar |
| PP12 | Primera activación, B/START | No activar; volver al contexto correcto; aviso aún pendiente |
| PP13 | Primera activación con A, siguientes activaciones | SUCCESS real; advertencia una vez según alcance vigente |
| PP14 | Fallo de Validate/Activate | Error recuperable, sin mensaje de éxito ni estado ficticio |
| PP15 | Reabrir tras activación | ACTIVE solo lectura con configuración exacta |
| PP16 | ACTIVE B/START | Salir sin desactivar |
| PP17 | Deactivate B/START | Pick intacto; sin selector, B vuelve a ACTIVE |
| PP18 | Deactivate con A | Clear una vez; CONFIG conserva valores de borrador, sin pick activo |
| PP19 | ONCE consumido por batalla | START no activo y CONFIG al reabrir; no consumir en encuentro rechazado |
| PP20 | PERSISTENT varios encuentros | ACTIVE persiste hasta desactivar/reset |
| PP21 | Tipos dual, monotipo, aleatorios, Deoxys/formas | Preview correcto, sin icono duplicado o slot inválido |
| PP22 | Abrir/cerrar 100 veces, navegar rápidamente | Sin fuga de ventanas, sprite IDs, tareas, tags, paletas, memoria ni input bloqueado |
| PP23 | Fallo de alloc, sprite, tarea, transición | Salida recuperable; campo y controles restaurados |
| PP24 | Campo con seguidor, clima, música, cambio de mapa | Sin corrupción gráfica ni efectos secundarios de transición |
| PP25 | Load/reset/new game | Semántica RAM original; no persistencia nueva; save intacto |
| PP26 | Fuentes, paletas, VBlank y transiciones | Sin clipping, parpadeos, tiles corruptos; color legible en GBA/mGBA; modal compacto 176x72 y `PRESS ANY KEY` cierra |
| PP27 | Regresión de matriz existente Wxx | Reejecutar casos de `docs/TESTING.md` (incluyendo elegibilidad, Repel, randomizador, pesca, shiny, nivel, ONCE/PERSISTENT) y documentar N/A/NOT RUN |

### 7.1. Criterios de entrega

- Las diez pantallas/variantes de referencia están cubiertas por el resultado; captura real de cada una en mGBA a 240×160, con diferencias justificadas (fuente nativa, paletas BGR555, dimming, tiles).
- Ningún texto nuevo visible conserva la marca Wild PIN; no cambiar el nombre interno del subsistema WildOverride.
- Izquierda/derecha pagina en selector de especies como antes; A en JUMP no aplica pick ni confirma especie.
- ACTIVE solo aparece si existe pick y permite consultar/desactivar; ninguna edición directa de configuración activa.
- Sin dependencias ni assets externos añadidos; usar gráficos originales del repositorio y composición propia.
- CI/build reproducible y pruebas funcionales documentadas; SHA-256 de ROM de prueba, sin incluir ROM ni partidas en el repositorio.

## 8. Riesgos y pendientes explícitos

| Riesgo | Mitigación |
|---|---|
| BG0 del overlay no cubre el diseño completo | Spike de ciclo de vida nativo antes de implementar gráficos |
| Uso de bancos OBJ por iconos y sprite | Medir y reservar recursos; no reutilizar a ciegas slots del summary/overworld |
| Diferencia de índice de tipos entre UI actual y summary | Inspeccionar `GetTypeBySpecies`, testear tipos dual/mono/aleatorios |
| Etiqueta PokePicker+ excede el ancho | Medir con fuente real y adaptar entrada, sin truncar |
| Paleta RGB888 del mockup no representa BGR555 exacto | Cuantización y test de paleta; preservar recursos compartidos |
| Reutilización de tilesets locales con múltiples bancos | No cargar completos; composición original si no hay extracción sencilla |
| Dimming del modal o sprites en foreground | Modal opaco o hardware blending validado; no ocultar texto |
| Duplicar estado activo y borrador | Core fuente de verdad; snapshot solo para visualizar y desactivar |
| Requisitos de licencia de recursos existentes | No traer material externo; mantener créditos y no inferir nuevas autorizaciones |

**Limitaciones de este paquete:** se han inspeccionado código y cabeceras/bytes de los recursos seleccionados; los PNG de Bulbasaur y tipos fueron obtenidos de la rama y verificados por SHA de blob antes de incorporarlos a los mockups. Los fondos, lettering, paneles y diagramas son diseños propios. No se ha compilado ni ejecutado la ROM ni validado la conversión de tiles, el presupuesto gráfico final o la tipografía exacta. La implementación debe resolver estos puntos en las fases descritas. No se incluye ningún binario de ROM ni asset de un repositorio externo.

## 9. Contenido del paquete

```text
pokepicker-plan/
├── PLAN.md
├── mockups/
│   ├── 01-config.png
│   ├── 02-config-level.png
│   ├── 03-species.png
│   ├── 04-jump.png
│   ├── 05-jump-invalid.png
│   ├── 06-warning.png
│   ├── 07-success.png
│   ├── 08-active-once.png
│   ├── 09-active-persistent.png
│   └── 10-deactivate.png
└── preview/
    └── overview.png
```

Cada mockup es PNG RGB a resolución nativa 240×160. La vista general usa escalado entero ×2 sin interpolación. Abrir `PLAN.md` con un visor Markdown compatible con Mermaid para los diagramas; en GitHub se renderizan los bloques Mermaid y las imágenes relativas una vez subida la carpeta completa.
