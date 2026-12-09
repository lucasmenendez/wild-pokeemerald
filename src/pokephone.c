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
#include "pokepicker.h"
#include "pokephone.h"
#include "pokephone_hud.h"
#include "pokephone_text.h"
#include "pokepills.h"
#include "poketutor.h"
#include "scanline_effect.h"
#include "sound.h"
#include "sprite.h"
#include "string_util.h"
#include "task.h"
#include "text.h"
#include "text_window.h"
#include "window.h"
#include "constants/rgb.h"
#include "constants/songs.h"
#include "constants/pokemon.h"

// ---------------------------------------------------------------------------
// PokePhone Home
//
// BG0      charblock 0 (PokePicker tileset), screenblock 28, 4bpp, priority 3.
//          Header rows 0-2, three 40 px app rows starting at y=24/64/104 and the
//          footer rows 18-19. Every band is tile aligned: 24 + 3 x 40 = 144, so
//          no half-tile/partial-row tiles are needed.
// BG1      charblock 2, screenblock 27, 4bpp, priority 1. Three text windows:
//          header, footer (message-box palette 15) and a transparent app-name
//          window (PokePicker palette 1, dark text index 9).
// OBJ      one 32x32 icon per visible app, palette banks 12 (Tutor), 13
//          (PokePicker), 14 (Options) and 15 (PokePills); index 0 stays
//          transparent over either row fill.
//
// The HUD is hidden before the phone opens; this scene never draws it.
// ---------------------------------------------------------------------------

#define PHONE_BG                0
#define PHONE_TEXT_BG           1
#define PHONE_BG_PALETTE        0
#define PHONE_ROW_PALETTE       1
#define PHONE_TEXT_PALETTE      15

#define PHONE_OBJ_TUTOR_BANK    12
#define PHONE_OBJ_PICKER_BANK   13
#define PHONE_OBJ_OPTIONS_BANK  14
#define PHONE_OBJ_PILLS_BANK    15
#define PHONE_OBJ_BANK_COUNT    4

#define PHONE_APP_COUNT         4
#define PHONE_VISIBLE_ROWS      3
#define PHONE_ROW_Y0            24
#define PHONE_ROW_H             40
#define PHONE_SELECTED_BORDER_TILE 256

#define PHONE_ICON_SIZE         (TILE_SIZE_4BPP * 16)

enum
{
    PHONE_WINDOW_HEADER,
    PHONE_WINDOW_FOOTER,
    PHONE_WINDOW_ROWS,
    PHONE_WINDOW_COUNT,
};

enum
{
    PHONE_APP_PICKER,
    PHONE_APP_PILLS,
    PHONE_APP_TUTOR,
    // Options is always the last Home app, no matter how many apps exist.
    // New apps go before it.
    PHONE_APP_OPTIONS,
};

enum
{
    PHONE_LAUNCH_NONE,
    PHONE_LAUNCH_FIELD,
    PHONE_LAUNCH_PICKER,
    PHONE_LAUNCH_TUTOR,
    PHONE_LAUNCH_OPTIONS,
};

// Message shown in the phone footer while the PokePills app prompt is open.
enum
{
    PHONE_PROMPT_NONE,
    PHONE_PROMPT_CONFIRM,
    PHONE_PROMPT_HEALTHY,
    PHONE_PROMPT_EMPTY,
    PHONE_PROMPT_OFF,
};

struct PokePhone
{
    u8 taskId;
    u16 *bgTilemap;
    u8 windowIds[PHONE_WINDOW_COUNT];
    u8 spriteIds[PHONE_VISIBLE_ROWS];
    u8 cursor;
    u8 scroll;
    bool8 exiting;
    u8 launch;
    u8 prompt;
    u16 savedObjPalette[PHONE_OBJ_BANK_COUNT][16];
};

EWRAM_DATA static struct PokePhone *sPhone = NULL;

// The PokePicker tileset has a surface + bottom-border tile but no selected
// variant. Build the selected row's last tile (7 selected rows + the shadow
// border row) from the decompressed tiles in VRAM. LoadBgTiles queues a DMA3
// copy that completes during VBlank, so this buffer must outlive
// Phone_DrawLayout(); a static in IWRAM keeps it stable without growing EWRAM.
static u16 sPhoneSelectedBorderTile[16];

