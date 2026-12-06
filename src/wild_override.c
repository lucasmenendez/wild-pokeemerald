#include "global.h"
#include "wild_override.h"
#include "pokemon.h"
#include "constants/species.h"

static EWRAM_DATA struct WildOverrideState sWildOverride = {0};

bool8 WildOverride_IsActive(void)
{
    return sWildOverride.active;
}

bool8 WildOverride_Validate(const struct WildOverrideConfig *config)
{
    u16 nationalDexNum;

    if (config == NULL)
        return FALSE;

    if (config->species == SPECIES_NONE || config->species == SPECIES_EGG)
        return FALSE;

    if (config->species >= NUM_SPECIES)
        return FALSE;

    nationalDexNum = SpeciesToNationalPokedexNum(config->species);
    if (nationalDexNum == 0 || nationalDexNum > WILD_OVERRIDE_MAX_NATIONAL_DEX)
        return FALSE;

    if (config->level != WILD_OVERRIDE_NATURAL_LEVEL
        && (config->level < 1 || config->level > WILD_OVERRIDE_MAX_LEVEL))
        return FALSE;

    if (config->mode != WILD_OVERRIDE_ONCE && config->mode != WILD_OVERRIDE_PERSISTENT)
        return FALSE;

    if (config->shiny != WILD_OVERRIDE_SHINY_NATURAL && config->shiny != WILD_OVERRIDE_SHINY_FORCED)
        return FALSE;

    return TRUE;
}

bool8 WildOverride_Activate(const struct WildOverrideConfig *config)
{
    if (!WildOverride_Validate(config))
        return FALSE;

    sWildOverride.config = *config;
    sWildOverride.active = TRUE;
    sWildOverride.pending = FALSE;
    return TRUE;
}

void WildOverride_Clear(void)
{
    sWildOverride.config.species = SPECIES_NONE;
    sWildOverride.config.level = WILD_OVERRIDE_NATURAL_LEVEL;
    sWildOverride.config.mode = WILD_OVERRIDE_ONCE;
    sWildOverride.config.shiny = WILD_OVERRIDE_SHINY_NATURAL;
    sWildOverride.active = FALSE;
    sWildOverride.pending = FALSE;
}

void WildOverride_GetConfig(struct WildOverrideConfig *config)
{
    if (config == NULL)
        return;

    if (sWildOverride.active)
    {
        *config = sWildOverride.config;
    }
    else
    {
        config->species = SPECIES_NONE;
        config->level = WILD_OVERRIDE_NATURAL_LEVEL;
        config->mode = WILD_OVERRIDE_ONCE;
        config->shiny = WILD_OVERRIDE_SHINY_NATURAL;
    }
}

bool8 WildOverride_Resolve(u16 originalSpecies, u8 originalLevel,
                           bool8 eligible, struct WildEncounterParams *result)
{
    if (result == NULL)
        return FALSE;

    result->species = originalSpecies;
    result->level = originalLevel;
    result->forceShiny = FALSE;
    result->overridden = FALSE;

    if (!eligible || !sWildOverride.active)
        return FALSE;

    result->species = sWildOverride.config.species;
    if (sWildOverride.config.level == WILD_OVERRIDE_NATURAL_LEVEL)
        result->level = originalLevel;
    else
        result->level = sWildOverride.config.level;
    result->forceShiny = (sWildOverride.config.shiny == WILD_OVERRIDE_SHINY_FORCED);
    result->overridden = TRUE;

    sWildOverride.pending = TRUE;
    return TRUE;
}

void WildOverride_OnEncounterStarted(void)
{
    if (!sWildOverride.active || !sWildOverride.pending)
        return;

    if (sWildOverride.config.mode == WILD_OVERRIDE_ONCE)
        sWildOverride.active = FALSE;

    sWildOverride.pending = FALSE;
}

void WildOverride_Reset(void)
{
    WildOverride_Clear();
}
