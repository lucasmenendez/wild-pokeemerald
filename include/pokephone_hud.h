#ifndef GUARD_POKEPHONE_HUD_H
#define GUARD_POKEPHONE_HUD_H

// PokePhone HUD: a 240x8 strip drawn with 10 OBJ sprites.
//
// Sprite budget: 7 x 32x8 + 1 x 16x8 + 2 x 8x8 = 10 OAM entries.
// Tile budget: 7*4 + 2 + 1 + 1 = 32 4bpp tiles (1024 bytes) allocated from
// the engine sprite tile pool. The palette is a tagged sprite palette loaded
// through the engine allocator (never a fixed OBJ bank).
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

// Raw graphic blobs (src/graphics.c).
extern const u32 gPokePhoneHudBarTiles[];
extern const u32 gPokePhonePhoneTiles[];
extern const u32 gPokePhoneBallTiles[];
extern const u16 gPokePhoneHudPal[];

#endif // GUARD_POKEPHONE_HUD_H
