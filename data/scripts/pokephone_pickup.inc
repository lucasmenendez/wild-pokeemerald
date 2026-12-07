@ PokePhone acquisition (Task 4).
@ Shared by the object placed in front of the GameCube in the player's bedroom
@ (LittlerootTown_BrendansHouse_2F) and in the rival's bedroom
@ (LittlerootTown_MaysHouse_2F). The object event is hidden by
@ FLAG_POKEPHONE_OWNED, so the item can only be obtained once.

PokePhone_EventScript_Pickup::
	lock
	faceplayer
	goto_if_set FLAG_POKEPHONE_OWNED, PokePhone_EventScript_AlreadyOwned
	msgbox PokePhone_Text_Found, MSGBOX_DEFAULT
	closemessage
	giveitem ITEM_POKEPHONE
	goto_if_eq VAR_RESULT, FALSE, Common_EventScript_ShowBagIsFull
	playfanfare MUS_OBTAIN_ITEM
	msgbox PokePhone_Text_Obtained, MSGBOX_DEFAULT
	waitfanfare
	setflag FLAG_POKEPHONE_OWNED
	removeobject VAR_LAST_TALKED
	release
	end

@ Defensive: the hide flag keeps the object from spawning once owned, but the
@ script can still be reached if the flag is set externally (debug tools).
PokePhone_EventScript_AlreadyOwned::
	msgbox PokePhone_Text_AlreadyOwned, MSGBOX_DEFAULT
	release
	end

PokePhone_Text_Found:
	.string "A PokePhone is sitting in front of\n"
	.string "the GameCube.\p"
	.string "It looks like a welcome gift for\n"
	.string "the new Trainer!$"

PokePhone_Text_Obtained:
	.string "{PLAYER} obtained the PokePhone!\p"
	.string "It was stored in the Key Items Pocket.\n"
	.string "Press START to open it.$"

PokePhone_Text_AlreadyOwned:
	.string "The PokePhone is already in your\n"
	.string "Key Items Pocket.$"
