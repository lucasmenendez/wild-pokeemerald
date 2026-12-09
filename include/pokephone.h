#ifndef GUARD_POKEPHONE_H
#define GUARD_POKEPHONE_H

#include "global.h"

// PokePhone Home screen (BG0 layout + BG1 text windows) and its Options entry.
void CB2_OpenPokePhone(void);
void CB2_OpenPokePhoneOptions(void);
void Task_PokePhone(u8 taskId);
void PokePhone_ExitToField(void);
void PokePhone_Cleanup(void);

// Unified PokePhone UI blobs (src/graphics.c).
extern const u32 gPokePhoneUiTiles[];
extern const u16 gPokePhoneUiPal[];
extern const u16 gPokePhoneIconPal[];

// Home app icon image blobs, all indexed against gPokePhoneIconPal.
extern const u32 gPokePhoneOptionsIconTiles[];
extern const u32 gPokePhonePickerIconTiles[];
extern const u32 gPokePhonePillsIconTiles[];
extern const u32 gPokePhoneTutorIconTiles[];

#endif // GUARD_POKEPHONE_H
