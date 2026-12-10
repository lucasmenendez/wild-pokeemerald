#include "global.h"
#include "battle_main.h"
#include "event_data.h"
#include "field_screen_effect.h"
#include "graphics.h"
#include "main.h"
#include "overworld.h"
#include "palette.h"
#include "pokephone.h"
#include "pokephone_hud.h"
#include "pokepills.h"
#include "script.h"
#include "sprite.h"
#include "start_menu.h"
#include "task.h"
#include "wild_override.h"
#include "constants/flags.h"

// ---------------------------------------------------------------------------
// PokePhone HUD (240x12)
//
// BUDGET (ruling R1)
//   OAM:  7 * 32x16 + 1 * 16x16 + 4 * 8x8 = 12 entries.
//         The bar is 7*32 + 16 = 240 px wide; the 8x8 sprites are the phone
//         (left edge 2), the wild-pick ball (left edge 14), the PokePills pill
//         (left edge 26) and its digit (left edge 34).
//   VRAM: 7*8 + 4 + 4 = 64 tiles (2048 B) for the bar/end and icons. Their
//         animation frames reuse the allocated tile (the engine copies the
//         active frame into it), so the effective allocation is 64 tiles;
//         still inside OBJ VRAM. No raw VRAM addresses are used.
//   PAL:  one tagged sprite palette (LoadSpritePalette), the unified B palette
//         shared with the Home icons. The engine allocator picks the bank.
//         Never a hardcoded OBJ bank; NPC/object event palettes are never
//         overwritten.
//
// VISIBILITY
//   Visible only while the player has field control with no interface open,
//   or during the battle action-selection state. START, fades, scripts,
//   link sessions, PC/bag/party/summary/battle bag, animations, evolutions
//   and item use all hide it (directly or by switching main callback and
//   resetting sprites). The tick recreates the sprites after any
//   ResetTasks/ResetSpriteData because the engine recycles the sprite slots.
//   The PokePills pill/digit only show while gPokePillsEnabled is TRUE.
// ---------------------------------------------------------------------------

#define HUD_SPRITE_COUNT       12
#define HUD_BAR_SPRITES        7
#define HUD_SPRITE_16          7
#define HUD_SPRITE_PHONE       8
#define HUD_SPRITE_BALL        9
#define HUD_SPRITE_PILL        10
#define HUD_SPRITE_DIGIT       11
#define HUD_SPRITE_MAGIC       0x4844 // "HD"
#define HUD_PALETTE_TAG        POKEPHONE_HUD_PALETTE_TAG

// The bar sheet is 32x16 (4x2 = 8 tiles), the end cap 16x16 (2x2 = 4 tiles)
// and the icons one tile each.
#define HUD_BAR_IMAGE_SIZE     (TILE_SIZE_4BPP * 8)
#define HUD_BAR16_IMAGE_SIZE   (TILE_SIZE_4BPP * 4)
#define HUD_ICON_IMAGE_SIZE    (TILE_SIZE_4BPP * 1)

static const struct SpriteFrameImage sHudBarFrame     = { .data = gPokePhoneHudBarTiles,   .size = HUD_BAR_IMAGE_SIZE };
static const struct SpriteFrameImage sHudBar16Frame   = { .data = gPokePhoneHudEndTiles,   .size = HUD_BAR16_IMAGE_SIZE };
static const struct SpriteFrameImage sHudPhoneFrame   = { .data = gPokePhonePhoneTiles,    .size = HUD_ICON_IMAGE_SIZE };
static const struct SpriteFrameImage sHudBallFrame    = { .data = gPokePhoneBallTiles,     .size = HUD_ICON_IMAGE_SIZE };

// PokePills: two pill frames (normal/dim) and four digit frames (0-3). Each
// frame is one 8x8 tile. TAG_NONE allocates images[0].size (one tile); the
// animation system copies the selected frame into that same tile slot.
static const struct SpriteFrameImage sHudPillFrames[] =
{
    { .data = gPokePillsPillTiles,    .size = HUD_ICON_IMAGE_SIZE },
    { .data = gPokePillsPillDimTiles, .size = HUD_ICON_IMAGE_SIZE },
};

