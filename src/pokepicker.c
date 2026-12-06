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
//          Task 3 layout unchanged: header rows 0-2, 8 px gap row 3,
//          panels rows 4-16, 8 px gap row 17, footer rows 18-19.
//          BG palette bank 0 receives gPokePickerPal.
// BG1      charblock 2 (0x06008000), screenblock 27 (0x0600D800), 4bpp,
//          priority 1 (above BG0 at 3, below BG2 at 0 so the opaque modal
//          text layer composites over the CONFIG windows). Transparent text
//          layer with four windows (header, footer, ficha card, right panel),
//          paletteNum 15. baseBlocks are packed from 0: header 90 tiles,
//          footer 60, card 130, panel 221 = 501 tiles = 16032 B, ending at
//          0x0600BEA0, inside charblock 2 and clear of screenblocks 25/27/28.
//          AddWindow owns the BG1 tilemap buffer (2048 B) and each window
//          glyph buffer; RemoveWindow frees them. Text palette is the native
//          overworld textbox palette at BG_PLT_ID(15); color 0 is transparent,
//          so BG0 shows through.
// BG2      charblock 1 (0x06004000), screenblock 25 (0x0600C800), 4bpp,
//          priority 0 (topmost BG). Modal message window (7,6,16,7),
//          baseBlock 0 = 112 tiles = 3584 B, ending at 0x06004E00, inside
//          charblock 1 and clear of screenblocks 25/27/28. Hidden except
//          while MESSAGE is shown.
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

// Ficha card content (panel x1..10, y4..16 => 8..87 x 32..135 px).
// Sprite x/y are centres: mon 64x64 => x16..79, y40..103; type badges 32x16
// => badge1 x16..48, badge2 x48..80, both y116..132.
#define POKE_PICKER_PREVIEW_X          48
#define POKE_PICKER_PREVIEW_Y          72
#define POKE_PICKER_TYPE1_X            32
#define POKE_PICKER_TYPE1_Y            124
#define POKE_PICKER_TYPE2_X            64
#define POKE_PICKER_TYPE2_Y            124

// Right panel interior (panel x12..28, y4..16 => tiles x13..27, y5..15).
#define POKE_PICKER_PANEL_X            13
#define POKE_PICKER_PANEL_W            15

// OBJ palette banks used by the screen: mon bank 0 and type banks 10/11/12.
#define POKE_PICKER_OBJ_BANK_COUNT     4

static const u8 sPokePickerObjBankOffsets[POKE_PICKER_OBJ_BANK_COUNT] =
{
    0, 10, 11, 12,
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
};

EWRAM_DATA static struct PokePicker *sPokePicker = NULL;

static void CB2_PokePicker(void);
static void VBlankCB_PokePicker(void);
static void ResetPokePickerVideoRegisters(u16 regBits);
static void PokePicker_CreatePreview(struct PokePicker *picker);
static void PokePicker_DestroyPreview(struct PokePicker *picker);
static void PokePicker_CreateTypeIcon(u8 typeId, u16 *spriteId, u8 x, u8 y);
static void PokePicker_SnapshotObjPalettes(struct PokePicker *picker);
static void PokePicker_RestoreObjPalettes(struct PokePicker *picker);
static void PokePicker_Cleanup(void);
static bool8 PokePicker_CreateWindows(struct PokePicker *picker);
static void PokePicker_RemoveWindows(struct PokePicker *picker);
static void PokePicker_FillBgRect(u16 tile, u8 x, u8 y, u8 width, u8 height);
static void PokePicker_DrawPanel(u8 x, u8 y, u8 width, u8 height);
static void PokePicker_DrawLayout(void);
static void PokePicker_InitDraft(struct PokePicker *picker);
static void PokePicker_DrawRows(struct PokePicker *picker);
static void PokePicker_DrawConfigScreen(struct PokePicker *picker);
static void PokePicker_DrawMessageScreen(struct PokePicker *picker);
static void PokePicker_DrawScreen(struct PokePicker *picker);
static void PokePicker_PrintText(u8 windowId, const u8 *text, u8 x, u8 y, const u8 *color, u8 fontId);
static void PokePicker_HandleInput(struct PokePicker *picker);
static void PokePicker_AttemptActivate(struct PokePicker *picker);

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

// BG1 text windows. baseBlocks are packed so the 501 glyph tiles fit in
// charblock 2 (16384 B) without touching screenblocks 25/27/28.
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