static const u8 sPhoneObjBankOffsets[PHONE_OBJ_BANK_COUNT] =
{
    PHONE_OBJ_TUTOR_BANK,
    PHONE_OBJ_PICKER_BANK,
    PHONE_OBJ_OPTIONS_BANK,
    PHONE_OBJ_PILLS_BANK,
};

static const struct BgTemplate sPhoneBgTemplates[] =
{
    {
        .bg = PHONE_BG,
        .charBaseIndex = 0,
        .mapBaseIndex = 28,
        .screenSize = 0,
        .paletteMode = 0,
        .priority = 3,
        .baseTile = 0,
    },
    {
        .bg = PHONE_TEXT_BG,
        .charBaseIndex = 2,
        .mapBaseIndex = 27,
        .screenSize = 0,
        .paletteMode = 0,
        .priority = 1,
        .baseTile = 0,
    },
};

// Header 30x3 (90 tiles), footer 30x2 (60, base 90) and the transparent app
// name window 21x15 (315, base 150). Total 465 tiles < 512 in charblock 2.
static const struct WindowTemplate sPhoneHeaderWindow =
{
    .bg = PHONE_TEXT_BG,
    .tilemapLeft = 0,
    .tilemapTop = 0,
    .width = 30,
    .height = 3,
    .paletteNum = PHONE_TEXT_PALETTE,
    .baseBlock = 0,
};

static const struct WindowTemplate sPhoneFooterWindow =
{
    .bg = PHONE_TEXT_BG,
    .tilemapLeft = 0,
    .tilemapTop = 18,
    .width = 30,
    .height = 2,
    .paletteNum = PHONE_TEXT_PALETTE,
    .baseBlock = 90,
};

// App names start at x=64; the window begins on tile 8 and covers the three
// 40 px rows (window-local y = 12/52/92).
static const struct WindowTemplate sPhoneRowsWindow =
{
    .bg = PHONE_TEXT_BG,
    .tilemapLeft = 8,
    .tilemapTop = 3,
    .width = 21,
    .height = 15,
    .paletteNum = PHONE_ROW_PALETTE,
    .baseBlock = 150,
};

static const struct WindowTemplate sPhoneWindowTemplates[] =
{
    DUMMY_WIN_TEMPLATE,
};

static const u8 *const sPhoneAppNames[PHONE_APP_COUNT] =
{
    [PHONE_APP_PICKER]  = gText_PokePhoneAppPokePicker,
    [PHONE_APP_PILLS]   = gText_PokePhoneAppPokePills,
    [PHONE_APP_TUTOR]   = gText_PokePhoneAppTutor,
    [PHONE_APP_OPTIONS] = gText_PokePhoneAppOptions,
};

static const u8 sPhoneColorsLight[] = { TEXT_COLOR_TRANSPARENT, TEXT_COLOR_WHITE, TEXT_COLOR_DARK_GRAY };
static const u8 sPhoneColorsRow[]   = { TEXT_COLOR_TRANSPARENT, 9, TEXT_COLOR_TRANSPARENT };

static const struct OamData sPhoneIconOam =
{
    .y = 0,
    .affineMode = ST_OAM_AFFINE_OFF,
    .objMode = ST_OAM_OBJ_NORMAL,
    .mosaic = FALSE,
    .bpp = ST_OAM_4BPP,
    .shape = SPRITE_SHAPE(32x32),
    .x = 0,
    .matrixNum = 0,
    .size = SPRITE_SIZE(32x32),
    .tileNum = 0,
    .priority = 0,
    .paletteNum = 0,
    .affineParam = 0,
};

static const union AnimCmd sPhoneIconAnim[] =
{
    ANIMCMD_FRAME(0, 0),
    ANIMCMD_END,
};

static const union AnimCmd *const sPhoneIconAnims[] =
{
    sPhoneIconAnim,
};

static const struct SpriteFrameImage sPickerIconFrame = { .data = gPokePhonePickerIconTiles, .size = PHONE_ICON_SIZE };
static const struct SpriteFrameImage sOptionsIconFrame = { .data = gPokePhoneOptionsIconTiles, .size = PHONE_ICON_SIZE };
static const struct SpriteFrameImage sPillsIconFrame = { .data = gPokePhonePillsIconTiles, .size = PHONE_ICON_SIZE };
static const struct SpriteFrameImage sTutorIconFrame = { .data = gPokePhoneTutorIconTiles, .size = PHONE_ICON_SIZE };

