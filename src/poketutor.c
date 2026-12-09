#include "global.h"
#include "bg.h"
#include "characters.h"
#include "daycare.h"
#include "decompress.h"
#include "gpu_regs.h"
#include "graphics.h"
#include "item.h"
#include "main.h"
#include "malloc.h"
#include "menu.h"
#include "overworld.h"
#include "palette.h"
#include "party_menu.h"
#include "pokemon.h"
#include "pokemon_icon.h"
#include "pokemon_summary_screen.h"
#include "pokepicker.h"
#include "pokephone.h"
#include "pokephone_hud.h"
#include "poketutor.h"
#include "poketutor_text.h"
#include "scanline_effect.h"
#include "sound.h"
#include "sprite.h"
#include "string_util.h"
#include "strings.h"
#include "task.h"
#include "text_window.h"
#include "trainer_pokemon_sprites.h"
#include "window.h"
#include "constants/daycare.h"
#include "constants/items.h"
#include "constants/moves.h"
#include "constants/party_menu.h"
#include "constants/pokemon.h"
#include "constants/rgb.h"
#include "constants/songs.h"
#include "data.h"

// ---------------------------------------------------------------------------
// PokeTutor: PokePhone Home app, 240x160 native, 8 px grid.
//
// BG0      charblock 0 (PokePicker tileset), screenblock 28, 4bpp, priority 3.
//          Header rows 0-2, content rows 3-17, footer rows 18-19. Team cards
//          are flat 13x5 rectangles at x=1/16, y=3/8/13. The sheet uses flat
//          panels (1,3,13,15) and (15,3,14,15); the second is split into
//          MOVES (row 3), six 16 px rows (4-15), status (16-17), a marker
//          column (26) and a one-tile scrollbar (27).
// BG1      charblock 2, screenblock 27, 4bpp, priority 1, transparent text
//          windows with palette 15 (overworld textbox). Header (30x3), footer
//          (30x2), six 8x5 team card windows, sheet name/current/moves/right
//          header/list/status and one modal dialog window. Base blocks are
//          packed below 512 tiles per set.
// OBJ      team: up to six native 32x32 mon icons (dynamic palette slots).
//          sheet: 64x64 front at 50% (bank 0), type tags (banks 10-12),
//          preview and type tags are never alive together with team icons.
//
// Banks 0/1 (preview), 8/9 and 10-15 (icon and type palettes) are snapshotted
// on open and restored on exit. The phone and the field both rebuild their own
// palettes, but the snapshot keeps the overworld stable. No SaveBlock data is
// touched.
// ---------------------------------------------------------------------------

#define TAG_POKETUTOR_TYPE_ICONS 30010

#define TUTOR_BG                 0
#define TUTOR_TEXT_BG            1
#define TUTOR_BG_PALETTE         0
#define TUTOR_TEXT_PALETTE       15
#define TUTOR_TYPE_PALETTE_BASE  10

#define TUTOR_TEAM_COLS          2
#define TUTOR_TEAM_ROWS          3
#define TUTOR_TEAM_MAX           (TUTOR_TEAM_COLS * TUTOR_TEAM_ROWS)
#define TUTOR_TEAM_CARD_W        13
#define TUTOR_TEAM_CARD_H        5
#define TUTOR_TEAM_CARD_X(c)     (((c) == 0) ? 1 : 16)
#define TUTOR_TEAM_CARD_Y(r)     (3 + (r) * 5)

#define TUTOR_ICON_SIZE          (TILE_SIZE_4BPP * 16)
#define TUTOR_TEAM_ICON_X(c)     (TUTOR_TEAM_CARD_X(c) * 8 + 4 + 16)
#define TUTOR_TEAM_ICON_Y(r)     (TUTOR_TEAM_CARD_Y(r) * 8 + 4 + 16)

#define TUTOR_SHEET_LEFT_TILE_X   1
#define TUTOR_SHEET_LEFT_TILE_W   13
#define TUTOR_SHEET_RIGHT_TILE_X  15
#define TUTOR_SHEET_RIGHT_TILE_W  14
#define TUTOR_SHEET_TILE_Y        3
#define TUTOR_SHEET_TILE_H        14

// The left panel has a one-tile border. The preview and the two stacked type
// tags share the first four rows; the four current moves use the remaining
// eight rows. The Pokémon name/level lives in the sheet header.
#define TUTOR_PREVIEW_X           40
#define TUTOR_PREVIEW_Y           48
#define TUTOR_TYPE_TAG_X          72
#define TUTOR_TYPE_TAG_Y1         40
#define TUTOR_TYPE_TAG_Y2         56
#define TUTOR_CURRENT_TAG_X       88
#define TUTOR_CURRENT_TAG_Y(i)    (72 + (i) * 16)
#define TUTOR_LIST_TAG_X          200
#define TUTOR_LIST_TAG_Y(i)       (40 + (i) * 16)

#define TUTOR_LIST_ROWS           6
#define TUTOR_LIST_ROW_TILE_Y     4
#define TUTOR_SCROLL_TILE_X       28
#define TUTOR_SCROLL_TILE_Y       4
#define TUTOR_SCROLL_TILE_H       12
#define TUTOR_SCROLL_MIN_THUMB    8
#define TUTOR_MARKER_TILE_X       27

#define TUTOR_HEADER_NAME_X       48
#define TUTOR_HEADER_NAME_MAX_W  184
#define TUTOR_SHEET_CURRENT_TEXT_X 8
#define TUTOR_SHEET_CURRENT_NAME_W 56
#define TUTOR_SHEET_LIST_TEXT_X   16
#define TUTOR_SHEET_LIST_NAME_W   48
#define TUTOR_SHEET_MARKER_TEXT_X 96

#define TUTOR_DIALOG_TILE_X       3
#define TUTOR_DIALOG_TILE_Y       4
#define TUTOR_DIALOG_TILE_W       24
#define TUTOR_DIALOG_TILE_H       7
#define TUTOR_YESNO_TILE_X        21
#define TUTOR_YESNO_TILE_Y        11
#define TUTOR_MODAL_PANEL_X       2
#define TUTOR_MODAL_PANEL_Y       3
#define TUTOR_MODAL_PANEL_W       26
#define TUTOR_MODAL_PANEL_H       14

// The border frame tile base used by the native Yes/No menu. It lives in BG
// charblock 1 (tile 0x214) and is loaded with the player's window frame. BG0's
// charBaseIndex is 0, so the hardware resolves tile 0x214 physically inside
// charblock 1; that charblock is unused by any BG in this scene.
#define TUTOR_YESNO_BORDER_TILE   0x214
#define TUTOR_YESNO_BORDER_PAL    14

#define TUTOR_SOURCE_LEVEL        1
#define TUTOR_SOURCE_TMHM         2
#define TUTOR_SOURCE_TUTOR        4
#define TUTOR_SOURCE_EGG          8

#define MAX_TUTOR_MOVES           200

enum
{
    TUTOR_SCREEN_TEAM,
    TUTOR_SCREEN_SHEET,
    TUTOR_SCREEN_REPLACE,
    TUTOR_SCREEN_LEARNED,
    TUTOR_SCREEN_TO_SUMMARY,
};

enum
{
    TUTOR_MOVE_AVAILABLE,
    TUTOR_MOVE_KNOWN,
    TUTOR_MOVE_HM_LOCKED,
};

enum
{
    TUTOR_WINDOW_HEADER,
    TUTOR_WINDOW_FOOTER,
    TUTOR_WINDOW_TEAM_CARD0,
    TUTOR_WINDOW_TEAM_CARD1,
    TUTOR_WINDOW_TEAM_CARD2,
    TUTOR_WINDOW_TEAM_CARD3,
    TUTOR_WINDOW_TEAM_CARD4,
    TUTOR_WINDOW_TEAM_CARD5,
    TUTOR_WINDOW_SHEET_MOVES,
    TUTOR_WINDOW_SHEET_LIST,
    TUTOR_WINDOW_DIALOG,
    TUTOR_WINDOW_COUNT,
};

struct TutorMoveRow
{
    u16 move;
    u8 type;
    u8 state;
    u8 source;
};

struct PokeTutor
{
    u8 taskId;
    u16 *bgTilemap;
    u16 *textTilemap;
    u8 windowIds[TUTOR_WINDOW_COUNT];
    u8 screen;
    u8 returnTarget;
    bool8 exiting;
    bool8 exitToPhone;
    bool8 resume;
    bool8 showLearned;
    bool8 yesNoOpen;
    bool8 typePalettesLoaded;
    u8 teamCount;
    u8 teamCursor;
    u8 partyIndex[TUTOR_TEAM_MAX];
    u8 teamIconIds[TUTOR_TEAM_MAX];
    u8 sheetPartyIndex;
    u16 moveCount;
    u16 listScroll;
    u8 listRow;
    u16 pendingMove;
    struct TutorMoveRow moves[MAX_TUTOR_MOVES];
    u8 previewSpriteId;
    u8 typeSpriteIds[2];
    u8 currentTagIds[MAX_MON_MOVES];
    u8 listTagIds[TUTOR_LIST_ROWS];
    u16 savedObjPalette[10][16];
};

EWRAM_DATA static struct PokeTutor *sPokeTutor = NULL;

static EWRAM_DATA u8 sPokeTutorRequestedReturnTarget = POKE_TUTOR_RETURN_FIELD;

static const u8 sTutorObjBankOffsets[] =
{
    0, 1, 8, 9, 10, 11, 12, 13, 14, 15,
};

static const struct BgTemplate sTutorBgTemplate[] =
{
    {
        .bg = TUTOR_BG,
        .charBaseIndex = 0,
        .mapBaseIndex = 28,
        .screenSize = 0,
        .paletteMode = 0,
        .priority = 3,
        .baseTile = 0,
    },
    {
        .bg = TUTOR_TEXT_BG,
        .charBaseIndex = 2,
        .mapBaseIndex = 27,
        .screenSize = 0,
        .paletteMode = 0,
        .priority = 1,
        .baseTile = 0,
    },
};

static const struct WindowTemplate sTutorHeaderWindow =
{
    .bg = TUTOR_TEXT_BG,
    .tilemapLeft = 0,
    .tilemapTop = 0,
    .width = 30,
    .height = 3,
    .paletteNum = TUTOR_TEXT_PALETTE,
    .baseBlock = 0,
};

static const struct WindowTemplate sTutorFooterWindow =
{
    .bg = TUTOR_TEXT_BG,
    .tilemapLeft = 0,
    .tilemapTop = 18,
    .width = 30,
    .height = 2,
    .paletteNum = TUTOR_TEXT_PALETTE,
    .baseBlock = 90,
};

