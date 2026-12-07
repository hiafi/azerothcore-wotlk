"""
Dire Maul item effects: the Fel-ripe Seed the hard mode trinket plants (the gear HANDOFF section 4.3, G13 A). The
spells are source/items/dire_maul_hard_mode_effects.py (the `dire_maul_items` spell reservation, HM-1 slice
217090-217119); the creature is 301356 of the same reservation's creature slice 301355-301359 (source/ids.yaml: 301355
Pimgib's imp, FX-1's source/npcs/dire_maul/items.py; 301357 kept for the Eye of Immol'thar, unused: the eye is a stock
aura visual; 301358-301359 spare). Self-contained: it never imports the dungeon build's npcs/dire_maul helpers, and
HM-2 appends its creatures (if any) below.

  301356  Fel-ripe Seed   spell_dmaul_item_fel_ripe_seed (modules/mod-dungeon-bosses src/DireMaul/
                          dire_maul_hard_mode_items.cpp) plants one at the wearer's feet for the Seed's 12 sec and
                          sends it away when its aura ends (its own despawn timer catches a lost aura). It has no
                          script and no AI of its own; the blooms are the wearer's own spell (217091), cast from the
                          script, picked around the seed.

A look the players never target and that never takes part: not selectable and not attackable (UNIT_FLAG_NON_ATTACKABLE
0x2 | UNIT_FLAG_NOT_SELECTABLE 0x02000000), friendly to all (faction 35: nothing aggroes on it), no loot, no XP
(flags_extra 0x40), no melee (DamageModifier 0), passive (the script sets REACT_PASSIVE) and rooted (the script). Model:
the Thornling's (display 14392, creature_template_model 14362, the thorn sprouts of the Warpwood Pods in Dire Maul
East) at half size, its own name and entry, never the stock 14362. (The Scarlet Monastery Seedling 300947 uses the same
display at the same scale in another dungeon.)
"""

from lib.dsl.registry import creature_model, creature_template

# The boss-kit helper columns (the Uldaman Waking Earthen's, source/npcs/uldaman/hard_mode_items.py), copied: not
# selectable and not attackable, no loot, no XP, no melee.
_HELPER = dict(
    subname='', IconName='', exp=0, npcflag=0, speed_walk=1.0, speed_run=1.14286, speed_swim=1.0, speed_flight=1.0,
    detection_range=0.0, dmgschool=0, BaseAttackTime=2000, RangeAttackTime=2000, BaseVariance=1.0, RangeVariance=1.0,
    unit_flags=0x2 | 0x02000000, unit_flags2=2048, dynamicflags=0, family=0, type_flags=0, PetSpellDataId=0,
    VehicleId=0, MovementType=0, HoverHeight=1.0, HealthModifier=1.0, ManaModifier=1.0, ArmorModifier=1.0,
    DamageModifier=0.0, ExperienceModifier=1.0, RacialLeader=0, movementId=0, RegenHealth=1, CreatureImmunitiesId=0,
    flags_extra=0x40, AIName='', VerifiedBuild=0, lootid=0, pickpocketloot=0, skinloot=0, mingold=0, maxgold=0,
    faction=35, minlevel=60, maxlevel=60, rank=0, unit_class=1, ScriptName='',
)

_TYPE_ELEMENTAL = 4             # the stock Thornling 14362's type
_DISPLAY_THORNLING = 14392      # creature_template_model 14362 (Thornling)

_SEED_SCALE = 0.5

fel_ripe_seed_301356 = creature_template(301356, 'Fel-ripe Seed', type=_TYPE_ELEMENTAL, **_HELPER)
creature_model(301356, display_id=_DISPLAY_THORNLING, scale=_SEED_SCALE, idx=0)
