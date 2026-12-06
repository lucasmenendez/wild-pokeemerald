#include "global.h"
#include "bg.h"
#include "characters.h"
#include "decompress.h"
#include "gpu_regs.h"
#include "graphics.h"
#include "main.h"
#include "malloc.h"
#include "menu.h"
#include "overworld.h"
#include "palette.h"
#include "pokedex.h"
#include "pokemon.h"
#include "scanline_effect.h"
#include "sound.h"
#include "sprite.h"
#include "string_util.h"
#include "task.h"
#include "text_window.h"
#include "window.h"
#include "trainer_pokemon_sprites.h"
#include "wild_override.h"
#include "pokepicker.h"
#include "pokepicker_text.h"
#include "constants/pokemon.h"
#include "constants/rgb.h"
#include "constants/songs.h"
#include "data.h"

// ---------------------------------------------------------------------------
// PokePicker dedicated screen: BG / OBJ / palette map
//
// BG0      charblock 0 (0x06000000), screenblock 28 (0x0600E000), 32x32
//          tiles (30x20 visible), 4bpp, priority 3. Owns the accepted
//          Task 3 layout: header rows 0-2, 8 px gap row 3, panels rows 4-16,
//          8 px gap row 17, footer rows 18-19. CONFIG/ACTIVE draw the ficha
//          card and right panel; SPECIES draws the range bar, list panel,
//          scroll track and ficha; JUMP draws its opaque modal panel and digit
//          cells; WARNING/SUCCESS/CONFIRM_DEACTIVATE draw the shared opaque
//          dialog panel (2,4,26,13). BG palette bank 0 receives gPokePickerPal.
// BG1      charblock 2 (0x06008000), screenblock 27 (0x0600D800), 4bpp,
//          priority 1 (above BG0 at 3, below BG2 at 0 so the opaque modal
//          text layer composites over the CONFIG windows). Transparent text
//          layer with per-screen windows, paletteNum 15. baseBlocks are
//          packed from 0 and reused on transition:
//            header 90, footer 60 (always present)
//            CONFIG   card 130 + panel 221         = 501 tiles
//            SPECIES  list 192 + ficha 130          = 472 tiles
//            JUMP     jump panel 312                = 462 tiles
//          The largest set is 501 tiles; every set fits the 512-tile
//          charblock (SPECIES byte end 0x8000 + 472*32 = 0xBB00 < 0xC000)
//          and is clear of screenblocks 25/27/28. AddWindow owns the BG1
//          tilemap buffer (2048 B) and each window glyph buffer; RemoveWindow
//          frees them. Text palette is the native overworld textbox palette
//          at BG_PLT_ID(15); color 0 is transparent, so BG0 shows through.
// BG2      charblock 1 (0x06004000), screenblock 25 (0x0600C800), 4bpp,
//          priority 0 (topmost BG). Shared opaque dialog window (2,4,26,13),
//          baseBlock 0 = 338 tiles, hidden except while WARNING,
//          CONFIRM_DEACTIVATE or MESSAGE is shown.
// OBJ      mon preview owns OBJ palette bank 0 and is drawn in the ficha
//          card. Type icons own banks 10/11/12 (the summary screen keeps
//          13/14/15). Banks 0-7 stay reserved for the engine and the mon
//          sprite through gReservedSpritePaletteCount = 8.
//
// OBJ banks 0, 10, 11 and 12 are snapshotted on open and restored on exit
// (R9). The field reloads its own palettes on return, but the snapshot keeps
// the overworld banks stable even if a bank is not rebuilt immediately.
// ---------------------------------------------------------------------------

#define TAG_POKEPICKER_TYPE_ICONS  30005

#define POKE_PICKER_BG                 0
#define POKE_PICKER_BG_PALETTE         0
#define POKE_PICKER_TEXT_BG            1
#define POKE_PICKER_MESSAGE_BG         2
#define POKE_PICKER_TEXT_PALETTE       15
#define POKE_PICKER_TYPE_PALETTE_BASE  10

#define POKE_PICKER_SPRITE_NONE        0xFFFF
#define POKE_PICKER_TYPE_ICON_COUNT    2

// National selector geometry (spec 3.4 adapted to the accepted 8 px grid).
// Row 3 is the panel's top border (flush under the header), rows 4-15 the six
// 16 px rows, row 16 the bottom border and row 17 the gap above the footer.
// The scrollbar spans the full panel height, top border included.
#define POKE_PICKER_SPECIES_ROWS       6
#define POKE_PICKER_LIST_TILE_X        1
#define POKE_PICKER_LIST_TILE_Y        4
#define POKE_PICKER_LIST_TILE_W        16
#define POKE_PICKER_LIST_TILE_H        12
#define POKE_PICKER_ROW_Y(i)           ((i) * 16)
#define POKE_PICKER_LIST_NUMBER_X      16
#define POKE_PICKER_LIST_NAME_X        40
#define POKE_PICKER_SCROLL_TILE_X      16
#define POKE_PICKER_SCROLL_TILE_Y      4
#define POKE_PICKER_SCROLL_TILE_H      12
#define POKE_PICKER_SCROLL_MIN_THUMB   8
#define POKE_PICKER_FICHA_TILE_X       19

// CONFIG ficha card content (panel x1..10, y4..16 => 8..87 x 32..135 px).
// The mon sprite x/y are its centre; type badges are 32x16 centred at
// (x - 16, y + 52) and (x + 16, y + 52).
#define POKE_PICKER_PREVIEW_X          48
#define POKE_PICKER_PREVIEW_Y          72
#define POKE_PICKER_FICHA_PREVIEW_X    192
#define POKE_PICKER_TYPE_OFFSET_X      16
#define POKE_PICKER_TYPE_OFFSET_Y      52

// Right panel interior (panel x12..28, y4..16 => tiles x13..27, y5..15).
#define POKE_PICKER_PANEL_X            13
#define POKE_PICKER_PANEL_W            15

// JUMP modal geometry (spec 3.5 adapted to the accepted 8 px grid).
#define POKE_PICKER_JUMP_TILE_X        3
#define POKE_PICKER_JUMP_TILE_Y        4
#define POKE_PICKER_JUMP_TILE_W        24
#define POKE_PICKER_JUMP_TILE_H        13
#define POKE_PICKER_JUMP_DIGIT_COUNT   3
#define POKE_PICKER_JUMP_DIGIT_TILE_X  9
#define POKE_PICKER_JUMP_DIGIT_TILE_Y  8
#define POKE_PICKER_JUMP_DIGIT_TILE_W  4
#define POKE_PICKER_JUMP_DIGIT_TILE_H  4
#define POKE_PICKER_JUMP_DIGIT_SPACING 32
#define POKE_PICKER_JUMP_TITLE_Y       12
#define POKE_PICKER_JUMP_DIGIT_Y       44
#define POKE_PICKER_JUMP_NAME_Y        80
#define POKE_PICKER_JUMP_ARROW_UP_Y    20
#define POKE_PICKER_JUMP_ARROW_DOWN_Y  68

// Shared opaque dialog geometry (spec 3.6-3.9, R25). The BG0 panel and the
// BG2 text window share tilemap (2,4) 26x13 = 208x104 px. Window-local text:
// title y8, body y32/48/64, YES centred at x56 and NO at x152 on y80.
#define POKE_PICKER_DIALOG_TILE_X      2
#define POKE_PICKER_DIALOG_TILE_Y      4
#define POKE_PICKER_DIALOG_TILE_W      26
#define POKE_PICKER_DIALOG_TILE_H      13
#define POKE_PICKER_DIALOG_CENTRE_X    104
#define POKE_PICKER_DIALOG_TITLE_Y     8
#define POKE_PICKER_DIALOG_BODY_Y      32
#define POKE_PICKER_DIALOG_OPTION_Y    80
#define POKE_PICKER_DIALOG_YES_X       56
#define POKE_PICKER_DIALOG_NO_X        152

// ACTIVE right-panel rows (window-local y = tile row * 8 - 32). The panel
// interior is rows 5..15: header 5-6, LEVEL 7-8, MODE 9-10, SHINY 11-12,
// status 13, danger button 14-15.
#define POKE_PICKER_ACTIVE_HEADER_Y    8
#define POKE_PICKER_ACTIVE_ROW_Y       24
#define POKE_PICKER_ACTIVE_STATUS_Y    72
#define POKE_PICKER_ACTIVE_BUTTON_Y    80
#define POKE_PICKER_ACTIVE_CENTRE_X    68

// OBJ palette banks used by the screen: the preview alternates between banks
// 0 and 1 (double buffering) and the type icons use banks 10/11/12.
#define POKE_PICKER_OBJ_BANK_COUNT     5

static const u8 sPokePickerObjBankOffsets[POKE_PICKER_OBJ_BANK_COUNT] =
{
    0, 1, 10, 11, 12,
};

enum
{
    POKE_PICKER_ROW_SPECIES,
    POKE_PICKER_ROW_LEVEL,
    POKE_PICKER_ROW_MODE,
    POKE_PICKER_ROW_SHINY,
    POKE_PICKER_ROW_ACTIVATE,
    POKE_PICKER_ROW_COUNT,
};

enum PokePickerScreen
{
    POKE_PICKER_CONFIG,
    POKE_PICKER_SPECIES,
    POKE_PICKER_JUMP,
    POKE_PICKER_ACTIVE,
    POKE_PICKER_WARNING,
    POKE_PICKER_CONFIRM_DEACTIVATE,
    POKE_PICKER_MESSAGE,
};

enum
{
    POKE_PICKER_MESSAGE_CONFIG,
    POKE_PICKER_MESSAGE_CLOSE,
};

// Shared YES/NO dialog selection. NO is focused by default so B (cancel) and
// a stray A can never confirm a destructive action (R25).
enum
{
    POKE_PICKER_DIALOG_YES,
    POKE_PICKER_DIALOG_NO,
};

enum
{
    POKE_PICKER_WINDOW_HEADER,
    POKE_PICKER_WINDOW_FOOTER,
    POKE_PICKER_WINDOW_CARD,
    POKE_PICKER_WINDOW_PANEL,
    POKE_PICKER_WINDOW_LIST,
    POKE_PICKER_WINDOW_FICHA,
    POKE_PICKER_WINDOW_JUMP,
    POKE_PICKER_WINDOW_MESSAGE,
    POKE_PICKER_WINDOW_COUNT,
};

struct PokePicker
{
    u8 taskId;
    u16 *bgTilemap;
    u16 previewSpriteId;
    u16 typeSpriteIds[POKE_PICKER_TYPE_ICON_COUNT];
    bool8 exiting;
    u16 savedObjPalette[POKE_PICKER_OBJ_BANK_COUNT][16];

    u8 windowIds[POKE_PICKER_WINDOW_COUNT];
    u8 screen;
    u8 cursor;
    u8 dialogChoice;
    u8 messageReturn;
    const u8 *messageText;
    bool8 needsRedraw;
    struct WildOverrideConfig draft;

    // National 001-386 selector state (Task 5).
    u16 *natNums;
    u16 speciesCount;
    u16 speciesScroll;
    u8 speciesRow;
    u8 pageWrapLatch;
    u16 previewSpecies;
    u8 previewPaletteSlot;
    u8 jumpDigits[POKE_PICKER_JUMP_DIGIT_COUNT];
    u8 jumpPos;
};

EWRAM_DATA static struct PokePicker *sPokePicker = NULL;

// First-activation warning, session scope: set only after a successful
// WildOverride_Activate and never reset on open/close (R1/R6).
static EWRAM_DATA bool8 sPokePickerWarningShown = FALSE;

static void CB2_PokePicker(void);
static void VBlankCB_PokePicker(void);
static void ResetPokePickerVideoRegisters(u16 regBits);
static void PokePicker_CreatePreview(struct PokePicker *picker, u16 species, u8 x, u8 y);
static void PokePicker_CreatePreviewMon(struct PokePicker *picker, u16 species, u8 x, u8 y);
static void PokePicker_CreatePreviewTypes(struct PokePicker *picker, u16 species, u8 x, u8 y);
static void PokePicker_DestroyPreview(struct PokePicker *picker);
static void PokePicker_SetPreview(struct PokePicker *picker, u16 species, u8 x, u8 y);
static void PokePicker_CreateTypeIcon(u8 typeId, u16 *spriteId, u8 x, u8 y);
static void PokePicker_SnapshotObjPalettes(struct PokePicker *picker);
static void PokePicker_RestoreObjPalettes(struct PokePicker *picker);
static void PokePicker_Cleanup(void);
static bool8 PokePicker_ApplyScreenWindows(struct PokePicker *picker, u8 screen);
static void PokePicker_RemoveWindows(struct PokePicker *picker);
static void PokePicker_FillBgRect(u16 tile, u8 x, u8 y, u8 width, u8 height);
static void PokePicker_DrawPanelFilled(u8 x, u8 y, u8 width, u8 height, u16 fill);
static void PokePicker_DrawPanel(u8 x, u8 y, u8 width, u8 height);
static void PokePicker_DrawLayoutConfig(void);
static void PokePicker_DrawLayoutSpecies(struct PokePicker *picker);
static void PokePicker_DrawLayoutJump(struct PokePicker *picker);
static void PokePicker_InitDraft(struct PokePicker *picker);
static void PokePicker_DrawRows(struct PokePicker *picker);
static void PokePicker_DrawActiveRows(struct PokePicker *picker);
static void PokePicker_DrawHeader(struct PokePicker *picker);
static void PokePicker_DrawFooter(struct PokePicker *picker);
static void PokePicker_DrawCardContent(struct PokePicker *picker, u8 windowId, u16 species);
static void PokePicker_DrawConfigScreen(struct PokePicker *picker);
static void PokePicker_DrawSpeciesScreen(struct PokePicker *picker);
static void PokePicker_DrawJumpScreen(struct PokePicker *picker);
static void PokePicker_DrawActiveScreen(struct PokePicker *picker);
static void PokePicker_DrawCenteredLines(u8 windowId, const u8 *text, u8 y, const u8 *color, u8 fontId);
static void PokePicker_DrawDialog(struct PokePicker *picker);
static void PokePicker_DrawScreen(struct PokePicker *picker);
static void PokePicker_PrintText(u8 windowId, const u8 *text, u8 x, u8 y, const u8 *color, u8 fontId);
static void PokePicker_HandleInput(struct PokePicker *picker);
static void PokePicker_HandleConfigInput(struct PokePicker *picker);
static void PokePicker_HandleSpeciesInput(struct PokePicker *picker);
static void PokePicker_HandleJumpInput(struct PokePicker *picker);
static void PokePicker_HandleActiveInput(struct PokePicker *picker);
static void PokePicker_HandleWarningInput(struct PokePicker *picker);
static void PokePicker_HandleConfirmDeactivateInput(struct PokePicker *picker);
static void PokePicker_AttemptActivate(struct PokePicker *picker);
static void PokePicker_ActivateNow(struct PokePicker *picker);
static void PokePicker_ShowInvalidMessage(struct PokePicker *picker);
static bool8 PokePicker_TryApplyScreenWindows(struct PokePicker *picker, u8 target);

// National selector helpers (baseline algorithms ported verbatim).
static void PokePicker_BuildSpeciesList(struct PokePicker *picker);
static u16 PokePicker_GetNatNumFromIndex(struct PokePicker *picker, u16 index);
static u16 PokePicker_GetIndexFromSpecies(struct PokePicker *picker, u16 species);
static u16 PokePicker_GetVisibleSpeciesNatNum(struct PokePicker *picker);
static u16 PokePicker_GetJumpNatNum(struct PokePicker *picker);
static bool8 PokePicker_IsJumpNatNumValid(struct PokePicker *picker, u16 natNum);
static void PokePicker_MoveSpeciesCursor(struct PokePicker *picker, s8 delta);
static void PokePicker_PageSpeciesList(struct PokePicker *picker, s8 pages);
static void PokePicker_OpenSpeciesScreen(struct PokePicker *picker);
static void PokePicker_OpenJumpScreen(struct PokePicker *picker);
static void PokePicker_ConfirmJump(struct PokePicker *picker);

