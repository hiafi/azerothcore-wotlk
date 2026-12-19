"""
Sunken Temple build D7H, The Wardens Return: Atal'alarion's hard mode (heroic only, human only)
(.agents/plans/sunken-temple-build/sunken-temple-build.HANDOFF.md s3.5 D7H, s3.6; build spec
docs/dungeons/sunken-temple-rework.md). WP-D7H owns this file: its spells sit in kSpellsAtalHardMode 224370-224449,
its creatures in 302195-302209 (the six pit Defenders and their adds) (modules/mod-dungeon-bosses
src/SunkenTemple/SunkenTempleRework.h).

WP-S0 declares nothing here. The trigger: the sixth statue lit in order on heroic (the instance's
go_sunk_atalai_statue path); the instance keeps the flag (DATA_ATAL_HM_ARMED 104, saved), decides the pull and writes
the kill slot 16. The engine side is the package (the boss's Fight header) and the instance.
"""
