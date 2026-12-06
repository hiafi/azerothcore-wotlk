"""
Stormwind Stockade item effects: the Stockade Guard the Riot Leader's Whistle calls (the gear HANDOFF section 3.2,
G3 A).
The spells are source/items/stormwind_stockade_hard_mode_effects.py (the `stormwind_stockade_items` spell reservation,
hard mode slice 216520-216539); the creature is the first of the same reservation's creature slice 301350-301354
(source/ids.yaml); 301351-301354 spare (the Lantern hangs as a spell look, 216523, so it needs no carrier).
Self-contained: it never imports the dungeon build's npcs/stormwind_stockade helpers.

  301350  Stockade Guard   spell_stockade_item_riot_leaders_whistle (modules/mod-dungeon-bosses src/Stockade/
                           stockade_items.cpp) summons two beside the wearer for the Whistle's 15 sec and sends them
                           away when its aura ends. Each takes the wearer's faction, sets its health to the Whistle's
                           effect 3 percent (50%) of the wearer's maximum health and holds one enemy (Riot Taunt 216525,
                           cast by the guard); npc_stockade_item_riot_guard starts nothing on its own (passive, no evade
                           home: it follows the wearer when it holds nothing).

User ruling G3 B + C (2026-12-05): the guards deal real damage and can be killed. Killable: attackable and selectable
(unit_flags 0, the stock Stockade Guard 4995's), no damage filter, no regeneration in the fight (RegenHealth 0); its
health is set at the summon from the wearer's, so it grows with the wearer's gear and tier (template health is a
placeholder). Its real damage is the wearer's Riot Strike 216529 (potency, scaled per tier with the item), cast every
2 sec on the guard's enemy; the guard's own swings deal nothing (DamageModifier 0, so its creature damage never needs
a per-tier table). No loot, no XP (flags_extra 0x40). The stock 4995's type (humanoid), class (warrior), speeds and its
four displays (2989-2992, creature_template_model 4995, equal chance). Its own entry, never the stock 4995, which the
dungeon build may drive (the hostage guards). Level 60 (the hard mode items need 60).
"""

from lib.dsl.registry import creature_model, creature_template

_TYPE_HUMANOID = 7              # the stock 4995's type
_STOCKADE_GUARD_DISPLAYS = (2989, 2990, 2991, 2992)  # creature_template_model 4995, idx 0-3

_GUARD = dict(
    subname='', IconName='', exp=0, npcflag=0, speed_walk=1.0, speed_run=1.14286, speed_swim=1.0, speed_flight=1.0,
    detection_range=0.0, dmgschool=0, BaseAttackTime=2000, RangeAttackTime=2000, BaseVariance=1.0, RangeVariance=1.0,
    unit_flags=0, unit_flags2=2048, dynamicflags=0, family=0, type_flags=0, PetSpellDataId=0,
    VehicleId=0, MovementType=0, HoverHeight=1.0, HealthModifier=1.0, ManaModifier=1.0, ArmorModifier=1.0,
    DamageModifier=0.0, ExperienceModifier=1.0, RacialLeader=0, movementId=0, RegenHealth=0, CreatureImmunitiesId=0,
    flags_extra=0x40, AIName='', VerifiedBuild=0, lootid=0, pickpocketloot=0, skinloot=0, mingold=0, maxgold=0,
    faction=35, minlevel=60, maxlevel=60, rank=0, unit_class=1, ScriptName='npc_stockade_item_riot_guard',
)

riot_guard_301350 = creature_template(301350, 'Stockade Guard', type=_TYPE_HUMANOID, **_GUARD)
for _idx, _display in enumerate(_STOCKADE_GUARD_DISPLAYS):
    creature_model(301350, display_id=_display, idx=_idx)
