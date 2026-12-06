#include "global.h"
#include "constants/pokemon.h"
#include "battle_main.h"
#include "constants/pokedex.h"
#include "constants/rgb.h"
#include "constants/songs.h"
#include "constants/species.h"
#include "data.h"
#include "event_object_movement.h"
#include "malloc.h"
#include "main.h"
#include "map_name_popup.h"
#include "menu.h"
#include "palette.h"
#include "pokedex.h"
#include "pokemon.h"
#include "script.h"
#include "sound.h"
#include "sprite.h"
#include "string_util.h"
#include "task.h"
#include "text.h"
#include "trainer_pokemon_sprites.h"
#include "wild_override.h"
#include "pokepicker.h"
#include "pokepicker_text.h"
#include "window.h"

// Screens of the PokePicker overlay menu
enum PokePickerScreen
{
    POKE_PICKER_CONFIG,
    POKE_PICKER_SPECIES,
    POKE_PICKER_JUMP,
    POKE_PICKER_ACTIVE,
    POKE_PICKER_CONFIRM_DEACTIVATE,
    POKE_PICKER_WARNING,
    POKE_PICKER_MESSAGE,
};

// Rows of the configuration screen
enum
{
    POKE_PICKER_ROW_SPECIES,
    POKE_PICKER_ROW_LEVEL,
    POKE_PICKER_ROW_MODE,
    POKE_PICKER_ROW_SHINY,
    POKE_PICKER_ROW_ACTIVATE,
    POKE_PICKER_ROW_CLEAR,
    POKE_PICKER_ROW_COUNT,
};

#define POKE_PICKER_SPECIES_ROWS       6

#define POKE_PICKER_STATUS_Y           8
#define POKE_PICKER_ROW_Y(i)           (24 + (i) * 16)
#define POKE_PICKER_CURSOR_X           8
#define POKE_PICKER_LABEL_X            16
#define POKE_PICKER_VALUE_X            112

#define POKE_PICKER_SPECIES_HEADER_Y   8
#define POKE_PICKER_SPECIES_CURSOR_X   12
#define POKE_PICKER_SPECIES_NUMBER_X   24
#define POKE_PICKER_SPECIES_NAME_X     48
#define POKE_PICKER_SPECIES_INFO_X     132
#define POKE_PICKER_SPECIES_NAME_Y     80
#define POKE_PICKER_SPECIES_TYPE1_Y    96
#define POKE_PICKER_SPECIES_TYPE2_Y    112

#define POKE_PICKER_JUMP_TITLE_Y       8
#define POKE_PICKER_JUMP_DIGITS_Y      40
#define POKE_PICKER_JUMP_DIGIT_X       88
#define POKE_PICKER_JUMP_DIGIT_SPACING 24
#define POKE_PICKER_JUMP_CURSOR_Y      60
#define POKE_PICKER_JUMP_NAME_X        8
#define POKE_PICKER_JUMP_NAME_Y        80
#define POKE_PICKER_JUMP_HINT_X        8
#define POKE_PICKER_JUMP_HINT_Y        104
#define POKE_PICKER_JUMP_DIGITS        3

#define POKE_PICKER_QUESTION_X         8
#define POKE_PICKER_QUESTION_Y         8
#define POKE_PICKER_CONFIRM_Y          72
#define POKE_PICKER_CONFIRM_YES_X      56
#define POKE_PICKER_CONFIRM_NO_X       112
#define POKE_PICKER_CONFIRM_CURSOR_YES 48
#define POKE_PICKER_CONFIRM_CURSOR_NO  104

#define POKE_PICKER_MESSAGE_X          8
#define POKE_PICKER_MESSAGE_Y          8

#define POKE_PICKER_PREVIEW_X          160
#define POKE_PICKER_PREVIEW_Y          40
#define POKE_PICKER_PREVIEW_NONE       0xFFFF

// Where a message screen returns to when the player presses A or B
#define POKE_PICKER_RETURN_CONFIG      0
#define POKE_PICKER_RETURN_CLOSE       1
#define POKE_PICKER_RETURN_JUMP        2

struct PokePickerMenu
{
    u8 taskId;
    u8 windowId;
    u8 screen;
    u8 cursor;          // configuration row
    u16 speciesScroll;  // first visible species of the valid national dex list
    u8 speciesRow;      // selected row inside the visible window, 0..5
    u8 pageWrapLatch;   // 1 = held left wrapped, 2 = held right wrapped
    u8 confirmChoice;   // 0 = NO, 1 = YES
    u8 messageReturn;   // POKE_PICKER_RETURN_*
    u8 jumpDigits[3];   // numeric jump input, 0..9 each
    u8 jumpPos;         // 0 = hundreds, 1 = tens, 2 = units
    bool8 needsRedraw;
    u16 species;        // internal species id
    u8 level;           // WILD_OVERRIDE_NATURAL_LEVEL or 1-100
    u8 mode;            // WILD_OVERRIDE_ONCE / WILD_OVERRIDE_PERSISTENT
    u8 shiny;           // WILD_OVERRIDE_SHINY_NATURAL / WILD_OVERRIDE_SHINY_FORCED
    u8 type1;
    u8 type2;
    u16 previewSpriteId;
    const u8 *messageText;
    u16 *natNums;           // valid national dex numbers of the 001-386 list
    u16 speciesCount;
    u16 savedObjPalette[16]; // OBJ palette 0, used by the mon preview sprite
};

