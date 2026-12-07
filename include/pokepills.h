#ifndef GUARD_POKEPILLS_H
#define GUARD_POKEPILLS_H

// PokePills: up to three full-party heals per route. The state is EWRAM only;
// no SaveBlock field is added and the save format is unchanged.
#define POKEPILLS_MAX 3

extern bool8 gPokePillsEnabled;
extern u8 gPokePillsRemaining;

// Fresh session: ON, 3 pills and the current route section. Called next to
// PokePhoneHud_Init/InitFromSave from the new-game and load paths.
void PokePills_Init(void);

// Route = gMapHeader.regionMapSectionId. A different section refills the
// counter; a house or another map in the same section does not.
void PokePills_OnMapSectionChanged(u16 previous, u16 current);

// Empty party counts as healthy. Checks HP, PP and status for every member.
bool8 PokePills_IsPartyHealthy(void);

// Uses one pill only when PokePills is ON, there is a pill left and the party
// is not already healthy. The Home app applies the same gate plus its messages;
// this is the defensive check that guarantees OFF never consumes.
bool8 PokePills_TryUse(void);

void PokePills_SetEnabled(bool8 enabled);
bool8 PokePills_IsEnabled(void);
u8 PokePills_GetRemaining(void);

#endif // GUARD_POKEPILLS_H
