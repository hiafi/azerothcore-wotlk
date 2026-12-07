"""
Dire Maul item effects: the look-only helpers the list item effects show (the Dire Maul gear stage, DMG-FX1; HANDOFF
section 4.1). The spells are source/items/dire_maul_effects.py; the creature is the first of the `dire_maul_items`
reservation's creature slice 301355-301359 (source/ids.yaml): 301355 Pimgib's imp (DMG-FX1); 301356 and 301357 are
the hard mode looks (DMG-HM1, source/npcs/dire_maul/hard_mode_items.py), 301358-301359 spare. Self-contained: it never
imports the dungeon build's npcs/dire_maul helpers.

  301355  Pimgib's Imp   Pimgib's Collar 18354: spell_dmaul_item_pimgibs_imp (modules/mod-dungeon-bosses
                         src/DireMaul/dire_maul_items.cpp) summons it beside the wearer for the Collar's 10 sec buff
                         (217041), keeps it following the wearer and sends it away when the buff ends (the wearer
                         dead or out of combat ends the buff). Its Firebolts are the wearer's own potency spell
                         (217042), cast by the script from the wearer. Pimgib's model (display 14380,
                         creature_template_model 14349, the Lethtendris fight's imp) at 0.8 scale and its own name,
                         so it never reads as Pimgib himself.

A look the players never target and that never takes part, the Uldaman Waking Earthen way
(source/npcs/uldaman/hard_mode_items.py): not selectable and not attackable, friendly to all (faction 35, so nothing
aggroes on it and it aggroes nothing), no loot, no XP, no melee (DamageModifier 0), passive (the script sets
REACT_PASSIVE), no script and no AI of its own. It runs at 8 yd per sec (speed_run 1.14286) to keep up with a
running wearer.
"""

from lib.dsl.registry import creature_model, creature_template

# The Uldaman Waking Earthen's helper columns (source/npcs/uldaman/hard_mode_items.py), copied: not selectable and not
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

_TYPE_DEMON = 3                 # an imp (Pimgib's own template says humanoid 7; the look is the demon)
_DISPLAY_PIMGIB = 14380         # creature_template_model 14349 (Pimgib), read live 2026-12-07
_IMP_SCALE = 0.8                # smaller than Pimgib (1.0): the wearer's own, at a glance

pimgibs_imp_301355 = creature_template(301355, "Pimgib's Imp", type=_TYPE_DEMON, **_HELPER)
creature_model(301355, display_id=_DISPLAY_PIMGIB, scale=_IMP_SCALE, idx=0)