static const struct BgTemplate sPokePickerBgTemplate[] =
{
    {
        .bg = POKE_PICKER_BG,
        .charBaseIndex = 0,
        .mapBaseIndex = 28, // screenblock 28, outside charblock 0
        .screenSize = 0,    // 32x32 tiles, 30x20 visible
        .paletteMode = 0,   // 4bpp
        .priority = 3,      // below all OBJ and the BG1 text layer
        .baseTile = 0,
    },
    {
        .bg = POKE_PICKER_TEXT_BG,
        .charBaseIndex = 2, // separate charblock from the BG0 layout tiles
        .mapBaseIndex = 27,
        .screenSize = 0,
        .paletteMode = 0,
        .priority = 1,      // above BG0 (3), below the BG2 modal (0)
        .baseTile = 0,
    },
    {
        .bg = POKE_PICKER_MESSAGE_BG,
        .charBaseIndex = 1, // 0x06004000, clear of BG0 charblock 0
        .mapBaseIndex = 25, // 0x0600C800, clear of screenblocks 27/28
        .screenSize = 0,
        .paletteMode = 0,
        .priority = 0,
        .baseTile = 0,
    },
};

// BG1 text windows. baseBlocks are packed so the largest set (CONFIG, 501
// glyph tiles) fits in charblock 2 (16384 B) without touching screenblocks
// 25/27/28. The baseBlocks are reused on every screen transition.
static const struct WindowTemplate sPokePickerHeaderWindow =
{
    .bg = POKE_PICKER_TEXT_BG,
    .tilemapLeft = 0,
    .tilemapTop = 0,
    .width = 30,
    .height = 3,
    .paletteNum = POKE_PICKER_TEXT_PALETTE,
    .baseBlock = 0,
};

static const struct WindowTemplate sPokePickerFooterWindow =
{
    .bg = POKE_PICKER_TEXT_BG,
    .tilemapLeft = 0,
    .tilemapTop = 18,
    .width = 30,
    .height = 2,
    .paletteNum = POKE_PICKER_TEXT_PALETTE,
    .baseBlock = 90,
};

static const struct WindowTemplate sPokePickerCardWindow =
{
    .bg = POKE_PICKER_TEXT_BG,
    .tilemapLeft = 1,
    .tilemapTop = 4,
    .width = 10,
    .height = 13,
    .paletteNum = POKE_PICKER_TEXT_PALETTE,
    .baseBlock = 150,
};

static const struct WindowTemplate sPokePickerPanelWindow =
{
    .bg = POKE_PICKER_TEXT_BG,
    .tilemapLeft = 12,
    .tilemapTop = 4,
    .width = 17,
    .height = 13,
    .paletteNum = POKE_PICKER_TEXT_PALETTE,
    .baseBlock = 280,
};

// SPECIES list window: six 16 px rows (rows 4-15). Row 3 is the top border and
// row 16 the bottom border; the text window only covers the six rows.
static const struct WindowTemplate sPokePickerListWindow =
{
    .bg = POKE_PICKER_TEXT_BG,
    .tilemapLeft = POKE_PICKER_LIST_TILE_X,
    .tilemapTop = POKE_PICKER_LIST_TILE_Y,
    .width = POKE_PICKER_LIST_TILE_W,
    .height = POKE_PICKER_LIST_TILE_H,
    .paletteNum = POKE_PICKER_TEXT_PALETTE,
    .baseBlock = 150,
};

// SPECIES ficha window: 10x13 text area (rows 4-16). Its BG panel starts at
// row 3 to align the top border. baseBlock 342 = list 150 + 192 list tiles;
// the SPECIES set ends at 342 + 130 = 472 tiles.
static const struct WindowTemplate sPokePickerFichaWindow =
{
    .bg = POKE_PICKER_TEXT_BG,
    .tilemapLeft = POKE_PICKER_FICHA_TILE_X,
    .tilemapTop = 4,
    .width = 10,
    .height = 13,
    .paletteNum = POKE_PICKER_TEXT_PALETTE,
    .baseBlock = 342,
};

// JUMP modal text window: 24x13 tiles, replaces the list/ficha set.
static const struct WindowTemplate sPokePickerJumpWindow =
{
    .bg = POKE_PICKER_TEXT_BG,
    .tilemapLeft = POKE_PICKER_JUMP_TILE_X,
    .tilemapTop = POKE_PICKER_JUMP_TILE_Y,
    .width = POKE_PICKER_JUMP_TILE_W,
    .height = POKE_PICKER_JUMP_TILE_H,
    .paletteNum = POKE_PICKER_TEXT_PALETTE,
    .baseBlock = 150,
};

// BG2 modal window: 26x13 = 338 tiles at charblock 1 base 0. Shared by
// WARNING, SUCCESS and CONFIRM_DEACTIVATE (R25).
static const struct WindowTemplate sPokePickerMessageWindow =
{
    .bg = POKE_PICKER_MESSAGE_BG,
    .tilemapLeft = 2,
    .tilemapTop = 4,
    .width = 26,
    .height = 13,
    .paletteNum = POKE_PICKER_TEXT_PALETTE,
    .baseBlock = 0,
};

// InitWindows only resets the window table; AddWindow then allocates the
// BG1/BG2 tilemap buffers and the window glyph buffers.
static const struct WindowTemplate sPokePickerWindowTemplates[] =
{
    DUMMY_WIN_TEMPLATE,
};

static const struct WindowTemplate *const sPokePickerWindowTemplateTable[POKE_PICKER_WINDOW_COUNT] =
{
    [POKE_PICKER_WINDOW_HEADER] = &sPokePickerHeaderWindow,
    [POKE_PICKER_WINDOW_FOOTER] = &sPokePickerFooterWindow,
    [POKE_PICKER_WINDOW_CARD]   = &sPokePickerCardWindow,
    [POKE_PICKER_WINDOW_PANEL]  = &sPokePickerPanelWindow,
    [POKE_PICKER_WINDOW_LIST]   = &sPokePickerListWindow,
    [POKE_PICKER_WINDOW_FICHA]  = &sPokePickerFichaWindow,
    [POKE_PICKER_WINDOW_JUMP]   = &sPokePickerJumpWindow,
    [POKE_PICKER_WINDOW_MESSAGE] = &sPokePickerMessageWindow,
};

// Per-screen window sets. HEADER/FOOTER/MESSAGE are shared; the BG1 content
// windows are swapped on transition and their baseBlocks are reused.
static const u8 sPokePickerConfigWindows[] =
{
    POKE_PICKER_WINDOW_HEADER,
    POKE_PICKER_WINDOW_FOOTER,
    POKE_PICKER_WINDOW_CARD,
    POKE_PICKER_WINDOW_PANEL,
    POKE_PICKER_WINDOW_MESSAGE,
};

static const u8 sPokePickerSpeciesWindows[] =
{
    POKE_PICKER_WINDOW_HEADER,
    POKE_PICKER_WINDOW_FOOTER,
    POKE_PICKER_WINDOW_LIST,
    POKE_PICKER_WINDOW_FICHA,
    POKE_PICKER_WINDOW_MESSAGE,
};

static const u8 sPokePickerJumpWindows[] =
{
    POKE_PICKER_WINDOW_HEADER,
    POKE_PICKER_WINDOW_FOOTER,
    POKE_PICKER_WINDOW_JUMP,
    POKE_PICKER_WINDOW_MESSAGE,
};

static const u8 sPokePickerMessageWindows[] =
{
    POKE_PICKER_WINDOW_HEADER,
    POKE_PICKER_WINDOW_FOOTER,
    POKE_PICKER_WINDOW_CARD,
    POKE_PICKER_WINDOW_PANEL,
    POKE_PICKER_WINDOW_MESSAGE,
};

// Text colors: transparent background so the BG0 layout stays visible.
static const u8 sPokePickerColorsDark[] = { TEXT_COLOR_TRANSPARENT, TEXT_COLOR_DARK_GRAY, TEXT_COLOR_TRANSPARENT };
static const u8 sPokePickerColorsLight[] = { TEXT_COLOR_TRANSPARENT, TEXT_COLOR_WHITE, TEXT_COLOR_TRANSPARENT };
static const u8 sPokePickerColorsDanger[] = { TEXT_COLOR_TRANSPARENT, TEXT_COLOR_RED, TEXT_COLOR_TRANSPARENT };

static const u8 *const sPokePickerRowLabels[POKE_PICKER_ROW_COUNT] =
{
    gText_PokePickerSpecies,
    gText_PokePickerLevel,
    gText_PokePickerMode,
    gText_PokePickerShiny,
    gText_PokePickerActivate,
};

// Tile rows inside the right panel. The accepted panel interior is 11 tiles
// (y5..15); the five rows fill it exactly: four 2-tile rows and one 3-tile
// button.
static const u8 sPokePickerRowY[POKE_PICKER_ROW_COUNT] = { 5, 7, 9, 11, 13 };
static const u8 sPokePickerRowHeight[POKE_PICKER_ROW_COUNT] = { 2, 2, 2, 2, 3 };

// Type icon tiles: gMoveTypes_Gfx is the concatenated 4bpp sheet used by the
// summary screen. The size is the real uncompressed sheet size.
static const struct CompressedSpriteSheet sPokePickerTypeIconSheet =
{
    .data = gMoveTypes_Gfx,
    .size = (NUMBER_OF_MON_TYPES + CONTEST_CATEGORIES_COUNT) * 0x100,
    .tag = TAG_POKEPICKER_TYPE_ICONS,
};

// Footer button icons reused from the project's own UI assets. They are
// blitted into the text window and use palette 15; pixel index 0 is
// transparent, exactly like their use in src/ui_stat_editor.c.
static const u8 sPokePickerAButtonGfx[] = INCBIN_U8("graphics/ui_menu/a_button.4bpp");
static const u8 sPokePickerBButtonGfx[] = INCBIN_U8("graphics/ui_menu/b_button.4bpp");
static const u8 sPokePickerSelectButtonGfx[] = INCBIN_U8("graphics/summary_screen/select_button.4bpp");
static const u8 sPokePickerDPadButtonGfx[] = INCBIN_U8("graphics/ui_menu/dpad_button.4bpp");

#define POKE_PICKER_TYPE_ANIM(name, frame) \
    static const union AnimCmd sPokePickerAnim_##name[] = { ANIMCMD_FRAME((frame) * 8, 0, FALSE, FALSE), ANIMCMD_END };

POKE_PICKER_TYPE_ANIM(TypeNormal, TYPE_NORMAL)
POKE_PICKER_TYPE_ANIM(TypeFighting, TYPE_FIGHTING)
POKE_PICKER_TYPE_ANIM(TypeFlying, TYPE_FLYING)
POKE_PICKER_TYPE_ANIM(TypePoison, TYPE_POISON)
POKE_PICKER_TYPE_ANIM(TypeGround, TYPE_GROUND)
POKE_PICKER_TYPE_ANIM(TypeRock, TYPE_ROCK)
POKE_PICKER_TYPE_ANIM(TypeBug, TYPE_BUG)
POKE_PICKER_TYPE_ANIM(TypeGhost, TYPE_GHOST)
POKE_PICKER_TYPE_ANIM(TypeSteel, TYPE_STEEL)
POKE_PICKER_TYPE_ANIM(TypeMystery, TYPE_MYSTERY)
POKE_PICKER_TYPE_ANIM(TypeFire, TYPE_FIRE)
POKE_PICKER_TYPE_ANIM(TypeWater, TYPE_WATER)
POKE_PICKER_TYPE_ANIM(TypeGrass, TYPE_GRASS)
POKE_PICKER_TYPE_ANIM(TypeElectric, TYPE_ELECTRIC)
POKE_PICKER_TYPE_ANIM(TypePsychic, TYPE_PSYCHIC)
POKE_PICKER_TYPE_ANIM(TypeIce, TYPE_ICE)
POKE_PICKER_TYPE_ANIM(TypeDragon, TYPE_DRAGON)
POKE_PICKER_TYPE_ANIM(TypeDark, TYPE_DARK)
POKE_PICKER_TYPE_ANIM(TypeFairy, TYPE_FAIRY)
POKE_PICKER_TYPE_ANIM(CategoryCool, CONTEST_CATEGORY_COOL + NUMBER_OF_MON_TYPES)
POKE_PICKER_TYPE_ANIM(CategoryBeauty, CONTEST_CATEGORY_BEAUTY + NUMBER_OF_MON_TYPES)
POKE_PICKER_TYPE_ANIM(CategoryCute, CONTEST_CATEGORY_CUTE + NUMBER_OF_MON_TYPES)
POKE_PICKER_TYPE_ANIM(CategorySmart, CONTEST_CATEGORY_SMART + NUMBER_OF_MON_TYPES)
POKE_PICKER_TYPE_ANIM(CategoryTough, CONTEST_CATEGORY_TOUGH + NUMBER_OF_MON_TYPES)

static const union AnimCmd *const sPokePickerTypeAnimTable[NUMBER_OF_MON_TYPES + CONTEST_CATEGORIES_COUNT] =
{
    sPokePickerAnim_TypeNormal,
    sPokePickerAnim_TypeFighting,
    sPokePickerAnim_TypeFlying,
    sPokePickerAnim_TypePoison,
    sPokePickerAnim_TypeGround,
    sPokePickerAnim_TypeRock,
    sPokePickerAnim_TypeBug,
    sPokePickerAnim_TypeGhost,
    sPokePickerAnim_TypeSteel,
    sPokePickerAnim_TypeMystery,
    sPokePickerAnim_TypeFire,
    sPokePickerAnim_TypeWater,
    sPokePickerAnim_TypeGrass,
    sPokePickerAnim_TypeElectric,
    sPokePickerAnim_TypePsychic,
    sPokePickerAnim_TypeIce,
    sPokePickerAnim_TypeDragon,
    sPokePickerAnim_TypeDark,
    sPokePickerAnim_TypeFairy,
    sPokePickerAnim_CategoryCool,
    sPokePickerAnim_CategoryBeauty,
    sPokePickerAnim_CategoryCute,
    sPokePickerAnim_CategorySmart,
    sPokePickerAnim_CategoryTough,
};

// Duplicate of the summary screen's type -> OBJ palette table (it is static
// there). Banks are shifted from 13/14/15 to 10/11/12 so PokePicker never
// touches the summary's banks.
static const u8 sPokePickerTypeToOamPaletteNum[NUMBER_OF_MON_TYPES + CONTEST_CATEGORIES_COUNT] =
{
    [TYPE_NORMAL] = POKE_PICKER_TYPE_PALETTE_BASE,
    [TYPE_FIGHTING] = POKE_PICKER_TYPE_PALETTE_BASE,
    [TYPE_FLYING] = POKE_PICKER_TYPE_PALETTE_BASE + 1,
    [TYPE_POISON] = POKE_PICKER_TYPE_PALETTE_BASE + 1,
    [TYPE_GROUND] = POKE_PICKER_TYPE_PALETTE_BASE,
    [TYPE_ROCK] = POKE_PICKER_TYPE_PALETTE_BASE,
    [TYPE_BUG] = POKE_PICKER_TYPE_PALETTE_BASE + 2,
    [TYPE_GHOST] = POKE_PICKER_TYPE_PALETTE_BASE + 1,
    [TYPE_STEEL] = POKE_PICKER_TYPE_PALETTE_BASE,
    [TYPE_MYSTERY] = POKE_PICKER_TYPE_PALETTE_BASE + 2,
    [TYPE_FIRE] = POKE_PICKER_TYPE_PALETTE_BASE,
    [TYPE_WATER] = POKE_PICKER_TYPE_PALETTE_BASE + 1,
    [TYPE_GRASS] = POKE_PICKER_TYPE_PALETTE_BASE + 2,
    [TYPE_ELECTRIC] = POKE_PICKER_TYPE_PALETTE_BASE,
    [TYPE_PSYCHIC] = POKE_PICKER_TYPE_PALETTE_BASE + 1,
    [TYPE_ICE] = POKE_PICKER_TYPE_PALETTE_BASE + 1,
    [TYPE_DRAGON] = POKE_PICKER_TYPE_PALETTE_BASE + 2,
    [TYPE_DARK] = POKE_PICKER_TYPE_PALETTE_BASE,
    [TYPE_FAIRY] = POKE_PICKER_TYPE_PALETTE_BASE + 1,
    [NUMBER_OF_MON_TYPES + CONTEST_CATEGORY_COOL] = POKE_PICKER_TYPE_PALETTE_BASE,
    [NUMBER_OF_MON_TYPES + CONTEST_CATEGORY_BEAUTY] = POKE_PICKER_TYPE_PALETTE_BASE + 1,
    [NUMBER_OF_MON_TYPES + CONTEST_CATEGORY_CUTE] = POKE_PICKER_TYPE_PALETTE_BASE + 1,
    [NUMBER_OF_MON_TYPES + CONTEST_CATEGORY_SMART] = POKE_PICKER_TYPE_PALETTE_BASE + 2,
    [NUMBER_OF_MON_TYPES + CONTEST_CATEGORY_TOUGH] = POKE_PICKER_TYPE_PALETTE_BASE,
};

