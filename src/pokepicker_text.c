#include "global.h"
#include "characters.h"
#include "pokepicker_text.h"

const u8 gText_MenuPokePicker[] = _("PokePicker");
const u8 gText_MenuPokePickerActive[] = _("PokePicker+");

const u8 gText_PokePickerTitle[] = _("PokePicker");
const u8 gText_PokePickerSpecies[] = _("SPECIES");
const u8 gText_PokePickerChangeShort[] = _("CHANGE");
const u8 gText_PokePickerLevel[] = _("LEVEL");
const u8 gText_PokePickerMode[] = _("MODE");
const u8 gText_PokePickerShiny[] = _("SHINY");
const u8 gText_PokePickerActivate[] = _("ACTIVATE PICK");
const u8 gText_PokePickerNatural[] = _("NATURAL");
const u8 gText_PokePickerOnce[] = _("ONCE");
const u8 gText_PokePickerPersistent[] = _("PERSISTENT");
const u8 gText_PokePickerForced[] = _("FORCED");
const u8 gText_PokePickerYes[] = _("YES");
const u8 gText_PokePickerNo[] = _("NO");
const u8 gText_PokePickerPinActive[] = _("PICK ACTIVE");
const u8 gText_PokePickerNoPin[] = _("NO PICK");
const u8 gText_PokePickerClearQuestion[] = _("CLEAR PIN?");
const u8 gText_PokePickerWarningTitle[] = _("TEMPORARY PICK");
const u8 gText_PokePickerWarning[] = _("PICK IS NOT SAVED.\nLOST ON LOAD OR RESET.\nACTIVATE ANYWAY?");
const u8 gText_PokePickerInvalid[] = _("INVALID VALUE");
const u8 gText_PokePickerActivated[] = _("PICK ACTIVATED!");
const u8 gText_PokePickerNoPrefix[] = _("NO.");
const u8 gText_PokePickerJump[] = _("JUMP TO SPECIES");
const u8 gText_PokePickerCursor[] = _("▶");

// Task 5: SPECIES selector and numeric JUMP.
const u8 gText_PokePickerSelectSpecies[] = _("SELECT SPECIES");
const u8 gText_PokePickerNationalDex[] = _("NATIONAL DEX: 001-386");
const u8 gText_PokePickerInvalidNumber[] = _("INVALID NUMBER");
// Font glyph codes (not translatable): the JUMP screen arrows.
const u8 gText_PokePickerArrowUp[] = { CHAR_UP_ARROW, 0 };
const u8 gText_PokePickerArrowDown[] = { CHAR_DOWN_ARROW, 0 };
const u8 gText_PokePickerDash[] = _("-");
const u8 gText_PokePickerChevronLeft[] = _("<");
const u8 gText_PokePickerChevronRight[] = _(">");
const u8 gText_PokePickerSpace[] = _(" ");

// Footer action labels; the button itself is drawn with a project icon.
const u8 gText_PokePickerActionSelect[] = _("SELECT");
const u8 gText_PokePickerActionPick[] = _("PICK");
const u8 gText_PokePickerActionJump[] = _("JUMP");
const u8 gText_PokePickerActionBack[] = _("BACK");
const u8 gText_PokePickerActionConfirm[] = _("CONFIRM");
const u8 gText_PokePickerActionCancel[] = _("CANCEL");

// Task 6: ACTIVE state and shared dialogs.
const u8 gText_PokePickerNextEncounter[] = _("NEXT ENCOUNTER");
const u8 gText_PokePickerEligibleEncounters[] = _("ELIGIBLE ENCOUNTERS");
const u8 gText_PokePickerWaitingForBattle[] = _("WAITING FOR BATTLE");
const u8 gText_PokePickerUntilDeactivated[] = _("UNTIL DEACTIVATED");
const u8 gText_PokePickerDeactivate[] = _("DEACTIVATE PICK?");
const u8 gText_PokePickerDeactivateButton[] = _("DEACTIVATE PICK");
const u8 gText_PokePickerDeactivateBody[] = _("WILD ENCOUNTERS WILL RETURN TO NORMAL.");
const u8 gText_PokePickerActionDeactivate[] = _("DEACTIVATE");
const u8 gText_PokePickerActionMove[] = _("MOVE");
const u8 gText_PokePickerReturnToField[] = _("A/B RETURN TO FIELD");
const u8 gText_PokePickerReturn[] = _("A/B RETURN");
