"""
Blackfathom Deeps build WP-S0: the Fires of Aku'mai wave copies (.agents/plans/blackfathom-deeps-build/
blackfathom-deeps-build.HANDOFF.md s3.2 "Fires", s7 #17 A). The fires 21118 and 21120 summon their waves through
creature_summon_groups (summonerType 1, group 1); the S0 rev points those rows at two new entries so the instance's
portal count (`_waveUnits`: IsSummon() and BlackfathomDeepsRework::IsWaveEntry) never counts the placed Snapjaws (seven
spawns of 4825) or Crustaceans (three of 4823). The stock 4977 (21119) and 4978 (21121) are only ever summoned, so
they keep their entries.

  301920  Aku'mai Snapjaw     a copy of 4825 (SELECT 2026-12-11): every column, its display 5026, Ravage 8391 in slot 0
  301921  Barbed Crustacean   a copy of 4823 (SELECT 2026-12-11): every column, its display 9565

Each keeps its stock's loot (lootid 4825 / 4823; Snapjaw skinning 100012) and SmartAI. dbc-tools has no smart_scripts
or creature_template_addon table, so the S0 rev copies the stock SmartAI rows (Ravage on 301920, set in combat with
the zone on summon) and the addon rows (bytes2 1; 301921's aura 9464). KillCredit1 names the stock entry, so a kill
counts wherever the stock creature's would. Their heroic bodies are WP-H's (the elite tier, as the stock 4825 and
4823): both are in source/world/dungeons/blackfathom_deeps.py's `extra=` and carry
`difficulty_entry_1` = heroic_entry(<entry>) here.
"""

from lib.dsl.registry import creature_model, creature_spell, creature_template

from ._common import FACTION_BLACKFATHOM, TYPE_BEAST, heroic_entry

WAVE_SNAPJAW = 301920
WAVE_CRUSTACEAN = 301921
STOCK_SNAPJAW = 4825
STOCK_CRUSTACEAN = 4823
DISPLAY_SNAPJAW = 5026
DISPLAY_CRUSTACEAN = 9565
SPELL_RAVAGE = 8391

# The columns both stock rows share (SELECT 2026-12-11).
_WAVE_COMMON = {
    'subname': '', 'minlevel': 23, 'maxlevel': 23, 'exp': 0, 'faction': FACTION_BLACKFATHOM, 'npcflag': 0,
    'speed_walk': 1.0, 'speed_run': 1.14286, 'speed_swim': 1.0, 'speed_flight': 1.0, 'detection_range': 20.0,
    'rank': 1, 'dmgschool': 0, 'BaseAttackTime': 2000, 'RangeAttackTime': 2000, 'BaseVariance': 1.0,
    'RangeVariance': 1.0, 'unit_class': 1, 'unit_flags2': 2048, 'dynamicflags': 0, 'type': TYPE_BEAST,
    'type_flags': 1, 'pickpocketloot': 0, 'VehicleId': 0, 'mingold': 0, 'maxgold': 0, 'AIName': 'SmartAI',
    'MovementType': 1, 'HoverHeight': 1.0, 'ManaModifier': 1.0, 'ArmorModifier': 1.0, 'ExperienceModifier': 1.25,
    'RacialLeader': 0, 'movementId': 0, 'RegenHealth': 1, 'CreatureImmunitiesId': 0, 'flags_extra': 0,
    'ScriptName': '',
}

wave_snapjaw_301920 = creature_template(
    WAVE_SNAPJAW, "Aku'mai Snapjaw",
    **{**_WAVE_COMMON, 'KillCredit1': STOCK_SNAPJAW, 'DamageModifier': 1.7, 'unit_flags': 32832, 'family': 21,
       'lootid': STOCK_SNAPJAW, 'skinloot': 100012, 'PetSpellDataId': 5930, 'HealthModifier': 3.0,
       'difficulty_entry_1': heroic_entry(WAVE_SNAPJAW)},
)
creature_model(WAVE_SNAPJAW, display_id=DISPLAY_SNAPJAW)
creature_spell(WAVE_SNAPJAW, 0, SPELL_RAVAGE)

wave_crustacean_301921 = creature_template(
    WAVE_CRUSTACEAN, 'Barbed Crustacean',
    **{**_WAVE_COMMON, 'KillCredit1': STOCK_CRUSTACEAN, 'DamageModifier': 0.75, 'unit_flags': 64, 'family': 8,
       'lootid': STOCK_CRUSTACEAN, 'skinloot': 0, 'PetSpellDataId': 5844, 'HealthModifier': 2.3,
       'difficulty_entry_1': heroic_entry(WAVE_CRUSTACEAN)},
)
creature_model(WAVE_CRUSTACEAN, display_id=DISPLAY_CRUSTACEAN)
