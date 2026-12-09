#include "global.h"
#include "characters.h"
#include "pokephone_text.h"

// START entry and Home title.
const u8 gText_MenuPokePhone[] = _("PokePhone");
const u8 gText_PokePhoneTitle[] = _("PokePhone");

// Home app list.
const u8 gText_PokePhoneAppPokePicker[] = _("PokePicker");
const u8 gText_PokePhoneAppOptions[] = _("Options");
const u8 gText_PokePhoneAppPokePills[] = _("PokePills");
const u8 gText_PokePhoneAppTutor[] = _("Tutor");

// Home footer and defensive empty state. The A/B glyphs are native button
// icons blitted by Phone_DrawFooter, so the strings carry the labels only.
const u8 gText_PokePhoneFooterOpen[] = _("OPEN");
const u8 gText_PokePhoneFooterClose[] = _("CLOSE");
const u8 gText_PokePhoneEmpty[] = _("No apps installed.");

// Options (Option Plus in PokePhone mode).
const u8 gText_PokePhoneOptionsTopbar[] = _("PokePhone Options");
const u8 gText_PokePhoneHud[] = _("HUD");
const u8 gText_PokePhoneOn[] = _("ON");
const u8 gText_PokePhoneOff[] = _("OFF");
const u8 gText_PokePhoneCancel[] = _("CANCEL");
const u8 gText_PokePhoneHudDescriptionOn[] = _("Show the PokePhone HUD.");
const u8 gText_PokePhoneHudDescriptionOff[] = _("Hide the PokePhone HUD.");

// PokePills (Options row, Home app prompt and HUD counter).
const u8 gText_PokePills[] = _("PokePills");
const u8 gText_PokePillsDescriptionOn[] = _("ON shows the HUD counter and enables\nthe Home app. OFF hides both.");
const u8 gText_PokePillsDescriptionOff[] = _("OFF hides the HUD and disables it.\nTurn it on to use the Home app.");
// Home app prompt, drawn in the phone's message window while the Home stays open.
const u8 gText_PokePillsHomeConfirm[] = _("Use a PokePill?  {A_BUTTON} YES  {B_BUTTON} NO");
const u8 gText_PokePillsHomeHealthy[] = _("Party is healthy.  {A_BUTTON}/{B_BUTTON} close");
const u8 gText_PokePillsHomeEmpty[] = _("No PokePills left.  {A_BUTTON}/{B_BUTTON} close");
const u8 gText_PokePillsHomeOff[] = _("PokePills are OFF. Turn them on in Options.");
