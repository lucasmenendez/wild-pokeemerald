#include "global.h"
#include "main.h"
#include "option_plus_menu.h"
#include "pokephone.h"
#include "pokephone_hud.h"

// PokePhone Options = the real Option Plus menu in scoped mode. The phone Home
// callback is restored through gMain.savedCallback. The HUD is destroyed before
// the menu opens and is not recreated until the field regains control.
void CB2_OpenPokePhoneOptions(void)
{
    if (gMain.state == 0)
    {
        PokePhoneHud_Hide();
        OptionPlusMenu_SetPokePhoneMode(TRUE);
        gMain.savedCallback = CB2_OpenPokePhone;
    }

    CB2_InitOptionPlusMenu();
}
