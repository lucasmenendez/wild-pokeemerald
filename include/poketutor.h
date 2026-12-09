#ifndef GUARD_POKETUTOR_H
#define GUARD_POKETUTOR_H

// PokeTutor: PokePhone Home app that teaches any move from a party Pokémon's
// full learnset (level-up + pre-evolutions, TM/HM, tutor and egg) without
// consuming TM/HM items.
void CB2_OpenPokeTutor(void);
void CB2_PokeTutorReturnFromSelectMove(void);
void PokeTutor_SetReturnTarget(u8 target);

// Where B/START on the root Tutor screen leaves the scene. Defaults to FIELD.
enum
{
    POKE_TUTOR_RETURN_FIELD,
    POKE_TUTOR_RETURN_PHONE,
};

#endif // GUARD_POKETUTOR_H