// Text colors: transparent background so the BG0 layout stays visible.
static const u8 sPokePickerColorsDark[] = { TEXT_COLOR_TRANSPARENT, TEXT_COLOR_DARK_GRAY, TEXT_COLOR_TRANSPARENT };
static const u8 sPokePickerColorsLight[] = { TEXT_COLOR_TRANSPARENT, TEXT_COLOR_WHITE, TEXT_COLOR_TRANSPARENT };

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
// button. The spec's 28/56/72/88/108 origins cannot be expressed on the
// accepted 8 px tile grid without moving the panels, so the rows are kept
// inside the panels and separated by the selection fill/cursor instead.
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
// paletteTag is therefore TAG_NONE: CreateSprite must not call
// IndexOfSpritePaletteTag (it would return 0xFF for an unregistered tag), and
// PokePicker_CreateTypeIcon sets sprite->oam.paletteNum explicitly from
// sPokePickerTypeToOamPaletteNum. No AllocSpritePalette/FreeSpritePaletteByTag
// is involved, so banks 10/11/12 stay owned by the fixed load.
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

// The preview always shows the draft species. It is recreated only when the
// species changes (Task 5); level/mode/shiny focus changes keep the sprite.
static void PokePicker_CreatePreview(struct PokePicker *picker)
{
    u16 species = picker->draft.species;
    u16 natNum;
    u8 type1;
    u8 type2;

    if (species == SPECIES_NONE || species >= NUM_SPECIES)
        species = SPECIES_BULBASAUR;

    natNum = SpeciesToNationalPokedexNum(species);
    if (natNum == 0 || natNum > WILD_OVERRIDE_MAX_NATIONAL_DEX)
        natNum = NATIONAL_DEX_BULBASAUR;

    // Normal sprite for every mode (R19). The preview always uses OBJ bank 0.
    picker->previewSpriteId = CreateMonSpriteFromNationalDexNumber(natNum, POKE_PICKER_PREVIEW_X, POKE_PICKER_PREVIEW_Y, 0);
    if (picker->previewSpriteId >= MAX_SPRITES)
        picker->previewSpriteId = POKE_PICKER_SPRITE_NONE;

    type1 = GetTypeBySpecies(species, 1);
    type2 = GetTypeBySpecies(species, 2);
    if (type1 >= NUMBER_OF_MON_TYPES)
        type1 = TYPE_NORMAL;
    if (type2 >= NUMBER_OF_MON_TYPES)
        type2 = type1;

    picker->typeSpriteIds[0] = POKE_PICKER_SPRITE_NONE;
    picker->typeSpriteIds[1] = POKE_PICKER_SPRITE_NONE;

    PokePicker_CreateTypeIcon(type1, &picker->typeSpriteIds[0], POKE_PICKER_TYPE1_X, POKE_PICKER_TYPE1_Y);
    if (type2 != type1)
        PokePicker_CreateTypeIcon(type2, &picker->typeSpriteIds[1], POKE_PICKER_TYPE2_X, POKE_PICKER_TYPE2_Y);
}