static const struct WindowTemplate sPokePickerWindowTemplate =
{
    .bg = 0,
    .tilemapLeft = 1,
    .tilemapTop = 1,
    .width = 28,
    .height = 18,
    .paletteNum = 15,
    .baseBlock = 1,
};

EWRAM_DATA static struct PokePickerMenu *sPokePickerMenu = NULL;
EWRAM_DATA static bool8 sPokePickerWarningShown = FALSE;

static void Task_PokePicker(u8 taskId);
static void DrawPokePickerMenu(struct PokePickerMenu *menu);
static void DrawConfigScreen(struct PokePickerMenu *menu);
static void DrawSpeciesScreen(struct PokePickerMenu *menu);
static void DrawJumpScreen(struct PokePickerMenu *menu);
static void DrawConfirmScreen(struct PokePickerMenu *menu, const u8 *question);
static void DrawMessageScreen(struct PokePickerMenu *menu);
static void HandleConfigInput(struct PokePickerMenu *menu);
static void HandleSpeciesInput(struct PokePickerMenu *menu);
static void HandleJumpInput(struct PokePickerMenu *menu);
static void HandleConfirmInput(struct PokePickerMenu *menu);
static void HandleMessageInput(struct PokePickerMenu *menu);
static void AttemptActivate(struct PokePickerMenu *menu);
static void OpenSpeciesScreen(struct PokePickerMenu *menu);
static void OpenJumpScreen(struct PokePickerMenu *menu);
static void ConfirmJump(struct PokePickerMenu *menu);
static void MoveSpeciesCursor(struct PokePickerMenu *menu, s8 delta);
static void PageSpeciesList(struct PokePickerMenu *menu, s8 pages);
static u16 GetVisibleSpeciesNatNum(struct PokePickerMenu *menu);
static u16 GetJumpNatNum(struct PokePickerMenu *menu);
static bool8 IsJumpNatNumValid(struct PokePickerMenu *menu, u16 natNum);
static void BuildSpeciesList(struct PokePickerMenu *menu);
static u16 GetNatNumFromIndex(struct PokePickerMenu *menu, u16 index);
static u16 GetIndexFromSpecies(struct PokePickerMenu *menu, u16 species);
static void UpdatePreview(struct PokePickerMenu *menu);
static void DestroyPreview(struct PokePickerMenu *menu);

static void PrintText(u8 windowId, const u8 *text, u8 x, u8 y)
{
    AddTextPrinterParameterized(windowId, FONT_NORMAL, text, x, y, TEXT_SKIP_DRAW, NULL);
}

static void PrintSmallText(u8 windowId, const u8 *text, u8 x, u8 y)
{
    AddTextPrinterParameterized(windowId, FONT_SMALL, text, x, y, TEXT_SKIP_DRAW, NULL);
}

// The 001-386 list skips national dex numbers without a valid species.
// The mapping is cached in the menu state so navigation never walks the
// whole species table again.
static void BuildSpeciesList(struct PokePickerMenu *menu)
{
    u16 natNum;
    u16 count = 0;

    menu->speciesCount = 0;
    if (menu->natNums == NULL)
        return;

    for (natNum = 1; natNum <= WILD_OVERRIDE_MAX_NATIONAL_DEX; natNum++)
    {
        if (NationalPokedexNumToSpecies(natNum) != SPECIES_NONE)
            menu->natNums[count++] = natNum;
    }

    menu->speciesCount = count;
}

static u16 GetNatNumFromIndex(struct PokePickerMenu *menu, u16 index)
{
    if (menu->natNums == NULL || index >= menu->speciesCount)
        return NATIONAL_DEX_BULBASAUR;

    return menu->natNums[index];
}

static u16 GetIndexFromSpecies(struct PokePickerMenu *menu, u16 species)
{
    u16 natNum = SpeciesToNationalPokedexNum(species);
    u16 i;

    if (natNum == 0 || menu->natNums == NULL)
        return 0;

    for (i = 0; i < menu->speciesCount; i++)
    {
        if (menu->natNums[i] == natNum)
            return i;
    }

    return 0;
}

static u16 GetVisibleSpeciesNatNum(struct PokePickerMenu *menu)
{
    return GetNatNumFromIndex(menu, menu->speciesScroll + menu->speciesRow);
}

static u16 GetJumpNatNum(struct PokePickerMenu *menu)
{
    return menu->jumpDigits[0] * 100 + menu->jumpDigits[1] * 10 + menu->jumpDigits[2];
}

static bool8 IsJumpNatNumValid(struct PokePickerMenu *menu, u16 natNum)
{
    u16 i;

    if (natNum == 0 || natNum > WILD_OVERRIDE_MAX_NATIONAL_DEX)
        return FALSE;

    if (NationalPokedexNumToSpecies(natNum) == SPECIES_NONE)
        return FALSE;

    if (menu->natNums == NULL)
        return FALSE;

    for (i = 0; i < menu->speciesCount; i++)
    {
        if (menu->natNums[i] == natNum)
            return TRUE;
    }

    return FALSE;
}

static void DestroyPreview(struct PokePickerMenu *menu)
{
    if (menu->previewSpriteId != POKE_PICKER_PREVIEW_NONE)
    {
        FreeAndDestroyMonPicSprite(menu->previewSpriteId);
        menu->previewSpriteId = POKE_PICKER_PREVIEW_NONE;
    }
}