// Six team card text windows; the icon sits at card local x 4-36 and these
// windows cover the remaining 64 px of each 104 px card.
static const struct WindowTemplate sTutorTeamCardWindows[TUTOR_TEAM_MAX] =
{
    { .bg = TUTOR_TEXT_BG, .tilemapLeft = 6,  .tilemapTop = 3,  .width = 8, .height = 5, .paletteNum = TUTOR_TEXT_PALETTE, .baseBlock = 150 },
    { .bg = TUTOR_TEXT_BG, .tilemapLeft = 21, .tilemapTop = 3,  .width = 8, .height = 5, .paletteNum = TUTOR_TEXT_PALETTE, .baseBlock = 190 },
    { .bg = TUTOR_TEXT_BG, .tilemapLeft = 6,  .tilemapTop = 8,  .width = 8, .height = 5, .paletteNum = TUTOR_TEXT_PALETTE, .baseBlock = 230 },
    { .bg = TUTOR_TEXT_BG, .tilemapLeft = 21, .tilemapTop = 8,  .width = 8, .height = 5, .paletteNum = TUTOR_TEXT_PALETTE, .baseBlock = 270 },
    { .bg = TUTOR_TEXT_BG, .tilemapLeft = 6,  .tilemapTop = 13, .width = 8, .height = 5, .paletteNum = TUTOR_TEXT_PALETTE, .baseBlock = 310 },
    { .bg = TUTOR_TEXT_BG, .tilemapLeft = 21, .tilemapTop = 13, .width = 8, .height = 5, .paletteNum = TUTOR_TEXT_PALETTE, .baseBlock = 350 },
};

static const struct WindowTemplate sTutorSheetMovesWindow =
{
    .bg = TUTOR_TEXT_BG,
    .tilemapLeft = TUTOR_SHEET_LEFT_TILE_X,
    .tilemapTop = 8,
    .width = TUTOR_SHEET_LEFT_TILE_W,
    .height = 8,
    .paletteNum = TUTOR_TEXT_PALETTE,
    .baseBlock = 150,
};

static const struct WindowTemplate sTutorSheetListWindow =
{
    .bg = TUTOR_TEXT_BG,
    .tilemapLeft = TUTOR_SHEET_RIGHT_TILE_X,
    .tilemapTop = TUTOR_LIST_ROW_TILE_Y,
    .width = TUTOR_SHEET_RIGHT_TILE_W,
    .height = 12,
    .paletteNum = TUTOR_TEXT_PALETTE,
    .baseBlock = 254,
};

static const struct WindowTemplate sTutorDialogWindow =
{
    .bg = TUTOR_TEXT_BG,
    .tilemapLeft = TUTOR_DIALOG_TILE_X,
    .tilemapTop = TUTOR_DIALOG_TILE_Y,
    .width = TUTOR_DIALOG_TILE_W,
    .height = TUTOR_DIALOG_TILE_H,
    .paletteNum = TUTOR_TEXT_PALETTE,
    .baseBlock = 150,
};

// Native Yes/No window: BG0 frame at tile 0x214 / palette 14, glyphs at tile
// 0x40 in charblock 0 (PokePicker art only uses 0-31).
static const struct WindowTemplate sTutorYesNoWindow =
{
    .bg = TUTOR_BG,
    .tilemapLeft = TUTOR_YESNO_TILE_X,
    .tilemapTop = TUTOR_YESNO_TILE_Y,
    .width = 5,
    .height = 4,
    .paletteNum = TUTOR_TEXT_PALETTE,
    // The PokePicker art must stay below tile 0x40: the Yes/No glyphs start
    // here on BG0 charblock 0.
    .baseBlock = 0x40,
};

static const struct WindowTemplate sTutorWindowTemplates[] =
{
    DUMMY_WIN_TEMPLATE,
};

static const struct WindowTemplate *const sTutorWindowTemplateTable[TUTOR_WINDOW_COUNT] =
{
    [TUTOR_WINDOW_HEADER]              = &sTutorHeaderWindow,
    [TUTOR_WINDOW_FOOTER]              = &sTutorFooterWindow,
    [TUTOR_WINDOW_TEAM_CARD0]          = &sTutorTeamCardWindows[0],
    [TUTOR_WINDOW_TEAM_CARD1]          = &sTutorTeamCardWindows[1],
    [TUTOR_WINDOW_TEAM_CARD2]          = &sTutorTeamCardWindows[2],
    [TUTOR_WINDOW_TEAM_CARD3]          = &sTutorTeamCardWindows[3],
    [TUTOR_WINDOW_TEAM_CARD4]          = &sTutorTeamCardWindows[4],
    [TUTOR_WINDOW_TEAM_CARD5]          = &sTutorTeamCardWindows[5],
    [TUTOR_WINDOW_SHEET_MOVES]         = &sTutorSheetMovesWindow,
    [TUTOR_WINDOW_SHEET_LIST]          = &sTutorSheetListWindow,
    [TUTOR_WINDOW_DIALOG]              = &sTutorDialogWindow,
};

static const u8 sTutorTeamWindows[] =
{
    TUTOR_WINDOW_HEADER,
    TUTOR_WINDOW_FOOTER,
    TUTOR_WINDOW_TEAM_CARD0,
    TUTOR_WINDOW_TEAM_CARD1,
    TUTOR_WINDOW_TEAM_CARD2,
    TUTOR_WINDOW_TEAM_CARD3,
    TUTOR_WINDOW_TEAM_CARD4,
    TUTOR_WINDOW_TEAM_CARD5,
};

static const u8 sTutorSheetWindows[] =
{
    TUTOR_WINDOW_HEADER,
    TUTOR_WINDOW_FOOTER,
    TUTOR_WINDOW_SHEET_MOVES,
    TUTOR_WINDOW_SHEET_LIST,
};

static const u8 sTutorDialogWindows[] =
{
    TUTOR_WINDOW_HEADER,
    TUTOR_WINDOW_FOOTER,
    TUTOR_WINDOW_DIALOG,
};

static const u8 sTutorColorsDark[]  = { TEXT_COLOR_TRANSPARENT, TEXT_COLOR_DARK_GRAY, TEXT_COLOR_TRANSPARENT };
static const u8 sTutorColorsLight[] = { TEXT_COLOR_TRANSPARENT, TEXT_COLOR_WHITE, TEXT_COLOR_TRANSPARENT };
static const u8 sTutorColorsDanger[] = { TEXT_COLOR_TRANSPARENT, TEXT_COLOR_RED, TEXT_COLOR_TRANSPARENT };

static const struct CompressedSpriteSheet sTutorTypeIconSheet =
{
    .data = gMoveTypes_Gfx,
    .size = (NUMBER_OF_MON_TYPES + CONTEST_CATEGORIES_COUNT) * 0x100,
    .tag = TAG_POKETUTOR_TYPE_ICONS,
};

#define TUTOR_TYPE_ANIM(name, frame) \
    static const union AnimCmd sTutorAnim_##name[] = { ANIMCMD_FRAME((frame) * 8, 0, FALSE, FALSE), ANIMCMD_END };

TUTOR_TYPE_ANIM(TypeNormal, TYPE_NORMAL)
TUTOR_TYPE_ANIM(TypeFighting, TYPE_FIGHTING)
TUTOR_TYPE_ANIM(TypeFlying, TYPE_FLYING)
TUTOR_TYPE_ANIM(TypePoison, TYPE_POISON)
TUTOR_TYPE_ANIM(TypeGround, TYPE_GROUND)
TUTOR_TYPE_ANIM(TypeRock, TYPE_ROCK)
TUTOR_TYPE_ANIM(TypeBug, TYPE_BUG)
TUTOR_TYPE_ANIM(TypeGhost, TYPE_GHOST)
TUTOR_TYPE_ANIM(TypeSteel, TYPE_STEEL)
TUTOR_TYPE_ANIM(TypeMystery, TYPE_MYSTERY)
TUTOR_TYPE_ANIM(TypeFire, TYPE_FIRE)
TUTOR_TYPE_ANIM(TypeWater, TYPE_WATER)
TUTOR_TYPE_ANIM(TypeGrass, TYPE_GRASS)
TUTOR_TYPE_ANIM(TypeElectric, TYPE_ELECTRIC)
TUTOR_TYPE_ANIM(TypePsychic, TYPE_PSYCHIC)
TUTOR_TYPE_ANIM(TypeIce, TYPE_ICE)
TUTOR_TYPE_ANIM(TypeDragon, TYPE_DRAGON)
TUTOR_TYPE_ANIM(TypeDark, TYPE_DARK)
TUTOR_TYPE_ANIM(TypeFairy, TYPE_FAIRY)
TUTOR_TYPE_ANIM(CategoryCool, CONTEST_CATEGORY_COOL + NUMBER_OF_MON_TYPES)
TUTOR_TYPE_ANIM(CategoryBeauty, CONTEST_CATEGORY_BEAUTY + NUMBER_OF_MON_TYPES)
TUTOR_TYPE_ANIM(CategoryCute, CONTEST_CATEGORY_CUTE + NUMBER_OF_MON_TYPES)
TUTOR_TYPE_ANIM(CategorySmart, CONTEST_CATEGORY_SMART + NUMBER_OF_MON_TYPES)
TUTOR_TYPE_ANIM(CategoryTough, CONTEST_CATEGORY_TOUGH + NUMBER_OF_MON_TYPES)

static const union AnimCmd *const sTutorTypeAnimTable[NUMBER_OF_MON_TYPES + CONTEST_CATEGORIES_COUNT] =
{
    sTutorAnim_TypeNormal,
    sTutorAnim_TypeFighting,
    sTutorAnim_TypeFlying,
    sTutorAnim_TypePoison,
    sTutorAnim_TypeGround,
    sTutorAnim_TypeRock,
    sTutorAnim_TypeBug,
    sTutorAnim_TypeGhost,
    sTutorAnim_TypeSteel,
    sTutorAnim_TypeMystery,
    sTutorAnim_TypeFire,
    sTutorAnim_TypeWater,
    sTutorAnim_TypeGrass,
    sTutorAnim_TypeElectric,
    sTutorAnim_TypePsychic,
    sTutorAnim_TypeIce,
    sTutorAnim_TypeDragon,
    sTutorAnim_TypeDark,
    sTutorAnim_TypeFairy,
    sTutorAnim_CategoryCool,
    sTutorAnim_CategoryBeauty,
    sTutorAnim_CategoryCute,
    sTutorAnim_CategorySmart,
    sTutorAnim_CategoryTough,
};

