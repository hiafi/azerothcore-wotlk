"""
The Zealot's set creature: the Kennel Call hound, in the `zealot_set` creature reservation 300890-300899
(source/ids.yaml; 300890-300893 are retired, 300895-300899 spare).

**300894 Scarlet Tracking Hound**: the Kennel Call look (Houndmaster's Harness 3 piece, zealot_set_bonuses.py
212140). spell_zealot_martyr summons two beside the wearer for the buff's 12 sec; spell_zealot_kennel_call has them
chase the wearer's target and play a bite while the wearer's triggered bite (212142 / 212143) deals the damage, so the
number scales with the wearer (potency). A look the players never target (the Blackrock Depths Lava Spawn's columns):
not selectable, not attackable, friendly to all, no loot, no XP, no melee (DamageModifier 0), passive. Model: the stock
Scarlet Tracking Hound's (4304, display 2709), not a spirit wolf (ruling 59). A look-alike entry, never 4304 itself
(a hostile dungeon add with its own loot).
"""

from lib.dsl.registry import creature_model, creature_template

# The Blackrock Depths look creatures' columns (source/npcs/blackrock_depths/hard_mode_items.py _HELPER): not
# selectable and not attackable (UNIT_FLAG_NON_ATTACKABLE 0x2 | UNIT_FLAG_NOT_SELECTABLE 0x02000000), no loot, no XP
# (flags_extra 0x40), no melee (DamageModifier 0).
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

scarlet_tracking_hound_300894 = creature_template(300894, 'Scarlet Tracking Hound', **{**_HELPER, 'type': _TYPE_BEAST})
creature_model(300894, display_id=2709, idx=0)