static void UpdatePreview(struct PokePickerMenu *menu)
{
    u16 natNum = GetVisibleSpeciesNatNum(menu);
    u16 species = NationalPokedexNumToSpecies(natNum);

    DestroyPreview(menu);
    menu->type1 = TYPE_NORMAL;
    menu->type2 = TYPE_NORMAL;

    if (species == SPECIES_NONE || species == SPECIES_EGG)
        return;

    menu->type1 = GetTypeBySpecies(species, 0);
    menu->type2 = GetTypeBySpecies(species, 1);
    if (menu->type1 >= NUMBER_OF_MON_TYPES)
        menu->type1 = TYPE_NORMAL;
    if (menu->type2 >= NUMBER_OF_MON_TYPES)
        menu->type2 = menu->type1;

    // The preview always occupies OBJ palette 0. HideStartMenuWindow/ClearStdWindow
    // do not touch it, so the palette is restored when the overlay closes.
    if (menu->shiny == WILD_OVERRIDE_SHINY_FORCED)
        menu->previewSpriteId = CreateMonPicSprite_HandleDeoxys(species, 0, 0, TRUE, POKE_PICKER_PREVIEW_X, POKE_PICKER_PREVIEW_Y, 0, TAG_NONE);
    else
        menu->previewSpriteId = CreateMonSpriteFromNationalDexNumber(natNum, POKE_PICKER_PREVIEW_X, POKE_PICKER_PREVIEW_Y, 0);
}

static void DrawPokePickerMenu(struct PokePickerMenu *menu)
{
    FillWindowPixelBuffer(menu->windowId, PIXEL_FILL(1));

    switch (menu->screen)
    {
    case POKE_PICKER_SPECIES:
        DrawSpeciesScreen(menu);
        break;
    case POKE_PICKER_JUMP:
        DrawJumpScreen(menu);
        break;
    case POKE_PICKER_CONFIRM_DEACTIVATE:
        DrawConfirmScreen(menu, gText_PokePickerClearQuestion);
        break;
    case POKE_PICKER_WARNING:
        DrawConfirmScreen(menu, gText_PokePickerWarning);
        break;
    case POKE_PICKER_MESSAGE:
        DrawMessageScreen(menu);
        break;
    case POKE_PICKER_CONFIG:
    default:
        DrawConfigScreen(menu);
        break;
    }

    CopyWindowToVram(menu->windowId, COPYWIN_FULL);
}

static void DrawConfigScreen(struct PokePickerMenu *menu)
{
    const u8 *labels[POKE_PICKER_ROW_COUNT] =
    {
        gText_PokePickerSpecies,
        gText_PokePickerLevel,
        gText_PokePickerMode,
        gText_PokePickerShiny,
        gText_PokePickerActivate,
        gText_PokePickerClear,
    };
    u8 i;

    if (WildOverride_IsActive())
        PrintText(menu->windowId, gText_PokePickerPinActive, POKE_PICKER_LABEL_X, POKE_PICKER_STATUS_Y);
    else
        PrintText(menu->windowId, gText_PokePickerNoPin, POKE_PICKER_LABEL_X, POKE_PICKER_STATUS_Y);

    for (i = 0; i < POKE_PICKER_ROW_COUNT; i++)
    {
        u8 y = POKE_PICKER_ROW_Y(i);

        PrintText(menu->windowId, labels[i], POKE_PICKER_LABEL_X, y);

        if (i == menu->cursor)
            PrintText(menu->windowId, gText_PokePickerCursor, POKE_PICKER_CURSOR_X, y);

        switch (i)
        {
        case POKE_PICKER_ROW_SPECIES:
            PrintText(menu->windowId, gSpeciesNames[menu->species], POKE_PICKER_VALUE_X, y);
            break;
        case POKE_PICKER_ROW_LEVEL:
            if (menu->level == WILD_OVERRIDE_NATURAL_LEVEL)
            {
                PrintText(menu->windowId, gText_PokePickerNatural, POKE_PICKER_VALUE_X, y);
            }
            else
            {
                ConvertIntToDecimalStringN(gStringVar1, menu->level, STR_CONV_MODE_LEFT_ALIGN, 3);
                PrintText(menu->windowId, gStringVar1, POKE_PICKER_VALUE_X, y);
            }
            break;
        case POKE_PICKER_ROW_MODE:
            if (menu->mode == WILD_OVERRIDE_PERSISTENT)
                PrintText(menu->windowId, gText_PokePickerPersistent, POKE_PICKER_VALUE_X, y);
            else
                PrintText(menu->windowId, gText_PokePickerOnce, POKE_PICKER_VALUE_X, y);
            break;
        case POKE_PICKER_ROW_SHINY:
            if (menu->shiny == WILD_OVERRIDE_SHINY_FORCED)
                PrintText(menu->windowId, gText_PokePickerForced, POKE_PICKER_VALUE_X, y);
            else
                PrintText(menu->windowId, gText_PokePickerNatural, POKE_PICKER_VALUE_X, y);
            break;
        }
    }
}