static const u8 sTutorTypeToOamPaletteNum[NUMBER_OF_MON_TYPES + CONTEST_CATEGORIES_COUNT] =
{
    [TYPE_NORMAL] = TUTOR_TYPE_PALETTE_BASE,
    [TYPE_FIGHTING] = TUTOR_TYPE_PALETTE_BASE,
    [TYPE_FLYING] = TUTOR_TYPE_PALETTE_BASE + 1,
    [TYPE_POISON] = TUTOR_TYPE_PALETTE_BASE + 1,
    [TYPE_GROUND] = TUTOR_TYPE_PALETTE_BASE,
    [TYPE_ROCK] = TUTOR_TYPE_PALETTE_BASE,
    [TYPE_BUG] = TUTOR_TYPE_PALETTE_BASE + 2,
    [TYPE_GHOST] = TUTOR_TYPE_PALETTE_BASE + 1,
    [TYPE_STEEL] = TUTOR_TYPE_PALETTE_BASE,
    [TYPE_MYSTERY] = TUTOR_TYPE_PALETTE_BASE + 2,
    [TYPE_FIRE] = TUTOR_TYPE_PALETTE_BASE,
    [TYPE_WATER] = TUTOR_TYPE_PALETTE_BASE + 1,
    [TYPE_GRASS] = TUTOR_TYPE_PALETTE_BASE + 2,
    [TYPE_ELECTRIC] = TUTOR_TYPE_PALETTE_BASE,
    [TYPE_PSYCHIC] = TUTOR_TYPE_PALETTE_BASE + 1,
    [TYPE_ICE] = TUTOR_TYPE_PALETTE_BASE + 1,
    [TYPE_DRAGON] = TUTOR_TYPE_PALETTE_BASE + 2,
    [TYPE_DARK] = TUTOR_TYPE_PALETTE_BASE,
    [TYPE_FAIRY] = TUTOR_TYPE_PALETTE_BASE + 1,
    [NUMBER_OF_MON_TYPES + CONTEST_CATEGORY_COOL] = TUTOR_TYPE_PALETTE_BASE,
    [NUMBER_OF_MON_TYPES + CONTEST_CATEGORY_BEAUTY] = TUTOR_TYPE_PALETTE_BASE + 1,
    [NUMBER_OF_MON_TYPES + CONTEST_CATEGORY_CUTE] = TUTOR_TYPE_PALETTE_BASE + 1,
    [NUMBER_OF_MON_TYPES + CONTEST_CATEGORY_SMART] = TUTOR_TYPE_PALETTE_BASE + 2,
    [NUMBER_OF_MON_TYPES + CONTEST_CATEGORY_TOUGH] = TUTOR_TYPE_PALETTE_BASE,
};

static const struct OamData sTutorTypeIconOam =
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

static const struct SpriteTemplate sTutorTypeIconTemplate =
{
    .tileTag = TAG_POKETUTOR_TYPE_ICONS,
    .paletteTag = TAG_NONE,
    .oam = &sTutorTypeIconOam,
    .anims = sTutorTypeAnimTable,
    .images = NULL,
    .affineAnims = gDummySpriteAffineAnimTable,
    .callback = SpriteCallbackDummy,
};

static const union AffineAnimCmd sTutorPreviewAffine[] =
{
    AFFINEANIMCMD_FRAME(0x80, 0x80, 0, 0),
    AFFINEANIMCMD_END,
};

static const union AffineAnimCmd *const sTutorPreviewAffineTable[] =
{
    sTutorPreviewAffine,
};

static void CB2_PokeTutor(void);
static void VBlankCB_PokeTutor(void);
static void Task_PokeTutor(u8 taskId);
static void Tutor_CleanupScene(struct PokeTutor *tutor, bool8 freeStruct);
static void Tutor_ApplyScreenWindows(struct PokeTutor *tutor, u8 screen);
static void Tutor_RemoveWindows(struct PokeTutor *tutor);
static void Tutor_DrawTeam(struct PokeTutor *tutor);
static void Tutor_DrawSheet(struct PokeTutor *tutor);
static void Tutor_DrawModalLayout(void);
static void Tutor_DrawHeader(struct PokeTutor *tutor);
static void Tutor_DrawFooter(struct PokeTutor *tutor);
static void Tutor_BuildTeam(struct PokeTutor *tutor);
static void Tutor_BuildMoveList(struct PokeTutor *tutor, struct Pokemon *mon);
static void Tutor_ClampList(struct PokeTutor *tutor);
static void Tutor_CreateTeamIcons(struct PokeTutor *tutor);
static void Tutor_DestroyTeamIcons(struct PokeTutor *tutor);
static void Tutor_LoadTypePalettes(struct PokeTutor *tutor);
static void Tutor_CreateSheetSprites(struct PokeTutor *tutor);
static void Tutor_DestroySheetSprites(struct PokeTutor *tutor);
static void Tutor_DestroyListTags(struct PokeTutor *tutor);
static void Tutor_EnterTeam(struct PokeTutor *tutor);
static void Tutor_EnterSheetForParty(struct PokeTutor *tutor, u8 partyIndex, bool8 preserve);
static void Tutor_ShowReplacePrompt(struct PokeTutor *tutor, u16 move);
static void Tutor_ShowLearned(struct PokeTutor *tutor, u16 move);
static void Tutor_Teach(struct PokeTutor *tutor);
static void Tutor_HandleTeamInput(struct PokeTutor *tutor);
static void Tutor_HandleSheetInput(struct PokeTutor *tutor);
static void Tutor_HandleReplaceInput(struct PokeTutor *tutor);
static void Tutor_HandleLearnedInput(struct PokeTutor *tutor);

static void Tutor_Print(u8 windowId, const u8 *text, u8 x, u8 y, const u8 *colors, u8 fontId)
{
    AddTextPrinterParameterized4(windowId, fontId, x, y, 0, 0, colors, TEXT_SKIP_DRAW, text);
}

static void Tutor_PrintCentered(u8 windowId, const u8 *text, u8 y, const u8 *colors, u8 fontId)
{
    s32 width = GetStringWidth(fontId, text, 0);

    Tutor_Print(windowId, text, (width < 240) ? (240 - width) / 2 : 0, y, colors, fontId);
}

static void Tutor_PrintEllipsized(u8 windowId, const u8 *text, u8 x, u8 y, const u8 *colors, u8 fontId, u8 maxWidth)
{
    static u8 buffer[32];
    u8 length;
    u8 i;

    if (GetStringWidth(fontId, text, 0) <= maxWidth)
    {
        Tutor_Print(windowId, text, x, y, colors, fontId);
        return;
    }

    length = StringLength(text);
    if (length > ARRAY_COUNT(buffer) - 2)
        length = ARRAY_COUNT(buffer) - 2;

    for (i = length; i > 0; i--)
    {
        StringCopyN(buffer, text, i);
        buffer[i] = CHAR_ELLIPSIS;
        buffer[i + 1] = EOS;
        if (GetStringWidth(fontId, buffer, 0) <= maxWidth)
            break;
    }

    if (i == 0)
    {
        buffer[0] = CHAR_ELLIPSIS;
        buffer[1] = EOS;
    }

    Tutor_Print(windowId, buffer, x, y, colors, fontId);
}

static void Tutor_FillBgRect(u16 tile, u8 x, u8 y, u8 width, u8 height)
{
    FillBgTilemapBufferRect(TUTOR_BG, tile, x, y, width, height, TUTOR_BG_PALETTE);
}

static void Tutor_DrawPanelFilled(u8 x, u8 y, u8 width, u8 height, u16 fill)
{
    Tutor_FillBgRect(fill, x, y, width, height);

    Tutor_FillBgRect(POKE_PICKER_TILE_BORDER_TOP, x + 1, y, width - 2, 1);
    Tutor_FillBgRect(POKE_PICKER_TILE_BORDER_BOTTOM, x + 1, y + height - 1, width - 2, 1);
    Tutor_FillBgRect(POKE_PICKER_TILE_BORDER_LEFT, x, y + 1, 1, height - 2);
    Tutor_FillBgRect(POKE_PICKER_TILE_BORDER_RIGHT, x + width - 1, y + 1, 1, height - 2);
    Tutor_FillBgRect(POKE_PICKER_TILE_CORNER_TOP_LEFT, x, y, 1, 1);
    Tutor_FillBgRect(POKE_PICKER_TILE_CORNER_TOP_RIGHT, x + width - 1, y, 1, 1);
    Tutor_FillBgRect(POKE_PICKER_TILE_CORNER_BOTTOM_LEFT, x, y + height - 1, 1, 1);
    Tutor_FillBgRect(POKE_PICKER_TILE_CORNER_BOTTOM_RIGHT, x + width - 1, y + height - 1, 1, 1);
}

static void Tutor_SnapshotObjPalettes(struct PokeTutor *tutor)
{
    u8 i;

    for (i = 0; i < ARRAY_COUNT(sTutorObjBankOffsets); i++)
        memcpy(tutor->savedObjPalette[i], &gPlttBufferUnfaded[OBJ_PLTT_ID(sTutorObjBankOffsets[i])], PLTT_SIZE_4BPP);
}

static void Tutor_RestoreObjPalettes(struct PokeTutor *tutor)
{
    u8 i;

    for (i = 0; i < ARRAY_COUNT(sTutorObjBankOffsets); i++)
        LoadPalette(tutor->savedObjPalette[i], OBJ_PLTT_ID(sTutorObjBankOffsets[i]), PLTT_SIZE_4BPP);
}

static void Tutor_CreateTypeIcon(u8 typeId, u8 *spriteId, s16 x, s16 y)
{
    u8 id;

    if (typeId >= NUMBER_OF_MON_TYPES)
        return;

    id = CreateSprite(&sTutorTypeIconTemplate, x, y, 2);
    if (id >= MAX_SPRITES)
        return;

    StartSpriteAnim(&gSprites[id], typeId);
    gSprites[id].oam.paletteNum = sTutorTypeToOamPaletteNum[typeId];
    *spriteId = id;
}

static u8 Tutor_FindTeamIndex(struct PokeTutor *tutor, u8 partyIndex)
{
    u8 i;

    for (i = 0; i < tutor->teamCount; i++)
    {
        if (tutor->partyIndex[i] == partyIndex)
            return i;
    }

    return 0;
}

static struct Pokemon *Tutor_GetPartyMon(struct PokeTutor *tutor)
{
    if (tutor->sheetPartyIndex >= PARTY_SIZE)
        return &gPlayerParty[0];

    return &gPlayerParty[tutor->sheetPartyIndex];
}

static void Tutor_BuildTeam(struct PokeTutor *tutor)
{
    u8 i;
    u8 count = 0;

    for (i = 0; i < gPlayerPartyCount && i < PARTY_SIZE; i++)
    {
        struct Pokemon *mon = &gPlayerParty[i];
        u16 species;

        if (GetMonData(mon, MON_DATA_IS_EGG))
            continue;

        species = GetMonData(mon, MON_DATA_SPECIES);
        if (species == SPECIES_NONE || species >= NUM_SPECIES)
            continue;

        if (GetMonData(mon, MON_DATA_HP) == 0)
            continue;

        tutor->partyIndex[count++] = i;
    }

    tutor->teamCount = count;
    if (tutor->teamCursor >= count)
        tutor->teamCursor = (count > 0) ? count - 1 : 0;
}

