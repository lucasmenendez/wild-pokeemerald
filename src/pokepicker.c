#include "global.h"
#include "bg.h"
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
//          8 px gap row 17, footer rows 18-19. CONFIG draws the ficha card
//          and right panel; SPECIES draws the range bar, list panel, scroll
//          track and ficha; JUMP draws the opaque modal panel and its digit
//          cells. BG palette bank 0 receives gPokePickerPal.
// BG1      charblock 2 (0x06008000), screenblock 27 (0x0600D800), 4bpp,
//          priority 1 (above BG0 at 3, below BG2 at 0 so the opaque modal
//          text layer composites over the CONFIG windows). Transparent text
//          layer with per-screen windows, paletteNum 15. baseBlocks are
//          packed from 0 and reused on transition:
//            header 90, footer 60 (always present)
//            CONFIG   card 130 + panel 221         = 501 tiles
//            SPECIES  list 208 + ficha 130          = 488 tiles
//            JUMP     jump panel 312                = 462 tiles
//          The largest set is 501 tiles; every set fits the 512-tile
//          charblock (SPECIES byte end 0x8000 + 488*32 = 0xBD00 < 0xC000)
//          and is clear of screenblocks 25/27/28. AddWindow owns the BG1
//          tilemap buffer (2048 B) and each window glyph buffer; RemoveWindow
//          frees them. Text palette is the native overworld textbox palette
//          at BG_PLT_ID(15); color 0 is transparent, so BG0 shows through.
// BG2      charblock 1 (0x06004000), screenblock 25 (0x0600C800), 4bpp,
//          priority 0 (topmost BG). Modal message window (7,6,16,7),
//          baseBlock 0 = 112 tiles, hidden except while MESSAGE is shown.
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
// The range bar is 16 px (rows 3-4) and the six 16 px rows occupy rows 5-16.
#define POKE_PICKER_SPECIES_ROWS       6
#define POKE_PICKER_LIST_TILE_X        1
#define POKE_PICKER_LIST_TILE_Y        3
#define POKE_PICKER_LIST_TILE_W        16
#define POKE_PICKER_LIST_TILE_H        14
#define POKE_PICKER_RANGE_Y            2
#define POKE_PICKER_ROW_Y(i)           (16 + (i) * 16)
#define POKE_PICKER_LIST_NUMBER_X      16
#define POKE_PICKER_LIST_NAME_X        40
#define POKE_PICKER_SCROLL_TILE_X      16
#define POKE_PICKER_SCROLL_TILE_Y      5
#define POKE_PICKER_SCROLL_TILE_H      11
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
    POKE_PICKER_MESSAGE,
};