static const struct SpriteFrameImage sPickerIconImages[]  = { sPickerIconFrame };
static const struct SpriteFrameImage sOptionsIconImages[] = { sOptionsIconFrame };
static const struct SpriteFrameImage sPillsIconImages[]   = { sPillsIconFrame };
static const struct SpriteFrameImage sTutorIconImages[]   = { sTutorIconFrame };

static const struct SpriteTemplate sPickerIconTemplate =
{
    .tileTag = TAG_NONE,
    .paletteTag = TAG_NONE,
    .oam = &sPhoneIconOam,
    .anims = sPhoneIconAnims,
    .images = sPickerIconImages,
    .affineAnims = gDummySpriteAffineAnimTable,
    .callback = SpriteCallbackDummy,
};

static const struct SpriteTemplate sOptionsIconTemplate =
{
    .tileTag = TAG_NONE,
    .paletteTag = TAG_NONE,
    .oam = &sPhoneIconOam,
    .anims = sPhoneIconAnims,
    .images = sOptionsIconImages,
    .affineAnims = gDummySpriteAffineAnimTable,
    .callback = SpriteCallbackDummy,
};

static const struct SpriteTemplate sPillsIconTemplate =
{
    .tileTag = TAG_NONE,
    .paletteTag = TAG_NONE,
    .oam = &sPhoneIconOam,
    .anims = sPhoneIconAnims,
    .images = sPillsIconImages,
    .affineAnims = gDummySpriteAffineAnimTable,
    .callback = SpriteCallbackDummy,
};

static const struct SpriteTemplate sTutorIconTemplate =
{
    .tileTag = TAG_NONE,
    .paletteTag = TAG_NONE,
    .oam = &sPhoneIconOam,
    .anims = sPhoneIconAnims,
    .images = sTutorIconImages,
    .affineAnims = gDummySpriteAffineAnimTable,
    .callback = SpriteCallbackDummy,
};

static void CB2_PokePhone(void);
static void VBlankCB_PokePhone(void);
static void Phone_AddWindows(void);
static void Phone_DrawLayout(void);
static void Phone_DrawText(void);
static void Phone_DrawFooter(void);
static void Phone_RebuildIcons(void);
static bool8 Phone_CreateIcon(u8 slot, u8 app);
static void Phone_DestroyIcons(void);
static void Phone_RestoreObjPalettes(struct PokePhone *phone);
static void Phone_SnapshotObjPalettes(struct PokePhone *phone);
static void Phone_HandleInput(void);
static void Phone_OpenPillsPrompt(void);
static void Phone_MoveCursor(s8 delta);
static void Phone_BeginExit(u8 launch);
static u16 Phone_FillTile(u8 fill);

static void Phone_SnapshotObjPalettes(struct PokePhone *phone)
{
    u8 i;

    for (i = 0; i < PHONE_OBJ_BANK_COUNT; i++)
        memcpy(phone->savedObjPalette[i], &gPlttBufferUnfaded[OBJ_PLTT_ID(sPhoneObjBankOffsets[i])], PLTT_SIZE_4BPP);
}

static void Phone_RestoreObjPalettes(struct PokePhone *phone)
{
    u8 i;

    for (i = 0; i < PHONE_OBJ_BANK_COUNT; i++)
        LoadPalette(phone->savedObjPalette[i], OBJ_PLTT_ID(sPhoneObjBankOffsets[i]), PLTT_SIZE_4BPP);
}

static void Phone_FillBg(u16 tile, u8 x, u8 y, u8 width, u8 height)
{
    FillBgTilemapBufferRect(PHONE_BG, tile, x, y, width, height, PHONE_BG_PALETTE);
}

static u16 Phone_FillTile(u8 fill)
{
    switch (fill)
    {
    case 4:
        return POKE_PICKER_TILE_SELECTED;
    case 1:
        return POKE_PICKER_TILE_SURFACE;
    default:
        return POKE_PICKER_TILE_GRID;
    }
}

