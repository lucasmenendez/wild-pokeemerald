#include "global.h"
#include "bg.h"
#include "decompress.h"
#include "gpu_regs.h"
#include "menu.h"
#include "palette.h"
#include "pokephone.h"
#include "pokephone_ui.h"
#include "text.h"
#include "window.h"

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

// Native controller button icons, reused from the engine's own UI assets.
// They are blitted into the text window and use palette 15; pixel index 0 is
// transparent, exactly like their use in src/ui_stat_editor.c.
static const u8 sPokePhoneUiAButtonGfx[] = INCBIN_U8("graphics/ui_menu/a_button.4bpp");
static const u8 sPokePhoneUiBButtonGfx[] = INCBIN_U8("graphics/ui_menu/b_button.4bpp");
static const u8 sPokePhoneUiSelectButtonGfx[] = INCBIN_U8("graphics/summary_screen/select_button.4bpp");
static const u8 sPokePhoneUiDPadButtonGfx[] = INCBIN_U8("graphics/ui_menu/dpad_button.4bpp");

void PokePhoneUi_BlitButton(u8 windowId, u8 button, u8 x, u8 y)
{
    switch (button)
    {
    case POKEPHONE_UI_BUTTON_A:
        BlitBitmapToWindow(windowId, sPokePhoneUiAButtonGfx, x, y, 8, 8);
        break;
    case POKEPHONE_UI_BUTTON_B:
        BlitBitmapToWindow(windowId, sPokePhoneUiBButtonGfx, x, y, 8, 8);
        break;
    case POKEPHONE_UI_BUTTON_SELECT:
        BlitBitmapToWindow(windowId, sPokePhoneUiSelectButtonGfx, x, y, 24, 16);
        break;
    case POKEPHONE_UI_BUTTON_DPAD:
        BlitBitmapToWindow(windowId, sPokePhoneUiDPadButtonGfx, x, y, 24, 8);
        break;
    }
}

void PokePhoneUi_DrawScrollbar(u8 bg, u8 palette, u8 x, u8 topTileY,
                               u8 trackTileH, u16 itemCount, u16 scroll,
                               u8 visibleRows, u8 minThumbPx,
                               bool8 singleTileThumb)
{
    u32 trackTop;

    if (topTileY == 0)
        return;

    trackTop = topTileY * 8;
    u32 trackH = trackTileH * 8;
    u16 maxScroll = (itemCount > visibleRows) ? itemCount - visibleRows : 0;
    u32 thumbH;
    u32 thumbY;
    u8 thumbTileY;
    u8 tiles;
    u8 i;

    PokePhoneUi_FillRect(bg, palette, POKEPHONE_UI_TILE_SCROLLBAR_TOP, x, topTileY - 1, 1, 1);
    PokePhoneUi_FillRect(bg, palette, POKEPHONE_UI_TILE_SCROLLBAR_TRACK, x, topTileY, 1, trackTileH);
    PokePhoneUi_FillRect(bg, palette, POKEPHONE_UI_TILE_SCROLLBAR_CAP, x, topTileY + trackTileH, 1, 1);

    if (itemCount == 0)
        return;

    if (maxScroll == 0)
    {
        thumbH = trackH;
        thumbY = trackTop;
    }
    else
    {
        thumbH = trackH * visibleRows / itemCount;
        if (thumbH < minThumbPx)
            thumbH = minThumbPx;
        thumbY = trackTop + (trackH - thumbH) * scroll / maxScroll;
    }

    thumbTileY = thumbY / 8;
    tiles = singleTileThumb ? 1 : (thumbH + 7) / 8;
    if (thumbTileY + tiles > topTileY + trackTileH)
        thumbTileY = topTileY + trackTileH - tiles;
    for (i = 0; i < tiles; i++)
        PokePhoneUi_FillRect(bg, palette, POKEPHONE_UI_TILE_SCROLLBAR_THUMB, x, thumbTileY + i, 1, 1);
}