static const struct SpriteFrameImage sHudDigitFrames[] =
{
    { .data = gPokePillsDigitTiles + 0, .size = HUD_ICON_IMAGE_SIZE },
    { .data = gPokePillsDigitTiles + 8, .size = HUD_ICON_IMAGE_SIZE },
    { .data = gPokePillsDigitTiles + 16, .size = HUD_ICON_IMAGE_SIZE },
    { .data = gPokePillsDigitTiles + 24, .size = HUD_ICON_IMAGE_SIZE },
};

static const struct SpriteFrameImage sHudBarImages[]   = { sHudBarFrame };
static const struct SpriteFrameImage sHudBar16Images[] = { sHudBar16Frame };
static const struct SpriteFrameImage sHudPhoneImages[] = { sHudPhoneFrame };
static const struct SpriteFrameImage sHudBallImages[]  = { sHudBallFrame };

static const union AnimCmd sHudAnimFrame[] =
{
    ANIMCMD_FRAME(0, 0),
    ANIMCMD_END,
};

static const union AnimCmd sHudPillNormalAnim[] =
{
    ANIMCMD_FRAME(0, 0),
    ANIMCMD_END,
};

static const union AnimCmd sHudPillDimAnim[] =
{
    ANIMCMD_FRAME(1, 0),
    ANIMCMD_END,
};

static const union AnimCmd sHudDigit0Anim[] = { ANIMCMD_FRAME(0, 0), ANIMCMD_END };
static const union AnimCmd sHudDigit1Anim[] = { ANIMCMD_FRAME(1, 0), ANIMCMD_END };
static const union AnimCmd sHudDigit2Anim[] = { ANIMCMD_FRAME(2, 0), ANIMCMD_END };
static const union AnimCmd sHudDigit3Anim[] = { ANIMCMD_FRAME(3, 0), ANIMCMD_END };

static const union AnimCmd *const sHudAnimTable[] =
{
    sHudAnimFrame,
};

static const union AnimCmd *const sHudPillAnimTable[] =
{
    sHudPillNormalAnim,
    sHudPillDimAnim,
};

static const union AnimCmd *const sHudDigitAnimTable[] =
{
    sHudDigit0Anim,
    sHudDigit1Anim,
    sHudDigit2Anim,
    sHudDigit3Anim,
};

static const struct OamData sOamData_Hud32x16 =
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
    .priority = 0,
    .paletteNum = 0,
    .affineParam = 0,
};

static const struct OamData sOamData_Hud16x16 =
{
    .y = 0,
    .affineMode = ST_OAM_AFFINE_OFF,
    .objMode = ST_OAM_OBJ_NORMAL,
    .mosaic = FALSE,
    .bpp = ST_OAM_4BPP,
    .shape = SPRITE_SHAPE(16x16),
    .x = 0,
    .matrixNum = 0,
    .size = SPRITE_SIZE(16x16),
    .tileNum = 0,
    .priority = 0,
    .paletteNum = 0,
    .affineParam = 0,
};

static const struct OamData sOamData_Hud8x8 =
{
    .y = 0,
    .affineMode = ST_OAM_AFFINE_OFF,
    .objMode = ST_OAM_OBJ_NORMAL,
    .mosaic = FALSE,
    .bpp = ST_OAM_4BPP,
    .shape = SPRITE_SHAPE(8x8),
    .x = 0,
    .matrixNum = 0,
    .size = SPRITE_SIZE(8x8),
    .tileNum = 0,
    .priority = 0,
    .paletteNum = 0,
    .affineParam = 0,
};

static const struct SpriteTemplate sSpriteTemplate_Hud32x16 =
{
    .tileTag = TAG_NONE,
    .paletteTag = HUD_PALETTE_TAG,
    .oam = &sOamData_Hud32x16,
    .anims = sHudAnimTable,
    .images = sHudBarImages,
    .affineAnims = gDummySpriteAffineAnimTable,
    .callback = SpriteCallbackDummy,
};

static const struct SpriteTemplate sSpriteTemplate_Hud16x16 =
{
    .tileTag = TAG_NONE,
    .paletteTag = HUD_PALETTE_TAG,
    .oam = &sOamData_Hud16x16,
    .anims = sHudAnimTable,
    .images = sHudBar16Images,
    .affineAnims = gDummySpriteAffineAnimTable,
    .callback = SpriteCallbackDummy,
};