// Compose the selected row's last tile: 7 selected rows + the shadow row from
// the surface border tile. Both source tiles are already decompressed in VRAM.
static void Phone_BuildSelectedBorderTile(void)
{
    const u16 *selected = (const u16 *)((const u8 *)VRAM + POKE_PICKER_TILE_SELECTED * TILE_SIZE_4BPP);
    const u16 *border = (const u16 *)((const u8 *)VRAM + POKE_PICKER_TILE_BORDER_BOTTOM * TILE_SIZE_4BPP);
    u8 i;

    for (i = 0; i < 14; i++)
        sPhoneSelectedBorderTile[i] = selected[i];
    for (i = 0; i < 2; i++)
        sPhoneSelectedBorderTile[14 + i] = border[14 + i];

    LoadBgTiles(PHONE_BG, sPhoneSelectedBorderTile, sizeof(sPhoneSelectedBorderTile), PHONE_SELECTED_BORDER_TILE);
}

static void Phone_DrawLayout(void)
{
    u8 fills[PHONE_VISIBLE_ROWS] = {0, 0, 0};
    u8 i;

    for (i = 0; i < PHONE_VISIBLE_ROWS; i++)
    {
        u16 app = sPhone->scroll + i;

        if (app < PHONE_APP_COUNT)
            fills[i] = (app == sPhone->cursor) ? 4 : 1;
    }

    Phone_BuildSelectedBorderTile();

    Phone_FillBg(POKE_PICKER_TILE_GRID, 0, 0, 30, 20);
    Phone_FillBg(POKE_PICKER_TILE_HEADER, 0, 0, 30, 2);
    Phone_FillBg(POKE_PICKER_TILE_HEADER_ACCENT, 0, 2, 30, 1);
    Phone_FillBg(POKE_PICKER_TILE_HEADER, 0, 18, 30, 2);

    for (i = 0; i < PHONE_VISIBLE_ROWS; i++)
    {
        u8 rowTileY = (PHONE_ROW_Y0 + i * PHONE_ROW_H) / 8;
        u16 app = sPhone->scroll + i;

        if (app < PHONE_APP_COUNT)
        {
            u16 border = (fills[i] == 4) ? PHONE_SELECTED_BORDER_TILE : POKE_PICKER_TILE_BORDER_BOTTOM;

            Phone_FillBg(Phone_FillTile(fills[i]), 1, rowTileY, 28, 4);
            Phone_FillBg(border, 1, rowTileY + 4, 28, 1);
        }
        else
        {
            Phone_FillBg(POKE_PICKER_TILE_GRID, 1, rowTileY, 28, 5);
        }
    }

    if (PHONE_APP_COUNT > 0)
    {
        u8 slot = sPhone->cursor - sPhone->scroll;
        u8 cursorTileY = (PHONE_ROW_Y0 + slot * PHONE_ROW_H + 16) / 8;

        Phone_FillBg(POKE_PICKER_TILE_CURSOR_SELECTED, 1, cursorTileY, 1, 1);
    }

    CopyBgTilemapBufferToVram(PHONE_BG);
}

static void Phone_Print(u8 windowId, const u8 *text, u8 x, u8 y, const u8 *colors)
{
    AddTextPrinterParameterized4(windowId, FONT_NORMAL, x, y, 0, 0, colors, TEXT_SKIP_DRAW, text);
}

static const u8 *Phone_PromptText(void)
{
    switch (sPhone->prompt)
    {
    case PHONE_PROMPT_CONFIRM: return gText_PokePillsHomeConfirm;
    case PHONE_PROMPT_HEALTHY: return gText_PokePillsHomeHealthy;
    case PHONE_PROMPT_EMPTY:   return gText_PokePillsHomeEmpty;
    case PHONE_PROMPT_OFF:     return gText_PokePillsHomeOff;
    default:                   return NULL;
    }
}

