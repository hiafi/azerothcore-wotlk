"""
Wailing Caverns item effects: the look-only helper the list item effects show (the Wailing Caverns gear stage, WCG-FX;
HANDOFF section 4.1). The spells are source/items/wailing_caverns_effects.py; the creature is the first of the
`wailing_caverns_items` reservation's creature slice 301360-301364 (source/ids.yaml): 301360 Ripclaw (WCG-FX); 301361
is the hard mode's Fragment of Nightmare look if WCG-HM needs one (source/npcs/wailing_caverns/hard_mode_items.py),
301362-301364 spare. Self-contained: it never imports the dungeon build's npcs/wailing_caverns helpers, and it shares
nothing with the build's Serpentis pet Ripclaw (D7, 301790-301804) but the look.

  301360  Ripclaw   Ripclaw's Collar: spell_wc_item_ripclaws_collar (modules/mod-dungeon-bosses
                    src/WailingCaverns/wailing_caverns_items.cpp) summons it beside the wearer on the Use (218565),
                    makes it leap at the target and sends it away 2 sec after the pounce. The pounce is the wearer's
                    own potency spell (218566), cast by the script from the wearer. The red raptor the build picked for
                    Serpentis's Ripclaw (CDI 2573, `Raptor` red; it has a creature_model_info row with a radius, read
                    live by the build's visuals pass), at scale 1 (the boss pet is x1.75), under its own name.

A look the players never target and that never takes part, the Dire Maul Pimgib's Imp way
(source/npcs/dire_maul/items.py): not selectable and not attackable, friendly to all (faction 35, so nothing aggroes on
it and it aggroes nothing), no loot, no XP, no melee (DamageModifier 0), passive (the script sets REACT_PASSIVE), no
script and no AI of its own. The leap is a MoveJump the script orders, so its run speed does not matter.
"""

from lib.dsl.registry import creature_model, creature_template

# The Dire Maul and Uldaman helpers' columns (source/npcs/dire_maul/items.py), copied: not selectable and not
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

_TYPE_BEAST = 1
_DISPLAY_RED_RAPTOR = 2573      # the build's Ripclaw pick (VISUALS-REPORT: CDI 2573, `Raptor` red)
_RIPCLAW_SCALE = 1.0            # the boss pet is x1.75: the wearer's own, at a glance

ripclaw_301360 = creature_template(301360, 'Ripclaw', type=_TYPE_BEAST, **_HELPER)
creature_model(301360, display_id=_DISPLAY_RED_RAPTOR, scale=_RIPCLAW_SCALE, idx=0)