static const struct SpriteTemplate sSpriteTemplate_HudPhone =
{
    .tileTag = TAG_NONE,
    .paletteTag = HUD_PALETTE_TAG,
    .oam = &sOamData_Hud8x8,
    .anims = sHudAnimTable,
    .images = sHudPhoneImages,
    .affineAnims = gDummySpriteAffineAnimTable,
    .callback = SpriteCallbackDummy,
};

static const struct SpriteTemplate sSpriteTemplate_HudBall =
{
    .tileTag = TAG_NONE,
    .paletteTag = HUD_PALETTE_TAG,
    .oam = &sOamData_Hud8x8,
    .anims = sHudAnimTable,
    .images = sHudBallImages,
    .affineAnims = gDummySpriteAffineAnimTable,
    .callback = SpriteCallbackDummy,
};

static const struct SpriteTemplate sSpriteTemplate_HudPill =
{
    .tileTag = TAG_NONE,
    .paletteTag = HUD_PALETTE_TAG,
    .oam = &sOamData_Hud8x8,
    .anims = sHudPillAnimTable,
    .images = sHudPillFrames,
    .affineAnims = gDummySpriteAffineAnimTable,
    .callback = SpriteCallbackDummy,
};

static const struct SpriteTemplate sSpriteTemplate_HudDigit =
{
    .tileTag = TAG_NONE,
    .paletteTag = HUD_PALETTE_TAG,
    .oam = &sOamData_Hud8x8,
    .anims = sHudDigitAnimTable,
    .images = sHudDigitFrames,
    .affineAnims = gDummySpriteAffineAnimTable,
    .callback = SpriteCallbackDummy,
};

static const struct SpritePalette sHudPalette =
{
    .data = gPokePhoneIconPal,
    .tag = HUD_PALETTE_TAG,
};

EWRAM_DATA bool8 gPokePhoneHudEnabled = TRUE; // re-initialized explicitly by Init
EWRAM_DATA bool8 gPokePhoneOwned = FALSE;

static EWRAM_DATA u8 sHudSprites[HUD_SPRITE_COUNT] = {
    SPRITE_NONE, SPRITE_NONE, SPRITE_NONE, SPRITE_NONE, SPRITE_NONE,
    SPRITE_NONE, SPRITE_NONE, SPRITE_NONE, SPRITE_NONE, SPRITE_NONE,
    SPRITE_NONE, SPRITE_NONE,
};
static EWRAM_DATA bool8 sHudBallVisible = FALSE;
static EWRAM_DATA bool8 sHudBootInitialized = FALSE;
static EWRAM_DATA bool8 sHudPillsVisible = FALSE;
static EWRAM_DATA u8 sHudPillFrame = 0xFF;
static EWRAM_DATA u8 sHudDigitFrame = 0xFF;

static void PokePhoneHud_UpdatePokePills(void);

static u8 PokePhoneHud_EnsurePalette(void)
{
    u8 paletteNum = IndexOfSpritePaletteTag(HUD_PALETTE_TAG);

    if (paletteNum != 0xFF)
        return paletteNum;

    // The engine allocator picks a free slot, honouring
    // gReservedSpritePaletteCount. Never force a bank: NPC/object-event
    // palettes use the same allocator and must stay intact.
    return LoadSpritePalette(&sHudPalette);
}

static void PokePhoneHud_FreePalette(void)
{
    FreeSpritePaletteByTag(HUD_PALETTE_TAG);
}

static bool8 PokePhoneHudSpritesAlive(void)
{
    u8 i;

    for (i = 0; i < HUD_SPRITE_COUNT; i++)
    {
        u8 spriteId = sHudSprites[i];

        if (spriteId >= MAX_SPRITES
         || !gSprites[spriteId].inUse
         || gSprites[spriteId].callback != SpriteCallbackDummy
         || gSprites[spriteId].data[7] != HUD_SPRITE_MAGIC)
            return FALSE;

        // FreeAllSpritePalettes (and other scenes) can clear our tag while
        // sprites still exist. Recreate so the tagged palette is loaded again.
        if (i == 0
         && GetSpritePaletteTagByPaletteNum(gSprites[spriteId].oam.paletteNum) != HUD_PALETTE_TAG)
            return FALSE;
    }

    return TRUE;
}