static void Tutor_AddMove(struct PokeTutor *tutor, u16 move, u8 source)
{
    u16 i;

    if (move == MOVE_NONE || move >= MOVES_COUNT)
        return;

    for (i = 0; i < tutor->moveCount; i++)
    {
        if (tutor->moves[i].move == move)
        {
            tutor->moves[i].source |= source;
            return;
        }
    }

    if (tutor->moveCount >= MAX_TUTOR_MOVES)
        return;

    tutor->moves[tutor->moveCount].move = move;
    tutor->moves[tutor->moveCount].type = gBattleMoves[move].type;
    tutor->moves[tutor->moveCount].state = TUTOR_MOVE_AVAILABLE;
    tutor->moves[tutor->moveCount].source = source;
    tutor->moveCount++;
}

static void Tutor_BuildMoveList(struct PokeTutor *tutor, struct Pokemon *mon)
{
    u16 levelUpMoves[MAX_LEVEL_UP_MOVES];
    u16 eggMoves[EGG_MOVES_ARRAY_COUNT];
    u16 species = GetMonData(mon, MON_DATA_SPECIES);
    u16 current;
    u8 count;
    u8 guard;
    u16 i;
    u16 j;
    u16 move;

    tutor->moveCount = 0;

    if (species == SPECIES_NONE || species >= NUM_SPECIES)
        return;

    // Level-up learnset at every level for the current species and every
    // pre-evolution. GetLevelUpMovesBySpecies already selects the
    // tx_Mode_Modern_Moves table and applies tx_Random_Moves.
    current = species;
    for (guard = 0; current != SPECIES_NONE && current < NUM_SPECIES && guard < NUM_SPECIES; guard++)
    {
        count = GetLevelUpMovesBySpecies(current, levelUpMoves);
        for (i = 0; i < count; i++)
            Tutor_AddMove(tutor, levelUpMoves[i], TUTOR_SOURCE_LEVEL);
        current = GetPreEvolution(current);
    }

    // TM/HM learnset. CanMonLearnTMHM already handles modern/original and the
    // move randomizer.
    for (i = 0; i < NUM_TECHNICAL_MACHINES + NUM_HIDDEN_MACHINES; i++)
    {
        if (CanMonLearnTMHM(mon, i))
            Tutor_AddMove(tutor, ItemIdToBattleMoveId(ITEM_TM01 + i), TUTOR_SOURCE_TMHM);
    }

    // Move tutor learnset.
    for (i = 0; i < TUTOR_MOVE_COUNT; i++)
    {
        if (CanLearnTutorMove(species, i))
            Tutor_AddMove(tutor, gTutorMoves[i], TUTOR_SOURCE_TUTOR);
    }

    // Egg moves. There is no event-move table in this fork; "event" moves can
    // only appear through the egg table.
    count = GetEggMovesSpecies(species, eggMoves);
    for (i = 0; i < count; i++)
        Tutor_AddMove(tutor, eggMoves[i], TUTOR_SOURCE_EGG);

    // Alphabetical by encoded move name (insertion sort, at most 200 rows).
    for (i = 1; i < tutor->moveCount; i++)
    {
        struct TutorMoveRow row = tutor->moves[i];

        for (j = i; j > 0 && StringCompare(gMoveNames[tutor->moves[j - 1].move], gMoveNames[row.move]) > 0; j--)
            tutor->moves[j] = tutor->moves[j - 1];
        tutor->moves[j] = row;
    }

    // Row state: known, HM without possession, or available. HM gating applies
    // to every source, including level-up and egg moves.
    for (i = 0; i < tutor->moveCount; i++)
    {
        move = tutor->moves[i].move;

        if (MonKnowsMove(mon, move))
        {
            tutor->moves[i].state = TUTOR_MOVE_KNOWN;
        }
        else if (IsMoveHm(move) && !CheckBagHasItem(BattleMoveIdToItemId(move), 1))
        {
            tutor->moves[i].state = TUTOR_MOVE_HM_LOCKED;
        }
        else
        {
            tutor->moves[i].state = TUTOR_MOVE_AVAILABLE;
        }
    }

    Tutor_ClampList(tutor);
}

static void Tutor_ClampList(struct PokeTutor *tutor)
{
    u16 maxScroll;

    if (tutor->moveCount == 0)
    {
        tutor->listScroll = 0;
        tutor->listRow = 0;
        return;
    }

    maxScroll = (tutor->moveCount > TUTOR_LIST_ROWS) ? tutor->moveCount - TUTOR_LIST_ROWS : 0;
    if (tutor->listScroll > maxScroll)
        tutor->listScroll = maxScroll;

    if (tutor->listRow >= TUTOR_LIST_ROWS)
        tutor->listRow = TUTOR_LIST_ROWS - 1;

    if (tutor->listScroll + tutor->listRow >= tutor->moveCount)
        tutor->listRow = tutor->moveCount - 1 - tutor->listScroll;
}

// Hide the text and sprite layers while a screen swap is being prepared. The
// window and BG buffers are rewritten in several steps; without this, VBlanks
// can display a half-built layout or leftover glyphs/tags for a few frames.
static void Tutor_HideForeground(void)
{
    HideBg(TUTOR_TEXT_BG);
    SetGpuReg(REG_OFFSET_DISPCNT, GetGpuReg(REG_OFFSET_DISPCNT) & ~DISPCNT_OBJ_ON);
}

static void Tutor_ShowForeground(void)
{
    // The swap can span several frames, so rebuild OAM before enabling OBJ:
    // destroyed tags/preview must not be displayed again from the last buffer.
    BuildOamBuffer();
    SetGpuReg(REG_OFFSET_DISPCNT, GetGpuReg(REG_OFFSET_DISPCNT) | DISPCNT_OBJ_ON);
    ShowBg(TUTOR_TEXT_BG);
}

static void Tutor_ApplyScreenWindows(struct PokeTutor *tutor, u8 screen)
{
    const u8 *desired;
    u8 desiredCount;
    bool8 needed[TUTOR_WINDOW_COUNT];
    u8 i;

    switch (screen)
    {
    case TUTOR_SCREEN_SHEET:
        desired = sTutorSheetWindows;
        desiredCount = ARRAY_COUNT(sTutorSheetWindows);
        break;
    case TUTOR_SCREEN_REPLACE:
    case TUTOR_SCREEN_LEARNED:
    case TUTOR_SCREEN_TO_SUMMARY:
        desired = sTutorDialogWindows;
        desiredCount = ARRAY_COUNT(sTutorDialogWindows);
        break;
    case TUTOR_SCREEN_TEAM:
    default:
        desired = sTutorTeamWindows;
        desiredCount = ARRAY_COUNT(sTutorTeamWindows);
        break;
    }

    for (i = 0; i < TUTOR_WINDOW_COUNT; i++)
        needed[i] = FALSE;
    for (i = 0; i < desiredCount; i++)
        needed[desired[i]] = TRUE;

    for (i = 0; i < TUTOR_WINDOW_COUNT; i++)
    {
        if (!needed[i] && tutor->windowIds[i] != WINDOW_NONE)
        {
            RemoveWindow(tutor->windowIds[i]);
            tutor->windowIds[i] = WINDOW_NONE;
        }
    }

    // RemoveWindow leaves the BG1 tilemap entries of the removed rectangle
    // behind. Clear the whole text tilemap before re-adding the destination
    // windows, and cancel any pending window copies from the previous screen.
    ClearScheduledBgCopiesToVram();
    if (GetBgTilemapBuffer(TUTOR_TEXT_BG) != NULL)
        FillBgTilemapBufferRect(TUTOR_TEXT_BG, 0, 0, 0, 30, 20, TUTOR_TEXT_PALETTE);

    for (i = 0; i < TUTOR_WINDOW_COUNT; i++)
    {
        if (!needed[i])
            continue;

        if (tutor->windowIds[i] == WINDOW_NONE)
            tutor->windowIds[i] = AddWindow(sTutorWindowTemplateTable[i]);
    }

    // Window base blocks are reused between screens and tile data survives
    // RemoveWindow. Blank every destination window in VRAM before its tilemap
    // entries are visible: otherwise the new layout can show glyphs left over
    // from the previous screen until the draw function rewrites them.
    for (i = 0; i < TUTOR_WINDOW_COUNT; i++)
    {
        if (!needed[i] || tutor->windowIds[i] == WINDOW_NONE)
            continue;

        FillWindowPixelBuffer(tutor->windowIds[i], PIXEL_FILL(0));
        CopyWindowToVram(tutor->windowIds[i], COPYWIN_GFX);
    }

    for (i = 0; i < TUTOR_WINDOW_COUNT; i++)
    {
        if (!needed[i] || tutor->windowIds[i] == WINDOW_NONE)
            continue;

        PutWindowTilemap(tutor->windowIds[i]);
    }

    CopyBgTilemapBufferToVram(TUTOR_TEXT_BG);
}

static void Tutor_RemoveWindows(struct PokeTutor *tutor)
{
    u8 i;

    for (i = 0; i < TUTOR_WINDOW_COUNT; i++)
    {
        if (tutor->windowIds[i] != WINDOW_NONE)
        {
            RemoveWindow(tutor->windowIds[i]);
            tutor->windowIds[i] = WINDOW_NONE;
        }
    }

    UnsetBgTilemapBuffer(TUTOR_TEXT_BG);
}

static void Tutor_DrawHeader(struct PokeTutor *tutor)
{
    u8 windowId = tutor->windowIds[TUTOR_WINDOW_HEADER];

    if (windowId == WINDOW_NONE)
        return;

    FillWindowPixelBuffer(windowId, PIXEL_FILL(0));
    Tutor_Print(windowId, gText_PokeTutorTitle, 8, 4, sTutorColorsLight, FONT_NORMAL);

    if (tutor->screen == TUTOR_SCREEN_TEAM)
    {
        u8 x = 232 - GetStringWidth(FONT_NORMAL, gText_PokeTutorTeam, 0);

        Tutor_Print(windowId, gText_PokeTutorTeam, x, 4, sTutorColorsLight, FONT_NORMAL);
    }
    else if (tutor->screen == TUTOR_SCREEN_SHEET)
    {
        struct Pokemon *mon = Tutor_GetPartyMon(tutor);
        s32 width;

        GetMonNickname(mon, gStringVar1);
        StringAppend(gStringVar1, gText_PokeTutorSpace);
        StringCopy(gStringVar2, gText_PokeTutorLevelPrefix);
        ConvertIntToDecimalStringN(gStringVar3, GetMonData(mon, MON_DATA_LEVEL),
                                   STR_CONV_MODE_LEFT_ALIGN, 3);
        StringAppend(gStringVar2, gStringVar3);
        StringAppend(gStringVar1, gStringVar2);

        width = GetStringWidth(FONT_NORMAL, gStringVar1, 0);
        if (width > TUTOR_HEADER_NAME_MAX_W)
            Tutor_PrintEllipsized(windowId, gStringVar1, TUTOR_HEADER_NAME_X, 4,
                                  sTutorColorsLight, FONT_NORMAL, TUTOR_HEADER_NAME_MAX_W);
        else
            Tutor_Print(windowId, gStringVar1, 232 - width, 4, sTutorColorsLight, FONT_NORMAL);
    }

    CopyWindowToVram(windowId, COPYWIN_FULL);
}

