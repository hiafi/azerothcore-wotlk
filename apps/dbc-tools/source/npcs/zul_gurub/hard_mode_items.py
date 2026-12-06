"""
Zul'Gurub item effects: the look-only helpers the hard mode items show (the gear HANDOFF section 5.2). The spells are
source/items/zul_gurub_hard_mode_effects.py; the creatures are the `zul_gurub_items` reservation's creature slice
301340-301349 (source/ids.yaml): 301340 the spiderling (ZGG-FX1), 301341 the panther and 301342-301346 the five loa
(ZGG-FX2), 301347-301349 spare. Self-contained: it never imports the dungeon build's npcs/zul_gurub helpers.

Each helper is a look the players never target and that never takes part, the Uldaman Waking Earthen way
(source/npcs/uldaman/hard_mode_items.py): not selectable and not attackable, friendly to all (faction 35, so nothing
aggroes on it and it aggroes nothing), no loot, no XP, no melee (DamageModifier 0), passive (the script sets
REACT_PASSIVE), no script and no AI of its own. Its "attacks" are the wearer's own potency spells.

  301340  Broodmother's Spiderling  Broodmother's Silk Leggings: spell_zg_item_spiderling_bite (modules/
                                    mod-dungeon-bosses src/ZulGurub/hard_mode_items.cpp) summons it beside the bitten
                                    enemy for the bite's 10 sec and sends it away when the bite ends. The Spawn of
                                    Mar'li model (display 15136, creature 15041) at half scale, so it never reads as
                                    one of Mar'li's own spawn (full size) in the fight that drops the Leggings.
  301341  Shadow Panther            Mark of Arlokk: spell_zg_item_shadow_panther brings it beside the marked enemy for
                                    the mark's 10 sec (the spiderling's way). The Zulian Prowler model (display 613,
                                    creature 15101) at 0.6 scale, smaller than Arlokk's own prowlers.
  301342  Shirvallah                Bulwark of the Five Loa, the five loa (spell_zg_item_loa_aid): each follows the
  301343  Bethekk                   wearer for its aid's 10 sec and leaves when the aid ends or the wearer dies or
  301344  Hethiss                   leaves combat. Stock ZG beast models: the Zulian Tiger (display 11031, creature
  301345  Hir'eek                   11361), the Zulian Panther (633, 11365), the Razzashi Cobra (14559, 11373), the
  301346  Shadra                    Frenzied Bloodseeker Bat (14562, 14965) and the Razzashi Venombrood (14950, 14532),
                                    at 0.8 scale (the bat at 1.0).
"""

from lib.dsl.registry import creature_model, creature_template

# The Uldaman Waking Earthen's helper columns (source/npcs/uldaman/hard_mode_items.py), copied: not selectable and not
# attackable (UNIT_FLAG_NON_ATTACKABLE 0x2 | UNIT_FLAG_NOT_SELECTABLE 0x02000000), no loot, no XP (flags_extra 0x40),
# no melee (DamageModifier 0), faction 35.
_HELPER = dict(
    subname='', IconName='', exp=0, npcflag=0, speed_walk=1.0, speed_run=1.71429, speed_swim=1.0, speed_flight=1.0,
    detection_range=0.0, dmgschool=0, BaseAttackTime=2000, RangeAttackTime=2000, BaseVariance=1.0, RangeVariance=1.0,
    unit_flags=0x2 | 0x02000000, unit_flags2=2048, dynamicflags=0, family=0, type_flags=0, PetSpellDataId=0,
    VehicleId=0, MovementType=0, HoverHeight=1.0, HealthModifier=1.0, ManaModifier=1.0, ArmorModifier=1.0,
    DamageModifier=0.0, ExperienceModifier=1.0, RacialLeader=0, movementId=0, RegenHealth=1, CreatureImmunitiesId=0,
    flags_extra=0x40, AIName='', VerifiedBuild=0, lootid=0, pickpocketloot=0, skinloot=0, mingold=0, maxgold=0,
    faction=35, minlevel=60, maxlevel=60, rank=0, unit_class=1, ScriptName='',
)

_TYPE_BEAST = 1                     # the stock Spawn of Mar'li's type
_DISPLAY_SPAWN_OF_MARLI = 15136     # creature_template_model 15041 (Spawn of Mar'li)
_SPIDERLING_SCALE = 0.5             # half Mar'li's spawn: the wearer's own, at a glance

broodmothers_spiderling_301340 = creature_template(301340, "Broodmother's Spiderling", type=_TYPE_BEAST, **_HELPER)
creature_model(301340, display_id=_DISPLAY_SPAWN_OF_MARLI, scale=_SPIDERLING_SCALE, idx=0)

# --- ZGG-FX2: the Mark of Arlokk's panther and the Bulwark's five loa ------------------------------------------------

_DISPLAY_ZULIAN_PROWLER = 613       # creature_template_model 15101 (Zulian Prowler), black tiger
_DISPLAY_ZULIAN_TIGER = 11031       # 11361 (Zulian Tiger), red tiger
_DISPLAY_ZULIAN_PANTHER = 633       # 11365 (Zulian Panther), black tiger
_DISPLAY_RAZZASHI_COBRA = 14559     # 11373 (Razzashi Cobra), white serpent
_DISPLAY_BLOODSEEKER_BAT = 14562    # 14965 (Frenzied Bloodseeker Bat)
_DISPLAY_RAZZASHI_VENOMBROOD = 14950  # 14532 (Razzashi Venombrood), cave spider
_PANTHER_SCALE = 0.6
_LOA_SCALE = 0.8

shadow_panther_301341 = creature_template(301341, 'Shadow Panther', type=_TYPE_BEAST, **_HELPER)
creature_model(301341, display_id=_DISPLAY_ZULIAN_PROWLER, scale=_PANTHER_SCALE, idx=0)

shirvallah_301342 = creature_template(301342, 'Shirvallah', type=_TYPE_BEAST, **_HELPER)
creature_model(301342, display_id=_DISPLAY_ZULIAN_TIGER, scale=_LOA_SCALE, idx=0)
bethekk_301343 = creature_template(301343, 'Bethekk', type=_TYPE_BEAST, **_HELPER)
creature_model(301343, display_id=_DISPLAY_ZULIAN_PANTHER, scale=_LOA_SCALE, idx=0)
hethiss_301344 = creature_template(301344, 'Hethiss', type=_TYPE_BEAST, **_HELPER)
creature_model(301344, display_id=_DISPLAY_RAZZASHI_COBRA, scale=_LOA_SCALE, idx=0)
hireek_301345 = creature_template(301345, "Hir'eek", type=_TYPE_BEAST, **_HELPER)
creature_model(301345, display_id=_DISPLAY_BLOODSEEKER_BAT, scale=1.0, idx=0)
shadra_301346 = creature_template(301346, 'Shadra', type=_TYPE_BEAST, **_HELPER)
creature_model(301346, display_id=_DISPLAY_RAZZASHI_VENOMBROOD, scale=_LOA_SCALE, idx=0)
