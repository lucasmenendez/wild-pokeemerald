#ifndef GUARD_POKEPHONE_HUD_H
#define GUARD_POKEPHONE_HUD_H

// PokePhone HUD: a 240x8 strip drawn with 12 OBJ sprites.
//
// Sprite budget: 7 x 32x8 + 1 x 16x8 + 4 x 8x8 = 12 OAM entries.
// Tile budget: 7*4 + 2 + 1 + 1 = 32 tiles for the bar/phone/ball, plus the
// PokePills sprites. Each new sprite allocates one tile and its animation
// frames reuse that slot, so the effective allocation is 34 tiles; the design
// budget is 38 (2 pill frames + 4 digits), well inside OBJ VRAM.
// Palettes are tagged sprite palettes loaded through the engine allocator
// (never a fixed OBJ bank): POKEPHONE_HUD_PALETTE_TAG for the bar and
// PILL_PALETTE_TAG for the pill/digits.
#define POKEPHONE_HUD_PALETTE_TAG 30008
#define PILL_PALETTE_TAG          30009

extern bool8 gPokePhoneHudEnabled;
extern bool8 gPokePhoneOwned;

// Called from CB2_NewGame. Starts a fresh session with the HUD enabled.
void PokePhoneHud_Init(void);
// Called from CB2_ContinueSavedGame. Keeps the in-session EWRAM toggle and
// refreshes ownership from FLAG_POKEPHONE_OWNED.
void PokePhoneHud_InitFromSave(void);

// Field/battle hook. Wanted/active state machine; recreates the sprites after
// ResetTasks/ResetSpriteData and destroys them whenever the HUD must be hidden.
void PokePhoneHud_Tick(void);

// Destroy immediately (START menu hooks, scene transitions).
void PokePhoneHud_Hide(void);

// Test/debug hooks. SetOwned is for manual testing until the acquisition
// task (Task 4) sets FLAG_POKEPHONE_OWNED.
void PokePhoneHud_SetEnabled(bool8 enabled);
void PokePhoneHud_SetOwned(bool8 owned);
bool8 PokePhoneHud_IsEnabled(void);
bool8 PokePhoneHud_IsOwned(void);
bool8 PokePhoneHud_IsVisible(void);

// Re-applies the PokePills pill/digit frame, count and visibility after a use,
// a route reset or an ON/OFF change. Safe when the HUD is destroyed.
void PokePhoneHud_RefreshPokePills(void);

// Raw graphic blobs (src/graphics.c).
extern const u32 gPokePhoneHudBarTiles[];
extern const u32 gPokePhonePhoneTiles[];
extern const u32 gPokePhoneBallTiles[];
extern const u16 gPokePhoneHudPal[];
extern const u32 gPokePillsPillTiles[];
extern const u32 gPokePillsPillDimTiles[];
extern const u32 gPokePillsDigitTiles[];
extern const u16 gPokePillsPal[];

#endif // GUARD_POKEPHONE_HUD_H