static void Tutor_DrawFooter(struct PokeTutor *tutor)
{
    u8 windowId = tutor->windowIds[TUTOR_WINDOW_FOOTER];
    const u8 *hint;

    if (windowId == WINDOW_NONE)
        return;

    FillWindowPixelBuffer(windowId, PIXEL_FILL(0));

    switch (tutor->screen)
    {
    case TUTOR_SCREEN_SHEET:
        hint = gText_PokeTutorHintSheet;
        break;
    case TUTOR_SCREEN_REPLACE:
        hint = gText_PokeTutorHintConfirm;
        break;
    case TUTOR_SCREEN_LEARNED:
        hint = gText_PokeTutorHintOk;
        break;
    case TUTOR_SCREEN_TEAM:
    default:
        if (tutor->teamCount == 0)
        {
            const u8 *back = gText_PokeTutorHintBack;
            u8 x;

            Tutor_Print(windowId, gText_PokeTutorNoPokemon, 8, 0, sTutorColorsLight, FONT_NORMAL);
            StringExpandPlaceholders(gStringVar4, back);
            x = 232 - GetStringWidth(FONT_NORMAL, gStringVar4, 0);
            Tutor_Print(windowId, gStringVar4, x, 0, sTutorColorsLight, FONT_NORMAL);
            hint = NULL;
        }
        else
        {
            hint = gText_PokeTutorHintTeam;
        }
        break;
    }

    if (hint != NULL)
    {
        StringExpandPlaceholders(gStringVar4, hint);
        Tutor_PrintCentered(windowId, gStringVar4, 0, sTutorColorsLight, FONT_NORMAL);
    }

    CopyWindowToVram(windowId, COPYWIN_FULL);
}

static void Tutor_DrawTeam(struct PokeTutor *tutor)
{
    u8 i;

    Tutor_FillBgRect(POKE_PICKER_TILE_GRID, 0, 0, 30, 20);
    Tutor_FillBgRect(POKE_PICKER_TILE_HEADER, 0, 0, 30, 2);
    Tutor_FillBgRect(POKE_PICKER_TILE_HEADER_ACCENT, 0, 2, 30, 1);
    Tutor_FillBgRect(POKE_PICKER_TILE_HEADER, 0, 18, 30, 2);

    for (i = 0; i < tutor->teamCount; i++)
    {
        u8 col = i % TUTOR_TEAM_COLS;
        u8 row = i / TUTOR_TEAM_COLS;
        u16 fill = (i == tutor->teamCursor) ? POKE_PICKER_TILE_SELECTED : POKE_PICKER_TILE_SURFACE;

        Tutor_FillBgRect(fill, TUTOR_TEAM_CARD_X(col), TUTOR_TEAM_CARD_Y(row), TUTOR_TEAM_CARD_W, TUTOR_TEAM_CARD_H);
    }

    if (tutor->teamCount > 0)
    {
        u8 col = tutor->teamCursor % TUTOR_TEAM_COLS;
        u8 row = tutor->teamCursor / TUTOR_TEAM_COLS;

        Tutor_FillBgRect(POKE_PICKER_TILE_CURSOR_SELECTED, TUTOR_TEAM_CARD_X(col), TUTOR_TEAM_CARD_Y(row) + 2, 1, 1);
    }

    CopyBgTilemapBufferToVram(TUTOR_BG);

    Tutor_DrawHeader(tutor);
    Tutor_DrawFooter(tutor);

    // All six card windows are added by the screen set, but only the first
    // teamCount are visible. Clear the unused ones too: their base blocks are
    // reused from the sheet and would otherwise show stale move names.
    for (i = 0; i < TUTOR_TEAM_MAX; i++)
    {
        u8 windowId = tutor->windowIds[TUTOR_WINDOW_TEAM_CARD0 + i];
        struct Pokemon *mon;
        u8 level;

        if (windowId == WINDOW_NONE)
            continue;

        FillWindowPixelBuffer(windowId, PIXEL_FILL(0));

        if (i >= tutor->teamCount)
        {
            CopyWindowToVram(windowId, COPYWIN_FULL);
            continue;
        }

        mon = &gPlayerParty[tutor->partyIndex[i]];
        GetMonNickname(mon, gStringVar1);
        Tutor_PrintEllipsized(windowId, gStringVar1, 0, 4, sTutorColorsDark, FONT_NORMAL, 64);

        level = GetMonData(mon, MON_DATA_LEVEL);
        StringCopy(gStringVar1, gText_PokeTutorLevelPrefix);
        ConvertIntToDecimalStringN(gStringVar2, level, STR_CONV_MODE_LEFT_ALIGN, 3);
        StringAppend(gStringVar1, gStringVar2);
        Tutor_Print(windowId, gStringVar1, 0, 20, sTutorColorsDark, FONT_NORMAL);

        CopyWindowToVram(windowId, COPYWIN_FULL);
    }
}

static void Tutor_DrawSheetScrollbar(struct PokeTutor *tutor)
{
    u16 maxScroll = (tutor->moveCount > TUTOR_LIST_ROWS) ? tutor->moveCount - TUTOR_LIST_ROWS : 0;
    u32 trackTop = TUTOR_SCROLL_TILE_Y * 8;
    u32 trackH = TUTOR_SCROLL_TILE_H * 8;
    u32 thumbH;
    u32 thumbY;
    u8 thumbTileY;

    Tutor_FillBgRect(POKE_PICKER_TILE_SCROLLBAR_TOP, TUTOR_SCROLL_TILE_X, TUTOR_SCROLL_TILE_Y - 1, 1, 1);
    Tutor_FillBgRect(POKE_PICKER_TILE_SCROLLBAR_TRACK, TUTOR_SCROLL_TILE_X, TUTOR_SCROLL_TILE_Y, 1, TUTOR_SCROLL_TILE_H);
    Tutor_FillBgRect(POKE_PICKER_TILE_SCROLLBAR_CAP, TUTOR_SCROLL_TILE_X, TUTOR_SCROLL_TILE_Y + TUTOR_SCROLL_TILE_H, 1, 1);

    if (tutor->moveCount == 0)
        return;

    if (maxScroll == 0)
    {
        thumbH = trackH;
        thumbY = trackTop;
    }
    else
    {
        thumbH = trackH * TUTOR_LIST_ROWS / tutor->moveCount;
        if (thumbH < TUTOR_SCROLL_MIN_THUMB)
            thumbH = TUTOR_SCROLL_MIN_THUMB;
        thumbY = trackTop + (trackH - thumbH) * tutor->listScroll / maxScroll;
    }

    thumbTileY = thumbY / 8;
    if (thumbTileY < TUTOR_SCROLL_TILE_Y)
        thumbTileY = TUTOR_SCROLL_TILE_Y;
    if (thumbTileY > TUTOR_SCROLL_TILE_Y + TUTOR_SCROLL_TILE_H - 1)
        thumbTileY = TUTOR_SCROLL_TILE_Y + TUTOR_SCROLL_TILE_H - 1;

    // A single thumb tile: the track already shows the travel, and repeating
    // the pill tile looks like several indicators.
    Tutor_FillBgRect(POKE_PICKER_TILE_SCROLLBAR_THUMB, TUTOR_SCROLL_TILE_X, thumbTileY, 1, 1);
}

static void Tutor_DrawSheet(struct PokeTutor *tutor)
{
    struct Pokemon *mon = Tutor_GetPartyMon(tutor);
    u8 movesWindow = tutor->windowIds[TUTOR_WINDOW_SHEET_MOVES];
    u8 listWindow = tutor->windowIds[TUTOR_WINDOW_SHEET_LIST];
    u8 i;

    Tutor_LoadTypePalettes(tutor);

    Tutor_FillBgRect(POKE_PICKER_TILE_GRID, 0, 0, 30, 20);
    Tutor_FillBgRect(POKE_PICKER_TILE_HEADER, 0, 0, 30, 2);
    Tutor_FillBgRect(POKE_PICKER_TILE_HEADER_ACCENT, 0, 2, 30, 1);
    Tutor_FillBgRect(POKE_PICKER_TILE_HEADER, 0, 18, 30, 2);

    Tutor_DrawPanelFilled(TUTOR_SHEET_LEFT_TILE_X, TUTOR_SHEET_TILE_Y, TUTOR_SHEET_LEFT_TILE_W, TUTOR_SHEET_TILE_H, POKE_PICKER_TILE_SURFACE);
    Tutor_DrawPanelFilled(TUTOR_SHEET_RIGHT_TILE_X, TUTOR_SHEET_TILE_Y, TUTOR_SHEET_RIGHT_TILE_W, TUTOR_SHEET_TILE_H, POKE_PICKER_TILE_SURFACE);

    if (tutor->moveCount > 0)
    {
        u8 rowTileY = TUTOR_LIST_ROW_TILE_Y + tutor->listRow * 2;

        // Fill the whole interior row, arrow column included, so no square
        // stays unpainted under the cursor.
        Tutor_FillBgRect(POKE_PICKER_TILE_SELECTED, TUTOR_SHEET_RIGHT_TILE_X + 1, rowTileY, TUTOR_SHEET_RIGHT_TILE_W - 2, 2);
        Tutor_FillBgRect(POKE_PICKER_TILE_CURSOR_SELECTED, TUTOR_SHEET_RIGHT_TILE_X + 1, rowTileY, 1, 1);

        for (i = 0; i < TUTOR_LIST_ROWS; i++)
        {
            u16 index = tutor->listScroll + i;

            if (index >= tutor->moveCount)
                break;

            if (tutor->moves[index].state == TUTOR_MOVE_KNOWN)
                Tutor_FillBgRect(POKE_PICKER_TILE_CHECK, TUTOR_MARKER_TILE_X, TUTOR_LIST_ROW_TILE_Y + i * 2 + 1, 1, 1);
        }
    }

    Tutor_DrawSheetScrollbar(tutor);
    CopyBgTilemapBufferToVram(TUTOR_BG);

    Tutor_DrawHeader(tutor);
    Tutor_DrawFooter(tutor);

    if (movesWindow != WINDOW_NONE)
    {
        FillWindowPixelBuffer(movesWindow, PIXEL_FILL(0));

        for (i = 0; i < MAX_MON_MOVES; i++)
        {
            u16 move = GetMonData(mon, MON_DATA_MOVE1 + i);

            if (move == MOVE_NONE)
                continue;

            Tutor_PrintEllipsized(movesWindow, gMoveNames[move], TUTOR_SHEET_CURRENT_TEXT_X, i * 16,
                                  sTutorColorsDark, FONT_SMALL_NARROW, TUTOR_SHEET_CURRENT_NAME_W);
        }

        CopyWindowToVram(movesWindow, COPYWIN_FULL);
    }

    if (listWindow != WINDOW_NONE)
    {
        FillWindowPixelBuffer(listWindow, PIXEL_FILL(0));

        if (tutor->moveCount == 0)
        {
            s32 width = GetStringWidth(FONT_SMALL, gText_PokeTutorNoMoves, 0);

            Tutor_Print(listWindow, gText_PokeTutorNoMoves, (TUTOR_SHEET_RIGHT_TILE_W * 8 - width) / 2, 40,
                        sTutorColorsDark, FONT_SMALL);
        }
        else
        {
            for (i = 0; i < TUTOR_LIST_ROWS; i++)
            {
                u16 index = tutor->listScroll + i;

                if (index >= tutor->moveCount)
                    break;

                Tutor_PrintEllipsized(listWindow, gMoveNames[tutor->moves[index].move], TUTOR_SHEET_LIST_TEXT_X, i * 16,
                                      sTutorColorsDark, FONT_SMALL_NARROW, TUTOR_SHEET_LIST_NAME_W);

                if (tutor->moves[index].state == TUTOR_MOVE_HM_LOCKED)
                    Tutor_Print(listWindow, gText_PokeTutorCross, TUTOR_SHEET_MARKER_TEXT_X, i * 16 + 2,
                                sTutorColorsDark, FONT_SMALL);
            }
        }

        CopyWindowToVram(listWindow, COPYWIN_FULL);
    }

    Tutor_DestroyListTags(tutor);
    if (listWindow != WINDOW_NONE)
    {
        for (i = 0; i < TUTOR_LIST_ROWS; i++)
        {
            u16 index = tutor->listScroll + i;

            if (index >= tutor->moveCount)
                break;

            Tutor_CreateTypeIcon(tutor->moves[index].type, &tutor->listTagIds[i], TUTOR_LIST_TAG_X, TUTOR_LIST_TAG_Y(i));
        }
    }
}