static const struct OamData sPokePickerTypeIconOam =
{
    .y = 0,
    .affineMode = ST_OAM_AFFINE_OFF,
    .objMode = ST_OAM_OBJ_NORMAL,
    .mosaic = FALSE,
    .bpp = ST_OAM_4BPP,
    .shape = SPRITE_SHAPE(32x16),
    .x = 0,
    .matrixNum = 0,
    .size = SPRITE_SIZE(32x16),
    .tileNum = 0,
    .priority = 2,
    .paletteNum = 0,
    .affineParam = 0,
};

// The type palettes are placed at fixed OBJ banks 10/11/12 with
// LoadCompressedPalette, so no sprite-palette tag is registered for them.
static const struct SpriteTemplate sPokePickerTypeIconTemplate =
{
    .tileTag = TAG_POKEPICKER_TYPE_ICONS,
    .paletteTag = TAG_NONE,
    .oam = &sPokePickerTypeIconOam,
    .anims = sPokePickerTypeAnimTable,
    .images = NULL,
    .affineAnims = gDummySpriteAffineAnimTable,
    .callback = SpriteCallbackDummy,
};

// Mirrors ResetOtherVideoRegisters from src/pokedex_plus_hgss.c. That function
// is static there, so PokePicker keeps its own copy (R11).
static void ResetPokePickerVideoRegisters(u16 regBits)
{
    if (!(regBits & DISPCNT_BG0_ON))
    {
        ClearGpuRegBits(0, DISPCNT_BG0_ON);
        SetGpuReg(REG_OFFSET_BG0CNT, 0);
        SetGpuReg(REG_OFFSET_BG0HOFS, 0);
        SetGpuReg(REG_OFFSET_BG0VOFS, 0);
    }
    if (!(regBits & DISPCNT_BG1_ON))
    {
        ClearGpuRegBits(0, DISPCNT_BG1_ON);
        SetGpuReg(REG_OFFSET_BG1CNT, 0);
        SetGpuReg(REG_OFFSET_BG1HOFS, 0);
        SetGpuReg(REG_OFFSET_BG1VOFS, 0);
    }
    if (!(regBits & DISPCNT_BG2_ON))
    {
        ClearGpuRegBits(0, DISPCNT_BG2_ON);
        SetGpuReg(REG_OFFSET_BG2CNT, 0);
        SetGpuReg(REG_OFFSET_BG2HOFS, 0);
        SetGpuReg(REG_OFFSET_BG2VOFS, 0);
    }
    if (!(regBits & DISPCNT_BG3_ON))
    {
        ClearGpuRegBits(0, DISPCNT_BG3_ON);
        SetGpuReg(REG_OFFSET_BG3CNT, 0);
        SetGpuReg(REG_OFFSET_BG3HOFS, 0);
        SetGpuReg(REG_OFFSET_BG3VOFS, 0);
    }
    if (!(regBits & DISPCNT_OBJ_ON))
    {
        ClearGpuRegBits(0, DISPCNT_OBJ_ON);
        ResetSpriteData();
        FreeAllSpritePalettes();
        gReservedSpritePaletteCount = 8;
    }
}

static void VBlankCB_PokePicker(void)
{
    LoadOam();
    ProcessSpriteCopyRequests();
    TransferPlttBuffer();
}

static void CB2_PokePicker(void)
{
    RunTasks();
    AnimateSprites();
    BuildOamBuffer();
    UpdatePaletteFade();
}

static void PokePicker_CreateTypeIcon(u8 typeId, u16 *spriteId, u8 x, u8 y)
{
    u8 spriteId2;

    if (typeId >= NUMBER_OF_MON_TYPES)
        return;

    spriteId2 = CreateSprite(&sPokePickerTypeIconTemplate, x, y, 2);
    if (spriteId2 >= MAX_SPRITES)
        return;

    StartSpriteAnim(&gSprites[spriteId2], typeId);
    gSprites[spriteId2].oam.paletteNum = sPokePickerTypeToOamPaletteNum[typeId];
    *spriteId = spriteId2;
}

// 75% affine scale: a 64x64 OAM sprite becomes a 48x48 visible span centred
// on the same point (CONFIG x24..72/y48..96, SPECIES x168..216/y48..96).
static const union AffineAnimCmd sPokePickerAffineAnim[] =
{
    AFFINEANIMCMD_FRAME(0xC0, 0xC0, 0, 0),
    AFFINEANIMCMD_END,
};

static const union AffineAnimCmd *const sPokePickerAffineAnimTable[] =
{
    sPokePickerAffineAnim,
};

// Creates the mon preview centred at (x, y) in the current palette slot and
// applies the 75% affine scale. The type badges are created separately.
static void PokePicker_CreatePreviewMon(struct PokePicker *picker, u16 species, u8 x, u8 y)
{
    u16 natNum;

    if (species == SPECIES_NONE || species >= NUM_SPECIES)
        species = SPECIES_BULBASAUR;

    natNum = SpeciesToNationalPokedexNum(species);
    if (natNum == 0 || natNum > WILD_OVERRIDE_MAX_NATIONAL_DEX)
        natNum = NATIONAL_DEX_BULBASAUR;

    // Normal sprite for every mode (R19). The palette goes to the toggled bank
    // so loading it cannot recolor the previous sprite for one frame.
    picker->previewSpriteId = CreateMonSpriteFromNationalDexNumber(natNum, x, y, picker->previewPaletteSlot);
    if (picker->previewSpriteId >= MAX_SPRITES)
    {
        picker->previewSpriteId = POKE_PICKER_SPRITE_NONE;
        return;
    }

    gSprites[picker->previewSpriteId].oam.affineMode = ST_OAM_AFFINE_NORMAL;
    gSprites[picker->previewSpriteId].affineAnims = sPokePickerAffineAnimTable;
    InitSpriteAffineAnim(&gSprites[picker->previewSpriteId]);
}

static void PokePicker_CreatePreviewTypes(struct PokePicker *picker, u16 species, u8 x, u8 y)
{
    u8 type1;
    u8 type2;

    if (species == SPECIES_NONE || species >= NUM_SPECIES)
        species = SPECIES_BULBASAUR;

    // R5: typeNum 1 = first type, 2 = second type.
    type1 = GetTypeBySpecies(species, 1);
    type2 = GetTypeBySpecies(species, 2);
    if (type1 >= NUMBER_OF_MON_TYPES)
        type1 = TYPE_NORMAL;
    if (type2 >= NUMBER_OF_MON_TYPES)
        type2 = type1;

    picker->typeSpriteIds[0] = POKE_PICKER_SPRITE_NONE;
    picker->typeSpriteIds[1] = POKE_PICKER_SPRITE_NONE;

    // R23: a single badge is centred on the preview x; two badges are only
    // drawn when the second type differs from the first.
    PokePicker_CreateTypeIcon(type1, &picker->typeSpriteIds[0], x, y + POKE_PICKER_TYPE_OFFSET_Y);
    if (type2 != type1)
    {
        if (picker->typeSpriteIds[0] != POKE_PICKER_SPRITE_NONE)
            gSprites[picker->typeSpriteIds[0]].x = x - POKE_PICKER_TYPE_OFFSET_X;
        PokePicker_CreateTypeIcon(type2, &picker->typeSpriteIds[1], x + POKE_PICKER_TYPE_OFFSET_X, y + POKE_PICKER_TYPE_OFFSET_Y);
    }
}

static void PokePicker_CreatePreview(struct PokePicker *picker, u16 species, u8 x, u8 y)
{
    PokePicker_CreatePreviewMon(picker, species, x, y);
    PokePicker_CreatePreviewTypes(picker, species, x, y);
    picker->previewSpecies = species;
}

static void PokePicker_DestroyPreview(struct PokePicker *picker)
{
    u8 i;

    if (picker->previewSpriteId != POKE_PICKER_SPRITE_NONE)
    {
        FreeSpriteOamMatrix(&gSprites[picker->previewSpriteId]);
        FreeAndDestroyMonPicSprite(picker->previewSpriteId);
        picker->previewSpriteId = POKE_PICKER_SPRITE_NONE;
    }

    for (i = 0; i < POKE_PICKER_TYPE_ICON_COUNT; i++)
    {
        if (picker->typeSpriteIds[i] != POKE_PICKER_SPRITE_NONE)
        {
            DestroySprite(&gSprites[picker->typeSpriteIds[i]]);
            picker->typeSpriteIds[i] = POKE_PICKER_SPRITE_NONE;
        }
    }
}

// Updates the preview only when the species changes; a screen transition with
// the same species just moves the existing sprite and badges.
static void PokePicker_SetPreview(struct PokePicker *picker, u16 species, u8 x, u8 y)
{
    u16 oldSpriteId;
    u8 i;

    if (species == picker->previewSpecies && picker->previewSpriteId != POKE_PICKER_SPRITE_NONE)
    {
        bool8 singleBadge = (picker->typeSpriteIds[1] == POKE_PICKER_SPRITE_NONE);

        gSprites[picker->previewSpriteId].x = x;
        gSprites[picker->previewSpriteId].y = y;
        for (i = 0; i < POKE_PICKER_TYPE_ICON_COUNT; i++)
        {
            if (picker->typeSpriteIds[i] != POKE_PICKER_SPRITE_NONE)
            {
                s8 offsetX = singleBadge ? 0 : (i == 0 ? -POKE_PICKER_TYPE_OFFSET_X : POKE_PICKER_TYPE_OFFSET_X);
                gSprites[picker->typeSpriteIds[i]].x = x + offsetX;
                gSprites[picker->typeSpriteIds[i]].y = y + POKE_PICKER_TYPE_OFFSET_Y;
            }
        }
        return;
    }

    // Double-buffer the preview palette so the old sprite cannot be recolored
    // for one frame. Order: destroy the old type badges (they use fixed banks),
    // toggle the preview bank, create the new mon in the new bank, then destroy
    // the old mon (its bank is not touched by the new palette load).
    for (i = 0; i < POKE_PICKER_TYPE_ICON_COUNT; i++)
    {
        if (picker->typeSpriteIds[i] != POKE_PICKER_SPRITE_NONE)
        {
            DestroySprite(&gSprites[picker->typeSpriteIds[i]]);
            picker->typeSpriteIds[i] = POKE_PICKER_SPRITE_NONE;
        }
    }

    oldSpriteId = picker->previewSpriteId;
    picker->previewPaletteSlot ^= 1;
    picker->previewSpriteId = POKE_PICKER_SPRITE_NONE;

    PokePicker_CreatePreviewMon(picker, species, x, y);

    if (oldSpriteId != POKE_PICKER_SPRITE_NONE)
    {
        FreeSpriteOamMatrix(&gSprites[oldSpriteId]);
        FreeAndDestroyMonPicSprite(oldSpriteId);
    }

    PokePicker_CreatePreviewTypes(picker, species, x, y);
    picker->previewSpecies = species;
}

static void PokePicker_SnapshotObjPalettes(struct PokePicker *picker)
{
    u8 i;

    for (i = 0; i < POKE_PICKER_OBJ_BANK_COUNT; i++)
        memcpy(picker->savedObjPalette[i], &gPlttBufferUnfaded[OBJ_PLTT_ID(sPokePickerObjBankOffsets[i])], PLTT_SIZE_4BPP);
}

static void PokePicker_RestoreObjPalettes(struct PokePicker *picker)
{
    u8 i;

    for (i = 0; i < POKE_PICKER_OBJ_BANK_COUNT; i++)
        LoadPalette(picker->savedObjPalette[i], OBJ_PLTT_ID(sPokePickerObjBankOffsets[i]), PLTT_SIZE_4BPP);
}

static void PokePicker_FillBgRect(u16 tile, u8 x, u8 y, u8 width, u8 height)
{
    FillBgTilemapBufferRect(POKE_PICKER_BG, tile, x, y, width, height, POKE_PICKER_BG_PALETTE);
}

// 1px border around a fill, using the corner tiles for a rounded look.
static void PokePicker_DrawPanelFilled(u8 x, u8 y, u8 width, u8 height, u16 fill)
{
    PokePicker_FillBgRect(fill, x, y, width, height);
    PokePicker_FillBgRect(POKE_PICKER_TILE_BORDER_TOP, x + 1, y, width - 2, 1);
    PokePicker_FillBgRect(POKE_PICKER_TILE_BORDER_BOTTOM, x + 1, y + height - 1, width - 2, 1);
    PokePicker_FillBgRect(POKE_PICKER_TILE_BORDER_LEFT, x, y + 1, 1, height - 2);
    PokePicker_FillBgRect(POKE_PICKER_TILE_BORDER_RIGHT, x + width - 1, y + 1, 1, height - 2);
    PokePicker_FillBgRect(POKE_PICKER_TILE_CORNER_TOP_LEFT, x, y, 1, 1);
    PokePicker_FillBgRect(POKE_PICKER_TILE_CORNER_TOP_RIGHT, x + width - 1, y, 1, 1);
    PokePicker_FillBgRect(POKE_PICKER_TILE_CORNER_BOTTOM_LEFT, x, y + height - 1, 1, 1);
    PokePicker_FillBgRect(POKE_PICKER_TILE_CORNER_BOTTOM_RIGHT, x + width - 1, y + height - 1, 1, 1);
}

static void PokePicker_DrawPanel(u8 x, u8 y, u8 width, u8 height)
{
    PokePicker_DrawPanelFilled(x, y, width, height, POKE_PICKER_TILE_SURFACE);
}

// Accepted Task 3 CONFIG layout, unchanged.
static void PokePicker_DrawLayoutConfig(void)
{
    PokePicker_FillBgRect(POKE_PICKER_TILE_GRID, 0, 0, 30, 20);

    // Header: two solid rows plus a one-tile accent line.
    PokePicker_FillBgRect(POKE_PICKER_TILE_HEADER, 0, 0, 30, 2);
    PokePicker_FillBgRect(POKE_PICKER_TILE_HEADER_ACCENT, 0, 2, 30, 1);

    // Footer.
    PokePicker_FillBgRect(POKE_PICKER_TILE_HEADER, 0, 18, 30, 2);

    // Ficha (summary) panel and the right configuration panel. Row 3 is an
    // 8 px gap below the header; the panels end on row 16, leaving row 17 as
    // an 8 px gap above the footer.
    PokePicker_DrawPanel(1, 4, 10, 13);
    PokePicker_DrawPanel(12, 4, 17, 13);
}