// The footer window doubles as the phone's message window: navigation hints
// normally, the PokePills prompt while it is open. It uses the message-box
// palette (15) and stays inside the Home, so the phone never closes for it.
static void Phone_DrawFooter(void)
{
    u8 windowId = sPhone->windowIds[PHONE_WINDOW_FOOTER];
    const u8 *prompt = Phone_PromptText();
    u8 x;

    FillWindowPixelBuffer(windowId, PIXEL_FILL(0));

    if (prompt != NULL)
    {
        s16 width;

        StringExpandPlaceholders(gStringVar4, prompt);
        width = GetStringWidth(FONT_NORMAL, gStringVar4, 0);
        x = (width < 240) ? (240 - width) / 2 : 0;
        Phone_Print(windowId, gStringVar4, x, 0, sPhoneColorsLight);
    }
    else
    {
        StringExpandPlaceholders(gStringVar4, gText_PokePhoneFooterOpen);
        Phone_Print(windowId, gStringVar4, 8, 0, sPhoneColorsLight);

        StringExpandPlaceholders(gStringVar4, gText_PokePhoneFooterClose);
        x = 232 - GetStringWidth(FONT_NORMAL, gStringVar4, 0);
        Phone_Print(windowId, gStringVar4, x, 0, sPhoneColorsLight);
    }

    CopyWindowToVram(windowId, COPYWIN_FULL);
}

static void Phone_DrawText(void)
{
    u8 i;

    if (sPhone->windowIds[PHONE_WINDOW_HEADER] != WINDOW_NONE)
    {
        u8 windowId = sPhone->windowIds[PHONE_WINDOW_HEADER];

        FillWindowPixelBuffer(windowId, PIXEL_FILL(0));
        Phone_Print(windowId, gText_PokePhoneTitle, 8, 4, sPhoneColorsLight);
        CopyWindowToVram(windowId, COPYWIN_FULL);
    }

    if (sPhone->windowIds[PHONE_WINDOW_FOOTER] != WINDOW_NONE)
        Phone_DrawFooter();

    if (sPhone->windowIds[PHONE_WINDOW_ROWS] != WINDOW_NONE)
    {
        u8 windowId = sPhone->windowIds[PHONE_WINDOW_ROWS];

        FillWindowPixelBuffer(windowId, PIXEL_FILL(0));
        for (i = 0; i < PHONE_VISIBLE_ROWS; i++)
        {
            u16 app = sPhone->scroll + i;

            if (app < PHONE_APP_COUNT)
                Phone_Print(windowId, sPhoneAppNames[app], 0, 12 + i * PHONE_ROW_H, sPhoneColorsRow);
        }
        CopyWindowToVram(windowId, COPYWIN_FULL);
    }
}

static void Phone_DestroyIcons(void)
{
    u8 i;

    for (i = 0; i < PHONE_VISIBLE_ROWS; i++)
    {
        u8 spriteId = sPhone->spriteIds[i];

        if (spriteId < MAX_SPRITES && gSprites[spriteId].inUse)
            DestroySprite(&gSprites[spriteId]);
        sPhone->spriteIds[i] = SPRITE_NONE;
    }
}

static bool8 Phone_CreateIcon(u8 slot, u8 app)
{
    const struct SpriteTemplate *template;
    u8 paletteNum;
    u8 spriteId;

    switch (app)
    {
    case PHONE_APP_PICKER:
    default:
        template = &sPickerIconTemplate;
        paletteNum = PHONE_OBJ_PICKER_BANK;
        break;
    case PHONE_APP_OPTIONS:
        template = &sOptionsIconTemplate;
        paletteNum = PHONE_OBJ_OPTIONS_BANK;
        break;
    case PHONE_APP_PILLS:
        template = &sPillsIconTemplate;
        paletteNum = PHONE_OBJ_PILLS_BANK;
        break;
    case PHONE_APP_TUTOR:
        template = &sTutorIconTemplate;
        paletteNum = PHONE_OBJ_TUTOR_BANK;
        break;
    }

    // x/y are the sprite centre: icon left edge 24, top row + 4.
    spriteId = CreateSprite(template, 40, PHONE_ROW_Y0 + slot * PHONE_ROW_H + 20, 0);
    if (spriteId == MAX_SPRITES)
        return FALSE;

    gSprites[spriteId].oam.paletteNum = paletteNum;
    sPhone->spriteIds[slot] = spriteId;
    return TRUE;
}

