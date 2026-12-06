#ifndef GUARD_POKEPICKER_H
#define GUARD_POKEPICKER_H

// Overlay menu drawn on top of the overworld. It preserves and restores the
// object event lock state and the player control state by itself.
void PokePicker_Show(void);
void PokePicker_Destroy(void);

#endif // GUARD_POKEPICKER_H
