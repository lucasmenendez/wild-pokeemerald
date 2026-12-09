#ifndef GUARD_POKEPHONE_HUD_H
#define GUARD_POKEPHONE_HUD_H

// PokePhone HUD: a 240x12 strip drawn with 12 OBJ sprites.
//
// Sprite budget: 7 x 32x16 + 1 x 16x16 + 4 x 8x8 = 12 OAM entries.
// Tile budget: 7*16 + 8 + 4 = 124 tiles (3968 B) for the bar/end, phone, ball,
// pill and digit; animation frames reuse the allocated tile. Well inside OBJ
// VRAM.
// The whole HUD shares one tagged sprite palette (POKEPHONE_HUD_PALETTE_TAG)
// loaded through the engine allocator, never a fixed OBJ bank.
#define POKEPHONE_HUD_PALETTE_TAG 30008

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
extern const u32 gPokePhoneHudEndTiles[];
extern const u32 gPokePhonePhoneTiles[];
extern const u32 gPokePhoneBallTiles[];
extern const u32 gPokePillsPillTiles[];
extern const u32 gPokePillsPillDimTiles[];
extern const u32 gPokePillsDigitTiles[];

#endif // GUARD_POKEPHONE_HUD_H
