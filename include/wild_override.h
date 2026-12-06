#ifndef GUARD_WILD_OVERRIDE_H
#define GUARD_WILD_OVERRIDE_H

#include "constants/pokedex.h"

enum WildOverrideMode
{
    WILD_OVERRIDE_ONCE,
    WILD_OVERRIDE_PERSISTENT,
};

enum WildOverrideShiny
{
    WILD_OVERRIDE_SHINY_NATURAL,
    WILD_OVERRIDE_SHINY_FORCED,
};

#define WILD_OVERRIDE_NATURAL_LEVEL 0
#define WILD_OVERRIDE_MAX_NATIONAL_DEX NATIONAL_DEX_DEOXYS
#define WILD_OVERRIDE_MAX_LEVEL 100

struct WildOverrideConfig
{
    u16 species; // internal species id, not a national dex number
    u8 level;    // WILD_OVERRIDE_NATURAL_LEVEL or 1-100
    u8 mode;
    u8 shiny;
};

struct WildOverrideState
{
    struct WildOverrideConfig config;
    bool8 active;
    bool8 pending; // applied to the current battle, ONCE not consumed yet
};

struct WildEncounterParams
{
    u16 species;
    u8 level;
    bool8 forceShiny;
    bool8 overridden;
};

bool8 WildOverride_IsActive(void);
bool8 WildOverride_Validate(const struct WildOverrideConfig *config);
bool8 WildOverride_Activate(const struct WildOverrideConfig *config);
void WildOverride_Clear(void);
void WildOverride_GetConfig(struct WildOverrideConfig *config);
bool8 WildOverride_Resolve(u16 originalSpecies, u8 originalLevel,
                           bool8 eligible, struct WildEncounterParams *result);
void WildOverride_OnEncounterStarted(void);
void WildOverride_Reset(void);

#endif // GUARD_WILD_OVERRIDE_H