static void DrawSpeciesScreen(struct PokePickerMenu *menu)
{
    u16 total = menu->speciesCount;
    u16 natNum;
    u16 species;
    u8 i;

    PrintText(menu->windowId, gText_PokePickerSpecies, POKE_PICKER_LABEL_X, POKE_PICKER_SPECIES_HEADER_Y);

    for (i = 0; i < POKE_PICKER_SPECIES_ROWS; i++)
    {
        u8 y = POKE_PICKER_ROW_Y(i);
        u16 index = menu->speciesScroll + i;

        if (index >= total)
            break;

        natNum = GetNatNumFromIndex(menu, index);
        species = NationalPokedexNumToSpecies(natNum);

        ConvertIntToDecimalStringN(gStringVar1, natNum, STR_CONV_MODE_LEADING_ZEROS, 3);
        PrintText(menu->windowId, gStringVar1, POKE_PICKER_SPECIES_NUMBER_X, y);
        PrintText(menu->windowId, gSpeciesNames[species], POKE_PICKER_SPECIES_NAME_X, y);

        if (i == menu->speciesRow)
            PrintText(menu->windowId, gText_PokePickerCursor, POKE_PICKER_SPECIES_CURSOR_X, y);
    }

    natNum = GetVisibleSpeciesNatNum(menu);
    species = NationalPokedexNumToSpecies(natNum);
    if (species == SPECIES_NONE || species == SPECIES_EGG)
        return;

    PrintText(menu->windowId, gSpeciesNames[species], POKE_PICKER_SPECIES_INFO_X, POKE_PICKER_SPECIES_NAME_Y);
    PrintText(menu->windowId, gTypeNames[menu->type1], POKE_PICKER_SPECIES_INFO_X, POKE_PICKER_SPECIES_TYPE1_Y);
    if (menu->type2 != menu->type1 && menu->type2 != TYPE_NONE)
        PrintText(menu->windowId, gTypeNames[menu->type2], POKE_PICKER_SPECIES_INFO_X, POKE_PICKER_SPECIES_TYPE2_Y);
}

static void DrawJumpScreen(struct PokePickerMenu *menu)
{
    u16 natNum = GetJumpNatNum(menu);
    u8 i;

    PrintText(menu->windowId, gText_PokePickerJump, POKE_PICKER_LABEL_X, POKE_PICKER_JUMP_TITLE_Y);

    for (i = 0; i < POKE_PICKER_JUMP_DIGITS; i++)
    {
        ConvertIntToDecimalStringN(gStringVar1, menu->jumpDigits[i], STR_CONV_MODE_LEADING_ZEROS, 1);
        PrintText(menu->windowId, gStringVar1, POKE_PICKER_JUMP_DIGIT_X + i * POKE_PICKER_JUMP_DIGIT_SPACING, POKE_PICKER_JUMP_DIGITS_Y);
    }

    PrintText(menu->windowId, gText_PokePickerCursor,
              POKE_PICKER_JUMP_DIGIT_X + menu->jumpPos * POKE_PICKER_JUMP_DIGIT_SPACING - 2,
              POKE_PICKER_JUMP_CURSOR_Y);

    if (IsJumpNatNumValid(menu, natNum))
        PrintText(menu->windowId, gSpeciesNames[NationalPokedexNumToSpecies(natNum)], POKE_PICKER_JUMP_NAME_X, POKE_PICKER_JUMP_NAME_Y);

    PrintSmallText(menu->windowId, gText_PokePickerJumpHint, POKE_PICKER_JUMP_HINT_X, POKE_PICKER_JUMP_HINT_Y);
}

static void DrawConfirmScreen(struct PokePickerMenu *menu, const u8 *question)
{
    PrintText(menu->windowId, question, POKE_PICKER_QUESTION_X, POKE_PICKER_QUESTION_Y);
    PrintText(menu->windowId, gText_PokePickerYes, POKE_PICKER_CONFIRM_YES_X, POKE_PICKER_CONFIRM_Y);
    PrintText(menu->windowId, gText_PokePickerNo, POKE_PICKER_CONFIRM_NO_X, POKE_PICKER_CONFIRM_Y);

    if (menu->confirmChoice)
        PrintText(menu->windowId, gText_PokePickerCursor, POKE_PICKER_CONFIRM_CURSOR_YES, POKE_PICKER_CONFIRM_Y);
    else
        PrintText(menu->windowId, gText_PokePickerCursor, POKE_PICKER_CONFIRM_CURSOR_NO, POKE_PICKER_CONFIRM_Y);
}

static void DrawMessageScreen(struct PokePickerMenu *menu)
{
    PrintText(menu->windowId, menu->messageText, POKE_PICKER_MESSAGE_X, POKE_PICKER_MESSAGE_Y);
}

static void OpenSpeciesScreen(struct PokePickerMenu *menu)
{
    u16 total = menu->speciesCount;
    u16 index = GetIndexFromSpecies(menu, menu->species);
    u16 maxScroll;

    if (total == 0)
        return;

    if (index > total - 1)
        index = total - 1;

    maxScroll = (total > POKE_PICKER_SPECIES_ROWS) ? total - POKE_PICKER_SPECIES_ROWS : 0;

    menu->speciesRow = index % POKE_PICKER_SPECIES_ROWS;
    menu->speciesScroll = index - menu->speciesRow;
    if (menu->speciesScroll > maxScroll)
    {
        menu->speciesScroll = maxScroll;
        menu->speciesRow = index - menu->speciesScroll;
    }
    menu->screen = POKE_PICKER_SPECIES;
    menu->needsRedraw = TRUE;
    UpdatePreview(menu);
}