static void Tutor_DrawModalLayout(void)
{
    Tutor_FillBgRect(POKE_PICKER_TILE_GRID, 0, 0, 30, 20);
    Tutor_FillBgRect(POKE_PICKER_TILE_HEADER, 0, 0, 30, 2);
    Tutor_FillBgRect(POKE_PICKER_TILE_HEADER_ACCENT, 0, 2, 30, 1);
    Tutor_FillBgRect(POKE_PICKER_TILE_HEADER, 0, 18, 30, 2);
    Tutor_DrawPanelFilled(TUTOR_MODAL_PANEL_X, TUTOR_MODAL_PANEL_Y, TUTOR_MODAL_PANEL_W, TUTOR_MODAL_PANEL_H, POKE_PICKER_TILE_SURFACE);
    CopyBgTilemapBufferToVram(TUTOR_BG);
}

static void Tutor_CreateTeamIcons(struct PokeTutor *tutor)
{
    u8 i;

    // LoadMonIconPalette allocates from slot 8 upward and the sprite palette
    // allocator does not know about the raw type palettes at 10-12. Invalidate
    // the type banks here; the sheet reloads them before creating any tag.
    tutor->typePalettesLoaded = FALSE;

    for (i = 0; i < tutor->teamCount; i++)
    {
        struct Pokemon *mon = &gPlayerParty[tutor->partyIndex[i]];
        u16 species = GetMonData(mon, MON_DATA_SPECIES);
        u8 col = i % TUTOR_TEAM_COLS;
        u8 row = i / TUTOR_TEAM_COLS;
        u8 spriteId;

        LoadMonIconPalette(species);
        spriteId = CreateMonIconNoPersonality(species, SpriteCallbackDummy,
                                              TUTOR_TEAM_ICON_X(col), TUTOR_TEAM_ICON_Y(row), 1, FALSE);
        if (spriteId < MAX_SPRITES)
            tutor->teamIconIds[i] = spriteId;
    }
}

static void Tutor_DestroyTeamIcons(struct PokeTutor *tutor)
{
    u8 i;

    for (i = 0; i < TUTOR_TEAM_MAX; i++)
    {
        u8 spriteId = tutor->teamIconIds[i];

        if (spriteId < MAX_SPRITES && gSprites[spriteId].inUse)
            FreeAndDestroyMonIconSprite(&gSprites[spriteId]);
        tutor->teamIconIds[i] = SPRITE_NONE;
    }

    FreeMonIconPalettes();
}

static void Tutor_LoadTypePalettes(struct PokeTutor *tutor)
{
    if (tutor->typePalettesLoaded)
        return;

    LoadCompressedPalette(gMoveTypes_Pal, OBJ_PLTT_ID(TUTOR_TYPE_PALETTE_BASE), 3 * PLTT_SIZE_4BPP);
    tutor->typePalettesLoaded = TRUE;
}

static void Tutor_CreateSheetSprites(struct PokeTutor *tutor)
{
    struct Pokemon *mon = Tutor_GetPartyMon(tutor);
    u16 species = GetMonData(mon, MON_DATA_SPECIES);
    u32 otId = GetMonData(mon, MON_DATA_OT_ID);
    u32 personality = GetMonData(mon, MON_DATA_PERSONALITY);
    u8 type1 = GetTypeBySpecies(species, 1);
    u8 type2 = GetTypeBySpecies(species, 2);
    u8 i;

    Tutor_DestroySheetSprites(tutor);
    Tutor_LoadTypePalettes(tutor);

    // Use the mon's own species, OT id and personality so form species, shiny
    // palettes and personality-dependent sprites render correctly.
    tutor->previewSpriteId = CreateMonPicSprite_HandleDeoxys(species, otId, personality, TRUE,
                                                             TUTOR_PREVIEW_X, TUTOR_PREVIEW_Y, 0, TAG_NONE);
    if (tutor->previewSpriteId >= MAX_SPRITES)
    {
        tutor->previewSpriteId = SPRITE_NONE;
    }
    else
    {
        gSprites[tutor->previewSpriteId].oam.affineMode = ST_OAM_AFFINE_NORMAL;
        gSprites[tutor->previewSpriteId].affineAnims = sTutorPreviewAffineTable;
        InitSpriteAffineAnim(&gSprites[tutor->previewSpriteId]);
    }

    if (type1 >= NUMBER_OF_MON_TYPES)
        type1 = TYPE_NORMAL;
    if (type2 >= NUMBER_OF_MON_TYPES)
        type2 = type1;

    if (type2 != type1)
    {
        Tutor_CreateTypeIcon(type1, &tutor->typeSpriteIds[0], TUTOR_TYPE_TAG_X, TUTOR_TYPE_TAG_Y1);
        Tutor_CreateTypeIcon(type2, &tutor->typeSpriteIds[1], TUTOR_TYPE_TAG_X, TUTOR_TYPE_TAG_Y2);
    }
    else
    {
        Tutor_CreateTypeIcon(type1, &tutor->typeSpriteIds[0], TUTOR_TYPE_TAG_X, TUTOR_PREVIEW_Y);
    }

    for (i = 0; i < MAX_MON_MOVES; i++)
    {
        u16 move = GetMonData(mon, MON_DATA_MOVE1 + i);

        if (move == MOVE_NONE)
            continue;

        Tutor_CreateTypeIcon(gBattleMoves[move].type, &tutor->currentTagIds[i], TUTOR_CURRENT_TAG_X, TUTOR_CURRENT_TAG_Y(i));
    }
}

static void Tutor_DestroySheetSprites(struct PokeTutor *tutor)
{
    u8 i;

    if (tutor->previewSpriteId < MAX_SPRITES && gSprites[tutor->previewSpriteId].inUse)
    {
        FreeSpriteOamMatrix(&gSprites[tutor->previewSpriteId]);
        FreeAndDestroyMonPicSprite(tutor->previewSpriteId);
    }
    tutor->previewSpriteId = SPRITE_NONE;

    for (i = 0; i < 2; i++)
    {
        if (tutor->typeSpriteIds[i] < MAX_SPRITES && gSprites[tutor->typeSpriteIds[i]].inUse)
            DestroySprite(&gSprites[tutor->typeSpriteIds[i]]);
        tutor->typeSpriteIds[i] = SPRITE_NONE;
    }

    for (i = 0; i < MAX_MON_MOVES; i++)
    {
        if (tutor->currentTagIds[i] < MAX_SPRITES && gSprites[tutor->currentTagIds[i]].inUse)
            DestroySprite(&gSprites[tutor->currentTagIds[i]]);
        tutor->currentTagIds[i] = SPRITE_NONE;
    }

    Tutor_DestroyListTags(tutor);
}

static void Tutor_DestroyListTags(struct PokeTutor *tutor)
{
    u8 i;

    for (i = 0; i < TUTOR_LIST_ROWS; i++)
    {
        if (tutor->listTagIds[i] < MAX_SPRITES && gSprites[tutor->listTagIds[i]].inUse)
            DestroySprite(&gSprites[tutor->listTagIds[i]]);
        tutor->listTagIds[i] = SPRITE_NONE;
    }
}

static void Tutor_EnterTeam(struct PokeTutor *tutor)
{
    Tutor_DestroySheetSprites(tutor);
    Tutor_HideForeground();
    Tutor_ApplyScreenWindows(tutor, TUTOR_SCREEN_TEAM);
    tutor->teamCursor = Tutor_FindTeamIndex(tutor, tutor->sheetPartyIndex);
    tutor->screen = TUTOR_SCREEN_TEAM;
    Tutor_DrawTeam(tutor);
    Tutor_CreateTeamIcons(tutor);
    Tutor_ShowForeground();
}

static void Tutor_EnterSheetForParty(struct PokeTutor *tutor, u8 partyIndex, bool8 preserve)
{
    struct Pokemon *mon;

    tutor->sheetPartyIndex = partyIndex;
    mon = Tutor_GetPartyMon(tutor);

    if (!preserve)
    {
        tutor->listScroll = 0;
        tutor->listRow = 0;
    }

    Tutor_DestroyTeamIcons(tutor);
    Tutor_LoadTypePalettes(tutor);

    // Build the list before publishing the sheet windows: the sort can span
    // several frames and must not run while the old tile data is still visible
    // through the new window tilemap.
    Tutor_BuildMoveList(tutor, mon);
    Tutor_HideForeground();
    Tutor_ApplyScreenWindows(tutor, TUTOR_SCREEN_SHEET);
    tutor->screen = TUTOR_SCREEN_SHEET;
    Tutor_CreateSheetSprites(tutor);
    Tutor_DrawSheet(tutor);
    Tutor_ShowForeground();
}