// SPECIES layout: top border row 3 flush under the header, six list rows 4-15,
// bottom border row 16 and the gap row 17 above the footer. The scrollbar
// spans the full panel height, top border included.
static void PokePicker_DrawLayoutSpecies(struct PokePicker *picker)
{
    u32 trackTop = POKE_PICKER_SCROLL_TILE_Y * 8;
    u32 trackH = POKE_PICKER_SCROLL_TILE_H * 8;
    u16 maxScroll = (picker->speciesCount > POKE_PICKER_SPECIES_ROWS) ? picker->speciesCount - POKE_PICKER_SPECIES_ROWS : 0;

    PokePicker_FillBgRect(POKE_PICKER_TILE_GRID, 0, 0, 30, 20);
    PokePicker_FillBgRect(POKE_PICKER_TILE_HEADER, 0, 0, 30, 2);
    PokePicker_FillBgRect(POKE_PICKER_TILE_HEADER_ACCENT, 0, 2, 30, 1);
    PokePicker_FillBgRect(POKE_PICKER_TILE_HEADER, 0, 18, 30, 2);

    // Top border strip (row 3) and list surface (rows 4-15).
    PokePicker_FillBgRect(POKE_PICKER_TILE_CORNER_TOP_LEFT, POKE_PICKER_LIST_TILE_X, POKE_PICKER_LIST_TILE_Y - 1, 1, 1);
    PokePicker_FillBgRect(POKE_PICKER_TILE_BORDER_TOP, POKE_PICKER_LIST_TILE_X + 1, POKE_PICKER_LIST_TILE_Y - 1, POKE_PICKER_LIST_TILE_W - 2, 1);
    PokePicker_FillBgRect(POKE_PICKER_TILE_CORNER_TOP_RIGHT, POKE_PICKER_LIST_TILE_X + POKE_PICKER_LIST_TILE_W - 1, POKE_PICKER_LIST_TILE_Y - 1, 1, 1);
    PokePicker_FillBgRect(POKE_PICKER_TILE_SURFACE, POKE_PICKER_LIST_TILE_X, POKE_PICKER_LIST_TILE_Y, POKE_PICKER_LIST_TILE_W, POKE_PICKER_LIST_TILE_H);

    // Focused row fill (inset one tile so the borders stay visible) and cursor.
    if (picker->speciesCount > 0)
    {
        u8 row = POKE_PICKER_LIST_TILE_Y + picker->speciesRow * 2;
        PokePicker_FillBgRect(POKE_PICKER_TILE_SELECTED, POKE_PICKER_LIST_TILE_X + 1, row, POKE_PICKER_LIST_TILE_W - 2, 2);
        PokePicker_FillBgRect(POKE_PICKER_TILE_CURSOR_SELECTED, POKE_PICKER_LIST_TILE_X + 1, row, 1, 1);
    }

    PokePicker_FillBgRect(POKE_PICKER_TILE_BORDER_LEFT, POKE_PICKER_LIST_TILE_X, POKE_PICKER_LIST_TILE_Y, 1, POKE_PICKER_LIST_TILE_H);
    PokePicker_FillBgRect(POKE_PICKER_TILE_BORDER_RIGHT, POKE_PICKER_LIST_TILE_X + POKE_PICKER_LIST_TILE_W - 1, POKE_PICKER_LIST_TILE_Y, 1, POKE_PICKER_LIST_TILE_H);
    PokePicker_FillBgRect(POKE_PICKER_TILE_BORDER_BOTTOM, POKE_PICKER_LIST_TILE_X + 1, POKE_PICKER_LIST_TILE_Y + POKE_PICKER_LIST_TILE_H, POKE_PICKER_LIST_TILE_W - 2, 1);
    PokePicker_FillBgRect(POKE_PICKER_TILE_CORNER_BOTTOM_LEFT, POKE_PICKER_LIST_TILE_X, POKE_PICKER_LIST_TILE_Y + POKE_PICKER_LIST_TILE_H, 1, 1);

    // Scrollbar integrated with the list's right edge: rounded top cap on row
    // 3, track rows 4-15 and bottom cap on row 16 flush with the list border.
    // The thumb uses the track height between caps and keeps the min-8 px/clamp
    // math. A list of six or fewer entries fills the track (no divide by zero).
    PokePicker_FillBgRect(POKE_PICKER_TILE_SCROLLBAR_TOP, POKE_PICKER_SCROLL_TILE_X, POKE_PICKER_SCROLL_TILE_Y - 1, 1, 1);
    PokePicker_FillBgRect(POKE_PICKER_TILE_SCROLLBAR_TRACK, POKE_PICKER_SCROLL_TILE_X, POKE_PICKER_SCROLL_TILE_Y, 1, POKE_PICKER_SCROLL_TILE_H);
    PokePicker_FillBgRect(POKE_PICKER_TILE_SCROLLBAR_CAP, POKE_PICKER_SCROLL_TILE_X, POKE_PICKER_SCROLL_TILE_Y + POKE_PICKER_SCROLL_TILE_H, 1, 1);
    if (picker->speciesCount > 0)
    {
        u32 thumbH;
        u32 thumbY;
        u8 tileY;
        u8 tiles;
        u8 i;

        if (maxScroll == 0)
        {
            thumbH = trackH;
            thumbY = trackTop;
        }
        else
        {
            thumbH = trackH * POKE_PICKER_SPECIES_ROWS / picker->speciesCount;
            if (thumbH < POKE_PICKER_SCROLL_MIN_THUMB)
                thumbH = POKE_PICKER_SCROLL_MIN_THUMB;
            thumbY = trackTop + (trackH - thumbH) * picker->speciesScroll / maxScroll;
        }

        tileY = thumbY / 8;
        tiles = (thumbH + 7) / 8;
        if (tileY + tiles > POKE_PICKER_SCROLL_TILE_Y + POKE_PICKER_SCROLL_TILE_H)
            tileY = POKE_PICKER_SCROLL_TILE_Y + POKE_PICKER_SCROLL_TILE_H - tiles;
        for (i = 0; i < tiles; i++)
            PokePicker_FillBgRect(POKE_PICKER_TILE_SCROLLBAR_THUMB, POKE_PICKER_SCROLL_TILE_X, tileY + i, 1, 1);
    }

    // Ficha panel starts at row 3 too, so both top borders align; its text
    // window and content still start at row 4.
    PokePicker_DrawPanel(POKE_PICKER_FICHA_TILE_X, 3, 10, 14);
    CopyBgTilemapBufferToVram(POKE_PICKER_BG);
}

// JUMP layout: opaque modal panel and three 4x4 digit cells.
static void PokePicker_DrawLayoutJump(struct PokePicker *picker)
{
    u8 i;

    PokePicker_FillBgRect(POKE_PICKER_TILE_GRID, 0, 0, 30, 20);
    PokePicker_FillBgRect(POKE_PICKER_TILE_HEADER, 0, 0, 30, 2);
    PokePicker_FillBgRect(POKE_PICKER_TILE_HEADER_ACCENT, 0, 2, 30, 1);
    PokePicker_FillBgRect(POKE_PICKER_TILE_HEADER, 0, 18, 30, 2);

    PokePicker_DrawPanel(POKE_PICKER_JUMP_TILE_X, POKE_PICKER_JUMP_TILE_Y, POKE_PICKER_JUMP_TILE_W, POKE_PICKER_JUMP_TILE_H);

    for (i = 0; i < POKE_PICKER_JUMP_DIGIT_COUNT; i++)
    {
        u8 cellX = POKE_PICKER_JUMP_DIGIT_TILE_X + i * POKE_PICKER_JUMP_DIGIT_TILE_W;
        u16 fill = (i == picker->jumpPos) ? POKE_PICKER_TILE_SELECTED : POKE_PICKER_TILE_SURFACE;
        PokePicker_DrawPanelFilled(cellX, POKE_PICKER_JUMP_DIGIT_TILE_Y, POKE_PICKER_JUMP_DIGIT_TILE_W, POKE_PICKER_JUMP_DIGIT_TILE_H, fill);
    }

    CopyBgTilemapBufferToVram(POKE_PICKER_BG);
}

static void PokePicker_InitDraft(struct PokePicker *picker)
{
    WildOverride_GetConfig(&picker->draft);
    if (!WildOverride_IsActive() || picker->draft.species == SPECIES_NONE)
    {
        picker->draft.species = SPECIES_BULBASAUR;
        picker->draft.level = WILD_OVERRIDE_NATURAL_LEVEL;
        picker->draft.mode = WILD_OVERRIDE_ONCE;
        picker->draft.shiny = WILD_OVERRIDE_SHINY_NATURAL;
    }

    // Entry state: ACTIVE when a pick is already running, else CONFIG
    // (spec 3.8). ACTIVE itself reads WildOverride_GetConfig() only.
    if (WildOverride_IsActive())
    {
        picker->cursor = POKE_PICKER_ROW_ACTIVATE;
        picker->screen = POKE_PICKER_ACTIVE;
    }
    else
    {
        picker->cursor = POKE_PICKER_ROW_SPECIES;
        picker->screen = POKE_PICKER_CONFIG;
    }

    picker->dialogChoice = POKE_PICKER_DIALOG_NO;
    picker->messageReturn = POKE_PICKER_MESSAGE_CONFIG;
    picker->messageText = NULL;
    picker->needsRedraw = TRUE;
}

// Redraw only the five row regions inside the right panel. The panel borders
// and the 8 px gap rows are never touched.
static void PokePicker_DrawRows(struct PokePicker *picker)
{
    u8 i;

    for (i = 0; i < POKE_PICKER_ROW_COUNT; i++)
    {
        u16 tile;

        if (i == POKE_PICKER_ROW_ACTIVATE)
            tile = POKE_PICKER_TILE_PRIMARY;
        else if (i == picker->cursor)
            tile = POKE_PICKER_TILE_SELECTED;
        else
            tile = POKE_PICKER_TILE_SURFACE;

        PokePicker_FillBgRect(tile, POKE_PICKER_PANEL_X, sPokePickerRowY[i], POKE_PICKER_PANEL_W, sPokePickerRowHeight[i]);

        if (i == picker->cursor)
            PokePicker_FillBgRect(POKE_PICKER_TILE_CURSOR_SELECTED, POKE_PICKER_PANEL_X, sPokePickerRowY[i], 1, 1);
    }

    CopyBgTilemapBufferToVram(POKE_PICKER_BG);
}

// ACTIVE right-panel rows (read-only). Header 5-6 primary, LEVEL/MODE/SHINY
// 7-12 surface, status 13 surface, DEACTIVATE button 14-15 danger with the
// cursor tile (the button is always the single focus).
static void PokePicker_DrawActiveRows(struct PokePicker *picker)
{
    (void)picker;

    PokePicker_FillBgRect(POKE_PICKER_TILE_PRIMARY, POKE_PICKER_PANEL_X, 5, POKE_PICKER_PANEL_W, 2);
    PokePicker_FillBgRect(POKE_PICKER_TILE_SURFACE, POKE_PICKER_PANEL_X, 7, POKE_PICKER_PANEL_W, 2);
    PokePicker_FillBgRect(POKE_PICKER_TILE_SURFACE, POKE_PICKER_PANEL_X, 9, POKE_PICKER_PANEL_W, 2);
    PokePicker_FillBgRect(POKE_PICKER_TILE_SURFACE, POKE_PICKER_PANEL_X, 11, POKE_PICKER_PANEL_W, 2);
    PokePicker_FillBgRect(POKE_PICKER_TILE_SURFACE, POKE_PICKER_PANEL_X, 13, POKE_PICKER_PANEL_W, 1);
    PokePicker_FillBgRect(POKE_PICKER_TILE_DANGER, POKE_PICKER_PANEL_X, 14, POKE_PICKER_PANEL_W, 2);
    PokePicker_FillBgRect(POKE_PICKER_TILE_CURSOR, POKE_PICKER_PANEL_X, 14, 1, 1);

    CopyBgTilemapBufferToVram(POKE_PICKER_BG);
}

static void PokePicker_PrintText(u8 windowId, const u8 *text, u8 x, u8 y, const u8 *color, u8 fontId)
{
    AddTextPrinterParameterized4(windowId, fontId, x, y, 0, 0, color, TEXT_SKIP_DRAW, text);
}

static void PokePicker_DrawHeader(struct PokePicker *picker)
{
    u8 windowId = picker->windowIds[POKE_PICKER_WINDOW_HEADER];
    const u8 *title;
    const u8 *right;
    u8 x;

    if (windowId == WINDOW_NONE)
        return;

    FillWindowPixelBuffer(windowId, PIXEL_FILL(0));

    switch (picker->screen)
    {
    case POKE_PICKER_SPECIES:
        title = gText_PokePickerSelectSpecies;
        break;
    case POKE_PICKER_JUMP:
        title = gText_PokePickerJump;
        break;
    case POKE_PICKER_MESSAGE:
    case POKE_PICKER_CONFIG:
    default:
        title = gText_PokePickerTitle;
        break;
    }

    PokePicker_PrintText(windowId, title, 8, 4, sPokePickerColorsLight, FONT_NORMAL);

    if (picker->screen == POKE_PICKER_SPECIES)
    {
        u16 first = 0;
        u16 last = 0;

        if (picker->speciesCount > 0)
        {
            u16 lastIndex = picker->speciesScroll + POKE_PICKER_SPECIES_ROWS - 1;

            if (lastIndex >= picker->speciesCount)
                lastIndex = picker->speciesCount - 1;
            first = PokePicker_GetNatNumFromIndex(picker, picker->speciesScroll);
            last = PokePicker_GetNatNumFromIndex(picker, lastIndex);
        }

        StringCopy(gStringVar1, gText_PokePickerChevronLeft);
        StringAppend(gStringVar1, gText_PokePickerSpace);
        ConvertIntToDecimalStringN(gStringVar2, first, STR_CONV_MODE_LEADING_ZEROS, 3);
        StringAppend(gStringVar1, gStringVar2);
        StringAppend(gStringVar1, gText_PokePickerDash);
        ConvertIntToDecimalStringN(gStringVar2, last, STR_CONV_MODE_LEADING_ZEROS, 3);
        StringAppend(gStringVar1, gStringVar2);
        StringAppend(gStringVar1, gText_PokePickerSpace);
        StringAppend(gStringVar1, gText_PokePickerChevronRight);
        right = gStringVar1;
    }
    else if (picker->screen == POKE_PICKER_CONFIG
          || picker->screen == POKE_PICKER_ACTIVE
          || picker->screen == POKE_PICKER_WARNING
          || picker->screen == POKE_PICKER_CONFIRM_DEACTIVATE
          || picker->screen == POKE_PICKER_MESSAGE)
    {
        right = WildOverride_IsActive() ? gText_PokePickerPinActive : gText_PokePickerNoPin;
    }
    else
    {
        right = NULL;
    }

    if (right != NULL)
    {
        x = 232 - GetStringWidth(FONT_NORMAL, right, 0);
        PokePicker_PrintText(windowId, right, x, 4, sPokePickerColorsLight, FONT_NORMAL);
    }

    CopyWindowToVram(windowId, COPYWIN_FULL);
}