static void OpenJumpScreen(struct PokePickerMenu *menu)
{
    u16 natNum = GetVisibleSpeciesNatNum(menu);

    menu->jumpDigits[0] = natNum / 100;
    menu->jumpDigits[1] = (natNum / 10) % 10;
    menu->jumpDigits[2] = natNum % 10;
    menu->jumpPos = 0;

    DestroyPreview(menu);
    menu->screen = POKE_PICKER_JUMP;
    menu->needsRedraw = TRUE;
}

static void ConfirmJump(struct PokePickerMenu *menu)
{
    u16 natNum = GetJumpNatNum(menu);
    u16 total = menu->speciesCount;
    u16 index;
    u16 maxScroll;

    if (!IsJumpNatNumValid(menu, natNum))
    {
        menu->messageText = gText_PokePickerInvalid;
        menu->messageReturn = POKE_PICKER_RETURN_JUMP;
        menu->screen = POKE_PICKER_MESSAGE;
        menu->needsRedraw = TRUE;
        return;
    }

    for (index = 0; index < total; index++)
    {
        if (menu->natNums[index] == natNum)
            break;
    }

    maxScroll = (total > POKE_PICKER_SPECIES_ROWS) ? total - POKE_PICKER_SPECIES_ROWS : 0;

    menu->speciesRow = index % POKE_PICKER_SPECIES_ROWS;
    menu->speciesScroll = index - menu->speciesRow;
    if (menu->speciesScroll > maxScroll)
    {
        menu->speciesScroll = maxScroll;
        menu->speciesRow = index - menu->speciesScroll;
    }
    menu->screen = POKE_PICKER_SPECIES;
    menu->needsRedraw = TRUE;
    UpdatePreview(menu);
}

static void MoveSpeciesCursor(struct PokePickerMenu *menu, s8 delta)
{
    s16 total = menu->speciesCount;
    s16 index = menu->speciesScroll + menu->speciesRow;
    s16 maxScroll;
    u16 oldNatNum;

    if (total <= 0)
        return;

    oldNatNum = GetVisibleSpeciesNatNum(menu);

    index += delta;
    if (index < 0)
        index = 0;
    if (index > total - 1)
        index = total - 1;

    maxScroll = (total > POKE_PICKER_SPECIES_ROWS) ? total - POKE_PICKER_SPECIES_ROWS : 0;

    if (menu->speciesScroll > index)
        menu->speciesScroll = index;
    if (index >= menu->speciesScroll + POKE_PICKER_SPECIES_ROWS)
        menu->speciesScroll = index - (POKE_PICKER_SPECIES_ROWS - 1);
    if (menu->speciesScroll > maxScroll)
        menu->speciesScroll = maxScroll;
    menu->speciesRow = index - menu->speciesScroll;

    if (GetVisibleSpeciesNatNum(menu) != oldNatNum)
        UpdatePreview(menu);
}

static void PageSpeciesList(struct PokePickerMenu *menu, s8 pages)
{
    s16 total = menu->speciesCount;
    s16 maxScroll;
    s16 scroll;
    u16 oldNatNum;

    if (total <= 0)
        return;

    oldNatNum = GetVisibleSpeciesNatNum(menu);

    maxScroll = (total > POKE_PICKER_SPECIES_ROWS) ? total - POKE_PICKER_SPECIES_ROWS : 0;

    if (maxScroll == 0)
        return;

    if (pages > 0)
    {
        if (menu->speciesScroll >= maxScroll)
            scroll = 0;
        else
            scroll = menu->speciesScroll + POKE_PICKER_SPECIES_ROWS;

        if (scroll > maxScroll)
            scroll = maxScroll;
    }
    else
    {
        if (menu->speciesScroll == 0)
            scroll = maxScroll;
        else
            scroll = menu->speciesScroll - POKE_PICKER_SPECIES_ROWS;

        if (scroll < 0)
            scroll = 0;
    }

    menu->speciesScroll = scroll;
    if (menu->speciesScroll + menu->speciesRow > total - 1)
        menu->speciesRow = total - 1 - menu->speciesScroll;

    if (GetVisibleSpeciesNatNum(menu) != oldNatNum)
        UpdatePreview(menu);
}

static void AttemptActivate(struct PokePickerMenu *menu)
{
    struct WildOverrideConfig config;

    config.species = menu->species;
    config.level = menu->level;
    config.mode = menu->mode;
    config.shiny = menu->shiny;

    if (!WildOverride_Validate(&config))
    {
        menu->messageText = gText_PokePickerInvalid;
        menu->messageReturn = POKE_PICKER_RETURN_CONFIG;
        menu->screen = POKE_PICKER_MESSAGE;
        menu->needsRedraw = TRUE;
        return;
    }

    if (!sPokePickerWarningShown)
    {
        menu->confirmChoice = 0; // default to NO
        menu->screen = POKE_PICKER_WARNING;
        menu->needsRedraw = TRUE;
        return;
    }

    WildOverride_Activate(&config);
    menu->messageText = gText_PokePickerPinActive;
    menu->messageReturn = POKE_PICKER_RETURN_CLOSE;
    menu->screen = POKE_PICKER_MESSAGE;
    menu->needsRedraw = TRUE;
}