static void Tutor_ShowReplacePrompt(struct PokeTutor *tutor, u16 move)
{
    struct Pokemon *mon = Tutor_GetPartyMon(tutor);
    u8 windowId;

    tutor->pendingMove = move;
    Tutor_HideForeground();
    Tutor_DestroySheetSprites(tutor);
    Tutor_ApplyScreenWindows(tutor, TUTOR_SCREEN_REPLACE);
    Tutor_DrawModalLayout();
    Tutor_DrawHeader(tutor);

    GetMonNickname(mon, gStringVar1);
    StringCopy(gStringVar2, gMoveNames[move]);
    StringExpandPlaceholders(gStringVar4, gText_PokeTutorReplacePrompt);

    windowId = tutor->windowIds[TUTOR_WINDOW_DIALOG];
    if (windowId != WINDOW_NONE)
    {
        FillWindowPixelBuffer(windowId, PIXEL_FILL(0));
        Tutor_Print(windowId, gStringVar4, 8, 6, sTutorColorsDark, FONT_SMALL);
        CopyWindowToVram(windowId, COPYWIN_FULL);
    }

    tutor->screen = TUTOR_SCREEN_REPLACE;
    Tutor_DrawFooter(tutor);
    Tutor_ShowForeground();

    LoadUserWindowBorderGfxOnBg(TUTOR_BG, TUTOR_YESNO_BORDER_TILE, BG_PLTT_ID(TUTOR_YESNO_BORDER_PAL));
    CreateYesNoMenu(&sTutorYesNoWindow, TUTOR_YESNO_BORDER_TILE, TUTOR_YESNO_BORDER_PAL, 0);
    tutor->yesNoOpen = TRUE;
}

static void Tutor_ShowLearned(struct PokeTutor *tutor, u16 move)
{
    struct Pokemon *mon = Tutor_GetPartyMon(tutor);
    u8 windowId;

    tutor->pendingMove = move;
    Tutor_HideForeground();
    Tutor_DestroySheetSprites(tutor);
    Tutor_ApplyScreenWindows(tutor, TUTOR_SCREEN_LEARNED);
    Tutor_DrawModalLayout();
    Tutor_DrawHeader(tutor);

    GetMonNickname(mon, gStringVar1);
    StringCopy(gStringVar2, gMoveNames[move]);
    StringExpandPlaceholders(gStringVar4, gText_PkmnLearnedMove3);

    windowId = tutor->windowIds[TUTOR_WINDOW_DIALOG];
    if (windowId != WINDOW_NONE)
    {
        FillWindowPixelBuffer(windowId, PIXEL_FILL(0));
        Tutor_Print(windowId, gStringVar4, 8, 6, sTutorColorsDark, FONT_NORMAL);
        CopyWindowToVram(windowId, COPYWIN_FULL);
    }

    tutor->screen = TUTOR_SCREEN_LEARNED;
    Tutor_DrawFooter(tutor);
    Tutor_ShowForeground();
    PlayFanfare(MUS_LEVEL_UP);
}

static void Tutor_Teach(struct PokeTutor *tutor)
{
    struct Pokemon *mon = Tutor_GetPartyMon(tutor);
    struct TutorMoveRow *row;
    u16 index;
    u16 move;
    u16 result;

    if (tutor->moveCount == 0)
        return;

    index = tutor->listScroll + tutor->listRow;
    if (index >= tutor->moveCount)
        return;

    row = &tutor->moves[index];
    move = row->move;

    if (row->state != TUTOR_MOVE_AVAILABLE)
    {
        PlaySE(SE_FAILURE);
        return;
    }

    if (MonKnowsMove(mon, move))
    {
        row->state = TUTOR_MOVE_KNOWN;
        Tutor_DrawSheet(tutor);
        return;
    }

    result = GiveMoveToMon(mon, move);

    if (result == move)
    {
        if (row->source & TUTOR_SOURCE_TMHM)
            AdjustFriendship(mon, FRIENDSHIP_EVENT_LEARN_TMHM);

        Tutor_BuildMoveList(tutor, mon);
        tutor->screen = TUTOR_SCREEN_SHEET;
        Tutor_ShowLearned(tutor, move);
    }
    else if (result == MON_ALREADY_KNOWS_MOVE)
    {
        row->state = TUTOR_MOVE_KNOWN;
        Tutor_DrawSheet(tutor);
    }
    else if (result == MON_HAS_MAX_MOVES)
    {
        Tutor_ShowReplacePrompt(tutor, move);
    }
}

static void Tutor_MoveTeamCursor(struct PokeTutor *tutor, s8 dx, s8 dy)
{
    s16 col;
    s16 row;
    s16 nextCol;
    s16 nextRow;
    s16 next;

    if (tutor->teamCount == 0)
        return;

    col = tutor->teamCursor % TUTOR_TEAM_COLS;
    row = tutor->teamCursor / TUTOR_TEAM_COLS;
    nextCol = col + dx;
    nextRow = row + dy;

    if (nextCol < 0 || nextCol >= TUTOR_TEAM_COLS)
        return;
    if (nextRow < 0 || nextRow >= TUTOR_TEAM_ROWS)
        return;

    next = nextRow * TUTOR_TEAM_COLS + nextCol;
    if (next >= tutor->teamCount || next == tutor->teamCursor)
        return;

    tutor->teamCursor = next;
    PlaySE(SE_SELECT);
    Tutor_DrawTeam(tutor);
}

static void Tutor_HandleTeamInput(struct PokeTutor *tutor)
{
    if (JOY_REPEAT(DPAD_LEFT))
        Tutor_MoveTeamCursor(tutor, -1, 0);
    else if (JOY_REPEAT(DPAD_RIGHT))
        Tutor_MoveTeamCursor(tutor, 1, 0);
    else if (JOY_REPEAT(DPAD_UP))
        Tutor_MoveTeamCursor(tutor, 0, -1);
    else if (JOY_REPEAT(DPAD_DOWN))
        Tutor_MoveTeamCursor(tutor, 0, 1);

    if (JOY_NEW(A_BUTTON))
    {
        PlaySE(SE_SELECT);
        if (tutor->teamCount > 0)
            Tutor_EnterSheetForParty(tutor, tutor->partyIndex[tutor->teamCursor], FALSE);
    }
    else if (JOY_NEW(B_BUTTON | START_BUTTON))
    {
        PlaySE(SE_SELECT);
        tutor->exitToPhone = (tutor->returnTarget == POKE_TUTOR_RETURN_PHONE);
        tutor->exiting = TRUE;
        BeginNormalPaletteFade(PALETTES_ALL, 0, 0, 16, RGB_BLACK);
    }
}

static void Tutor_MoveListCursor(struct PokeTutor *tutor, s8 delta)
{
    s16 index;
    s16 maxScroll;

    if (tutor->moveCount == 0)
        return;

    index = tutor->listScroll + tutor->listRow + delta;
    if (index < 0)
        index = 0;
    if (index >= tutor->moveCount)
        index = tutor->moveCount - 1;

    if (index == tutor->listScroll + tutor->listRow)
        return;

    maxScroll = (tutor->moveCount > TUTOR_LIST_ROWS) ? tutor->moveCount - TUTOR_LIST_ROWS : 0;

    if (index < tutor->listScroll)
        tutor->listScroll = index;
    if (index >= tutor->listScroll + TUTOR_LIST_ROWS)
        tutor->listScroll = index - (TUTOR_LIST_ROWS - 1);
    if (tutor->listScroll > maxScroll)
        tutor->listScroll = maxScroll;
    tutor->listRow = index - tutor->listScroll;

    PlaySE(SE_SELECT);
    Tutor_DrawSheet(tutor);
}

static void Tutor_PageList(struct PokeTutor *tutor, s8 pages)
{
    s16 maxScroll;
    s16 scroll;

    if (tutor->moveCount <= TUTOR_LIST_ROWS)
        return;

    maxScroll = tutor->moveCount - TUTOR_LIST_ROWS;

    if (pages > 0)
        scroll = (tutor->listScroll >= maxScroll) ? 0 : tutor->listScroll + TUTOR_LIST_ROWS;
    else
        scroll = (tutor->listScroll == 0) ? maxScroll : tutor->listScroll - TUTOR_LIST_ROWS;

    if (scroll > maxScroll)
        scroll = maxScroll;
    if (scroll < 0)
        scroll = 0;

    tutor->listScroll = scroll;
    if (tutor->listScroll + tutor->listRow >= tutor->moveCount)
        tutor->listRow = tutor->moveCount - 1 - tutor->listScroll;

    PlaySE(SE_SELECT);
    Tutor_DrawSheet(tutor);
}

static void Tutor_HandleSheetInput(struct PokeTutor *tutor)
{
    if (JOY_REPEAT(DPAD_UP))
        Tutor_MoveListCursor(tutor, -1);
    else if (JOY_REPEAT(DPAD_DOWN))
        Tutor_MoveListCursor(tutor, 1);
    else if (JOY_NEW(L_BUTTON))
        Tutor_PageList(tutor, -1);
    else if (JOY_NEW(R_BUTTON))
        Tutor_PageList(tutor, 1);

    if (JOY_NEW(A_BUTTON))
    {
        PlaySE(SE_SELECT);
        Tutor_Teach(tutor);
    }
    else if (JOY_NEW(B_BUTTON))
    {
        PlaySE(SE_SELECT);
        Tutor_EnterTeam(tutor);
    }
    else if (JOY_NEW(START_BUTTON))
    {
        PlaySE(SE_SELECT);
        tutor->exitToPhone = (tutor->returnTarget == POKE_TUTOR_RETURN_PHONE);
        tutor->exiting = TRUE;
        BeginNormalPaletteFade(PALETTES_ALL, 0, 0, 16, RGB_BLACK);
    }
}

static void Tutor_HandleReplaceInput(struct PokeTutor *tutor)
{
    s8 selection = Menu_ProcessInputNoWrap();

    if (selection == MENU_NOTHING_CHOSEN)
        return;

    // Menu_ProcessInputNoWrap does not erase; remove the native window exactly
    // once before either branch (the menu system tracks it, not windowIds).
    if (tutor->yesNoOpen)
    {
        EraseYesNoWindow();
        tutor->yesNoOpen = FALSE;
    }

    if (selection == 0)
    {
        // YES: free the Tutor scene but keep this persistent state, then let the
        // native summary screen choose the slot to replace.
        tutor->resume = TRUE;
        tutor->screen = TUTOR_SCREEN_TO_SUMMARY;
        BeginNormalPaletteFade(PALETTES_ALL, 0, 0, 16, RGB_BLACK);
    }
    else
    {
        // NO or B: return to the sheet with the list position intact.
        tutor->screen = TUTOR_SCREEN_SHEET;
        Tutor_EnterSheetForParty(tutor, tutor->sheetPartyIndex, TRUE);
    }
}