static void PokePicker_DrawFooter(struct PokePicker *picker)
{
    u8 windowId = picker->windowIds[POKE_PICKER_WINDOW_FOOTER];
    const u8 *text;
    u8 x;
    u8 groupX;

    if (windowId == WINDOW_NONE)
        return;

    FillWindowPixelBuffer(windowId, PIXEL_FILL(0));

    switch (picker->screen)
    {
    case POKE_PICKER_SPECIES:
        // A PICK ... SELECT JUMP ... B BACK
        BlitBitmapToWindow(windowId, sPokePickerAButtonGfx, 8, 4, 8, 8);
        PokePicker_PrintText(windowId, gText_PokePickerActionPick, 20, 0, sPokePickerColorsLight, FONT_NARROW);

        BlitBitmapToWindow(windowId, sPokePickerSelectButtonGfx, 96, 0, 24, 16);
        PokePicker_PrintText(windowId, gText_PokePickerActionJump, 124, 0, sPokePickerColorsLight, FONT_NARROW);

        x = 232 - GetStringWidth(FONT_NARROW, gText_PokePickerActionBack, 0);
        BlitBitmapToWindow(windowId, sPokePickerBButtonGfx, x - 12, 4, 8, 8);
        PokePicker_PrintText(windowId, gText_PokePickerActionBack, x, 0, sPokePickerColorsLight, FONT_NARROW);
        break;
    case POKE_PICKER_JUMP:
        // A CONFIRM ... B CANCEL
        BlitBitmapToWindow(windowId, sPokePickerAButtonGfx, 8, 4, 8, 8);
        PokePicker_PrintText(windowId, gText_PokePickerActionConfirm, 20, 0, sPokePickerColorsLight, FONT_NARROW);

        x = 232 - GetStringWidth(FONT_NARROW, gText_PokePickerActionCancel, 0);
        BlitBitmapToWindow(windowId, sPokePickerBButtonGfx, x - 12, 4, 8, 8);
        PokePicker_PrintText(windowId, gText_PokePickerActionCancel, x, 0, sPokePickerColorsLight, FONT_NARROW);
        break;
    case POKE_PICKER_ACTIVE:
        // A DEACTIVATE ... B BACK
        BlitBitmapToWindow(windowId, sPokePickerAButtonGfx, 8, 4, 8, 8);
        PokePicker_PrintText(windowId, gText_PokePickerActionDeactivate, 20, 0, sPokePickerColorsLight, FONT_NARROW);

        x = 232 - GetStringWidth(FONT_NARROW, gText_PokePickerActionBack, 0);
        BlitBitmapToWindow(windowId, sPokePickerBButtonGfx, x - 12, 4, 8, 8);
        PokePicker_PrintText(windowId, gText_PokePickerActionBack, x, 0, sPokePickerColorsLight, FONT_NARROW);
        break;
    case POKE_PICKER_WARNING:
    case POKE_PICKER_CONFIRM_DEACTIVATE:
        // < > MOVE ... A CONFIRM ... B CANCEL
        StringCopy(gStringVar1, gText_PokePickerChevronLeft);
        StringAppend(gStringVar1, gText_PokePickerSpace);
        StringAppend(gStringVar1, gText_PokePickerChevronRight);
        StringAppend(gStringVar1, gText_PokePickerSpace);
        StringAppend(gStringVar1, gText_PokePickerActionMove);
        PokePicker_PrintText(windowId, gStringVar1, 8, 0, sPokePickerColorsLight, FONT_NARROW);

        groupX = 24 + 4 + GetStringWidth(FONT_NARROW, gText_PokePickerActionConfirm, 0);
        groupX = 120 - groupX / 2;
        BlitBitmapToWindow(windowId, sPokePickerAButtonGfx, groupX, 4, 8, 8);
        PokePicker_PrintText(windowId, gText_PokePickerActionConfirm, groupX + 12, 0, sPokePickerColorsLight, FONT_NARROW);

        x = 232 - GetStringWidth(FONT_NARROW, gText_PokePickerActionCancel, 0);
        BlitBitmapToWindow(windowId, sPokePickerBButtonGfx, x - 12, 4, 8, 8);
        PokePicker_PrintText(windowId, gText_PokePickerActionCancel, x, 0, sPokePickerColorsLight, FONT_NARROW);
        break;
    case POKE_PICKER_MESSAGE:
        // A/B RETURN [TO FIELD]
        if (picker->messageReturn == POKE_PICKER_MESSAGE_CLOSE)
            text = gText_PokePickerReturnToField;
        else
            text = gText_PokePickerReturn;
        x = 120 - GetStringWidth(FONT_NARROW, text, 0) / 2;
        PokePicker_PrintText(windowId, text, x, 0, sPokePickerColorsLight, FONT_NARROW);
        break;
    case POKE_PICKER_CONFIG:
    default:
        // A SELECT ... D-PAD CHANGE ... B BACK
        BlitBitmapToWindow(windowId, sPokePickerAButtonGfx, 8, 4, 8, 8);
        PokePicker_PrintText(windowId, gText_PokePickerActionSelect, 20, 0, sPokePickerColorsLight, FONT_NARROW);

        groupX = 24 + 4 + GetStringWidth(FONT_NARROW, gText_PokePickerChangeShort, 0);
        groupX = 120 - groupX / 2;
        BlitBitmapToWindow(windowId, sPokePickerDPadButtonGfx, groupX, 4, 24, 8);
        PokePicker_PrintText(windowId, gText_PokePickerChangeShort, groupX + 28, 0, sPokePickerColorsLight, FONT_NARROW);

        x = 232 - GetStringWidth(FONT_NARROW, gText_PokePickerActionBack, 0);
        BlitBitmapToWindow(windowId, sPokePickerBButtonGfx, x - 12, 4, 8, 8);
        PokePicker_PrintText(windowId, gText_PokePickerActionBack, x, 0, sPokePickerColorsLight, FONT_NARROW);
        break;
    }

    CopyWindowToVram(windowId, COPYWIN_FULL);
}

// Card/ficha content shared by CONFIG (draft species) and SPECIES (focused
// species): national number centred at the top and the name centred below the
// preview sprite.
static void PokePicker_DrawCardContent(struct PokePicker *picker, u8 windowId, u16 species)
{
    u16 natNum;
    u8 x;

    if (windowId == WINDOW_NONE)
        return;

    if (species == SPECIES_NONE || species >= NUM_SPECIES)
        species = SPECIES_BULBASAUR;

    natNum = SpeciesToNationalPokedexNum(species);
    if (natNum == 0 || natNum > WILD_OVERRIDE_MAX_NATIONAL_DEX)
        natNum = NATIONAL_DEX_BULBASAUR;

    ConvertIntToDecimalStringN(gStringVar2, natNum, STR_CONV_MODE_LEADING_ZEROS, 3);
    StringCopy(gStringVar1, gText_PokePickerNoPrefix);
    StringAppend(gStringVar1, gStringVar2);
    x = 40 - GetStringWidth(FONT_SMALL, gStringVar1, 0) / 2;
    PokePicker_PrintText(windowId, gStringVar1, x, 0, sPokePickerColorsDark, FONT_SMALL);

    // Name centred in the card (window-local centre x=40) at screen y=104.
    x = 40 - GetStringWidth(FONT_SMALL, gSpeciesNames[species], 0) / 2;
    PokePicker_PrintText(windowId, gSpeciesNames[species], x, 72, sPokePickerColorsDark, FONT_SMALL);
}

static void PokePicker_DrawConfigScreen(struct PokePicker *picker)
{
    u8 cardWindow = picker->windowIds[POKE_PICKER_WINDOW_CARD];
    u8 panelWindow = picker->windowIds[POKE_PICKER_WINDOW_PANEL];
    const u8 *value;
    u8 x;
    u8 i;

    if (cardWindow == WINDOW_NONE || panelWindow == WINDOW_NONE)
        return;

    FillWindowPixelBuffer(cardWindow, PIXEL_FILL(0));
    FillWindowPixelBuffer(panelWindow, PIXEL_FILL(0));

    // The modal hid the preview; CONFIG redraws the card, so show it again.
    if (picker->previewSpriteId != POKE_PICKER_SPRITE_NONE)
        gSprites[picker->previewSpriteId].invisible = FALSE;

    // Ficha: national number and species name. The preview sprite and type
    // icons are OBJ and are positioned over this card.
    PokePicker_DrawCardContent(picker, cardWindow, picker->draft.species);

    // Right panel rows: label left, draft value right. The window starts at
    // tile (12,4), so local y = screen y - 32.
    for (i = 0; i < POKE_PICKER_ROW_COUNT; i++)
    {
        u8 y = sPokePickerRowY[i] * 8 - 32;

        if (i == POKE_PICKER_ROW_ACTIVATE)
        {
            value = gText_PokePickerActivate;
            x = 68 - GetStringWidth(FONT_NORMAL, value, 0) / 2;
            PokePicker_PrintText(panelWindow, value, x, y + 4, sPokePickerColorsLight, FONT_NORMAL);
            continue;
        }

        switch (i)
        {
        case POKE_PICKER_ROW_SPECIES:
            // The card shows the draft species; the row value is the action.
            value = gText_PokePickerChangeShort;
            break;
        case POKE_PICKER_ROW_LEVEL:
            if (picker->draft.level == WILD_OVERRIDE_NATURAL_LEVEL)
            {
                value = gText_PokePickerNatural;
            }
            else
            {
                ConvertIntToDecimalStringN(gStringVar1, picker->draft.level, STR_CONV_MODE_LEFT_ALIGN, 3);
                value = gStringVar1;
            }
            break;
        case POKE_PICKER_ROW_MODE:
            value = (picker->draft.mode == WILD_OVERRIDE_PERSISTENT) ? gText_PokePickerPersistent : gText_PokePickerOnce;
            break;
        case POKE_PICKER_ROW_SHINY:
            value = (picker->draft.shiny == WILD_OVERRIDE_SHINY_FORCED) ? gText_PokePickerForced : gText_PokePickerNatural;
            break;
        default:
            value = NULL;
            break;
        }

        if (value == NULL)
            continue;

        PokePicker_PrintText(panelWindow, sPokePickerRowLabels[i], 16, y, sPokePickerColorsDark, FONT_NORMAL);
        x = 128 - GetStringWidth(FONT_NORMAL, value, 0);
        PokePicker_PrintText(panelWindow, value, x, y, sPokePickerColorsDark, FONT_NORMAL);
    }

    CopyWindowToVram(cardWindow, COPYWIN_FULL);
    CopyWindowToVram(panelWindow, COPYWIN_FULL);
}

// ACTIVE screen content (read-only). Every value comes from the running pick
// via WildOverride_GetConfig(), never from the draft (spec 3.8).
static void PokePicker_DrawActiveScreen(struct PokePicker *picker)
{
    struct WildOverrideConfig config;
    u8 cardWindow = picker->windowIds[POKE_PICKER_WINDOW_CARD];
    u8 panelWindow = picker->windowIds[POKE_PICKER_WINDOW_PANEL];
    const u8 *header;
    const u8 *status;
    const u8 *value;
    u8 x;

    WildOverride_GetConfig(&config);
    if (!WildOverride_IsActive() || config.species == SPECIES_NONE)
        return;

    if (cardWindow == WINDOW_NONE || panelWindow == WINDOW_NONE)
        return;

    FillWindowPixelBuffer(cardWindow, PIXEL_FILL(0));
    FillWindowPixelBuffer(panelWindow, PIXEL_FILL(0));

    // The modal hid the preview; ACTIVE redraws the card, so show it again.
    if (picker->previewSpriteId != POKE_PICKER_SPRITE_NONE)
        gSprites[picker->previewSpriteId].invisible = FALSE;

    PokePicker_DrawCardContent(picker, cardWindow, config.species);

    // Header row (y5-6): NEXT ENCOUNTER / ELIGIBLE ENCOUNTERS.
    if (config.mode == WILD_OVERRIDE_PERSISTENT)
        header = gText_PokePickerEligibleEncounters;
    else
        header = gText_PokePickerNextEncounter;
    x = POKE_PICKER_ACTIVE_CENTRE_X - GetStringWidth(FONT_NARROW, header, 0) / 2;
    PokePicker_PrintText(panelWindow, header, x, POKE_PICKER_ACTIVE_HEADER_Y, sPokePickerColorsDark, FONT_NARROW);

    // LEVEL (y7-8).
    PokePicker_PrintText(panelWindow, gText_PokePickerLevel, 16, POKE_PICKER_ACTIVE_ROW_Y, sPokePickerColorsDark, FONT_NORMAL);
    if (config.level == WILD_OVERRIDE_NATURAL_LEVEL)
        value = gText_PokePickerNatural;
    else
    {
        ConvertIntToDecimalStringN(gStringVar1, config.level, STR_CONV_MODE_LEFT_ALIGN, 3);
        value = gStringVar1;
    }
    x = 128 - GetStringWidth(FONT_NORMAL, value, 0);
    PokePicker_PrintText(panelWindow, value, x, POKE_PICKER_ACTIVE_ROW_Y, sPokePickerColorsDark, FONT_NORMAL);

    // MODE (y9-10).
    PokePicker_PrintText(panelWindow, gText_PokePickerMode, 16, POKE_PICKER_ACTIVE_ROW_Y + 16, sPokePickerColorsDark, FONT_NORMAL);
    value = (config.mode == WILD_OVERRIDE_PERSISTENT) ? gText_PokePickerPersistent : gText_PokePickerOnce;
    x = 128 - GetStringWidth(FONT_NORMAL, value, 0);
    PokePicker_PrintText(panelWindow, value, x, POKE_PICKER_ACTIVE_ROW_Y + 16, sPokePickerColorsDark, FONT_NORMAL);

    // SHINY (y11-12).
    PokePicker_PrintText(panelWindow, gText_PokePickerShiny, 16, POKE_PICKER_ACTIVE_ROW_Y + 32, sPokePickerColorsDark, FONT_NORMAL);
    value = (config.shiny == WILD_OVERRIDE_SHINY_FORCED) ? gText_PokePickerForced : gText_PokePickerNatural;
    x = 128 - GetStringWidth(FONT_NORMAL, value, 0);
    PokePicker_PrintText(panelWindow, value, x, POKE_PICKER_ACTIVE_ROW_Y + 32, sPokePickerColorsDark, FONT_NORMAL);

    // Status (y13).
    if (config.mode == WILD_OVERRIDE_PERSISTENT)
        status = gText_PokePickerUntilDeactivated;
    else
        status = gText_PokePickerWaitingForBattle;
    x = POKE_PICKER_ACTIVE_CENTRE_X - GetStringWidth(FONT_SMALL, status, 0) / 2;
    PokePicker_PrintText(panelWindow, status, x, POKE_PICKER_ACTIVE_STATUS_Y, sPokePickerColorsDark, FONT_SMALL);

    // DEACTIVATE button (y14-15), light text.
    value = gText_PokePickerDeactivateButton;
    x = POKE_PICKER_ACTIVE_CENTRE_X - GetStringWidth(FONT_NORMAL, value, 0) / 2;
    PokePicker_PrintText(panelWindow, value, x, POKE_PICKER_ACTIVE_BUTTON_Y, sPokePickerColorsLight, FONT_NORMAL);

    CopyWindowToVram(cardWindow, COPYWIN_FULL);
    CopyWindowToVram(panelWindow, COPYWIN_FULL);
}

static void PokePicker_DrawSpeciesScreen(struct PokePicker *picker)
{
    u8 listWindow = picker->windowIds[POKE_PICKER_WINDOW_LIST];
    u8 fichaWindow = picker->windowIds[POKE_PICKER_WINDOW_FICHA];
    u16 total = picker->speciesCount;
    u16 species;
    u8 i;

    if (listWindow == WINDOW_NONE || fichaWindow == WINDOW_NONE)
        return;

    FillWindowPixelBuffer(listWindow, PIXEL_FILL(0));
    FillWindowPixelBuffer(fichaWindow, PIXEL_FILL(0));

    // Six rows: national number + name. The range is shown in the main header.
    for (i = 0; i < POKE_PICKER_SPECIES_ROWS; i++)
    {
        u16 index = picker->speciesScroll + i;
        u16 natNum;

        if (index >= total)
            break;

        natNum = PokePicker_GetNatNumFromIndex(picker, index);
        ConvertIntToDecimalStringN(gStringVar1, natNum, STR_CONV_MODE_LEADING_ZEROS, 3);
        PokePicker_PrintText(listWindow, gStringVar1, POKE_PICKER_LIST_NUMBER_X, POKE_PICKER_ROW_Y(i), sPokePickerColorsDark, FONT_NORMAL);
        PokePicker_PrintText(listWindow, gSpeciesNames[NationalPokedexNumToSpecies(natNum)], POKE_PICKER_LIST_NAME_X, POKE_PICKER_ROW_Y(i), sPokePickerColorsDark, FONT_NORMAL);
    }

    // Ficha shows the focused species.
    species = NationalPokedexNumToSpecies(PokePicker_GetVisibleSpeciesNatNum(picker));
    PokePicker_DrawCardContent(picker, fichaWindow, species);

    CopyWindowToVram(listWindow, COPYWIN_FULL);
    CopyWindowToVram(fichaWindow, COPYWIN_FULL);
}

