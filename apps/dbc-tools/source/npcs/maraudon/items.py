"""
Maraudon item effects: the look-only mine the Dud Detonator drops (the Maraudon gear stage, MARG-FX; HANDOFF section
4.1). The spells are source/items/maraudon_effects.py; the creature is the FX slice of the `maraudon_items`
reservation's creatures (source/ids.yaml): 301380; 301381-301382 are the hard mode items' (MARG-HM), 301383-301384
spare.

  301380  Dud Mine   spell_mara_item_dud_detonator_drop (modules/mod-dungeon-bosses src/Maraudon/maraudon_items.cpp)
                     sets it at the enemy's feet when the Dud Detonator procs; when the fuse (218941's duration) runs
                     out the wearer's event queue makes it cast the blast's look (218943) on itself and the wearer casts
                     the tier's blast (218942) at its spot; it despawns on its own (a timed summon). The stock
                     Proximity Bomb's look (creature 2665, display 277): no stock mine-sized ground visual exists, and
                     the stock land mine display 6271 is the build's Hypertech Mine.

A look the players never target and that never takes part (the Stratholme Crimson Cannon way,
source/npcs/stratholme/items.py): not selectable and not attackable, friendly to all (faction 35), no loot, no XP, no
melee (DamageModifier 0), passive (the script sets REACT_PASSIVE), no script and no AI of its own, never moves.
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

_TYPE_NOT_SPECIFIED = 10        # the stock 2665's
_DISPLAY_PROXIMITY_BOMB = 277   # the stock Proximity Bomb 2665's (and Syndicate Bomb 2637's)

dud_mine_301380 = creature_template(301380, 'Dud Mine', type=_TYPE_NOT_SPECIFIED, **_HELPER)
creature_model(301380, display_id=_DISPLAY_PROXIMITY_BOMB, scale=1.0, idx=0)
