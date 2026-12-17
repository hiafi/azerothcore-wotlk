"""
Maraudon hard mode item effects: the two look-only helpers (the Maraudon gear stage, MARG-HM; HANDOFF section 4.3).
The spells are source/items/maraudon_hard_mode_effects.py; the creatures are the HM slice of the `maraudon_items`
reservation's creatures (source/ids.yaml): 301381-301382 (301380 is FX's mine, 301383-301384 spare). Self-contained
columns (the source/npcs/blackfathom_deeps/hard_mode_items.py way): no build file is imported.

  301381  Spectral Khan   spell_mara_item_call_of_the_first_khans (modules/mod-dungeon-bosses
                          src/Maraudon/maraudon_hard_mode_items.cpp) sets it beside the wearer when the Chain of the
                          First Khans procs and charges it at the enemy; the hit (218975) is the wearer's, cast from the
                          wearer's event queue on arrival. It fades on its own (a timed summon). A stock centaur spirit
                          display (12371, one of the three the HANDOFF names for the Khan; the build's ghosts and Khans
                          wear them too, a look twin the HANDOFF accepts).
  301382  Zaetar's Bloom  spell_mara_item_zaetars_bloom sets it at the ally's feet when Zaetar's Last Breath procs: the
                          bloom's look for its 6 sec (a timed summon); a new bloom of the same wearer replaces it. The
                          stock Wild Flower's look (creature 27870, display 24890, its stock scale 8.82): no stock
                          ground visual reads as a bloom, and Tranquility's circle (SV 11144) is the build's.

A look the players never target and that never takes part (the source/npcs/maraudon/items.py and Stratholme helper
way): not selectable and not attackable, friendly to all (faction 35), no loot, no XP, no melee (DamageModifier 0),
passive (the script sets REACT_PASSIVE), no script and no AI of its own. The Khan moves (the script's charge); the bloom
never does. Neither look was checked in game.
"""

from lib.dsl.registry import creature_model, creature_template

# The Stratholme helper's columns (source/npcs/stratholme/items.py), copied: not selectable and not attackable
# (UNIT_FLAG_NON_ATTACKABLE 0x2 | UNIT_FLAG_NOT_SELECTABLE 0x02000000), no loot, no XP (flags_extra 0x40), no melee
# (DamageModifier 0), faction 35.
_HELPER = dict(
    subname='', IconName='', exp=0, npcflag=0, speed_walk=1.0, speed_run=1.14286, speed_swim=1.0, speed_flight=1.0,
    detection_range=0.0, dmgschool=0, BaseAttackTime=2000, RangeAttackTime=2000, BaseVariance=1.0, RangeVariance=1.0,
    unit_flags=0x2 | 0x02000000, unit_flags2=2048, dynamicflags=0, family=0, type_flags=0, PetSpellDataId=0,
    VehicleId=0, MovementType=0, HoverHeight=1.0, HealthModifier=1.0, ManaModifier=1.0, ArmorModifier=1.0,
    DamageModifier=0.0, ExperienceModifier=1.0, RacialLeader=0, movementId=0, RegenHealth=1, CreatureImmunitiesId=0,
    flags_extra=0x40, AIName='', VerifiedBuild=0, lootid=0, pickpocketloot=0, skinloot=0, mingold=0, maxgold=0,
    faction=35, minlevel=60, maxlevel=60, rank=0, unit_class=1, ScriptName='',
)

_TYPE_HUMANOID = 7              # a centaur
_TYPE_NOT_SPECIFIED = 10        # the stock Wild Flower 27870's
_DISPLAY_CENTAUR_SPIRIT = 12371  # a stock centaur spirit (HANDOFF section 4: 12371, 12372, 12374)
_DISPLAY_WILD_FLOWER = 24890     # the stock Wild Flower 27870's first display
_WILD_FLOWER_SCALE = 8.82        # the stock Wild Flower 27870's DisplayScale

spectral_khan_301381 = creature_template(301381, 'Spectral Khan', type=_TYPE_HUMANOID, **_HELPER)
creature_model(301381, display_id=_DISPLAY_CENTAUR_SPIRIT, scale=1.0, idx=0)

zaetars_bloom_301382 = creature_template(301382, "Zaetar's Bloom", type=_TYPE_NOT_SPECIFIED, **_HELPER)
creature_model(301382, display_id=_DISPLAY_WILD_FLOWER, scale=_WILD_FLOWER_SCALE, idx=0)
