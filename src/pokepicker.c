#include "global.h"
#include "bg.h"
#include "decompress.h"
#include "gpu_regs.h"
#include "graphics.h"
#include "main.h"
#include "malloc.h"
#include "overworld.h"
#include "palette.h"
#include "pokedex.h"
#include "pokemon.h"
#include "scanline_effect.h"
#include "sprite.h"
#include "task.h"
#include "trainer_pokemon_sprites.h"
#include "wild_override.h"
#include "pokepicker.h"
#include "constants/pokemon.h"
#include "constants/rgb.h"

// ---------------------------------------------------------------------------
// PokePicker dedicated screen: BG / OBJ / palette map
//
// BG0      charblock 0 (0x06000000), screenblock 28 (0x0600E000), 32x32
//          tiles (30x20 visible), 4bpp, priority 3 so every OBJ (mon preview 0,
//          type icons 2) draws in front, BG palette bank 0. The screenblock
//          sits outside charblock 0 so the tilemap does not overwrite the tile
//          data. Tile art comes from the original tileset in
//          graphics/pokepicker/ (256 tiles, 30 used); the layout is drawn in
//          code with FillBgTilemapBufferRect rather than a committed .bin.
// OBJ      mon preview owns OBJ palette bank 0. Type icons own banks 10/11/12
//          (the summary screen keeps 13/14/15). Banks 0-7 stay reserved for the
//          engine and the mon sprite through gReservedSpritePaletteCount = 8.
// BG pal   bank 0 receives gPokePickerPal (16 colors, BGR555).
//
// OBJ banks 0, 10, 11 and 12 are snapshotted on open and restored on exit (R9).
// The field reloads its own palettes on return, but the snapshot keeps the
// overworld banks stable even if a bank is not rebuilt immediately.
// ---------------------------------------------------------------------------

#define TAG_POKEPICKER_TYPE_ICONS  30005

#define POKE_PICKER_BG                 0
#define POKE_PICKER_BG_PALETTE         0
#define POKE_PICKER_TYPE_PALETTE_BASE  10

#define POKE_PICKER_SPRITE_NONE        0xFFFF
#define POKE_PICKER_TYPE_ICON_COUNT    2

#define POKE_PICKER_PREVIEW_X          160
#define POKE_PICKER_PREVIEW_Y          40
#define POKE_PICKER_TYPE1_X            176
#define POKE_PICKER_TYPE1_Y            112
#define POKE_PICKER_TYPE2_X            176
#define POKE_PICKER_TYPE2_Y            128

// OBJ palette banks used by the screen: mon bank 0 and type banks 10/11/12.
#define POKE_PICKER_OBJ_BANK_COUNT     4

static const u8 sPokePickerObjBankOffsets[POKE_PICKER_OBJ_BANK_COUNT] =
{
    0, 10, 11, 12,
};

struct PokePicker
{
    u8 taskId;
    u16 *bgTilemap;
    u16 previewSpriteId;
    u16 typeSpriteIds[POKE_PICKER_TYPE_ICON_COUNT];
    bool8 exiting;
    u16 savedObjPalette[POKE_PICKER_OBJ_BANK_COUNT][16];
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
static void PokePicker_FillBgRect(u16 tile, u8 x, u8 y, u8 width, u8 height);
static void PokePicker_DrawPanel(u8 x, u8 y, u8 width, u8 height);
static void PokePicker_DrawLayout(void);

static const struct BgTemplate sPokePickerBgTemplate[] =
{
    {
        .bg = POKE_PICKER_BG,
        .charBaseIndex = 0,
        .mapBaseIndex = 28, // screenblock 28, outside charblock 0
        .screenSize = 0,    // 32x32 tiles, 30x20 visible
        .paletteMode = 0,   // 4bpp
        .priority = 3,      // below all OBJ: preview 0, type icons 2
        .baseTile = 0,
    },
};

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

static void PokePicker_CreatePreview(struct PokePicker *picker)
{
    struct WildOverrideConfig config;
    u16 species;
    u16 natNum;
    u8 type1;
    u8 type2;

    WildOverride_GetConfig(&config);
    if (WildOverride_IsActive() && config.species != SPECIES_NONE)
        species = config.species;
    else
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

// Basic screen layout on the 30x20 visible tilemap. Text and CONFIG controls
// are added by Task 4 on top of these panels.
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

static void PokePicker_Cleanup(void)
{
    struct PokePicker *picker = sPokePicker;

    if (picker == NULL)
        return;

    sPokePicker = NULL;

    PokePicker_DestroyPreview(picker);
    FreeSpriteTilesByTag(TAG_POKEPICKER_TYPE_ICONS);
    PokePicker_RestoreObjPalettes(picker);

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

        if (JOY_NEW(START_BUTTON | B_BUTTON))
            PokePickerExitToField();
        break;
    }
}

void CB2_OpenPokePicker(void)
{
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
        PokePicker_DrawLayout();

        LoadCompressedSpriteSheet(&sPokePickerTypeIconSheet);
        LoadCompressedPalette(gMoveTypes_Pal, OBJ_PLTT_ID(POKE_PICKER_TYPE_PALETTE_BASE), 3 * PLTT_SIZE_4BPP);
        CopyBgTilemapBufferToVram(POKE_PICKER_BG);
        ShowBg(POKE_PICKER_BG);
        SetGpuRegBits(REG_OFFSET_DISPCNT, DISPCNT_OBJ_ON);

        PokePicker_CreatePreview(sPokePicker);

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