static void Phone_RebuildIcons(void)
{
    u8 i;

    Phone_DestroyIcons();
    for (i = 0; i < PHONE_VISIBLE_ROWS; i++)
    {
        u16 app = sPhone->scroll + i;

        if (app < PHONE_APP_COUNT)
            Phone_CreateIcon(i, app);
    }
}

static void Phone_AddWindows(void)
{
    sPhone->windowIds[PHONE_WINDOW_HEADER] = AddWindow(&sPhoneHeaderWindow);
    sPhone->windowIds[PHONE_WINDOW_FOOTER] = AddWindow(&sPhoneFooterWindow);
    sPhone->windowIds[PHONE_WINDOW_ROWS] = AddWindow(&sPhoneRowsWindow);

    if (sPhone->windowIds[PHONE_WINDOW_HEADER] != WINDOW_NONE)
        PutWindowTilemap(sPhone->windowIds[PHONE_WINDOW_HEADER]);
    if (sPhone->windowIds[PHONE_WINDOW_FOOTER] != WINDOW_NONE)
        PutWindowTilemap(sPhone->windowIds[PHONE_WINDOW_FOOTER]);
    if (sPhone->windowIds[PHONE_WINDOW_ROWS] != WINDOW_NONE)
        PutWindowTilemap(sPhone->windowIds[PHONE_WINDOW_ROWS]);
}

static void Phone_MoveCursor(s8 delta)
{
    s8 next = (s8)sPhone->cursor + delta;

    if (next < 0 || next >= PHONE_APP_COUNT)
        return;

    if (next == sPhone->cursor)
        return;

    sPhone->cursor = next;
    if (sPhone->cursor < sPhone->scroll)
        sPhone->scroll = sPhone->cursor;
    else if (sPhone->cursor >= sPhone->scroll + PHONE_VISIBLE_ROWS)
        sPhone->scroll = sPhone->cursor - (PHONE_VISIBLE_ROWS - 1);

    PlaySE(SE_SELECT);
    Phone_RebuildIcons();
    Phone_DrawLayout();
    Phone_DrawText();
}

// A on the PokePills app opens a prompt in the Home message window. The Home
// stays open; the state gate here mirrors the defensive check in TryUse.
static void Phone_OpenPillsPrompt(void)
{
    if (!PokePills_IsEnabled())
        sPhone->prompt = PHONE_PROMPT_OFF;
    else if (PokePills_GetRemaining() == 0)
        sPhone->prompt = PHONE_PROMPT_EMPTY;
    else if (PokePills_IsPartyHealthy())
        sPhone->prompt = PHONE_PROMPT_HEALTHY;
    else
        sPhone->prompt = PHONE_PROMPT_CONFIRM;

    Phone_DrawFooter();
}

static void Phone_HandleInput(void)
{
    if (sPhone->prompt != PHONE_PROMPT_NONE)
    {
        // While the PokePills prompt is open, A/B belong to the prompt. B closes
        // it and keeps the Home open; it never falls through to the phone exit.
        if (JOY_NEW(A_BUTTON | B_BUTTON))
        {
            if (sPhone->prompt == PHONE_PROMPT_CONFIRM && JOY_NEW(A_BUTTON))
                PokePills_TryUse();

            sPhone->prompt = PHONE_PROMPT_NONE;
            PlaySE(SE_SELECT);
            Phone_DrawFooter();
        }
        return;
    }

    if (JOY_NEW(DPAD_UP))
    {
        Phone_MoveCursor(-1);
    }
    else if (JOY_NEW(DPAD_DOWN))
    {
        Phone_MoveCursor(1);
    }
    else if (JOY_NEW(L_BUTTON | R_BUTTON))
    {
        if (PHONE_APP_COUNT > PHONE_VISIBLE_ROWS)
        {
            s8 delta = JOY_NEW(R_BUTTON) ? PHONE_VISIBLE_ROWS : -PHONE_VISIBLE_ROWS;
            s16 scroll = (s16)sPhone->scroll + delta;

            if (scroll < 0)
                scroll = 0;
            if (scroll > PHONE_APP_COUNT - PHONE_VISIBLE_ROWS)
                scroll = PHONE_APP_COUNT - PHONE_VISIBLE_ROWS;
            if (scroll != sPhone->scroll)
            {
                sPhone->scroll = scroll;
                if (sPhone->cursor < sPhone->scroll)
                    sPhone->cursor = sPhone->scroll;
                if (sPhone->cursor >= sPhone->scroll + PHONE_VISIBLE_ROWS)
                    sPhone->cursor = sPhone->scroll + PHONE_VISIBLE_ROWS - 1;
                PlaySE(SE_SELECT);
                Phone_RebuildIcons();
                Phone_DrawLayout();
                Phone_DrawText();
            }
        }
    }
    else if (JOY_NEW(A_BUTTON))
    {
        PlaySE(SE_SELECT);
        switch (sPhone->cursor)
        {
        case PHONE_APP_PICKER:
            Phone_BeginExit(PHONE_LAUNCH_PICKER);
            break;
        case PHONE_APP_PILLS:
            Phone_OpenPillsPrompt();
            break;
        case PHONE_APP_TUTOR:
            Phone_BeginExit(PHONE_LAUNCH_TUTOR);
            break;
        case PHONE_APP_OPTIONS:
        default:
            Phone_BeginExit(PHONE_LAUNCH_OPTIONS);
            break;
        }
    }
    else if (JOY_NEW(B_BUTTON | START_BUTTON))
    {
        PlaySE(SE_SELECT);
        Phone_BeginExit(PHONE_LAUNCH_FIELD);
    }
}

