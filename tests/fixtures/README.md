# Test fixtures

These files are independent reference data. They contain no original game
assets.

`weapons-srd-5.2.1.tsv` is a separate, source-verified table of all 38 weapons
from SRD 5.2.1 p.91. Tests compare every definition/property, including exact
quarter-pound/copper units, without reading expected values from implementation.

`armor-srd-5.2.1.tsv` is an independent transcription of the SRD 5.2.1 p. 92
table. Its thirteen rows cover twelve suits and Shield. Times are seconds;
Shield's zero times denote a Utilize action, not a free equipment change.

`spell-offer-baseline.txt` records the spell offers each class sees. The spell
table test writes it when it is missing and otherwise compares against it.

`creation_clicks.log` is a player's character-creation session, the `ui:`
lines of the game log: characters made one after another on one screen, a Goliath among
them. `opengold_godot_creation_replay` repeats the clicks on the real screen
and fails when one does not stick or shows an error (stuck Giant Ancestry,
Elven Lineage and Divine Order radios, before f2c94a0d).

## Save migration fixtures

`v59-buck.ogs` and `v59-vault.ogs` are frozen output of the version 59 writer.
They contain a synthetic Countdown warrior with 4 HP, 4,567 credits, three
items of type 15, two alternate items of type 31, and a separate vault with
57 platinum. `opengold_save_tests` checks the migrated records and second-save
round trip without installed games.

`v60-champions.ogs` is frozen output of the version 60 writer, with a knight,
a fighter and seven pooled denominations. The Champions outpost regression
checks how the version 59 and 60 readers distribute those holdings and how
the current writer preserves them.

`mt19937-libstdcxx-5489-1000.txt` is the text `std::mt19937` writes from
libstdc++ (GCC 13) after seed 5489 and 1,000 draws: 624 words and the
position, the form the project's own script dice save in.
`opengold_mersenne_twister_tests` reads it and writes it again.