static void PokePicker_DestroyPreview(struct PokePicker *picker)
{
    u8 i;

    if (picker->previewSpriteId != POKE_PICKER_SPRITE_NONE)
    {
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

// 1px border around a surface fill, using the corner tiles for a rounded look.
static void PokePicker_DrawPanel(u8 x, u8 y, u8 width, u8 height)
{
    PokePicker_FillBgRect(POKE_PICKER_TILE_SURFACE, x, y, width, height);
    PokePicker_FillBgRect(POKE_PICKER_TILE_BORDER_TOP, x + 1, y, width - 2, 1);
    PokePicker_FillBgRect(POKE_PICKER_TILE_BORDER_BOTTOM, x + 1, y + height - 1, width - 2, 1);
    PokePicker_FillBgRect(POKE_PICKER_TILE_BORDER_LEFT, x, y + 1, 1, height - 2);
    PokePicker_FillBgRect(POKE_PICKER_TILE_BORDER_RIGHT, x + width - 1, y + 1, 1, height - 2);
    PokePicker_FillBgRect(POKE_PICKER_TILE_CORNER_TOP_LEFT, x, y, 1, 1);
    PokePicker_FillBgRect(POKE_PICKER_TILE_CORNER_TOP_RIGHT, x + width - 1, y, 1, 1);
    PokePicker_FillBgRect(POKE_PICKER_TILE_CORNER_BOTTOM_LEFT, x, y + height - 1, 1, 1);
    PokePicker_FillBgRect(POKE_PICKER_TILE_CORNER_BOTTOM_RIGHT, x + width - 1, y + height - 1, 1, 1);
}

// Accepted Task 3 layout, unchanged. Text and CONFIG controls are drawn on
// top by the BG1 window and PokePicker_DrawRows.
static void PokePicker_DrawLayout(void)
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

static void PokePicker_DrawConfigScreen(struct PokePicker *picker)
{
    u8 headerWindow = picker->windowIds[POKE_PICKER_WINDOW_HEADER];
    u8 footerWindow = picker->windowIds[POKE_PICKER_WINDOW_FOOTER];
    u8 cardWindow = picker->windowIds[POKE_PICKER_WINDOW_CARD];
    u8 panelWindow = picker->windowIds[POKE_PICKER_WINDOW_PANEL];
    const u8 *status;
    const u8 *value;
    u8 x;
    u8 i;

    FillWindowPixelBuffer(headerWindow, PIXEL_FILL(0));
    FillWindowPixelBuffer(footerWindow, PIXEL_FILL(0));
    FillWindowPixelBuffer(cardWindow, PIXEL_FILL(0));
    FillWindowPixelBuffer(panelWindow, PIXEL_FILL(0));

    // The modal hid the preview; CONFIG redraws the card, so show it again.
    if (picker->previewSpriteId != POKE_PICKER_SPRITE_NONE)
        gSprites[picker->previewSpriteId].invisible = FALSE;

    // Header: title left, pick state right.
    PokePicker_PrintText(headerWindow, gText_PokePickerTitle, 8, 4, sPokePickerColorsLight, FONT_NORMAL);
    status = WildOverride_IsActive() ? gText_PokePickerPinActive : gText_PokePickerNoPin;
    x = 232 - GetStringWidth(FONT_NORMAL, status, 0);
    PokePicker_PrintText(headerWindow, status, x, 4, sPokePickerColorsLight, FONT_NORMAL);

    // Ficha: national number and species name. The preview sprite and type
    // icons are OBJ and are positioned over this card.
    {
        u16 natNum = SpeciesToNationalPokedexNum(picker->draft.species);

        if (natNum == 0 || natNum > WILD_OVERRIDE_MAX_NATIONAL_DEX)
            natNum = NATIONAL_DEX_BULBASAUR;

        ConvertIntToDecimalStringN(gStringVar2, natNum, STR_CONV_MODE_LEADING_ZEROS, 3);
        StringCopy(gStringVar1, gText_PokePickerNoPrefix);
        StringAppend(gStringVar1, gStringVar2);
        x = 40 - GetStringWidth(FONT_SMALL, gStringVar1, 0) / 2;
        PokePicker_PrintText(cardWindow, gStringVar1, x, 0, sPokePickerColorsDark, FONT_SMALL);
    }
    // Name centred in the card (window-local centre x=40) at screen y=104.
    x = 40 - GetStringWidth(FONT_SMALL, gSpeciesNames[picker->draft.species], 0) / 2;
    PokePicker_PrintText(cardWindow, gSpeciesNames[picker->draft.species], x, 72, sPokePickerColorsDark, FONT_SMALL);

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

    // Footer (window starts at y=144, so local y=0).
    PokePicker_PrintText(footerWindow, gText_PokePickerSelect, 8, 0, sPokePickerColorsLight, FONT_NORMAL);
    x = 120 - GetStringWidth(FONT_NORMAL, gText_PokePickerChange, 0) / 2;
    PokePicker_PrintText(footerWindow, gText_PokePickerChange, x, 0, sPokePickerColorsLight, FONT_NORMAL);
    x = 232 - GetStringWidth(FONT_NORMAL, gText_PokePickerBack, 0);
    PokePicker_PrintText(footerWindow, gText_PokePickerBack, x, 0, sPokePickerColorsLight, FONT_NORMAL);

    CopyWindowToVram(headerWindow, COPYWIN_FULL);
    CopyWindowToVram(footerWindow, COPYWIN_FULL);
    CopyWindowToVram(cardWindow, COPYWIN_FULL);
    CopyWindowToVram(panelWindow, COPYWIN_FULL);

    HideBg(POKE_PICKER_MESSAGE_BG);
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
    FillWindowPixelBuffer(cardWindow, PIXEL_FILL(0));
    CopyWindowToVram(cardWindow, COPYWIN_FULL);
    FillWindowPixelBuffer(panelWindow, PIXEL_FILL(0));
    CopyWindowToVram(panelWindow, COPYWIN_FULL);

    if (picker->previewSpriteId != POKE_PICKER_SPRITE_NONE)
        gSprites[picker->previewSpriteId].invisible = TRUE;

    PokePicker_DrawPanel(7, 6, 16, 7);
    CopyBgTilemapBufferToVram(POKE_PICKER_BG);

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
    if (picker->screen == POKE_PICKER_MESSAGE)
    {
        PokePicker_DrawMessageScreen(picker);
    }
    else
    {
        PokePicker_DrawLayout();
        PokePicker_DrawRows(picker);
        PokePicker_DrawConfigScreen(picker);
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
        // SPECIES is a no-op in Task 4 (Task 5 opens the list); A on a
        // horizontal selector never confirms anything.
        if (picker->cursor == POKE_PICKER_ROW_ACTIVATE)
        {
            PlaySE(SE_SELECT);
            PokePicker_AttemptActivate(picker);
        }
    }

    if (JOY_NEW(B_BUTTON | START_BUTTON))
    {
        PlaySE(SE_SELECT);
        PokePickerExitToField();
    }
}

// Creates the four BG1 text windows and the BG2 message window, then maps
// each window rectangle to its glyph tiles with PutWindowTilemap. Returns
// FALSE if any window allocation fails.
static bool8 PokePicker_CreateWindows(struct PokePicker *picker)
{
    static const struct WindowTemplate *const templates[POKE_PICKER_WINDOW_COUNT] =
    {
        [POKE_PICKER_WINDOW_HEADER] = &sPokePickerHeaderWindow,
        [POKE_PICKER_WINDOW_FOOTER] = &sPokePickerFooterWindow,
        [POKE_PICKER_WINDOW_CARD] = &sPokePickerCardWindow,
        [POKE_PICKER_WINDOW_PANEL] = &sPokePickerPanelWindow,
        [POKE_PICKER_WINDOW_MESSAGE] = &sPokePickerMessageWindow,
    };
    u8 i;

    for (i = 0; i < POKE_PICKER_WINDOW_COUNT; i++)
    {
        picker->windowIds[i] = AddWindow(templates[i]);
        if (picker->windowIds[i] == WINDOW_NONE)
            return FALSE;
    }

    for (i = 0; i < POKE_PICKER_WINDOW_COUNT; i++)
        PutWindowTilemap(picker->windowIds[i]);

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

        ResetBgsAndClearDma3BusyFlags(0);
        InitBgsFromTemplates(0, sPokePickerBgTemplate, ARRAY_COUNT(sPokePickerBgTemplate));
        SetBgTilemapBuffer(POKE_PICKER_BG, sPokePicker->bgTilemap);

        // Original tileset into BG charblock 0 and BG palette bank 0.
        LZ77UnCompVram(gPokePickerTiles, (void *)VRAM);
        LoadPalette(gPokePickerPal, BG_PLTT_ID(POKE_PICKER_BG_PALETTE), PLTT_SIZE_4BPP);
        // Text palette for the BG1 window.
        LoadPalette(GetOverworldTextboxPalettePtr(), BG_PLTT_ID(POKE_PICKER_TEXT_PALETTE), PLTT_SIZE_4BPP);
        PokePicker_DrawLayout();

        LoadCompressedSpriteSheet(&sPokePickerTypeIconSheet);
        LoadCompressedPalette(gMoveTypes_Pal, OBJ_PLTT_ID(POKE_PICKER_TYPE_PALETTE_BASE), 3 * PLTT_SIZE_4BPP);

        if (!InitWindows(sPokePickerWindowTemplates))
        {
            PokePicker_Cleanup();
            SetMainCallback2(CB2_ReturnToField);
            break;
        }

        if (!PokePicker_CreateWindows(sPokePicker))
        {
            PokePicker_Cleanup();
            SetMainCallback2(CB2_ReturnToField);
            break;
        }

        PokePicker_InitDraft(sPokePicker);
        PokePicker_CreatePreview(sPokePicker);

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