static void PokePicker_DrawJumpScreen(struct PokePicker *picker)
{
    u8 windowId = picker->windowIds[POKE_PICKER_WINDOW_JUMP];
    u16 natNum = PokePicker_GetJumpNatNum(picker);
    bool8 valid = PokePicker_IsJumpNatNumValid(picker, natNum);
    u8 x;
    u8 i;

    if (windowId == WINDOW_NONE)
        return;

    FillWindowPixelBuffer(windowId, PIXEL_FILL(0));

    x = 96 - GetStringWidth(FONT_NORMAL, gText_PokePickerNationalDex, 0) / 2;
    PokePicker_PrintText(windowId, gText_PokePickerNationalDex, x, POKE_PICKER_JUMP_TITLE_Y, sPokePickerColorsDark, FONT_NORMAL);

    for (i = 0; i < POKE_PICKER_JUMP_DIGIT_COUNT; i++)
    {
        ConvertIntToDecimalStringN(gStringVar1, picker->jumpDigits[i], STR_CONV_MODE_LEADING_ZEROS, 1);
        PokePicker_PrintText(windowId, gStringVar1, 60 + i * POKE_PICKER_JUMP_DIGIT_SPACING, POKE_PICKER_JUMP_DIGIT_Y, sPokePickerColorsDark, FONT_NORMAL);
    }

    // Up/down arrows on the focused digit cell.
    x = 64 + picker->jumpPos * POKE_PICKER_JUMP_DIGIT_SPACING - 4;
    PokePicker_PrintText(windowId, gText_PokePickerArrowUp, x, POKE_PICKER_JUMP_ARROW_UP_Y, sPokePickerColorsDark, FONT_SMALL);
    PokePicker_PrintText(windowId, gText_PokePickerArrowDown, x, POKE_PICKER_JUMP_ARROW_DOWN_Y, sPokePickerColorsDark, FONT_SMALL);

    if (valid)
    {
        const u8 *name = gSpeciesNames[NationalPokedexNumToSpecies(natNum)];
        x = 96 - GetStringWidth(FONT_NORMAL, name, 0) / 2;
        PokePicker_PrintText(windowId, name, x, POKE_PICKER_JUMP_NAME_Y, sPokePickerColorsDark, FONT_NORMAL);
    }
    else
    {
        x = 96 - GetStringWidth(FONT_NORMAL, gText_PokePickerInvalidNumber, 0) / 2;
        PokePicker_PrintText(windowId, gText_PokePickerInvalidNumber, x, POKE_PICKER_JUMP_NAME_Y, sPokePickerColorsDanger, FONT_NORMAL);
    }

    CopyWindowToVram(windowId, COPYWIN_FULL);
}

// Print a `\n`-separated string with every line centred on the dialog centre.
// The WARNING body stays a single string in the text table (R18); the split is
// only a draw-time detail so each line is individually centred (mockup 06).
static void PokePicker_DrawCenteredLines(u8 windowId, const u8 *text, u8 y, const u8 *color, u8 fontId)
{
    const u8 *p = text;
    u8 lineY = y;
    u8 line[32];
    u8 len;

    if (windowId == WINDOW_NONE)
        return;

    while (*p != EOS)
    {
        len = 0;
        while (*p != EOS && *p != CHAR_NEWLINE && len < ARRAY_COUNT(line) - 1)
        {
            line[len] = *p;
            len++;
            p++;
        }
        line[len] = EOS;
        if (*p == CHAR_NEWLINE)
            p++;

        PokePicker_PrintText(windowId, line, POKE_PICKER_DIALOG_CENTRE_X - GetStringWidth(fontId, line, 0) / 2, lineY, color, fontId);
        lineY += 16;
    }
}

// Shared opaque dialog (WARNING / SUCCESS / CONFIRM_DEACTIVATE, R25). The
// parent screen is drawn first, then the BG1 card/panel text and the preview
// are cleared so the BG0 panel and BG2 text window composite cleanly over the
// parent. ShowBg(BG2) is the only BG2 show; every non-dialog draw path hides it
// (R20) and the parent is fully redrawn on return.
static void PokePicker_DrawDialog(struct PokePicker *picker)
{
    u8 cardWindow = picker->windowIds[POKE_PICKER_WINDOW_CARD];
    u8 panelWindow = picker->windowIds[POKE_PICKER_WINDOW_PANEL];
    u8 messageWindow = picker->windowIds[POKE_PICKER_WINDOW_MESSAGE];
    const u8 *title;
    const u8 *color;
    u8 x;

    // The opaque BG0 panel does not cover the BG1 card/panel windows or the
    // preview OBJ, so clear those explicitly before drawing the modal text.
    // Header/footer do not overlap the modal and stay visible.
    if (cardWindow != WINDOW_NONE)
    {
        FillWindowPixelBuffer(cardWindow, PIXEL_FILL(0));
        CopyWindowToVram(cardWindow, COPYWIN_FULL);
    }
    if (panelWindow != WINDOW_NONE)
    {
        FillWindowPixelBuffer(panelWindow, PIXEL_FILL(0));
        CopyWindowToVram(panelWindow, COPYWIN_FULL);
    }

    if (picker->previewSpriteId != POKE_PICKER_SPRITE_NONE)
        gSprites[picker->previewSpriteId].invisible = TRUE;

    PokePicker_DrawPanel(POKE_PICKER_DIALOG_TILE_X, POKE_PICKER_DIALOG_TILE_Y, POKE_PICKER_DIALOG_TILE_W, POKE_PICKER_DIALOG_TILE_H);
    CopyBgTilemapBufferToVram(POKE_PICKER_BG);

    if (messageWindow == WINDOW_NONE)
        return;

    FillWindowPixelBuffer(messageWindow, PIXEL_FILL(0));

    // Title (y8).
    switch (picker->screen)
    {
    case POKE_PICKER_WARNING:
        title = gText_PokePickerWarningTitle;
        color = sPokePickerColorsDark;
        break;
    case POKE_PICKER_CONFIRM_DEACTIVATE:
        title = gText_PokePickerDeactivate;
        color = sPokePickerColorsDanger;
        break;
    case POKE_PICKER_MESSAGE:
    default:
        title = picker->messageText;
        color = (picker->messageReturn == POKE_PICKER_MESSAGE_CLOSE) ? sPokePickerColorsDark : sPokePickerColorsDanger;
        break;
    }

    x = POKE_PICKER_DIALOG_CENTRE_X - GetStringWidth(FONT_NORMAL, title, 0) / 2;
    PokePicker_PrintText(messageWindow, title, x, POKE_PICKER_DIALOG_TITLE_Y, color, FONT_NORMAL);

    // Body.
    switch (picker->screen)
    {
    case POKE_PICKER_WARNING:
        PokePicker_DrawCenteredLines(messageWindow, gText_PokePickerWarning, POKE_PICKER_DIALOG_BODY_Y, sPokePickerColorsDark, FONT_NORMAL);
        break;
    case POKE_PICKER_CONFIRM_DEACTIVATE:
        PokePicker_DrawCenteredLines(messageWindow, gText_PokePickerDeactivateBody, POKE_PICKER_DIALOG_BODY_Y + 16, sPokePickerColorsDark, FONT_NORMAL);
        break;
    case POKE_PICKER_MESSAGE:
        if (picker->messageReturn == POKE_PICKER_MESSAGE_CLOSE)
        {
            struct WildOverrideConfig config;
            const u8 *name;

            WildOverride_GetConfig(&config);
            if (config.species == SPECIES_NONE || config.species >= NUM_SPECIES)
                config.species = SPECIES_BULBASAUR;
            name = gSpeciesNames[config.species];
            x = POKE_PICKER_DIALOG_CENTRE_X - GetStringWidth(FONT_NORMAL, name, 0) / 2;
            PokePicker_PrintText(messageWindow, name, x, POKE_PICKER_DIALOG_BODY_Y + 16, sPokePickerColorsDark, FONT_NORMAL);
        }
        break;
    }

    // YES/NO options (WARNING and CONFIRM_DEACTIVATE only).
    if (picker->screen == POKE_PICKER_WARNING || picker->screen == POKE_PICKER_CONFIRM_DEACTIVATE)
    {
        const u8 *yes = gText_PokePickerYes;
        const u8 *no = gText_PokePickerNo;
        u8 yesW = GetStringWidth(FONT_NORMAL, yes, 0);
        u8 noW = GetStringWidth(FONT_NORMAL, no, 0);
        u8 cursorW = GetStringWidth(FONT_NORMAL, gText_PokePickerCursor, 0);
        u8 yesX = POKE_PICKER_DIALOG_YES_X - yesW / 2;
        u8 noX = POKE_PICKER_DIALOG_NO_X - noW / 2;

        PokePicker_PrintText(messageWindow, yes, yesX, POKE_PICKER_DIALOG_OPTION_Y, sPokePickerColorsDark, FONT_NORMAL);
        PokePicker_PrintText(messageWindow, no, noX, POKE_PICKER_DIALOG_OPTION_Y, sPokePickerColorsDark, FONT_NORMAL);

        if (picker->dialogChoice == POKE_PICKER_DIALOG_YES)
            PokePicker_PrintText(messageWindow, gText_PokePickerCursor, yesX - cursorW - 2, POKE_PICKER_DIALOG_OPTION_Y, sPokePickerColorsDark, FONT_NORMAL);
        else
            PokePicker_PrintText(messageWindow, gText_PokePickerCursor, noX - cursorW - 2, POKE_PICKER_DIALOG_OPTION_Y, sPokePickerColorsDark, FONT_NORMAL);
    }

    CopyWindowToVram(messageWindow, COPYWIN_FULL);
    ShowBg(POKE_PICKER_MESSAGE_BG);
}

static void PokePicker_DrawScreen(struct PokePicker *picker)
{
    switch (picker->screen)
    {
    case POKE_PICKER_SPECIES:
        PokePicker_DrawLayoutSpecies(picker);
        PokePicker_DrawHeader(picker);
        PokePicker_DrawFooter(picker);
        PokePicker_DrawSpeciesScreen(picker);
        HideBg(POKE_PICKER_MESSAGE_BG);
        break;
    case POKE_PICKER_JUMP:
        PokePicker_DrawLayoutJump(picker);
        PokePicker_DrawHeader(picker);
        PokePicker_DrawFooter(picker);
        PokePicker_DrawJumpScreen(picker);
        HideBg(POKE_PICKER_MESSAGE_BG);
        break;
    case POKE_PICKER_ACTIVE:
        PokePicker_DrawLayoutConfig();
        PokePicker_DrawActiveRows(picker);
        PokePicker_DrawHeader(picker);
        PokePicker_DrawFooter(picker);
        PokePicker_DrawActiveScreen(picker);
        HideBg(POKE_PICKER_MESSAGE_BG);
        break;
    case POKE_PICKER_WARNING:
        // Parent CONFIG, then the opaque dialog.
        PokePicker_DrawLayoutConfig();
        PokePicker_DrawRows(picker);
        PokePicker_DrawHeader(picker);
        PokePicker_DrawFooter(picker);
        PokePicker_DrawConfigScreen(picker);
        PokePicker_DrawDialog(picker);
        break;
    case POKE_PICKER_CONFIRM_DEACTIVATE:
        // Parent ACTIVE, then the opaque dialog.
        PokePicker_DrawLayoutConfig();
        PokePicker_DrawActiveRows(picker);
        PokePicker_DrawHeader(picker);
        PokePicker_DrawFooter(picker);
        PokePicker_DrawActiveScreen(picker);
        PokePicker_DrawDialog(picker);
        break;
    case POKE_PICKER_MESSAGE:
        // Parent CONFIG, then the opaque message.
        PokePicker_DrawLayoutConfig();
        PokePicker_DrawRows(picker);
        PokePicker_DrawHeader(picker);
        PokePicker_DrawFooter(picker);
        PokePicker_DrawConfigScreen(picker);
        PokePicker_DrawDialog(picker);
        break;
    case POKE_PICKER_CONFIG:
    default:
        PokePicker_DrawLayoutConfig();
        PokePicker_DrawRows(picker);
        PokePicker_DrawHeader(picker);
        PokePicker_DrawFooter(picker);
        PokePicker_DrawConfigScreen(picker);
        HideBg(POKE_PICKER_MESSAGE_BG);
        break;
    }
}

// Error path shared by a failed Validate and a failed Activate (R6): keep the
// draft, show INVALID VALUE and return to CONFIG. Never shows SUCCESS.
static void PokePicker_ShowInvalidMessage(struct PokePicker *picker)
{
    PlaySE(SE_FAILURE);
    picker->messageText = gText_PokePickerInvalid;
    picker->messageReturn = POKE_PICKER_MESSAGE_CONFIG;
    if (!PokePicker_TryApplyScreenWindows(picker, POKE_PICKER_MESSAGE))
        return;
    picker->screen = POKE_PICKER_MESSAGE;
    picker->needsRedraw = TRUE;
}

// Activate after the WARNING has been accepted (or was already shown this
// session). The bool8 return is checked (R6); the warning is marked only on
// success, so a failed activation leaves it pending.
static void PokePicker_ActivateNow(struct PokePicker *picker)
{
    if (!PokePicker_TryApplyScreenWindows(picker, POKE_PICKER_MESSAGE))
        return;

    if (!WildOverride_Activate(&picker->draft))
    {
        PokePicker_ShowInvalidMessage(picker);
        return;
    }

    sPokePickerWarningShown = TRUE;
    picker->messageText = gText_PokePickerActivated;
    picker->messageReturn = POKE_PICKER_MESSAGE_CLOSE;
    picker->screen = POKE_PICKER_MESSAGE;
    picker->needsRedraw = TRUE;
}

static void PokePicker_AttemptActivate(struct PokePicker *picker)
{
    if (!WildOverride_Validate(&picker->draft))
    {
        PokePicker_ShowInvalidMessage(picker);
        return;
    }

    // First activation this session: warn that the pick lives in RAM only.
    if (!sPokePickerWarningShown)
    {
        picker->dialogChoice = POKE_PICKER_DIALOG_NO;
        if (!PokePicker_TryApplyScreenWindows(picker, POKE_PICKER_WARNING))
            return;
        picker->screen = POKE_PICKER_WARNING;
        picker->needsRedraw = TRUE;
        return;
    }

    PokePicker_ActivateNow(picker);
}

// ---------------------------------------------------------------------------
// National 001-386 selector (baseline algorithms ported verbatim)
// ---------------------------------------------------------------------------

// The 001-386 list skips national dex numbers without a valid species.
static void PokePicker_BuildSpeciesList(struct PokePicker *picker)
{
    u16 natNum;
    u16 count = 0;

    picker->speciesCount = 0;
    if (picker->natNums == NULL)
        return;

    for (natNum = 1; natNum <= WILD_OVERRIDE_MAX_NATIONAL_DEX; natNum++)
    {
        if (NationalPokedexNumToSpecies(natNum) != SPECIES_NONE)
            picker->natNums[count++] = natNum;
    }

    picker->speciesCount = count;
}

static u16 PokePicker_GetNatNumFromIndex(struct PokePicker *picker, u16 index)
{
    if (picker->natNums == NULL || index >= picker->speciesCount)
        return NATIONAL_DEX_BULBASAUR;

    return picker->natNums[index];
}

static u16 PokePicker_GetIndexFromSpecies(struct PokePicker *picker, u16 species)
{
    u16 natNum = SpeciesToNationalPokedexNum(species);
    u16 i;

    if (natNum == 0 || picker->natNums == NULL)
        return 0;

    for (i = 0; i < picker->speciesCount; i++)
    {
        if (picker->natNums[i] == natNum)
            return i;
    }

    return 0;
}

static u16 PokePicker_GetVisibleSpeciesNatNum(struct PokePicker *picker)
{
    return PokePicker_GetNatNumFromIndex(picker, picker->speciesScroll + picker->speciesRow);
}

static u16 PokePicker_GetJumpNatNum(struct PokePicker *picker)
{
    return picker->jumpDigits[0] * 100 + picker->jumpDigits[1] * 10 + picker->jumpDigits[2];
}

static bool8 PokePicker_IsJumpNatNumValid(struct PokePicker *picker, u16 natNum)
{
    u16 i;

    if (natNum == 0 || natNum > WILD_OVERRIDE_MAX_NATIONAL_DEX)
        return FALSE;

    if (NationalPokedexNumToSpecies(natNum) == SPECIES_NONE)
        return FALSE;

    if (picker->natNums == NULL)
        return FALSE;

    for (i = 0; i < picker->speciesCount; i++)
    {
        if (picker->natNums[i] == natNum)
            return TRUE;
    }

    return FALSE;
}

static void PokePicker_MoveSpeciesCursor(struct PokePicker *picker, s8 delta)
{
    s16 total = picker->speciesCount;
    s16 index = picker->speciesScroll + picker->speciesRow;
    s16 maxScroll;
    u16 oldNatNum;

    if (total <= 0)
        return;

    oldNatNum = PokePicker_GetVisibleSpeciesNatNum(picker);

    index += delta;
    if (index < 0)
        index = 0;
    if (index > total - 1)
        index = total - 1;

    maxScroll = (total > POKE_PICKER_SPECIES_ROWS) ? total - POKE_PICKER_SPECIES_ROWS : 0;

    if (picker->speciesScroll > index)
        picker->speciesScroll = index;
    if (index >= picker->speciesScroll + POKE_PICKER_SPECIES_ROWS)
        picker->speciesScroll = index - (POKE_PICKER_SPECIES_ROWS - 1);
    if (picker->speciesScroll > maxScroll)
        picker->speciesScroll = maxScroll;
    picker->speciesRow = index - picker->speciesScroll;

    if (PokePicker_GetVisibleSpeciesNatNum(picker) != oldNatNum)
        PokePicker_SetPreview(picker, NationalPokedexNumToSpecies(PokePicker_GetVisibleSpeciesNatNum(picker)), POKE_PICKER_FICHA_PREVIEW_X, POKE_PICKER_PREVIEW_Y);
}

