#ifndef GUARD_POKEPICKER_H
#define GUARD_POKEPICKER_H

// Dedicated PokePicker screen (240x160, native tiled BG). Opened from the START
// menu and closed back to the overworld with CB2_ReturnToField.
void CB2_OpenPokePicker(void);
void PokePickerExitToField(void);
void PokePickerExitToPhone(void);
void Task_PokePicker(u8 taskId);

// Where a root-level B/START leaves PokePicker. SUCCESS always returns to the
// field (R5). Defaults to FIELD when no target was requested.
enum
{
    POKE_PICKER_RETURN_FIELD,
    POKE_PICKER_RETURN_PHONE,
};

void PokePicker_SetReturnTarget(u8 target);

// Original PokePicker UI tileset (graphics/pokepicker/tiles.png + tiles.pal).
// The sheet is a 16x16 grid of 8x8 tiles; tile number = row * 16 + column.
// Tiles 0-31 carry art; tiles 32-255 are blank.
// The mapping below is the contract Task 4+ builds text and controls on.
enum PokePickerTile
{
    POKE_PICKER_TILE_BG = 0,            // background solid
    POKE_PICKER_TILE_SURFACE,           // surface solid
    POKE_PICKER_TILE_HEADER,            // header/footer solid
    POKE_PICKER_TILE_PRIMARY,           // primary solid
    POKE_PICKER_TILE_SELECTED,          // selected solid
    POKE_PICKER_TILE_DANGER,            // danger solid
    POKE_PICKER_TILE_ACCENT,            // accent solid
    POKE_PICKER_TILE_SHADOW,            // shadow solid
    POKE_PICKER_TILE_BORDER_TOP,        // surface + 1px border on top
    POKE_PICKER_TILE_BORDER_BOTTOM,     // surface + 1px border on bottom
    POKE_PICKER_TILE_BORDER_LEFT,       // surface + 1px border on left
    POKE_PICKER_TILE_BORDER_RIGHT,      // surface + 1px border on right
    POKE_PICKER_TILE_CORNER_TOP_LEFT,   // rounded corner, 1px border
    POKE_PICKER_TILE_CORNER_TOP_RIGHT,
    POKE_PICKER_TILE_CORNER_BOTTOM_LEFT,
    POKE_PICKER_TILE_CORNER_BOTTOM_RIGHT,
    POKE_PICKER_TILE_CURSOR,            // right-facing triangle on background
    POKE_PICKER_TILE_SCROLLBAR_TRACK,   // shadow track + border sides
    POKE_PICKER_TILE_SCROLLBAR_THUMB,   // primary pill + border
    POKE_PICKER_TILE_GRID,              // background + subtle shadow grid lines
    POKE_PICKER_TILE_BUTTON_LEFT,       // primary button, left edge
    POKE_PICKER_TILE_BUTTON_MIDDLE,     // primary button, middle
    POKE_PICKER_TILE_BUTTON_RIGHT,      // primary button, right edge
    POKE_PICKER_TILE_DANGER_BUTTON_LEFT,   // danger button, left edge
    POKE_PICKER_TILE_DANGER_BUTTON_MIDDLE, // danger button, middle
    POKE_PICKER_TILE_DANGER_BUTTON_RIGHT,  // danger button, right edge
    POKE_PICKER_TILE_CHECK,             // check/status mark on surface
    POKE_PICKER_TILE_WARNING,           // warning/status mark on surface
    POKE_PICKER_TILE_HEADER_ACCENT,     // header + bottom accent line
    POKE_PICKER_TILE_CURSOR_SELECTED,   // triangle on selected fill
    POKE_PICKER_TILE_SCROLLBAR_CAP,     // scrollbar track bottom cap (tile 30)
    POKE_PICKER_TILE_SCROLLBAR_TOP,     // scrollbar track top cap (tile 31)
    // Keep the PokePicker tileset art below tile 0x40; the Tutor Yes/No menu
    // uses BG0 tiles from 0x40 upward.
};

extern const u32 gPokePickerTiles[];
extern const u16 gPokePickerPal[];

#endif // GUARD_POKEPICKER_H