static void HandleConfigInput(struct PokePickerMenu *menu)
{
    if (JOY_REPEAT(DPAD_UP))
    {
        PlaySE(SE_SELECT);
        menu->cursor = (menu->cursor == 0) ? POKE_PICKER_ROW_COUNT - 1 : menu->cursor - 1;
        menu->needsRedraw = TRUE;
    }

    if (JOY_REPEAT(DPAD_DOWN))
    {
        PlaySE(SE_SELECT);
        menu->cursor = (menu->cursor + 1 >= POKE_PICKER_ROW_COUNT) ? 0 : menu->cursor + 1;
        menu->needsRedraw = TRUE;
    }

    switch (menu->cursor)
    {
    case POKE_PICKER_ROW_LEVEL:
        if (JOY_REPEAT(DPAD_RIGHT))
        {
            if (menu->level == WILD_OVERRIDE_NATURAL_LEVEL)
                menu->level = 1;
            else if (menu->level < WILD_OVERRIDE_MAX_LEVEL)
                menu->level++;
            PlaySE(SE_SELECT);
            menu->needsRedraw = TRUE;
        }
        if (JOY_REPEAT(DPAD_LEFT))
        {
            if (menu->level == WILD_OVERRIDE_NATURAL_LEVEL)
                menu->level = WILD_OVERRIDE_MAX_LEVEL;
            else if (menu->level <= 1)
                menu->level = WILD_OVERRIDE_NATURAL_LEVEL;
            else
                menu->level--;
            PlaySE(SE_SELECT);
            menu->needsRedraw = TRUE;
        }
        break;
    case POKE_PICKER_ROW_MODE:
        if (JOY_NEW(DPAD_RIGHT | DPAD_LEFT))
        {
            menu->mode = (menu->mode == WILD_OVERRIDE_ONCE) ? WILD_OVERRIDE_PERSISTENT : WILD_OVERRIDE_ONCE;
            PlaySE(SE_SELECT);
            menu->needsRedraw = TRUE;
        }
        break;
    case POKE_PICKER_ROW_SHINY:
        if (JOY_NEW(DPAD_RIGHT | DPAD_LEFT))
        {
            menu->shiny = (menu->shiny == WILD_OVERRIDE_SHINY_NATURAL) ? WILD_OVERRIDE_SHINY_FORCED : WILD_OVERRIDE_SHINY_NATURAL;
            PlaySE(SE_SELECT);
            menu->needsRedraw = TRUE;
        }
        break;
    }

    if (JOY_NEW(A_BUTTON))
    {
        PlaySE(SE_SELECT);

        switch (menu->cursor)
        {
        case POKE_PICKER_ROW_SPECIES:
            OpenSpeciesScreen(menu);
            break;
        case POKE_PICKER_ROW_ACTIVATE:
            AttemptActivate(menu);
            break;
        case POKE_PICKER_ROW_CLEAR:
            menu->confirmChoice = 0; // default to NO
            menu->screen = POKE_PICKER_CONFIRM_DEACTIVATE;
            menu->needsRedraw = TRUE;
            break;
        }
    }

    if (JOY_NEW(B_BUTTON))
    {
        PlaySE(SE_SELECT);
        PokePicker_Destroy();
        return;
    }

    if (JOY_NEW(START_BUTTON))
    {
        PlaySE(SE_SELECT);
        PokePicker_Destroy();
        return;
    }
}

