"""
Sunken Temple build D6H, Wake the Dreamer: the Shade of Eranikus's hard mode (heroic only, human only)
(.agents/plans/sunken-temple-build/sunken-temple-build.HANDOFF.md s3.5 D6H, s3.6; build spec
docs/dungeons/sunken-temple-rework.md). WP-D6H owns this file: its spells sit in kSpellsShadeHardMode 224160-224239,
its creatures in 302175-302189 and its GO 301629 (the font's fallback twin) (modules/mod-dungeon-bosses
src/SunkenTemple/SunkenTempleRework.h).

WP-S0 declares nothing here. The trigger: the Essence Font 148512 (GO spawn 14724; ScriptName go_essence_font_wake,
bound by the S0 rev; its gossip sends SetGuidData(DATA_SHADE_HM_TOGGLE 110, player)); the instance keeps the flag
(DATA_SHADE_HM_ARMED 102, saved), decides the pull and writes the kill slot 15. The engine side is the package (the
boss's Fight header) and the instance.
"""
