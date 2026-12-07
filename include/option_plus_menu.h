#ifndef GUARD_OPTION_PLUS_MENU_H
#define GUARD_OPTION_PLUS_MENU_H

void CB2_InitOptionPlusMenu(void);

// Scoped PokePhone mode: the Main list is filtered to HUD + CANCEL, Custom and
// Sound are unreachable, HUD lives in EWRAM and CANCEL returns through
// gMain.savedCallback. Always reset to FALSE when leaving the menu.
void OptionPlusMenu_SetPokePhoneMode(bool8 enabled);
bool8 OptionPlusMenu_IsPokePhoneMode(void);

#endif // GUARD_OPTION_PLUS_MENU_H