static void HandleSpeciesInput(struct PokePickerMenu *menu)
{
    if (JOY_REPEAT(DPAD_UP))
    {
        PlaySE(SE_SELECT);
        MoveSpeciesCursor(menu, -1);
        menu->needsRedraw = TRUE;
    }

    if (JOY_REPEAT(DPAD_DOWN))
    {
        PlaySE(SE_SELECT);
        MoveSpeciesCursor(menu, 1);
        menu->needsRedraw = TRUE;
    }

    if (menu->pageWrapLatch == 1 && !JOY_HELD(DPAD_LEFT))
        menu->pageWrapLatch = 0;
    if (menu->pageWrapLatch == 2 && !JOY_HELD(DPAD_RIGHT))
        menu->pageWrapLatch = 0;

    if (JOY_NEW(L_BUTTON))
    {
        PlaySE(SE_SELECT);
        PageSpeciesList(menu, -1);
        menu->needsRedraw = TRUE;
    }
    else if (JOY_NEW(DPAD_LEFT))
    {
        PlaySE(SE_SELECT);
        PageSpeciesList(menu, -1);
        if (menu->speciesCount > POKE_PICKER_SPECIES_ROWS && menu->speciesScroll == menu->speciesCount - POKE_PICKER_SPECIES_ROWS)
            menu->pageWrapLatch = 1;
        menu->needsRedraw = TRUE;
    }
    else if (JOY_REPEAT(DPAD_LEFT) && menu->pageWrapLatch == 0)
    {
        u16 maxScroll = (menu->speciesCount > POKE_PICKER_SPECIES_ROWS) ? menu->speciesCount - POKE_PICKER_SPECIES_ROWS : 0;

        PlaySE(SE_SELECT);
        if (maxScroll != 0 && menu->speciesScroll == 0)
            menu->pageWrapLatch = 1;
        PageSpeciesList(menu, -1);
        menu->needsRedraw = TRUE;
    }

    if (JOY_NEW(R_BUTTON))
    {
        PlaySE(SE_SELECT);
        PageSpeciesList(menu, 1);
        menu->needsRedraw = TRUE;
    }
    else if (JOY_NEW(DPAD_RIGHT))
    {
        PlaySE(SE_SELECT);
        PageSpeciesList(menu, 1);
        if (menu->speciesCount > POKE_PICKER_SPECIES_ROWS && menu->speciesScroll == 0)
            menu->pageWrapLatch = 2;
        menu->needsRedraw = TRUE;
    }
    else if (JOY_REPEAT(DPAD_RIGHT) && menu->pageWrapLatch == 0)
    {
        u16 maxScroll = (menu->speciesCount > POKE_PICKER_SPECIES_ROWS) ? menu->speciesCount - POKE_PICKER_SPECIES_ROWS : 0;

        PlaySE(SE_SELECT);
        if (maxScroll != 0 && menu->speciesScroll >= maxScroll)
            menu->pageWrapLatch = 2;
        PageSpeciesList(menu, 1);
        menu->needsRedraw = TRUE;
    }

    // SELECT opens the numeric jump screen.
    if (JOY_NEW(SELECT_BUTTON))
    {
        PlaySE(SE_SELECT);
        OpenJumpScreen(menu);
        return;
    }

    if (JOY_NEW(A_BUTTON))
    {
        PlaySE(SE_SELECT);
        menu->species = NationalPokedexNumToSpecies(GetVisibleSpeciesNatNum(menu));
        DestroyPreview(menu);
        menu->screen = POKE_PICKER_CONFIG;
        menu->needsRedraw = TRUE;
        return;
    }

    if (JOY_NEW(B_BUTTON))
    {
        PlaySE(SE_SELECT);
        DestroyPreview(menu);
        menu->screen = POKE_PICKER_CONFIG;
        menu->needsRedraw = TRUE;
        return;
    }

    if (JOY_NEW(START_BUTTON))
    {
        PlaySE(SE_SELECT);
        PokePicker_Destroy();
        return;
    }
}

static void HandleJumpInput(struct PokePickerMenu *menu)
{
    if (JOY_REPEAT(DPAD_UP))
    {
        PlaySE(SE_SELECT);
        menu->jumpDigits[menu->jumpPos] = (menu->jumpDigits[menu->jumpPos] + 1) % 10;
        menu->needsRedraw = TRUE;
    }

    if (JOY_REPEAT(DPAD_DOWN))
    {
        PlaySE(SE_SELECT);
        menu->jumpDigits[menu->jumpPos] = (menu->jumpDigits[menu->jumpPos] + 9) % 10;
        menu->needsRedraw = TRUE;
    }

    if (JOY_REPEAT(DPAD_LEFT))
    {
        PlaySE(SE_SELECT);
        menu->jumpPos = (menu->jumpPos == 0) ? POKE_PICKER_JUMP_DIGITS - 1 : menu->jumpPos - 1;
        menu->needsRedraw = TRUE;
    }

    if (JOY_REPEAT(DPAD_RIGHT))
    {
        PlaySE(SE_SELECT);
        menu->jumpPos = (menu->jumpPos + 1) % POKE_PICKER_JUMP_DIGITS;
        menu->needsRedraw = TRUE;
    }

    if (JOY_NEW(A_BUTTON))
    {
        PlaySE(SE_SELECT);
        ConfirmJump(menu);
        return;
    }

    if (JOY_NEW(B_BUTTON))
    {
        PlaySE(SE_SELECT);
        menu->screen = POKE_PICKER_SPECIES;
        menu->needsRedraw = TRUE;
        UpdatePreview(menu);
        return;
    }

    if (JOY_NEW(START_BUTTON))
    {
        PlaySE(SE_SELECT);
        PokePicker_Destroy();
        return;
    }
}

static void HandleConfirmInput(struct PokePickerMenu *menu)
{
    if (JOY_NEW(DPAD_RIGHT | DPAD_LEFT))
    {
        PlaySE(SE_SELECT);
        menu->confirmChoice = menu->confirmChoice ? 0 : 1;
        menu->needsRedraw = TRUE;
    }

    if (JOY_NEW(A_BUTTON))
    {
        PlaySE(SE_SELECT);

        if (!menu->confirmChoice)
        {
            menu->screen = POKE_PICKER_CONFIG;
            menu->needsRedraw = TRUE;
            return;
        }

        if (menu->screen == POKE_PICKER_CONFIRM_DEACTIVATE)
        {
            WildOverride_Clear();
            menu->screen = POKE_PICKER_CONFIG;
            menu->needsRedraw = TRUE;
            return;
        }

        // POKE_PICKER_WARNING
        {
            struct WildOverrideConfig config;

            config.species = menu->species;
            config.level = menu->level;
            config.mode = menu->mode;
            config.shiny = menu->shiny;

            sPokePickerWarningShown = TRUE;
            WildOverride_Activate(&config);
            menu->messageText = gText_PokePickerPinActive;
            menu->messageReturn = POKE_PICKER_RETURN_CLOSE;
            menu->screen = POKE_PICKER_MESSAGE;
            menu->needsRedraw = TRUE;
        }
        return;
    }

    if (JOY_NEW(B_BUTTON))
    {
        PlaySE(SE_SELECT);
        menu->screen = POKE_PICKER_CONFIG;
        menu->needsRedraw = TRUE;
        return;
    }

    if (JOY_NEW(START_BUTTON))
    {
        PlaySE(SE_SELECT);
        PokePicker_Destroy();
        return;
    }
}