static bool8 PokePhoneHud_CreateSprite(const struct SpriteTemplate *template, s16 x, s16 y, u8 subpriority, u8 index)
{
    u8 spriteId = CreateSprite(template, x, y, subpriority);

    if (spriteId == MAX_SPRITES)
        return FALSE;

    gSprites[spriteId].data[7] = HUD_SPRITE_MAGIC;
    sHudSprites[index] = spriteId;
    return TRUE;
}

static bool8 PokePhoneHud_CreateSprites(void)
{
    u8 i;

    if (PokePhoneHud_EnsurePalette() == 0xFF)
        return FALSE;

    // 7 x 32x16, left to right. Sprite x/y are the centre of the image, so
    // y = 8 puts the 12 px bar top at 0.
    for (i = 0; i < HUD_BAR_SPRITES; i++)
    {
        if (!PokePhoneHud_CreateSprite(&sSpriteTemplate_Hud32x16, 16 + i * 32, 8, 2, i))
            goto fail;
    }

    // 1 x 16x16, right edge (224..239).
    if (!PokePhoneHud_CreateSprite(&sSpriteTemplate_Hud16x16, 232, 8, 2, HUD_SPRITE_16))
        goto fail;

    // Phone icon: left edge 2 (art starts two pixels inside the 8x8 frame).
    if (!PokePhoneHud_CreateSprite(&sSpriteTemplate_HudPhone, 6, 6, 1, HUD_SPRITE_PHONE))
        goto fail;

    // Pick indicator: left edge 14.
    if (!PokePhoneHud_CreateSprite(&sSpriteTemplate_HudBall, 18, 6, 1, HUD_SPRITE_BALL))
        goto fail;

    // PokePills pill (left edge 26) and digit (left edge 34).
    if (!PokePhoneHud_CreateSprite(&sSpriteTemplate_HudPill, 30, 6, 1, HUD_SPRITE_PILL))
        goto fail;
    if (!PokePhoneHud_CreateSprite(&sSpriteTemplate_HudDigit, 38, 6, 1, HUD_SPRITE_DIGIT))
        goto fail;

    sHudBallVisible = WildOverride_IsActive();
    gSprites[sHudSprites[HUD_SPRITE_BALL]].invisible = !sHudBallVisible;
    sHudPillsVisible = TRUE;
    sHudPillFrame = 0xFF;
    sHudDigitFrame = 0xFF;
    PokePhoneHud_UpdatePokePills();
    return TRUE;

fail:
    PokePhoneHud_Hide();
    return FALSE;
}

static void PokePhoneHud_UpdateBall(void)
{
    bool8 visible;

    if (sHudSprites[HUD_SPRITE_BALL] >= MAX_SPRITES)
        return;

    visible = WildOverride_IsActive();
    if (visible == sHudBallVisible)
        return;

    gSprites[sHudSprites[HUD_SPRITE_BALL]].invisible = !visible;
    sHudBallVisible = visible;
}

static void PokePhoneHud_UpdatePokePills(void)
{
    u8 pillId = sHudSprites[HUD_SPRITE_PILL];
    u8 digitId = sHudSprites[HUD_SPRITE_DIGIT];
    bool8 visible;
    u8 remaining, pillFrame, digitFrame;

    if (pillId >= MAX_SPRITES || digitId >= MAX_SPRITES)
        return;

    visible = gPokePillsEnabled ? TRUE : FALSE;
    if (visible != sHudPillsVisible)
    {
        gSprites[pillId].invisible = !visible;
        gSprites[digitId].invisible = !visible;
        sHudPillsVisible = visible;
    }

    if (!visible)
    {
        // Force the frames to be re-applied when the counter is shown again;
        // the remaining count may have changed while PokePills was OFF.
        sHudPillFrame = 0xFF;
        sHudDigitFrame = 0xFF;
        return;
    }

    remaining = gPokePillsRemaining;
    if (remaining > POKEPILLS_MAX)
        remaining = POKEPILLS_MAX;

    // Normal pill for 1-3, dim pill at 0; the digit frame is the count (0-3).
    pillFrame = (remaining == 0) ? 1 : 0;
    if (pillFrame != sHudPillFrame)
    {
        StartSpriteAnim(&gSprites[pillId], pillFrame);
        sHudPillFrame = pillFrame;
    }

    digitFrame = remaining;
    if (digitFrame != sHudDigitFrame)
    {
        StartSpriteAnim(&gSprites[digitId], digitFrame);
        sHudDigitFrame = digitFrame;
    }
}

