"""
Stratholme dungeon quests (docs/plans/dungeon-quests/dungeon-quests.STAGE-Q60-HANDOFF.md, stage Q60-A; the Dungeon
quests section of docs/dungeons/stratholme-rework.md, approved 2026-12-28): the two quest NPCs, in the
`stratholme_quests` slice 302450-302451 (source/ids.yaml).

    302450  Argent Agent Dovrel   the Main Gate: gives and ends 5243 Houses of the Holy and 90127 The Crusade's True
                                  Master
    302451  Argent Agent Merrin   the Service Entrance: gives and ends 5212 The Flesh Does Not Lie and 5213 The Active
                                  Agent

Two Argent Dawn humans, level 60, friendly to both factions (faction 35), quest givers only (npcflag 2), civilians
(flags_extra 2), standing still, with no script, gossip or loot (shared doc section 14, Quest NPCs). The looks are
stock Argent Dawn models no dungeon quest NPC uses yet: the Argent Recruiter's (16241) for him, the Argent Defender's
(11194) for her.

Heroic: normal only (`_NORMAL_ONLY_CREATURES` in source/world/dungeons/stratholme.py; its `extra=` lists them as npcs,
which get no heroic template). The spawns (waiting for the designer's `.gps`), the starters and enders and the quests
are the hand-written data/sql/updates/pending_db_world/rev_dungeon_quests_stratholme.sql.
"""

from lib.dsl.registry import creature_model, creature_template

DOVREL = 302450
MERRIN = 302451

FACTION_FRIENDLY = 35               # friendly to both factions (FactionTemplate hostileMask 0)
NPCFLAG_QUESTGIVER = 0x2
FLAGS_EXTRA_CIVILIAN = 0x2
TYPE_HUMANOID = 7
UNIT_CLASS_WARRIOR = 1
QUEST_NPC_LEVEL = 60
ARGENT_RECRUITER_DISPLAY = 16131    # 16241's model, a human man
ARGENT_DEFENDER_DISPLAY = 11407     # 11194's model, a human woman

_AGENT = dict(
    subname='The Argent Dawn', IconName='', exp=0, faction=FACTION_FRIENDLY, npcflag=NPCFLAG_QUESTGIVER,
    gossip_menu_id=0, minlevel=QUEST_NPC_LEVEL, maxlevel=QUEST_NPC_LEVEL, rank=0, unit_class=UNIT_CLASS_WARRIOR,
    speed_walk=1.0, speed_run=1.14286, speed_swim=1.0, speed_flight=1.0, detection_range=18.0, dmgschool=0,
    DamageModifier=1.0, BaseAttackTime=2000, RangeAttackTime=2000, BaseVariance=1.0, RangeVariance=1.0, unit_flags=0,
    unit_flags2=2048, dynamicflags=0, family=0, type=TYPE_HUMANOID, type_flags=0, lootid=0, pickpocketloot=0,
    skinloot=0, PetSpellDataId=0, VehicleId=0, mingold=0, maxgold=0, AIName='', MovementType=0, HoverHeight=1.0,
    HealthModifier=1.0, ManaModifier=1.0, ArmorModifier=1.0, ExperienceModifier=1.0, RacialLeader=0, movementId=0,
    RegenHealth=1, CreatureImmunitiesId=0, flags_extra=FLAGS_EXTRA_CIVILIAN, ScriptName='', VerifiedBuild=0,
)

argent_agent_dovrel_302450 = creature_template(DOVREL, 'Argent Agent Dovrel', **_AGENT)
creature_model(DOVREL, display_id=ARGENT_RECRUITER_DISPLAY, idx=0)

argent_agent_merrin_302451 = creature_template(MERRIN, 'Argent Agent Merrin', **_AGENT)
creature_model(MERRIN, display_id=ARGENT_DEFENDER_DISPLAY, idx=0)
