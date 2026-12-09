#include "global.h"
#include "bg.h"
#include "decompress.h"
#include "gpu_regs.h"
#include "menu.h"
#include "palette.h"
#include "pokephone.h"
#include "pokephone_ui.h"
#include "text.h"

void PokePhoneUi_LoadTiles(void)
{
    LZ77UnCompVram(gPokePhoneUiTiles, (void *)VRAM);
}

void PokePhoneUi_LoadBgPalette(u8 paletteSlot)
{
    LoadPalette(gPokePhoneUiPal, BG_PLTT_ID(paletteSlot), PLTT_SIZE_4BPP);
}

void PokePhoneUi_FillRect(u8 bg, u8 palette, u16 tile, u8 x, u8 y, u8 w, u8 h)
{
    FillBgTilemapBufferRect(bg, tile, x, y, w, h, palette);
}

void PokePhoneUi_DrawChrome(u8 bg, u8 palette)
{
    PokePhoneUi_FillRect(bg, palette, POKEPHONE_UI_TILE_GRID, 0, 0, 30, 20);
    PokePhoneUi_FillRect(bg, palette, POKEPHONE_UI_TILE_HEADER, 0, 0, 30, 2);
    PokePhoneUi_FillRect(bg, palette, POKEPHONE_UI_TILE_HEADER_ACCENT, 0, 2, 30, 1);
    PokePhoneUi_FillRect(bg, palette, POKEPHONE_UI_TILE_HEADER, 0, 18, 30, 2);
}

// 1px border around a fill, using the corner tiles for a rounded look.
void PokePhoneUi_DrawPanelFilled(u8 bg, u8 palette, u8 x, u8 y, u8 w, u8 h, u16 fill)
{
    PokePhoneUi_FillRect(bg, palette, fill, x, y, w, h);
    PokePhoneUi_FillRect(bg, palette, POKEPHONE_UI_TILE_BORDER_TOP, x + 1, y, w - 2, 1);
    PokePhoneUi_FillRect(bg, palette, POKEPHONE_UI_TILE_BORDER_BOTTOM, x + 1, y + h - 1, w - 2, 1);
    PokePhoneUi_FillRect(bg, palette, POKEPHONE_UI_TILE_BORDER_LEFT, x, y + 1, 1, h - 2);
    PokePhoneUi_FillRect(bg, palette, POKEPHONE_UI_TILE_BORDER_RIGHT, x + w - 1, y + 1, 1, h - 2);
    PokePhoneUi_FillRect(bg, palette, POKEPHONE_UI_TILE_CORNER_TOP_LEFT, x, y, 1, 1);
    PokePhoneUi_FillRect(bg, palette, POKEPHONE_UI_TILE_CORNER_TOP_RIGHT, x + w - 1, y, 1, 1);
    PokePhoneUi_FillRect(bg, palette, POKEPHONE_UI_TILE_CORNER_BOTTOM_LEFT, x, y + h - 1, 1, 1);
    PokePhoneUi_FillRect(bg, palette, POKEPHONE_UI_TILE_CORNER_BOTTOM_RIGHT, x + w - 1, y + h - 1, 1, 1);
}

void PokePhoneUi_DrawPanel(u8 bg, u8 palette, u8 x, u8 y, u8 w, u8 h)
{
    PokePhoneUi_DrawPanelFilled(bg, palette, x, y, w, h, POKEPHONE_UI_TILE_SURFACE);
}

void PokePhoneUi_Print(u8 windowId, const u8 *text, u8 x, u8 y, const u8 *colors, u8 fontId)
{
    AddTextPrinterParameterized4(windowId, fontId, x, y, 0, 0, colors, TEXT_SKIP_DRAW, text);
}

void PokePhoneUi_PrintCentered(u8 windowId, const u8 *text, u8 y, const u8 *colors, u8 fontId)
{
    s32 width = GetStringWidth(fontId, text, 0);

    PokePhoneUi_Print(windowId, text, (width < 240) ? (240 - width) / 2 : 0, y, colors, fontId);
}
