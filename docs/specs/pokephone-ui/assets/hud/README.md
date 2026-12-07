# PokePhone HUD — left aligned

240×8 px. All widgets are packed against the left edge, with a 2 px left margin, 4 px between widgets, and 1 px between each 8×8 icon and its counter. Widgets grow rightward as counters gain digits or apps are added. The right area stays empty.

Source: https://github.com/resetes12/pokeemerald/tree/master/graphics/battle_interface
- ball.png: original ball_caught_indicator.png
- numbers.png: original numbers1.png (blank tile, then digits 0–9)
- ball-transparent.png: palette index 0 transparent
- digits-transparent.png: extracted digits 0–9, 8×8 each, recolored for the light bar
- bar-empty.png: empty bar
- bar-example.png: three widgets (32, 1, 5)
- bar-single.png: one widget (5)
- bar-four.png: four widgets (32, 1, 5, 120)
- bar-preview.png: 6× nearest-neighbor preview

The same icon is repeated for demonstration. PNG compositions are RGBA mockups, not compiled or tested in the ROM.
