#ifndef GUARD_WILD_OVERRIDE_MENU_H
#define GUARD_WILD_OVERRIDE_MENU_H

// Overlay menu drawn on top of the overworld. It preserves and restores the
// object event lock state and the player control state by itself.
void WildOverride_ShowMenu(void);
void WildOverride_DestroyMenu(void);

#endif // GUARD_WILD_OVERRIDE_MENU_H