static void Phone_BeginExit(u8 launch)
{
    if (sPhone->exiting)
        return;

    sPhone->exiting = TRUE;
    sPhone->launch = launch;
    BeginNormalPaletteFade(PALETTES_ALL, 0, 0, 16, RGB_BLACK);
}

void PokePhone_ExitToField(void)
{
    if (sPhone != NULL)
        Phone_BeginExit(PHONE_LAUNCH_FIELD);
}

void PokePhone_Cleanup(void)
{
    struct PokePhone *phone = sPhone;
    u8 i;

    if (phone == NULL)
        return;

    DeactivateAllTextPrinters();
    Phone_DestroyIcons();
    sPhone = NULL;

    for (i = 0; i < PHONE_WINDOW_COUNT; i++)
    {
        if (phone->windowIds[i] != WINDOW_NONE)
        {
            RemoveWindow(phone->windowIds[i]);
            phone->windowIds[i] = WINDOW_NONE;
        }
    }

    Phone_RestoreObjPalettes(phone);

    if (phone->bgTilemap != NULL)
    {
        UnsetBgTilemapBuffer(PHONE_BG);
        Free(phone->bgTilemap);
    }

    UnsetBgTilemapBuffer(PHONE_TEXT_BG);
    Free(phone);
}

static void CB2_PokePhone(void)
{
    RunTasks();
    AnimateSprites();
    BuildOamBuffer();
    UpdatePaletteFade();
}

static void VBlankCB_PokePhone(void)
{
    LoadOam();
    ProcessSpriteCopyRequests();
    TransferPlttBuffer();
}

void Task_PokePhone(u8 taskId)
{
    struct PokePhone *phone = sPhone;

    if (phone == NULL)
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
        if (phone->exiting)
        {
            if (!gPaletteFade.active)
            {
                u8 launch = phone->launch;

                PokePhoneHud_Hide();
                PokePhone_Cleanup();
                DestroyTask(taskId);

                switch (launch)
                {
                case PHONE_LAUNCH_PICKER:
                    PokePicker_SetReturnTarget(POKE_PICKER_RETURN_PHONE);
                    SetMainCallback2(CB2_OpenPokePicker);
                    break;
                case PHONE_LAUNCH_TUTOR:
                    PokeTutor_SetReturnTarget(POKE_TUTOR_RETURN_PHONE);
                    SetMainCallback2(CB2_OpenPokeTutor);
                    break;
                case PHONE_LAUNCH_OPTIONS:
                    gMain.savedCallback = CB2_OpenPokePhone;
                    SetMainCallback2(CB2_OpenPokePhoneOptions);
                    break;
                case PHONE_LAUNCH_FIELD:
                default:
                    SetMainCallback2(CB2_ReturnToField);
                    break;
                }
            }
            break;
        }

        Phone_HandleInput();
        break;
    }
}

