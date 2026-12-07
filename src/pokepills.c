#include "global.h"
#include "overworld.h"
#include "pokemon.h"
#include "pokephone_hud.h"
#include "pokepills.h"
#include "script_pokemon_util.h"
#include "sound.h"
#include "constants/moves.h"
#include "constants/songs.h"

// EWRAM only: no SaveBlock field, no save-format change. Init writes all three
// values explicitly because EWRAM is cleared on boot/soft reset.
EWRAM_DATA bool8 gPokePillsEnabled = TRUE;
EWRAM_DATA u8 gPokePillsRemaining = POKEPILLS_MAX;
static EWRAM_DATA u16 sPokePillsSection = 0;

void PokePills_Init(void)
{
    gPokePillsEnabled = TRUE;
    gPokePillsRemaining = POKEPILLS_MAX;
    sPokePillsSection = gMapHeader.regionMapSectionId;
    PokePhoneHud_RefreshPokePills();
}

void PokePills_OnMapSectionChanged(u16 previous, u16 current)
{
    // previous is the section of the map being left (sLastMapSectionId);
    // current is the freshly loaded gMapHeader. The section fallback also
    // covers the first map load after Init.
    if (previous == current && current == sPokePillsSection)
        return;

    sPokePillsSection = current;
    gPokePillsRemaining = POKEPILLS_MAX;
    PokePhoneHud_RefreshPokePills();
}

bool8 PokePills_IsPartyHealthy(void)
{
    u8 i, j;

    for (i = 0; i < gPlayerPartyCount; i++)
    {
        u8 ppBonuses;

        if (GetMonData(&gPlayerParty[i], MON_DATA_HP) != GetMonData(&gPlayerParty[i], MON_DATA_MAX_HP))
            return FALSE;

        if (GetMonData(&gPlayerParty[i], MON_DATA_STATUS) != 0)
            return FALSE;

        ppBonuses = GetMonData(&gPlayerParty[i], MON_DATA_PP_BONUSES);
        for (j = 0; j < MAX_MON_MOVES; j++)
        {
            u16 move = GetMonData(&gPlayerParty[i], MON_DATA_MOVE1 + j);

            if (move == MOVE_NONE)
                continue;

            if (GetMonData(&gPlayerParty[i], MON_DATA_PP1 + j)
             < CalculatePPWithBonus(move, ppBonuses, j))
                return FALSE;
        }
    }

    return TRUE;
}

bool8 PokePills_TryUse(void)
{
    if (!gPokePillsEnabled)
        return FALSE;

    if (gPokePillsRemaining == 0 || PokePills_IsPartyHealthy())
        return FALSE;

    HealPlayerParty();
    PlayFanfare(MUS_HEAL);
    gPokePillsRemaining--;
    PokePhoneHud_RefreshPokePills();
    return TRUE;
}

void PokePills_SetEnabled(bool8 enabled)
{
    gPokePillsEnabled = enabled ? TRUE : FALSE;
    PokePhoneHud_RefreshPokePills();
}

bool8 PokePills_IsEnabled(void)
{
    return gPokePillsEnabled;
}

u8 PokePills_GetRemaining(void)
{
    return gPokePillsRemaining;
}
