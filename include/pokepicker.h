#ifndef GUARD_POKEPICKER_H
#define GUARD_POKEPICKER_H

#include "pokephone_ui.h"

// Dedicated PokePicker screen (240x160, native tiled BG). Opened from the START
// menu and closed back to the overworld with CB2_ReturnToField.
void CB2_OpenPokePicker(void);
void PokePickerExitToField(void);
void PokePickerExitToPhone(void);
void Task_PokePicker(u8 taskId);

// Where a root-level B/START leaves PokePicker. SUCCESS always returns to the
// field (R5). Defaults to FIELD when no target was requested.
enum
{
    POKE_PICKER_RETURN_FIELD,
    POKE_PICKER_RETURN_PHONE,
};

void PokePicker_SetReturnTarget(u8 target);

#endif // GUARD_POKEPICKER_H