static void PokePicker_PageSpeciesList(struct PokePicker *picker, s8 pages)
{
    s16 total = picker->speciesCount;
    s16 maxScroll;
    s16 scroll;
    u16 oldNatNum;

    if (total <= 0)
        return;

    oldNatNum = PokePicker_GetVisibleSpeciesNatNum(picker);

    maxScroll = (total > POKE_PICKER_SPECIES_ROWS) ? total - POKE_PICKER_SPECIES_ROWS : 0;

    if (maxScroll == 0)
        return;

    if (pages > 0)
    {
        if (picker->speciesScroll >= maxScroll)
            scroll = 0;
        else
            scroll = picker->speciesScroll + POKE_PICKER_SPECIES_ROWS;

        if (scroll > maxScroll)
            scroll = maxScroll;
    }
    else
    {
        if (picker->speciesScroll == 0)
            scroll = maxScroll;
        else
            scroll = picker->speciesScroll - POKE_PICKER_SPECIES_ROWS;

        if (scroll < 0)
            scroll = 0;
    }

    picker->speciesScroll = scroll;
    if (picker->speciesScroll + picker->speciesRow > total - 1)
        picker->speciesRow = total - 1 - picker->speciesScroll;

    if (PokePicker_GetVisibleSpeciesNatNum(picker) != oldNatNum)
        PokePicker_SetPreview(picker, NationalPokedexNumToSpecies(PokePicker_GetVisibleSpeciesNatNum(picker)), POKE_PICKER_FICHA_PREVIEW_X, POKE_PICKER_PREVIEW_Y);
}

static void PokePicker_OpenSpeciesScreen(struct PokePicker *picker)
{
    u16 total = picker->speciesCount;
    u16 index = PokePicker_GetIndexFromSpecies(picker, picker->draft.species);
    u16 maxScroll;

    if (total == 0)
        return;

    if (index > total - 1)
        index = total - 1;

    maxScroll = (total > POKE_PICKER_SPECIES_ROWS) ? total - POKE_PICKER_SPECIES_ROWS : 0;

    picker->speciesRow = index % POKE_PICKER_SPECIES_ROWS;
    picker->speciesScroll = index - picker->speciesRow;
    if (picker->speciesScroll > maxScroll)
    {
        picker->speciesScroll = maxScroll;
        picker->speciesRow = index - picker->speciesScroll;
    }
    picker->pageWrapLatch = 0;
    if (!PokePicker_TryApplyScreenWindows(picker, POKE_PICKER_SPECIES))
        return;
    picker->screen = POKE_PICKER_SPECIES;
    picker->needsRedraw = TRUE;
    PokePicker_SetPreview(picker, NationalPokedexNumToSpecies(PokePicker_GetVisibleSpeciesNatNum(picker)), POKE_PICKER_FICHA_PREVIEW_X, POKE_PICKER_PREVIEW_Y);
}

static void PokePicker_OpenJumpScreen(struct PokePicker *picker)
{
    u16 natNum = PokePicker_GetVisibleSpeciesNatNum(picker);

    picker->jumpDigits[0] = natNum / 100;
    picker->jumpDigits[1] = (natNum / 10) % 10;
    picker->jumpDigits[2] = natNum % 10;
    picker->jumpPos = 0;

    if (!PokePicker_TryApplyScreenWindows(picker, POKE_PICKER_JUMP))
        return;

    // The opaque JUMP panel covers the ficha, so drop the preview while the
    // modal is open; B/confirm recreate it.
    PokePicker_DestroyPreview(picker);
    picker->screen = POKE_PICKER_JUMP;
    picker->needsRedraw = TRUE;
}

// Baseline ConfirmJump semantics (R17): row = index % 6, scroll = index - row,
// clamp scroll to [0, max(0, count - 6)], then fix the row if it overflows.
static void PokePicker_ConfirmJump(struct PokePicker *picker)
{
    u16 natNum = PokePicker_GetJumpNatNum(picker);
    u16 total = picker->speciesCount;
    u16 index;
    u16 maxScroll;

    if (!PokePicker_IsJumpNatNumValid(picker, natNum))
    {
        PlaySE(SE_FAILURE);
        picker->needsRedraw = TRUE;
        return;
    }

    PlaySE(SE_SELECT);

    for (index = 0; index < total; index++)
    {
        if (picker->natNums[index] == natNum)
            break;
    }

    maxScroll = (total > POKE_PICKER_SPECIES_ROWS) ? total - POKE_PICKER_SPECIES_ROWS : 0;

    picker->speciesRow = index % POKE_PICKER_SPECIES_ROWS;
    picker->speciesScroll = index - picker->speciesRow;
    if (picker->speciesScroll > maxScroll)
    {
        picker->speciesScroll = maxScroll;
        picker->speciesRow = index - picker->speciesScroll;
    }
    if (!PokePicker_TryApplyScreenWindows(picker, POKE_PICKER_SPECIES))
        return;
    picker->screen = POKE_PICKER_SPECIES;
    picker->needsRedraw = TRUE;
    PokePicker_SetPreview(picker, NationalPokedexNumToSpecies(PokePicker_GetVisibleSpeciesNatNum(picker)), POKE_PICKER_FICHA_PREVIEW_X, POKE_PICKER_PREVIEW_Y);
}

// ---------------------------------------------------------------------------
// Input
// ---------------------------------------------------------------------------

static void PokePicker_HandleConfigInput(struct PokePicker *picker)
{
    if (JOY_REPEAT(DPAD_UP))
    {
        PlaySE(SE_SELECT);
        picker->cursor = (picker->cursor == 0) ? POKE_PICKER_ROW_COUNT - 1 : picker->cursor - 1;
        PokePicker_DrawRows(picker);
    }

    if (JOY_REPEAT(DPAD_DOWN))
    {
        PlaySE(SE_SELECT);
        picker->cursor = (picker->cursor + 1 >= POKE_PICKER_ROW_COUNT) ? 0 : picker->cursor + 1;
        PokePicker_DrawRows(picker);
    }

    switch (picker->cursor)
    {
    case POKE_PICKER_ROW_LEVEL:
        if (JOY_REPEAT(DPAD_RIGHT))
        {
            if (picker->draft.level == WILD_OVERRIDE_NATURAL_LEVEL)
                picker->draft.level = 1;
            else if (picker->draft.level < WILD_OVERRIDE_MAX_LEVEL)
                picker->draft.level++;
            PlaySE(SE_SELECT);
            picker->needsRedraw = TRUE;
        }
        if (JOY_REPEAT(DPAD_LEFT))
        {
            if (picker->draft.level == WILD_OVERRIDE_NATURAL_LEVEL)
                picker->draft.level = WILD_OVERRIDE_MAX_LEVEL;
            else if (picker->draft.level <= 1)
                picker->draft.level = WILD_OVERRIDE_NATURAL_LEVEL;
            else
                picker->draft.level--;
            PlaySE(SE_SELECT);
            picker->needsRedraw = TRUE;
        }
        break;
    case POKE_PICKER_ROW_MODE:
        if (JOY_NEW(DPAD_RIGHT | DPAD_LEFT))
        {
            picker->draft.mode = (picker->draft.mode == WILD_OVERRIDE_ONCE) ? WILD_OVERRIDE_PERSISTENT : WILD_OVERRIDE_ONCE;
            PlaySE(SE_SELECT);
            picker->needsRedraw = TRUE;
        }
        break;
    case POKE_PICKER_ROW_SHINY:
        if (JOY_NEW(DPAD_RIGHT | DPAD_LEFT))
        {
            picker->draft.shiny = (picker->draft.shiny == WILD_OVERRIDE_SHINY_NATURAL) ? WILD_OVERRIDE_SHINY_FORCED : WILD_OVERRIDE_SHINY_NATURAL;
            PlaySE(SE_SELECT);
            picker->needsRedraw = TRUE;
        }
        break;
    }

    if (JOY_NEW(A_BUTTON))
    {
        PlaySE(SE_SELECT);

        switch (picker->cursor)
        {
        case POKE_PICKER_ROW_SPECIES:
            PokePicker_OpenSpeciesScreen(picker);
            break;
        case POKE_PICKER_ROW_ACTIVATE:
            PokePicker_AttemptActivate(picker);
            break;
        }
    }

    if (JOY_NEW(B_BUTTON | START_BUTTON))
    {
        PlaySE(SE_SELECT);
        PokePickerExitToField();
    }
}

static void PokePicker_HandleSpeciesInput(struct PokePicker *picker)
{
    if (JOY_REPEAT(DPAD_UP))
    {
        PlaySE(SE_SELECT);
        PokePicker_MoveSpeciesCursor(picker, -1);
        picker->needsRedraw = TRUE;
    }

    if (JOY_REPEAT(DPAD_DOWN))
    {
        PlaySE(SE_SELECT);
        PokePicker_MoveSpeciesCursor(picker, 1);
        picker->needsRedraw = TRUE;
    }

    if (picker->pageWrapLatch == 1 && !JOY_HELD(DPAD_LEFT))
        picker->pageWrapLatch = 0;
    if (picker->pageWrapLatch == 2 && !JOY_HELD(DPAD_RIGHT))
        picker->pageWrapLatch = 0;

    if (JOY_NEW(L_BUTTON))
    {
        PlaySE(SE_SELECT);
        PokePicker_PageSpeciesList(picker, -1);
        picker->needsRedraw = TRUE;
    }
    else if (JOY_NEW(DPAD_LEFT))
    {
        PlaySE(SE_SELECT);
        PokePicker_PageSpeciesList(picker, -1);
        if (picker->speciesCount > POKE_PICKER_SPECIES_ROWS && picker->speciesScroll == picker->speciesCount - POKE_PICKER_SPECIES_ROWS)
            picker->pageWrapLatch = 1;
        picker->needsRedraw = TRUE;
    }
    else if (JOY_REPEAT(DPAD_LEFT) && picker->pageWrapLatch == 0)
    {
        u16 maxScroll = (picker->speciesCount > POKE_PICKER_SPECIES_ROWS) ? picker->speciesCount - POKE_PICKER_SPECIES_ROWS : 0;

        PlaySE(SE_SELECT);
        if (maxScroll != 0 && picker->speciesScroll == 0)
            picker->pageWrapLatch = 1;
        PokePicker_PageSpeciesList(picker, -1);
        picker->needsRedraw = TRUE;
    }

    if (JOY_NEW(R_BUTTON))
    {
        PlaySE(SE_SELECT);
        PokePicker_PageSpeciesList(picker, 1);
        picker->needsRedraw = TRUE;
    }
    else if (JOY_NEW(DPAD_RIGHT))
    {
        PlaySE(SE_SELECT);
        PokePicker_PageSpeciesList(picker, 1);
        if (picker->speciesCount > POKE_PICKER_SPECIES_ROWS && picker->speciesScroll == 0)
            picker->pageWrapLatch = 2;
        picker->needsRedraw = TRUE;
    }
    else if (JOY_REPEAT(DPAD_RIGHT) && picker->pageWrapLatch == 0)
    {
        u16 maxScroll = (picker->speciesCount > POKE_PICKER_SPECIES_ROWS) ? picker->speciesCount - POKE_PICKER_SPECIES_ROWS : 0;

        PlaySE(SE_SELECT);
        if (maxScroll != 0 && picker->speciesScroll >= maxScroll)
            picker->pageWrapLatch = 2;
        PokePicker_PageSpeciesList(picker, 1);
        picker->needsRedraw = TRUE;
    }

    // SELECT opens the numeric jump screen.
    if (JOY_NEW(SELECT_BUTTON))
    {
        PlaySE(SE_SELECT);
        PokePicker_OpenJumpScreen(picker);
        return;
    }

    if (JOY_NEW(A_BUTTON))
    {
        PlaySE(SE_SELECT);
        if (!PokePicker_TryApplyScreenWindows(picker, POKE_PICKER_CONFIG))
            return;
        picker->draft.species = NationalPokedexNumToSpecies(PokePicker_GetVisibleSpeciesNatNum(picker));
        picker->screen = POKE_PICKER_CONFIG;
        picker->needsRedraw = TRUE;
        PokePicker_SetPreview(picker, picker->draft.species, POKE_PICKER_PREVIEW_X, POKE_PICKER_PREVIEW_Y);
        return;
    }

    if (JOY_NEW(B_BUTTON))
    {
        PlaySE(SE_SELECT);
        if (!PokePicker_TryApplyScreenWindows(picker, POKE_PICKER_CONFIG))
            return;
        picker->screen = POKE_PICKER_CONFIG;
        picker->needsRedraw = TRUE;
        PokePicker_SetPreview(picker, picker->draft.species, POKE_PICKER_PREVIEW_X, POKE_PICKER_PREVIEW_Y);
        return;
    }

    if (JOY_NEW(START_BUTTON))
    {
        PlaySE(SE_SELECT);
        PokePickerExitToField();
        return;
    }
}

static void PokePicker_HandleJumpInput(struct PokePicker *picker)
{
    if (JOY_REPEAT(DPAD_UP))
    {
        PlaySE(SE_SELECT);
        picker->jumpDigits[picker->jumpPos] = (picker->jumpDigits[picker->jumpPos] + 1) % 10;
        picker->needsRedraw = TRUE;
    }

    if (JOY_REPEAT(DPAD_DOWN))
    {
        PlaySE(SE_SELECT);
        picker->jumpDigits[picker->jumpPos] = (picker->jumpDigits[picker->jumpPos] + 9) % 10;
        picker->needsRedraw = TRUE;
    }

    if (JOY_REPEAT(DPAD_LEFT))
    {
        PlaySE(SE_SELECT);
        picker->jumpPos = (picker->jumpPos == 0) ? POKE_PICKER_JUMP_DIGIT_COUNT - 1 : picker->jumpPos - 1;
        picker->needsRedraw = TRUE;
    }

    if (JOY_REPEAT(DPAD_RIGHT))
    {
        PlaySE(SE_SELECT);
        picker->jumpPos = (picker->jumpPos + 1) % POKE_PICKER_JUMP_DIGIT_COUNT;
        picker->needsRedraw = TRUE;
    }

    if (JOY_NEW(A_BUTTON))
    {
        // ConfirmJump plays SE_SELECT on a valid jump and SE_FAILURE on an
        // invalid one (R10).
        PokePicker_ConfirmJump(picker);
        return;
    }

    if (JOY_NEW(B_BUTTON))
    {
        PlaySE(SE_SELECT);
        if (!PokePicker_TryApplyScreenWindows(picker, POKE_PICKER_SPECIES))
            return;
        picker->screen = POKE_PICKER_SPECIES;
        picker->needsRedraw = TRUE;
        PokePicker_SetPreview(picker, NationalPokedexNumToSpecies(PokePicker_GetVisibleSpeciesNatNum(picker)), POKE_PICKER_FICHA_PREVIEW_X, POKE_PICKER_PREVIEW_Y);
        return;
    }

    if (JOY_NEW(START_BUTTON))
    {
        PlaySE(SE_SELECT);
        PokePickerExitToField();
        return;
    }
}

// ACTIVE is read-only: no draft edits and no arrows. The single focus is the
// DEACTIVATE PICK button; A opens the confirmation, B/START leave the pick
// untouched (spec 3.8).
static void PokePicker_HandleActiveInput(struct PokePicker *picker)
{
    if (JOY_NEW(A_BUTTON))
    {
        PlaySE(SE_SELECT);
        picker->dialogChoice = POKE_PICKER_DIALOG_NO;
        if (!PokePicker_TryApplyScreenWindows(picker, POKE_PICKER_CONFIRM_DEACTIVATE))
            return;
        picker->screen = POKE_PICKER_CONFIRM_DEACTIVATE;
        picker->needsRedraw = TRUE;
        return;
    }

    if (JOY_NEW(B_BUTTON | START_BUTTON))
    {
        PlaySE(SE_SELECT);
        PokePickerExitToField();
    }
}

