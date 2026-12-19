"""
Sunken Temple item effects: the look-only whelp Dragon's Call calls (the Sunken Temple gear stage, STG-FX; HANDOFF
section 4.1, G13 A). The spells are source/items/sunken_temple_effects.py; the creature is the FX slice of the
`sunken_temple_items` reservation's creatures (source/ids.yaml): 301385; 301386 is the hard mode items' (STG-HM),
301387-301389 spare.

  301385  Emerald Dragon Whelp  spell_sunk_item_dragons_call_whelp (modules/mod-dungeon-bosses
                                src/SunkenTemple/sunken_temple_items.cpp) summons it beside the wearer when Dragon's
                                Call procs; it follows the wearer and, each tick of the whelp's clock (223113), spits
                                its look (223115) at the wearer's target while the wearer casts the breath (223114). It
                                deals nothing itself and despawns on its own (a timed summon). The stock Emerald Dragon
                                Whelp's look (creature 8776, display 694, the whelp the stock Dragon's Call 13049
                                summoned; 8776 itself is never edited).

A look the players never target and that never takes part (the Stratholme Crimson Cannon and Maraudon Dud Mine way,
source/npcs/maraudon/items.py): not selectable and not attackable, friendly to all (faction 35), no loot, no XP, no
melee (DamageModifier 0), passive (the script sets REACT_PASSIVE), no script and no AI of its own; it only follows the
wearer (the script's MoveFollow).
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

_TYPE_DRAGONKIN = 2             # the stock 8776's
_DISPLAY_EMERALD_DRAGON_WHELP = 694  # the stock Emerald Dragon Whelp 8776's

emerald_dragon_whelp_301385 = creature_template(301385, 'Emerald Dragon Whelp', type=_TYPE_DRAGONKIN, **_HELPER)
creature_model(301385, display_id=_DISPLAY_EMERALD_DRAGON_WHELP, scale=1.0, idx=0)
