#ifndef GUARD_POKEPHONE_UI_H
#define GUARD_POKEPHONE_UI_H

// Unified PokePhone UI tileset (graphics/pokephone/tiles.png + interface.pal).
// The sheet is a 16x16 grid of 8x8 tiles; tile number = row * 16 + column.
// Tiles 0-31 carry art; tiles 32-255 are blank.
// The mapping below is the contract Home, PokePicker and PokeTutor build text
// and controls on.
enum PokePhoneUiTile
{
    POKEPHONE_UI_TILE_BG = 0,            // background solid
    POKEPHONE_UI_TILE_SURFACE,           // surface solid
    POKEPHONE_UI_TILE_HEADER,            // header/footer solid
    POKEPHONE_UI_TILE_PRIMARY,           // primary solid
    POKEPHONE_UI_TILE_SELECTED,          // selected solid
    POKEPHONE_UI_TILE_DANGER,            // danger solid
    POKEPHONE_UI_TILE_ACCENT,            // accent solid
    POKEPHONE_UI_TILE_SHADOW,            // shadow solid
    POKEPHONE_UI_TILE_BORDER_TOP,        // surface + 1px border on top
    POKEPHONE_UI_TILE_BORDER_BOTTOM,     // surface + 1px border on bottom
    POKEPHONE_UI_TILE_BORDER_LEFT,       // surface + 1px border on left
    POKEPHONE_UI_TILE_BORDER_RIGHT,      // surface + 1px border on right
    POKEPHONE_UI_TILE_CORNER_TOP_LEFT,   // rounded corner, 1px border
    POKEPHONE_UI_TILE_CORNER_TOP_RIGHT,
    POKEPHONE_UI_TILE_CORNER_BOTTOM_LEFT,
    POKEPHONE_UI_TILE_CORNER_BOTTOM_RIGHT,
    POKEPHONE_UI_TILE_CURSOR,            // right-facing triangle on background
    POKEPHONE_UI_TILE_SCROLLBAR_TRACK,   // shadow track + border sides
    POKEPHONE_UI_TILE_SCROLLBAR_THUMB,   // primary pill + border
    POKEPHONE_UI_TILE_GRID,              // background + subtle shadow grid lines
    POKEPHONE_UI_TILE_BUTTON_LEFT,       // primary button, left edge
    POKEPHONE_UI_TILE_BUTTON_MIDDLE,     // primary button, middle
    POKEPHONE_UI_TILE_BUTTON_RIGHT,      // primary button, right edge
    POKEPHONE_UI_TILE_DANGER_BUTTON_LEFT,   // danger button, left edge
    POKEPHONE_UI_TILE_DANGER_BUTTON_MIDDLE, // danger button, middle
    POKEPHONE_UI_TILE_DANGER_BUTTON_RIGHT,  // danger button, right edge
    POKEPHONE_UI_TILE_CHECK,             // check/status mark on surface
    POKEPHONE_UI_TILE_WARNING,           // warning/status mark on surface
    POKEPHONE_UI_TILE_HEADER_ACCENT,     // header + bottom accent line
    POKEPHONE_UI_TILE_CURSOR_SELECTED,   // triangle on selected fill
    POKEPHONE_UI_TILE_SCROLLBAR_CAP,     // scrollbar track bottom cap (tile 30)
    POKEPHONE_UI_TILE_SCROLLBAR_TOP,     // scrollbar track top cap (tile 31)
    // Keep the PokePhone UI tileset art below tile 0x40; the Tutor Yes/No menu
    // uses BG0 tiles from 0x40 upward.
};

void PokePhoneUi_LoadTiles(void);
void PokePhoneUi_LoadBgPalette(u8 paletteSlot);
void PokePhoneUi_FillRect(u8 bg, u8 palette, u16 tile, u8 x, u8 y, u8 w, u8 h);
void PokePhoneUi_DrawChrome(u8 bg, u8 palette);
void PokePhoneUi_DrawPanelFilled(u8 bg, u8 palette, u8 x, u8 y, u8 w, u8 h, u16 fill);
void PokePhoneUi_DrawPanel(u8 bg, u8 palette, u8 x, u8 y, u8 w, u8 h);
void PokePhoneUi_Print(u8 windowId, const u8 *text, u8 x, u8 y, const u8 *colors, u8 fontId);
void PokePhoneUi_PrintCentered(u8 windowId, const u8 *text, u8 y, const u8 *colors, u8 fontId);

#endif // GUARD_POKEPHONE_UI_H
