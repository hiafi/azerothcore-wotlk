"""
Stormwind Stockade build, the quests WP (Q; handoff 4.Q, section 7 #32 A; the dungeon doc's Dungeon quests section):
the entrance quest giver, in the `stormwind_stockade` creature reservation (301535, source/ids.yaml; the S0 header of
_common.py names it).

    301535  Guard Sergeant Marlowe  "Stormwind Stockade"  starts and ends 386 What Comes Around..., 377 Crime and
                                    Punishment, 378 The Fury Runs Deep, 387 Quell The Uprising and 388 The Color of
                                    Blood

One static spawn at the designer's spot (rev_dungeon_quests_stormwind_stockade.sql; the Stockade has no end NPC: "no
second NPC, the dungeon is short enough to walk back from Bazil"). A quest giver (npcflag 2) only, friendly to both
factions (faction 35 is hostile to nobody, so no one attacks him; the stock enders are Alliance NPCs of factions 11, 12
and 55, which a Horde player cannot talk to), a civilian (flags_extra 2: he never aggroes), level 30 (the dungeon's
Finder top), no AI, no gossip, no loot, standing still. The look is a Stockade Guard's: the stock entry 4995 carries
four displays (2989 to 2992); the handoff names 2989, so he wears that one alone (one look, no random pick; a
designer question lists the four). He is armed like that guard (F-Q n1, designer Q3 A: creature_equip_template
4995 ID 1, sword 5305 and shield 1984; his own ID 1 row is in the SQL rev, the spawn's equipment_id 1). The name
"Guard Sergeant Marlowe" is the designer's placeholder and the subname is this WP's (a designer question). The row
follows the Uldaman, Gnomeregan and Zul'Farrak quest givers' column set (source/npcs/uldaman/dungeon_quests.py). He
stays normal only: `normal_only_creatures=(301535,)` in
source/world/dungeons/stormwind_stockade.py (H), and no heroic body is declared (`difficulty_entry_1` 0; heroic is
level 60 and has no dungeon quests). The quest starter and ender rows and the spawn are the hand-written
data/sql/updates/pending_db_world/rev_dungeon_quests_stormwind_stockade.sql.
"""

from lib.dsl.registry import creature_model, creature_template

from ._common import FACTION_FRIENDLY, FLAGS_EXTRA_CIVILIAN, TYPE_HUMANOID

MARLOWE = 301535

# The stock Stockade Guard's (4995) first display. 4995 also wears 2990, 2991 and 2992.
DISPLAY_MARLOWE = 2989

_GIVER = dict(
    IconName='', exp=0, faction=FACTION_FRIENDLY, npcflag=2, minlevel=30, maxlevel=30, rank=0, unit_class=1,
    speed_walk=1.0, speed_run=1.14286, speed_swim=1.0, speed_flight=1.0, detection_range=18.0, dmgschool=0,
    DamageModifier=1.0, BaseAttackTime=2000, RangeAttackTime=2000, BaseVariance=1.0, RangeVariance=1.0, unit_flags=0,
    unit_flags2=2048, dynamicflags=0, family=0, type=TYPE_HUMANOID, type_flags=0, lootid=0, pickpocketloot=0,
    skinloot=0, PetSpellDataId=0, VehicleId=0, mingold=0, maxgold=0, AIName='', MovementType=0, HoverHeight=1.0,
    HealthModifier=1.0, ManaModifier=1.0, ArmorModifier=1.0, ExperienceModifier=1.0, RacialLeader=0, movementId=0,
    RegenHealth=1, CreatureImmunitiesId=0, flags_extra=FLAGS_EXTRA_CIVILIAN, ScriptName='', VerifiedBuild=0,
    gossip_menu_id=0,
)

marlowe_giver_301535 = creature_template(
    MARLOWE, 'Guard Sergeant Marlowe', subname="Stormwind Stockade", **_GIVER,
)
creature_model(MARLOWE, display_id=DISPLAY_MARLOWE, idx=0)