static bool8 PokePhoneHud_IsWanted(void)
{
    if (!gPokePhoneHudEnabled || !gPokePhoneOwned)
        return FALSE;

    if (gPaletteFade.active)
        return FALSE;

    if (gMain.callback2 == BattleMainCB2)
        return Battle_IsWaitingForPlayerAction();

    if (gMain.callback2 != CB2_Overworld)
        return FALSE;

    if (ArePlayerFieldControlsLocked())
        return FALSE;

    if (gFieldCallback2 == FieldCB_ReturnToFieldOpenStartMenu)
        return FALSE;

    if (FindTaskIdByFunc(Task_ShowStartMenu) != TASK_NONE)
        return FALSE;

    if (IsOverworldLinkActive())
        return FALSE;

    return TRUE;
}

void PokePhoneHud_Init(void)
{
    gPokePhoneHudEnabled = TRUE;
    sHudBootInitialized = TRUE;
    gPokePhoneOwned = FlagGet(FLAG_POKEPHONE_OWNED) ? TRUE : FALSE;
    PokePhoneHud_Hide();
}

void PokePhoneHud_InitFromSave(void)
{
    // EWRAM is cleared by the reset in crt0, so a missing boot initialization
    // means this is the first field entry after power-on/soft-reset. Keep the
    // in-session options toggle on later loads.
    if (!sHudBootInitialized)
    {
        gPokePhoneHudEnabled = TRUE;
        sHudBootInitialized = TRUE;
    }

    gPokePhoneOwned = FlagGet(FLAG_POKEPHONE_OWNED) ? TRUE : FALSE;
    PokePhoneHud_Hide();
}

void PokePhoneHud_Tick(void)
{
    // Acquisition may happen mid-session (Task 3/4 or a debug flag edit).
    if (!gPokePhoneOwned && FlagGet(FLAG_POKEPHONE_OWNED))
        gPokePhoneOwned = TRUE;

    if (!PokePhoneHud_IsWanted())
    {
        PokePhoneHud_Hide();
        return;
    }

    if (!PokePhoneHudSpritesAlive())
    {
        PokePhoneHud_Hide();
        if (!PokePhoneHud_CreateSprites())
            return;
    }

    PokePhoneHud_UpdateBall();
    PokePhoneHud_UpdatePokePills();
}

void PokePhoneHud_Hide(void)
{
    u8 i;

    for (i = 0; i < HUD_SPRITE_COUNT; i++)
    {
        u8 spriteId = sHudSprites[i];

        if (spriteId < MAX_SPRITES
         && gSprites[spriteId].inUse
         && gSprites[spriteId].data[7] == HUD_SPRITE_MAGIC)
            DestroySprite(&gSprites[spriteId]);

        sHudSprites[i] = SPRITE_NONE;
    }

    PokePhoneHud_FreePalette();
    sHudBallVisible = FALSE;
    sHudPillsVisible = FALSE;
    sHudPillFrame = 0xFF;
    sHudDigitFrame = 0xFF;
}

void PokePhoneHud_RefreshPokePills(void)
{
    PokePhoneHud_UpdatePokePills();
}

void PokePhoneHud_SetEnabled(bool8 enabled)
{
    gPokePhoneHudEnabled = enabled ? TRUE : FALSE;
}

void PokePhoneHud_SetOwned(bool8 owned)
{
    gPokePhoneOwned = owned ? TRUE : FALSE;
}

bool8 PokePhoneHud_IsEnabled(void)
{
    return gPokePhoneHudEnabled;
}

bool8 PokePhoneHud_IsOwned(void)
{
    return gPokePhoneOwned;
}

bool8 PokePhoneHud_IsVisible(void)
{
    if (sHudSprites[0] >= MAX_SPRITES)
        return FALSE;

    return PokePhoneHudSpritesAlive();
}
