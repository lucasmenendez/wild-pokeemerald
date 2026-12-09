#include "global.h"
#include "characters.h"
#include "poketutor_text.h"

// Header and section labels.
const u8 gText_PokeTutorTitle[] = _("Tutor");
const u8 gText_PokeTutorTeam[] = _("TEAM");
const u8 gText_PokeTutorMoves[] = _("MOVES");
const u8 gText_PokeTutorCurrent[] = _("CURRENT");
const u8 gText_PokeTutorLevelPrefix[] = _("Lv.");

// Move row states and empty states.
const u8 gText_PokeTutorCanLearn[] = _("Can learn");
const u8 gText_PokeTutorAlreadyKnown[] = _("Already known");
const u8 gText_PokeTutorHmRequired[] = _("HM required");
const u8 gText_PokeTutorNoPokemon[] = _("No Pokémon available");
const u8 gText_PokeTutorNoMoves[] = _("No moves");

// Replacement prompt. The native gText_PkmnNeedsToReplaceMove uses page breaks
// that need the scrolling message box; the Tutor dialog is static, so this is
// the same question in two lines.
const u8 gText_PokeTutorReplacePrompt[] = _("{STR_VAR_1} already knows four moves.\nReplace a move with {STR_VAR_2}?");
const u8 gText_PokeTutorSpace[] = _(" ");
// Font glyph code (not translatable): the "HM required" row marker.
const u8 gText_PokeTutorCross[] = { CHAR_MULT_SIGN, EOS };

// Footer hints.
const u8 gText_PokeTutorHintTeam[] = _("{A_BUTTON} SELECT   {B_BUTTON} BACK");
const u8 gText_PokeTutorHintSheet[] = _("{A_BUTTON} LEARN   {B_BUTTON} BACK");
const u8 gText_PokeTutorHintConfirm[] = _("{A_BUTTON} SELECT   {B_BUTTON} CANCEL");
const u8 gText_PokeTutorHintOk[] = _("{A_BUTTON} OK");
const u8 gText_PokeTutorHintBack[] = _("{B_BUTTON} BACK");