void CB2_OpenPokePhone(void)
{
    u8 i;

    switch (gMain.state)
    {
    case 0:
    default:
        sPhone = AllocZeroed(sizeof(struct PokePhone));
        if (sPhone == NULL)
        {
            SetMainCallback2(CB2_ReturnToField);
            break;
        }

        for (i = 0; i < PHONE_WINDOW_COUNT; i++)
            sPhone->windowIds[i] = WINDOW_NONE;
        for (i = 0; i < PHONE_VISIBLE_ROWS; i++)
            sPhone->spriteIds[i] = SPRITE_NONE;

        // Snapshot banks 12-15 before the PLTT clear so the field keeps them
        // intact when the phone closes.
        Phone_SnapshotObjPalettes(sPhone);
        sPhone->scroll = 0;
        sPhone->cursor = 0;
        sPhone->launch = PHONE_LAUNCH_NONE;
        sPhone->prompt = PHONE_PROMPT_NONE;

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
        gMain.state++;
        break;
    case 2:
        sPhone->bgTilemap = AllocZeroed(BG_SCREEN_SIZE);
        if (sPhone->bgTilemap == NULL)
        {
            PokePhone_Cleanup();
            SetMainCallback2(CB2_ReturnToField);
            break;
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
        InitBgsFromTemplates(0, sPhoneBgTemplates, ARRAY_COUNT(sPhoneBgTemplates));
        // The START menu leaves a non-zero BG1 scroll behind. Reset both
        // layers here so the header and app labels are drawn at y=0.
        ChangeBgX(PHONE_BG, 0, BG_COORD_SET);
        ChangeBgY(PHONE_BG, 0, BG_COORD_SET);
        ChangeBgX(PHONE_TEXT_BG, 0, BG_COORD_SET);
        ChangeBgY(PHONE_TEXT_BG, 0, BG_COORD_SET);
        SetBgTilemapBuffer(PHONE_BG, sPhone->bgTilemap);

        LZ77UnCompVram(gPokePickerTiles, (void *)VRAM);
        LoadPalette(gPokePickerPal, BG_PLTT_ID(PHONE_BG_PALETTE), PLTT_SIZE_4BPP);
        LoadPalette(gPokePickerPal, BG_PLTT_ID(PHONE_ROW_PALETTE), PLTT_SIZE_4BPP);
        LoadPalette(GetOverworldTextboxPalettePtr(), BG_PLTT_ID(PHONE_TEXT_PALETTE), PLTT_SIZE_4BPP);

        LoadPalette(gPokePhonePickerIconPal, OBJ_PLTT_ID(PHONE_OBJ_PICKER_BANK), PLTT_SIZE_4BPP);
        LoadPalette(gPokePhoneOptionsIconPal, OBJ_PLTT_ID(PHONE_OBJ_OPTIONS_BANK), PLTT_SIZE_4BPP);
        LoadPalette(gPokePhonePillsIconPal, OBJ_PLTT_ID(PHONE_OBJ_PILLS_BANK), PLTT_SIZE_4BPP);
        LoadPalette(gPokePhoneTutorIconPal, OBJ_PLTT_ID(PHONE_OBJ_TUTOR_BANK), PLTT_SIZE_4BPP);

        if (!InitWindows(sPhoneWindowTemplates))
        {
            PokePhone_Cleanup();
            SetMainCallback2(CB2_ReturnToField);
            break;
        }

        Phone_AddWindows();
        if (sPhone->windowIds[PHONE_WINDOW_HEADER] == WINDOW_NONE
         || sPhone->windowIds[PHONE_WINDOW_FOOTER] == WINDOW_NONE
         || sPhone->windowIds[PHONE_WINDOW_ROWS] == WINDOW_NONE)
        {
            PokePhone_Cleanup();
            SetMainCallback2(CB2_ReturnToField);
            break;
        }

        Phone_DrawLayout();
        Phone_DrawText();
        Phone_RebuildIcons();

        ShowBg(PHONE_BG);
        ShowBg(PHONE_TEXT_BG);
        sPhone->taskId = CreateTask(Task_PokePhone, 0);
        gMain.state++;
        break;
    case 3:
        EnableInterrupts(1);
        SetVBlankCallback(VBlankCB_PokePhone);
        SetMainCallback2(CB2_PokePhone);
        break;
    }
}