static void Tutor_HandleLearnedInput(struct PokeTutor *tutor)
{
    if (JOY_NEW(A_BUTTON | B_BUTTON | START_BUTTON))
    {
        PlaySE(SE_SELECT);
        tutor->screen = TUTOR_SCREEN_SHEET;
        Tutor_EnterSheetForParty(tutor, tutor->sheetPartyIndex, TRUE);
    }
}

static void Tutor_HandleInput(struct PokeTutor *tutor)
{
    switch (tutor->screen)
    {
    case TUTOR_SCREEN_SHEET:
        Tutor_HandleSheetInput(tutor);
        break;
    case TUTOR_SCREEN_REPLACE:
        Tutor_HandleReplaceInput(tutor);
        break;
    case TUTOR_SCREEN_LEARNED:
        Tutor_HandleLearnedInput(tutor);
        break;
    case TUTOR_SCREEN_TEAM:
    default:
        Tutor_HandleTeamInput(tutor);
        break;
    }
}

static void Tutor_ShowSummary(struct PokeTutor *tutor)
{
    Tutor_CleanupScene(tutor, FALSE);
    ShowSelectMovePokemonSummaryScreen(gPlayerParty, tutor->sheetPartyIndex, gPlayerPartyCount - 1,
                                        CB2_PokeTutorReturnFromSelectMove, tutor->pendingMove);
}

static void Tutor_CleanupScene(struct PokeTutor *tutor, bool8 freeStruct)
{
    if (tutor == NULL)
        return;

    DeactivateAllTextPrinters();

    if (tutor->yesNoOpen)
    {
        EraseYesNoWindow();
        tutor->yesNoOpen = FALSE;
    }

    Tutor_DestroyTeamIcons(tutor);
    Tutor_DestroySheetSprites(tutor);
    FreeSpriteTilesByTag(TAG_POKETUTOR_TYPE_ICONS);
    Tutor_RestoreObjPalettes(tutor);
    Tutor_RemoveWindows(tutor);

    if (tutor->bgTilemap != NULL)
    {
        UnsetBgTilemapBuffer(TUTOR_BG);
        Free(tutor->bgTilemap);
        tutor->bgTilemap = NULL;
    }

    if (tutor->textTilemap != NULL)
    {
        UnsetBgTilemapBuffer(TUTOR_TEXT_BG);
        Free(tutor->textTilemap);
        tutor->textTilemap = NULL;
    }

    if (freeStruct)
    {
        sPokeTutor = NULL;
        Free(tutor);
    }
}

static void VBlankCB_PokeTutor(void)
{
    LoadOam();
    ProcessSpriteCopyRequests();
    TransferPlttBuffer();
}

static void CB2_PokeTutor(void)
{
    RunTasks();
    AnimateSprites();
    BuildOamBuffer();
    UpdatePaletteFade();
}

void PokeTutor_SetReturnTarget(u8 target)
{
    sPokeTutorRequestedReturnTarget = target;
}

void CB2_PokeTutorReturnFromSelectMove(void)
{
    struct PokeTutor *tutor = sPokeTutor;
    struct Pokemon *mon;
    u8 slot;

    if (tutor == NULL)
    {
        SetMainCallback2(CB2_ReturnToField);
        return;
    }

    mon = &gPlayerParty[tutor->sheetPartyIndex];
    slot = GetMoveSlotToReplace();

    if (slot != MAX_MON_MOVES)
    {
        RemoveMonPPBonus(mon, slot);
        SetMonMoveSlot(mon, tutor->pendingMove, slot);
        tutor->showLearned = TRUE;
    }

    tutor->resume = TRUE;
    tutor->screen = TUTOR_SCREEN_SHEET;
    gMain.state = 0;
    SetMainCallback2(CB2_OpenPokeTutor);
}

static void Task_PokeTutor(u8 taskId)
{
    struct PokeTutor *tutor = sPokeTutor;

    if (tutor == NULL)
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
        if (tutor->screen == TUTOR_SCREEN_TO_SUMMARY)
        {
            if (!gPaletteFade.active)
            {
                DestroyTask(taskId);
                Tutor_ShowSummary(tutor);
            }
            break;
        }

        if (tutor->exiting)
        {
            if (!gPaletteFade.active)
            {
                bool8 toPhone = tutor->exitToPhone;

                Tutor_CleanupScene(tutor, TRUE);
                DestroyTask(taskId);

                if (toPhone)
                    SetMainCallback2(CB2_OpenPokePhone);
                else
                    SetMainCallback2(CB2_ReturnToField);
            }
            break;
        }

        Tutor_HandleInput(tutor);
        break;
    }
}

void CB2_OpenPokeTutor(void)
{
    struct PokeTutor *tutor = sPokeTutor;
    u8 i;

    switch (gMain.state)
    {
    case 0:
    default:
        if (tutor == NULL)
        {
            tutor = AllocZeroed(sizeof(struct PokeTutor));
            if (tutor == NULL)
            {
                SetMainCallback2(CB2_ReturnToField);
                break;
            }

            sPokeTutor = tutor;
            for (i = 0; i < TUTOR_WINDOW_COUNT; i++)
                tutor->windowIds[i] = WINDOW_NONE;
            for (i = 0; i < TUTOR_TEAM_MAX; i++)
                tutor->teamIconIds[i] = SPRITE_NONE;
            for (i = 0; i < MAX_MON_MOVES; i++)
                tutor->currentTagIds[i] = SPRITE_NONE;
            for (i = 0; i < TUTOR_LIST_ROWS; i++)
                tutor->listTagIds[i] = SPRITE_NONE;

            tutor->previewSpriteId = SPRITE_NONE;
            tutor->typeSpriteIds[0] = SPRITE_NONE;
            tutor->typeSpriteIds[1] = SPRITE_NONE;
            tutor->returnTarget = sPokeTutorRequestedReturnTarget;
            sPokeTutorRequestedReturnTarget = POKE_TUTOR_RETURN_FIELD;
            tutor->screen = TUTOR_SCREEN_TEAM;
            tutor->listScroll = 0;
            tutor->listRow = 0;
            Tutor_SnapshotObjPalettes(tutor);
        }

        PokePhoneHud_Hide();
        SetVBlankCallback(NULL);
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
        gReservedSpritePaletteCount = 8;
        ResetAllPicSprites();
        gMain.state++;
        break;
    case 2:
        if (tutor->bgTilemap == NULL)
        {
            tutor->bgTilemap = AllocZeroed(BG_SCREEN_SIZE);
            if (tutor->bgTilemap == NULL)
            {
                Tutor_CleanupScene(tutor, TRUE);
                SetMainCallback2(CB2_ReturnToField);
                break;
            }
        }

        SetGpuReg(REG_OFFSET_DISPCNT, DISPCNT_OBJ_ON | DISPCNT_OBJ_1D_MAP);
        SetGpuReg(REG_OFFSET_WIN0H, 0);
        SetGpuReg(REG_OFFSET_WIN0V, 0);
        SetGpuReg(REG_OFFSET_WININ, 0);
        SetGpuReg(REG_OFFSET_WINOUT, 0);
        SetGpuReg(REG_OFFSET_BLDCNT, 0);
        SetGpuReg(REG_OFFSET_BLDALPHA, 0);
        SetGpuReg(REG_OFFSET_BLDY, 0);

        ResetBgsAndClearDma3BusyFlags(0);
        InitBgsFromTemplates(0, sTutorBgTemplate, ARRAY_COUNT(sTutorBgTemplate));
        ChangeBgX(TUTOR_BG, 0, BG_COORD_SET);
        ChangeBgY(TUTOR_BG, 0, BG_COORD_SET);
        ChangeBgX(TUTOR_TEXT_BG, 0, BG_COORD_SET);
        ChangeBgY(TUTOR_TEXT_BG, 0, BG_COORD_SET);
        SetBgTilemapBuffer(TUTOR_BG, tutor->bgTilemap);

        if (tutor->textTilemap == NULL)
        {
            tutor->textTilemap = AllocZeroed(BG_SCREEN_SIZE);
            if (tutor->textTilemap == NULL)
            {
                Tutor_CleanupScene(tutor, TRUE);
                SetMainCallback2(CB2_ReturnToField);
                break;
            }
        }
        SetBgTilemapBuffer(TUTOR_TEXT_BG, tutor->textTilemap);

        LZ77UnCompVram(gPokePhoneUiTiles, (void *)VRAM);
        LoadPalette(gPokePhoneUiPal, BG_PLTT_ID(TUTOR_BG_PALETTE), PLTT_SIZE_4BPP);
        LoadPalette(GetOverworldTextboxPalettePtr(), BG_PLTT_ID(TUTOR_TEXT_PALETTE), PLTT_SIZE_4BPP);
        LoadUserWindowBorderGfxOnBg(TUTOR_BG, TUTOR_YESNO_BORDER_TILE, BG_PLTT_ID(TUTOR_YESNO_BORDER_PAL));

        LoadCompressedSpriteSheet(&sTutorTypeIconSheet);
        LoadCompressedPalette(gMoveTypes_Pal, OBJ_PLTT_ID(TUTOR_TYPE_PALETTE_BASE), 3 * PLTT_SIZE_4BPP);
        tutor->typePalettesLoaded = TRUE;

        if (!InitWindows(sTutorWindowTemplates))
        {
            Tutor_CleanupScene(tutor, TRUE);
            SetMainCallback2(CB2_ReturnToField);
            break;
        }

        Tutor_BuildTeam(tutor);

        if (tutor->resume)
        {
            Tutor_EnterSheetForParty(tutor, tutor->sheetPartyIndex, TRUE);
            if (tutor->showLearned)
            {
                tutor->showLearned = FALSE;
                Tutor_ShowLearned(tutor, tutor->pendingMove);
            }
        }
        else
        {
            Tutor_ApplyScreenWindows(tutor, TUTOR_SCREEN_TEAM);
            tutor->screen = TUTOR_SCREEN_TEAM;
            Tutor_DrawTeam(tutor);
            Tutor_CreateTeamIcons(tutor);
        }

        CopyBgTilemapBufferToVram(TUTOR_BG);
        ShowBg(TUTOR_BG);
        ShowBg(TUTOR_TEXT_BG);
        SetGpuRegBits(REG_OFFSET_DISPCNT, DISPCNT_OBJ_ON);

        tutor->taskId = CreateTask(Task_PokeTutor, 0);
        gMain.state++;
        break;
    case 3:
        EnableInterrupts(1);
        SetVBlankCallback(VBlankCB_PokeTutor);
        SetMainCallback2(CB2_PokeTutor);
        break;
    }
}