// WARNING: NO is focused by default; B cancels without applying and the
// warning stays pending. YES activates (R1/R6).
static void PokePicker_HandleWarningInput(struct PokePicker *picker)
{
    if (JOY_NEW(DPAD_LEFT | DPAD_RIGHT))
    {
        PlaySE(SE_SELECT);
        picker->dialogChoice = (picker->dialogChoice == POKE_PICKER_DIALOG_YES) ? POKE_PICKER_DIALOG_NO : POKE_PICKER_DIALOG_YES;
        picker->needsRedraw = TRUE;
    }

    if (JOY_NEW(A_BUTTON))
    {
        PlaySE(SE_SELECT);
        if (picker->dialogChoice == POKE_PICKER_DIALOG_YES)
        {
            PokePicker_ActivateNow(picker);
            return;
        }
        if (!PokePicker_TryApplyScreenWindows(picker, POKE_PICKER_CONFIG))
            return;
        picker->screen = POKE_PICKER_CONFIG;
        picker->needsRedraw = TRUE;
        return;
    }

    if (JOY_NEW(B_BUTTON))
    {
        PlaySE(SE_SELECT);
        if (!PokePicker_TryApplyScreenWindows(picker, POKE_PICKER_CONFIG))
            return;
        picker->screen = POKE_PICKER_CONFIG;
        picker->needsRedraw = TRUE;
        return;
    }

    if (JOY_NEW(START_BUTTON))
    {
        PlaySE(SE_SELECT);
        PokePickerExitToField();
    }
}

// CONFIRM_DEACTIVATE: YES copies the active config into the draft FIRST, then
// clears the pick exactly once and returns to CONFIG. NO/B return to ACTIVE
// unmutated; B never confirms (spec 3.9, R25).
static void PokePicker_HandleConfirmDeactivateInput(struct PokePicker *picker)
{
    if (JOY_NEW(DPAD_LEFT | DPAD_RIGHT))
    {
        PlaySE(SE_SELECT);
        picker->dialogChoice = (picker->dialogChoice == POKE_PICKER_DIALOG_YES) ? POKE_PICKER_DIALOG_NO : POKE_PICKER_DIALOG_YES;
        picker->needsRedraw = TRUE;
    }

    if (JOY_NEW(A_BUTTON))
    {
        PlaySE(SE_SELECT);
        if (picker->dialogChoice == POKE_PICKER_DIALOG_YES)
        {
            if (!PokePicker_TryApplyScreenWindows(picker, POKE_PICKER_CONFIG))
                return;
            // Snapshot the running pick into the draft before Clear resets it.
            WildOverride_GetConfig(&picker->draft);
            WildOverride_Clear();
            picker->screen = POKE_PICKER_CONFIG;
            picker->needsRedraw = TRUE;
            return;
        }
        if (!PokePicker_TryApplyScreenWindows(picker, POKE_PICKER_ACTIVE))
            return;
        picker->screen = POKE_PICKER_ACTIVE;
        picker->needsRedraw = TRUE;
        return;
    }

    if (JOY_NEW(B_BUTTON))
    {
        PlaySE(SE_SELECT);
        if (!PokePicker_TryApplyScreenWindows(picker, POKE_PICKER_ACTIVE))
            return;
        picker->screen = POKE_PICKER_ACTIVE;
        picker->needsRedraw = TRUE;
        return;
    }

    if (JOY_NEW(START_BUTTON))
    {
        PlaySE(SE_SELECT);
        PokePickerExitToField();
    }
}

static void PokePicker_HandleInput(struct PokePicker *picker)
{
    if (picker->screen == POKE_PICKER_MESSAGE)
    {
        if (JOY_NEW(A_BUTTON | B_BUTTON | START_BUTTON))
        {
            PlaySE(SE_SELECT);

            if (picker->messageReturn == POKE_PICKER_MESSAGE_CLOSE)
            {
                PokePickerExitToField();
            }
            else if (!PokePicker_TryApplyScreenWindows(picker, POKE_PICKER_CONFIG))
            {
                return;
            }
            else
            {
                picker->screen = POKE_PICKER_CONFIG;
                picker->needsRedraw = TRUE;
            }
        }
        return;
    }

    switch (picker->screen)
    {
    case POKE_PICKER_SPECIES:
        PokePicker_HandleSpeciesInput(picker);
        break;
    case POKE_PICKER_JUMP:
        PokePicker_HandleJumpInput(picker);
        break;
    case POKE_PICKER_ACTIVE:
        PokePicker_HandleActiveInput(picker);
        break;
    case POKE_PICKER_WARNING:
        PokePicker_HandleWarningInput(picker);
        break;
    case POKE_PICKER_CONFIRM_DEACTIVATE:
        PokePicker_HandleConfirmDeactivateInput(picker);
        break;
    case POKE_PICKER_CONFIG:
    default:
        PokePicker_HandleConfigInput(picker);
        break;
    }
}

// Creates exactly the windows needed for `screen`, removing the ones the
// screen does not use. baseBlocks are reused, so no gap is left in BG1
// charblock 2. Returns FALSE if a window allocation fails.
static bool8 PokePicker_ApplyScreenWindows(struct PokePicker *picker, u8 screen)
{
    const u8 *desired;
    u8 desiredCount;
    bool8 needed[POKE_PICKER_WINDOW_COUNT];
    u8 i;

    switch (screen)
    {
    case POKE_PICKER_SPECIES:
        desired = sPokePickerSpeciesWindows;
        desiredCount = ARRAY_COUNT(sPokePickerSpeciesWindows);
        break;
    case POKE_PICKER_JUMP:
        desired = sPokePickerJumpWindows;
        desiredCount = ARRAY_COUNT(sPokePickerJumpWindows);
        break;
    case POKE_PICKER_MESSAGE:
        desired = sPokePickerMessageWindows;
        desiredCount = ARRAY_COUNT(sPokePickerMessageWindows);
        break;
    case POKE_PICKER_ACTIVE:
    case POKE_PICKER_WARNING:
    case POKE_PICKER_CONFIRM_DEACTIVATE:
    case POKE_PICKER_CONFIG:
    default:
        // ACTIVE reuses the CONFIG window set; the dialogs keep their parent's
        // set so the transition is a no-op.
        desired = sPokePickerConfigWindows;
        desiredCount = ARRAY_COUNT(sPokePickerConfigWindows);
        break;
    }

    for (i = 0; i < POKE_PICKER_WINDOW_COUNT; i++)
        needed[i] = FALSE;
    for (i = 0; i < desiredCount; i++)
        needed[desired[i]] = TRUE;

    for (i = 0; i < POKE_PICKER_WINDOW_COUNT; i++)
    {
        if (!needed[i] && picker->windowIds[i] != WINDOW_NONE)
        {
            RemoveWindow(picker->windowIds[i]);
            picker->windowIds[i] = WINDOW_NONE;
        }
    }

    // RemoveWindow frees the glyph buffer but leaves the BG1 tilemap entries
    // of its rectangle behind. Those stale indices would point at baseBlocks
    // reused by another screen's windows, so clear the whole text tilemap and
    // rewrite every needed window rectangle (header/footer included). Tile 0
    // is the header's first glyph tile, which FillWindowPixelBuffer keeps
    // transparent, so uncovered cells show BG0.
    if (GetBgTilemapBuffer(POKE_PICKER_TEXT_BG) != NULL)
        FillBgTilemapBufferRect(POKE_PICKER_TEXT_BG, 0, 0, 0, 30, 20, POKE_PICKER_TEXT_PALETTE);

    for (i = 0; i < POKE_PICKER_WINDOW_COUNT; i++)
    {
        if (!needed[i])
            continue;

        if (picker->windowIds[i] == WINDOW_NONE)
        {
            picker->windowIds[i] = AddWindow(sPokePickerWindowTemplateTable[i]);
            if (picker->windowIds[i] == WINDOW_NONE)
                return FALSE;
        }

        PutWindowTilemap(picker->windowIds[i]);
    }

    // The window glyph tiles are copied to VRAM by CopyWindowToVram in the
    // draw path; the tilemap itself is flushed here so the cleared/rewritten
    // rectangles are visible on the next VBlank.
    CopyBgTilemapBufferToVram(POKE_PICKER_TEXT_BG);

    return TRUE;
}

// R21: every transition checks the window apply. On failure keep the current
// screen, restore its window set and redraw; never leave a partial set.
static bool8 PokePicker_TryApplyScreenWindows(struct PokePicker *picker, u8 target)
{
    u8 current = picker->screen;

    if (PokePicker_ApplyScreenWindows(picker, target))
        return TRUE;

    PlaySE(SE_FAILURE);
    PokePicker_ApplyScreenWindows(picker, current);
    picker->needsRedraw = TRUE;
    return FALSE;
}

static void PokePicker_RemoveWindows(struct PokePicker *picker)
{
    u8 i;

    for (i = 0; i < POKE_PICKER_WINDOW_COUNT; i++)
    {
        if (picker->windowIds[i] != WINDOW_NONE)
        {
            RemoveWindow(picker->windowIds[i]);
            picker->windowIds[i] = WINDOW_NONE;
        }
    }

    UnsetBgTilemapBuffer(POKE_PICKER_TEXT_BG);
    UnsetBgTilemapBuffer(POKE_PICKER_MESSAGE_BG);
}

static void PokePicker_Cleanup(void)
{
    struct PokePicker *picker = sPokePicker;

    if (picker == NULL)
        return;

    sPokePicker = NULL;

    DeactivateAllTextPrinters();
    PokePicker_DestroyPreview(picker);
    FreeSpriteTilesByTag(TAG_POKEPICKER_TYPE_ICONS);
    PokePicker_RestoreObjPalettes(picker);

    PokePicker_RemoveWindows(picker);

    if (picker->bgTilemap != NULL)
    {
        UnsetBgTilemapBuffer(POKE_PICKER_BG);
        Free(picker->bgTilemap);
    }

    if (picker->natNums != NULL)
    {
        Free(picker->natNums);
        picker->natNums = NULL;
    }

    Free(picker);
}

void PokePickerExitToField(void)
{
    struct PokePicker *picker = sPokePicker;

    if (picker == NULL || picker->exiting)
        return;

    picker->exiting = TRUE;
    BeginNormalPaletteFade(PALETTES_ALL, 0, 0, 16, RGB_BLACK);
}

void Task_PokePicker(u8 taskId)
{
    struct PokePicker *picker = sPokePicker;

    if (picker == NULL)
    {
        DestroyTask(taskId);
        return;
    }

    switch (gTasks[taskId].data[0])
    {
    case 0:
        BeginNormalPaletteFade(PALETTES_ALL, 0, 16, 0, RGB_BLACK);
        gTasks[taskId].data[0]++;
        break;
    case 1:
        if (gPaletteFade.active)
            break;
        gTasks[taskId].data[0]++;
        break;
    default:
        if (picker->exiting)
        {
            if (!gPaletteFade.active)
            {
                PokePicker_Cleanup();
                DestroyTask(taskId);
                SetMainCallback2(CB2_ReturnToField);
            }
            break;
        }

        PokePicker_HandleInput(picker);

        if (picker->needsRedraw)
        {
            PokePicker_DrawScreen(picker);
            picker->needsRedraw = FALSE;
        }
        break;
    }
}

void CB2_OpenPokePicker(void)
{
    u8 i;

    switch (gMain.state)
    {
    case 0:
    default:
        // Allocate and snapshot the field OBJ palettes before anything clears
        // PLTT or resets the palette state; otherwise the snapshot would
        // capture zeros (R9).
        sPokePicker = AllocZeroed(sizeof(struct PokePicker));
        if (sPokePicker == NULL)
        {
            SetMainCallback2(CB2_ReturnToField);
            break;
        }

        for (i = 0; i < POKE_PICKER_WINDOW_COUNT; i++)
            sPokePicker->windowIds[i] = WINDOW_NONE;
        sPokePicker->previewSpriteId = POKE_PICKER_SPRITE_NONE;
        sPokePicker->typeSpriteIds[0] = POKE_PICKER_SPRITE_NONE;
        sPokePicker->typeSpriteIds[1] = POKE_PICKER_SPRITE_NONE;
        PokePicker_SnapshotObjPalettes(sPokePicker);

        SetVBlankCallback(NULL);
        ResetPokePickerVideoRegisters(0);
        DmaFillLarge16(3, 0, (u8 *)VRAM, VRAM_SIZE, 0x1000);
        DmaClear32(3, OAM, OAM_SIZE);
        DmaClear16(3, PLTT, PLTT_SIZE);
        gMain.state = 1;
        break;
    case 1:
        ScanlineEffect_Stop();
        ResetTasks();
        ResetSpriteData();
        ResetPaletteFade();
        FreeAllSpritePalettes();
        // Keep OBJ banks 0-7 (mon sprite + engine) out of the allocator.
        gReservedSpritePaletteCount = 8;
        ResetAllPicSprites();
        gMain.state++;
        break;
    case 2:
        // sPokePicker was allocated (and the palette snapshot taken) in state 0.
        sPokePicker->bgTilemap = AllocZeroed(BG_SCREEN_SIZE);
        if (sPokePicker->bgTilemap == NULL)
        {
            PokePicker_Cleanup();
            SetMainCallback2(CB2_ReturnToField);
            break;
        }

        sPokePicker->natNums = AllocZeroed(sizeof(u16) * (WILD_OVERRIDE_MAX_NATIONAL_DEX + 1));
        if (sPokePicker->natNums == NULL)
        {
            PokePicker_Cleanup();
            SetMainCallback2(CB2_ReturnToField);
            break;
        }

        ResetBgsAndClearDma3BusyFlags(0);
        InitBgsFromTemplates(0, sPokePickerBgTemplate, ARRAY_COUNT(sPokePickerBgTemplate));
        SetBgTilemapBuffer(POKE_PICKER_BG, sPokePicker->bgTilemap);

        // Original tileset into BG charblock 0 and BG palette bank 0.
        LZ77UnCompVram(gPokePickerTiles, (void *)VRAM);
        LoadPalette(gPokePickerPal, BG_PLTT_ID(POKE_PICKER_BG_PALETTE), PLTT_SIZE_4BPP);
        // Text palette for the BG1 window.
        LoadPalette(GetOverworldTextboxPalettePtr(), BG_PLTT_ID(POKE_PICKER_TEXT_PALETTE), PLTT_SIZE_4BPP);
        PokePicker_DrawLayoutConfig();

        LoadCompressedSpriteSheet(&sPokePickerTypeIconSheet);
        LoadCompressedPalette(gMoveTypes_Pal, OBJ_PLTT_ID(POKE_PICKER_TYPE_PALETTE_BASE), 3 * PLTT_SIZE_4BPP);

        if (!InitWindows(sPokePickerWindowTemplates))
        {
            PokePicker_Cleanup();
            SetMainCallback2(CB2_ReturnToField);
            break;
        }

        PokePicker_BuildSpeciesList(sPokePicker);
        PokePicker_InitDraft(sPokePicker);

        if (!PokePicker_ApplyScreenWindows(sPokePicker, sPokePicker->screen))
        {
            PokePicker_Cleanup();
            SetMainCallback2(CB2_ReturnToField);
            break;
        }

        // Initial preview: create directly in bank 0 (no previous sprite to
        // double-buffer against).
        sPokePicker->previewPaletteSlot = 0;
        PokePicker_CreatePreview(sPokePicker, sPokePicker->draft.species, POKE_PICKER_PREVIEW_X, POKE_PICKER_PREVIEW_Y);

        CopyBgTilemapBufferToVram(POKE_PICKER_BG);
        ShowBg(POKE_PICKER_BG);
        ShowBg(POKE_PICKER_TEXT_BG);
        SetGpuRegBits(REG_OFFSET_DISPCNT, DISPCNT_OBJ_ON);

        sPokePicker->taskId = CreateTask(Task_PokePicker, 0);
        gMain.state++;
        break;
    case 3:
        EnableInterrupts(1);
        SetVBlankCallback(VBlankCB_PokePicker);
        SetMainCallback2(CB2_PokePicker);
        break;
    }
}