static void HandleMessageInput(struct PokePickerMenu *menu)
{
    if (JOY_NEW(A_BUTTON | B_BUTTON | START_BUTTON))
    {
        PlaySE(SE_SELECT);

        if (menu->messageReturn == POKE_PICKER_RETURN_CLOSE)
        {
            PokePicker_Destroy();
            return;
        }

        if (menu->messageReturn == POKE_PICKER_RETURN_JUMP)
        {
            menu->screen = POKE_PICKER_JUMP;
            menu->needsRedraw = TRUE;
            return;
        }

        menu->screen = POKE_PICKER_CONFIG;
        menu->needsRedraw = TRUE;
    }
}

static void Task_PokePicker(u8 taskId)
{
    struct PokePickerMenu *menu = sPokePickerMenu;

    if (menu == NULL)
    {
        DestroyTask(taskId);
        return;
    }

    // Wait for the fade-in started by PokePicker_Show.
    if (gPaletteFade.active)
        return;

    if (menu->needsRedraw)
    {
        DrawPokePickerMenu(menu);
        menu->needsRedraw = FALSE;
    }

    switch (menu->screen)
    {
    case POKE_PICKER_SPECIES:
        HandleSpeciesInput(menu);
        break;
    case POKE_PICKER_JUMP:
        HandleJumpInput(menu);
        break;
    case POKE_PICKER_CONFIRM_DEACTIVATE:
    case POKE_PICKER_WARNING:
        HandleConfirmInput(menu);
        break;
    case POKE_PICKER_MESSAGE:
        HandleMessageInput(menu);
        break;
    case POKE_PICKER_CONFIG:
    default:
        HandleConfigInput(menu);
        break;
    }
}

void PokePicker_Show(void)
{
    struct PokePickerMenu *menu;
    struct WildOverrideConfig config;

    if (sPokePickerMenu != NULL)
        PokePicker_Destroy();

    menu = AllocZeroed(sizeof(*menu));
    if (menu == NULL)
    {
        UnfreezeObjectEvents();
        UnlockPlayerFieldControls();
        return;
    }

    menu->natNums = AllocZeroed(sizeof(*menu->natNums) * (WILD_OVERRIDE_MAX_NATIONAL_DEX + 1));
    if (menu->natNums == NULL)
    {
        Free(menu);
        UnfreezeObjectEvents();
        UnlockPlayerFieldControls();
        return;
    }
    BuildSpeciesList(menu);

    HideMapNamePopUpWindow();
    LoadMessageBoxAndBorderGfx();

    menu->windowId = AddWindow(&sPokePickerWindowTemplate);
    if (menu->windowId == WINDOW_NONE)
    {
        Free(menu->natNums);
        Free(menu);
        UnfreezeObjectEvents();
        UnlockPlayerFieldControls();
        return;
    }

    DrawStdWindowFrame(menu->windowId, FALSE);
    memcpy(menu->savedObjPalette, &gPlttBufferUnfaded[OBJ_PLTT_ID(0)], sizeof(menu->savedObjPalette));

    WildOverride_GetConfig(&config);
    if (!WildOverride_IsActive() || config.species == SPECIES_NONE)
    {
        config.species = NationalPokedexNumToSpecies(NATIONAL_DEX_BULBASAUR);
        config.level = WILD_OVERRIDE_NATURAL_LEVEL;
        config.mode = WILD_OVERRIDE_ONCE;
        config.shiny = WILD_OVERRIDE_SHINY_NATURAL;
    }

    menu->species = config.species;
    menu->level = config.level;
    menu->mode = config.mode;
    menu->shiny = config.shiny;
    menu->cursor = POKE_PICKER_ROW_SPECIES;
    menu->speciesScroll = 0;
    menu->speciesRow = 0;
    menu->confirmChoice = 0;
    menu->messageReturn = POKE_PICKER_RETURN_CONFIG;
    menu->messageText = gText_PokePickerPinActive;
    menu->previewSpriteId = POKE_PICKER_PREVIEW_NONE;
    menu->screen = POKE_PICKER_CONFIG;
    menu->needsRedraw = FALSE;
    menu->taskId = CreateTask(Task_PokePicker, 1);

    sPokePickerMenu = menu;

    DrawPokePickerMenu(menu);
    BeginNormalPaletteFade(PALETTES_ALL, 0, 16, 0, RGB_BLACK);
}

void PokePicker_Destroy(void)
{
    struct PokePickerMenu *menu = sPokePickerMenu;

    if (menu == NULL)
        return;

    sPokePickerMenu = NULL;

    DestroyPreview(menu);
    LoadPalette(menu->savedObjPalette, OBJ_PLTT_ID(0), PLTT_SIZE_4BPP);
    ClearStdWindowAndFrame(menu->windowId, TRUE);
    RemoveWindow(menu->windowId);
    DestroyTask(menu->taskId);
    Free(menu->natNums);
    Free(menu);

    UnfreezeObjectEvents();
    UnlockPlayerFieldControls();
}
