#ifndef GUARD_POKEPICKER_H
#define GUARD_POKEPICKER_H

// Dedicated PokePicker screen (240x160, native tiled BG). Opened from the START
// menu and closed back to the overworld with CB2_ReturnToField.
void CB2_OpenPokePicker(void);
void PokePickerExitToField(void);
void Task_PokePicker(u8 taskId);

#endif // GUARD_POKEPICKER_H
