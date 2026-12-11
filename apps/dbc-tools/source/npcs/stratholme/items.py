"""
Stratholme item effects: the look-only helper Cannonball Runner's Use shows (dps trinket effects stage 1, 2026-12-10,
.agents/plans/dps-trinket-effects/). The spells are source/items/stratholme_effects.py; the creature is the first of the
`stratholme_items` reservation's creature slice 300470-300474 (source/ids.yaml), 300471-300474 spare.

  300470  Crimson Cannon   Cannonball Runner: spell_strat_item_cannonball_runner (modules/mod-dungeon-bosses
                           src/DpsTrinkets/dps_trinkets.cpp) sets it beside the wearer on the Use (205675), makes it
                           cast the shot's look (205676) at the wearer's target every 2 sec and despawns it when the
                           Use ends. The damage is the wearer's own potency spell (205677). The stock Crimson Cannon's
                           look (creature 11199, display 10753), under its own entry.

A look the players never target and that never takes part (the Wailing Caverns Ripclaw way,
source/npcs/wailing_caverns/items.py): not selectable and not attackable, friendly to all (faction 35), no loot, no XP,
no melee (DamageModifier 0), passive (the script sets REACT_PASSIVE), no script and no AI of its own, never moves.
"""

from lib.dsl.registry import creature_model, creature_template

# The Wailing Caverns helper's columns (source/npcs/wailing_caverns/items.py), copied: not selectable and not
# attackable (UNIT_FLAG_NON_ATTACKABLE 0x2 | UNIT_FLAG_NOT_SELECTABLE 0x02000000), no loot, no XP (flags_extra 0x40),
# no melee (DamageModifier 0), faction 35.
_HELPER = dict(
    subname='', IconName='', exp=0, npcflag=0, speed_walk=1.0, speed_run=1.14286, speed_swim=1.0, speed_flight=1.0,
    detection_range=0.0, dmgschool=0, BaseAttackTime=2000, RangeAttackTime=2000, BaseVariance=1.0, RangeVariance=1.0,
    unit_flags=0x2 | 0x02000000, unit_flags2=2048, dynamicflags=0, family=0, type_flags=0, PetSpellDataId=0,
    VehicleId=0, MovementType=0, HoverHeight=1.0, HealthModifier=1.0, ManaModifier=1.0, ArmorModifier=1.0,
    DamageModifier=0.0, ExperienceModifier=1.0, RacialLeader=0, movementId=0, RegenHealth=1, CreatureImmunitiesId=0,
    flags_extra=0x40, AIName='', VerifiedBuild=0, lootid=0, pickpocketloot=0, skinloot=0, mingold=0, maxgold=0,
    faction=35, minlevel=60, maxlevel=60, rank=0, unit_class=1, ScriptName='',
)

_TYPE_MECHANICAL = 9            # the stock 11199's
_DISPLAY_CRIMSON_CANNON = 10753  # the stock 11199's

crimson_cannon_300470 = creature_template(300470, 'Crimson Cannon', type=_TYPE_MECHANICAL, **_HELPER)
creature_model(300470, display_id=_DISPLAY_CRIMSON_CANNON, scale=1.0, idx=0)