enum
{
    POKE_PICKER_MESSAGE_CONFIG,
    POKE_PICKER_MESSAGE_CLOSE,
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
static void PokePicker_DrawHeader(struct PokePicker *picker);
static void PokePicker_DrawFooter(struct PokePicker *picker);
static void PokePicker_DrawCardContent(struct PokePicker *picker, u8 windowId, u16 species);
static void PokePicker_DrawConfigScreen(struct PokePicker *picker);
static void PokePicker_DrawSpeciesScreen(struct PokePicker *picker);
static void PokePicker_DrawJumpScreen(struct PokePicker *picker);
static void PokePicker_DrawMessageScreen(struct PokePicker *picker);
static void PokePicker_DrawScreen(struct PokePicker *picker);
static void PokePicker_PrintText(u8 windowId, const u8 *text, u8 x, u8 y, const u8 *color, u8 fontId);
static void PokePicker_HandleInput(struct PokePicker *picker);
static void PokePicker_HandleConfigInput(struct PokePicker *picker);
static void PokePicker_HandleSpeciesInput(struct PokePicker *picker);
static void PokePicker_HandleJumpInput(struct PokePicker *picker);
static void PokePicker_AttemptActivate(struct PokePicker *picker);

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

// SPECIES list window: 16 px range bar (rows 3-4) + six rows (rows 5-16).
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

// SPECIES ficha window: same 10x13 geometry as the CONFIG card, right side.
// baseBlock 374 = list baseBlock 150 + 224 list tiles.
static const struct WindowTemplate sPokePickerFichaWindow =
{
    .bg = POKE_PICKER_TEXT_BG,
    .tilemapLeft = POKE_PICKER_FICHA_TILE_X,
    .tilemapTop = 4,
    .width = 10,
    .height = 13,
    .paletteNum = POKE_PICKER_TEXT_PALETTE,
    .baseBlock = 374,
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

// BG2 modal window: 112 tiles at charblock 1 base 0.
static const struct WindowTemplate sPokePickerMessageWindow =
{
    .bg = POKE_PICKER_MESSAGE_BG,
    .tilemapLeft = 7,
    .tilemapTop = 6,
    .width = 16,
    .height = 7,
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

    PokePicker_CreateTypeIcon(type1, &picker->typeSpriteIds[0], x - POKE_PICKER_TYPE_OFFSET_X, y + POKE_PICKER_TYPE_OFFSET_Y);
    if (type2 != type1)
        PokePicker_CreateTypeIcon(type2, &picker->typeSpriteIds[1], x + POKE_PICKER_TYPE_OFFSET_X, y + POKE_PICKER_TYPE_OFFSET_Y);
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
        gSprites[picker->previewSpriteId].x = x;
        gSprites[picker->previewSpriteId].y = y;
        for (i = 0; i < POKE_PICKER_TYPE_ICON_COUNT; i++)
        {
            if (picker->typeSpriteIds[i] != POKE_PICKER_SPRITE_NONE)
            {
                gSprites[picker->typeSpriteIds[i]].x = x + (i == 0 ? -POKE_PICKER_TYPE_OFFSET_X : POKE_PICKER_TYPE_OFFSET_X);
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

// SPECIES layout: 16 px range bar (rows 3-4), list panel (rows 5-16), scroll
// track at tile x16 and the ficha panel on the right.
static void PokePicker_DrawLayoutSpecies(struct PokePicker *picker)
{
    u32 trackTop = POKE_PICKER_SCROLL_TILE_Y * 8;
    u32 trackH = POKE_PICKER_SCROLL_TILE_H * 8;
    u16 maxScroll = (picker->speciesCount > POKE_PICKER_SPECIES_ROWS) ? picker->speciesCount - POKE_PICKER_SPECIES_ROWS : 0;

    PokePicker_FillBgRect(POKE_PICKER_TILE_GRID, 0, 0, 30, 20);
    PokePicker_FillBgRect(POKE_PICKER_TILE_HEADER, 0, 0, 30, 2);
    PokePicker_FillBgRect(POKE_PICKER_TILE_HEADER_ACCENT, 0, 2, 30, 1);
    PokePicker_FillBgRect(POKE_PICKER_TILE_HEADER, 0, 18, 30, 2);

    // 16 px range bar directly under the header (rows 3-4). The bar takes the
    // old 8 px gap row so the six 16 px list rows still fit rows 5-16.
    PokePicker_FillBgRect(POKE_PICKER_TILE_HEADER, POKE_PICKER_LIST_TILE_X, POKE_PICKER_LIST_TILE_Y, POKE_PICKER_LIST_TILE_W, 2);
    PokePicker_FillBgRect(POKE_PICKER_TILE_SURFACE, POKE_PICKER_LIST_TILE_X, POKE_PICKER_LIST_TILE_Y + 2, POKE_PICKER_LIST_TILE_W, POKE_PICKER_LIST_TILE_H - 2);

    // Focused row fill (inset one tile so the borders stay visible).
    if (picker->speciesCount > 0)
    {
        u8 row = POKE_PICKER_LIST_TILE_Y + 2 + picker->speciesRow * 2;
        PokePicker_FillBgRect(POKE_PICKER_TILE_SELECTED, POKE_PICKER_LIST_TILE_X + 1, row, POKE_PICKER_LIST_TILE_W - 2, 2);
    }

    PokePicker_FillBgRect(POKE_PICKER_TILE_BORDER_LEFT, POKE_PICKER_LIST_TILE_X, POKE_PICKER_LIST_TILE_Y + 2, 1, POKE_PICKER_LIST_TILE_H - 2);
    PokePicker_FillBgRect(POKE_PICKER_TILE_BORDER_RIGHT, POKE_PICKER_LIST_TILE_X + POKE_PICKER_LIST_TILE_W - 1, POKE_PICKER_LIST_TILE_Y + 2, 1, POKE_PICKER_LIST_TILE_H - 2);
    PokePicker_FillBgRect(POKE_PICKER_TILE_BORDER_BOTTOM, POKE_PICKER_LIST_TILE_X + 1, POKE_PICKER_LIST_TILE_Y + POKE_PICKER_LIST_TILE_H - 1, POKE_PICKER_LIST_TILE_W - 2, 1);
    PokePicker_FillBgRect(POKE_PICKER_TILE_CORNER_BOTTOM_LEFT, POKE_PICKER_LIST_TILE_X, POKE_PICKER_LIST_TILE_Y + POKE_PICKER_LIST_TILE_H - 1, 1, 1);

    // Cursor on the focused row.
    if (picker->speciesCount > 0)
    {
        u8 row = POKE_PICKER_LIST_TILE_Y + 2 + picker->speciesRow * 2;
        PokePicker_FillBgRect(POKE_PICKER_TILE_CURSOR_SELECTED, POKE_PICKER_LIST_TILE_X + 1, row, 1, 1);
    }

    // Scrollbar integrated with the list's right edge: track at tile x16 rows
    // 5-15 with a bottom cap at (16,16) flush with the list bottom border. The
    // thumb uses the track height above the cap and keeps the min-8 px/clamp
    // math. A list of six or fewer entries fills the track (no divide by zero).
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

    // Ficha panel stays at screen y=32 (rows 4-16), independent of the list
    // window top.
    PokePicker_DrawPanel(POKE_PICKER_FICHA_TILE_X, 4, 10, 13);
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

    picker->cursor = POKE_PICKER_ROW_SPECIES;
    picker->screen = POKE_PICKER_CONFIG;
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
        u16 natNum = PokePicker_GetVisibleSpeciesNatNum(picker);
        ConvertIntToDecimalStringN(gStringVar1, natNum, STR_CONV_MODE_LEADING_ZEROS, 3);
        StringAppend(gStringVar1, gText_PokePickerSlash);
        ConvertIntToDecimalStringN(gStringVar2, WILD_OVERRIDE_MAX_NATIONAL_DEX, STR_CONV_MODE_LEADING_ZEROS, 3);
        StringAppend(gStringVar1, gStringVar2);
        right = gStringVar1;
    }
    else if (picker->screen == POKE_PICKER_CONFIG || picker->screen == POKE_PICKER_MESSAGE)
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
    case POKE_PICKER_MESSAGE:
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

    // Range bar: first and last visible valid national numbers.
    {
        u16 first;
        u16 last;
        u8 x;

        if (total == 0)
        {
            first = 0;
            last = 0;
        }
        else
        {
            u16 lastIndex = picker->speciesScroll + POKE_PICKER_SPECIES_ROWS - 1;
            if (lastIndex >= total)
                lastIndex = total - 1;
            first = PokePicker_GetNatNumFromIndex(picker, picker->speciesScroll);
            last = PokePicker_GetNatNumFromIndex(picker, lastIndex);
        }

        ConvertIntToDecimalStringN(gStringVar1, first, STR_CONV_MODE_LEADING_ZEROS, 3);
        StringAppend(gStringVar1, gText_PokePickerDash);
        ConvertIntToDecimalStringN(gStringVar2, last, STR_CONV_MODE_LEADING_ZEROS, 3);
        StringAppend(gStringVar1, gStringVar2);

        // Simple "< 001-006 >" scheme: chevrons at the ends, range centred.
        PokePicker_PrintText(listWindow, gText_PokePickerChevronLeft, 6, POKE_PICKER_RANGE_Y, sPokePickerColorsLight, FONT_SMALL_NARROW);
        x = 64 - GetStringWidth(FONT_SMALL_NARROW, gStringVar1, 0) / 2;
        PokePicker_PrintText(listWindow, gStringVar1, x, POKE_PICKER_RANGE_Y, sPokePickerColorsLight, FONT_SMALL_NARROW);
        x = 122 - GetStringWidth(FONT_SMALL_NARROW, gText_PokePickerChevronRight, 0);
        PokePicker_PrintText(listWindow, gText_PokePickerChevronRight, x, POKE_PICKER_RANGE_Y, sPokePickerColorsLight, FONT_SMALL_NARROW);
    }

    // Six rows: national number + name.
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

static void PokePicker_DrawMessageScreen(struct PokePicker *picker)
{
    u8 cardWindow = picker->windowIds[POKE_PICKER_WINDOW_CARD];
    u8 panelWindow = picker->windowIds[POKE_PICKER_WINDOW_PANEL];
    u8 messageWindow = picker->windowIds[POKE_PICKER_WINDOW_MESSAGE];
    const u8 *text;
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

    PokePicker_DrawPanel(7, 6, 16, 7);
    CopyBgTilemapBufferToVram(POKE_PICKER_BG);

    if (messageWindow == WINDOW_NONE)
        return;

    FillWindowPixelBuffer(messageWindow, PIXEL_FILL(0));

    // Window-local coordinates; centre on screen x=120 => local x=64.
    if (picker->messageReturn == POKE_PICKER_MESSAGE_CLOSE)
    {
        text = gText_PokePickerActivated;
        x = 64 - GetStringWidth(FONT_NORMAL, text, 0) / 2;
        PokePicker_PrintText(messageWindow, text, x, 16, sPokePickerColorsDark, FONT_NORMAL);
        text = gSpeciesNames[picker->draft.species];
        x = 64 - GetStringWidth(FONT_NORMAL, text, 0) / 2;
        PokePicker_PrintText(messageWindow, text, x, 32, sPokePickerColorsDark, FONT_NORMAL);
    }
    else
    {
        text = gText_PokePickerInvalid;
        x = 64 - GetStringWidth(FONT_NORMAL, text, 0) / 2;
        PokePicker_PrintText(messageWindow, text, x, 24, sPokePickerColorsDark, FONT_NORMAL);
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
        break;
    case POKE_PICKER_JUMP:
        PokePicker_DrawLayoutJump(picker);
        PokePicker_DrawHeader(picker);
        PokePicker_DrawFooter(picker);
        PokePicker_DrawJumpScreen(picker);
        break;
    case POKE_PICKER_MESSAGE:
        PokePicker_DrawMessageScreen(picker);
        break;
    case POKE_PICKER_CONFIG:
    default:
        PokePicker_DrawLayoutConfig();
        PokePicker_DrawRows(picker);
        PokePicker_DrawHeader(picker);
        PokePicker_DrawFooter(picker);
        PokePicker_DrawConfigScreen(picker);
        break;
    }
}

static void PokePicker_AttemptActivate(struct PokePicker *picker)
{
    if (!WildOverride_Validate(&picker->draft) || !WildOverride_Activate(&picker->draft))
    {
        PlaySE(SE_FAILURE);
        picker->messageText = gText_PokePickerInvalid;
        picker->messageReturn = POKE_PICKER_MESSAGE_CONFIG;
        picker->screen = POKE_PICKER_MESSAGE;
        picker->needsRedraw = TRUE;
        return;
    }

    picker->messageText = gText_PokePickerActivated;
    picker->messageReturn = POKE_PICKER_MESSAGE_CLOSE;
    picker->screen = POKE_PICKER_MESSAGE;
    picker->needsRedraw = TRUE;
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
    picker->screen = POKE_PICKER_SPECIES;
    picker->needsRedraw = TRUE;
    PokePicker_ApplyScreenWindows(picker, POKE_PICKER_SPECIES);
    PokePicker_SetPreview(picker, NationalPokedexNumToSpecies(PokePicker_GetVisibleSpeciesNatNum(picker)), POKE_PICKER_FICHA_PREVIEW_X, POKE_PICKER_PREVIEW_Y);
}

static void PokePicker_OpenJumpScreen(struct PokePicker *picker)
{
    u16 natNum = PokePicker_GetVisibleSpeciesNatNum(picker);

    picker->jumpDigits[0] = natNum / 100;
    picker->jumpDigits[1] = (natNum / 10) % 10;
    picker->jumpDigits[2] = natNum % 10;
    picker->jumpPos = 0;

    // The opaque JUMP panel covers the ficha, so drop the preview while the
    // modal is open; B/confirm recreate it.
    PokePicker_DestroyPreview(picker);
    picker->screen = POKE_PICKER_JUMP;
    picker->needsRedraw = TRUE;
    PokePicker_ApplyScreenWindows(picker, POKE_PICKER_JUMP);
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
    picker->screen = POKE_PICKER_SPECIES;
    picker->needsRedraw = TRUE;
    PokePicker_ApplyScreenWindows(picker, POKE_PICKER_SPECIES);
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
        picker->draft.species = NationalPokedexNumToSpecies(PokePicker_GetVisibleSpeciesNatNum(picker));
        picker->screen = POKE_PICKER_CONFIG;
        picker->needsRedraw = TRUE;
        PokePicker_ApplyScreenWindows(picker, POKE_PICKER_CONFIG);
        PokePicker_SetPreview(picker, picker->draft.species, POKE_PICKER_PREVIEW_X, POKE_PICKER_PREVIEW_Y);
        return;
    }

    if (JOY_NEW(B_BUTTON))
    {
        PlaySE(SE_SELECT);
        picker->screen = POKE_PICKER_CONFIG;
        picker->needsRedraw = TRUE;
        PokePicker_ApplyScreenWindows(picker, POKE_PICKER_CONFIG);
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
        picker->screen = POKE_PICKER_SPECIES;
        picker->needsRedraw = TRUE;
        PokePicker_ApplyScreenWindows(picker, POKE_PICKER_SPECIES);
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
    case POKE_PICKER_CONFIG:
    default:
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
