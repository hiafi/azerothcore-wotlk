"""
Scholomance dungeon quests (docs/plans/dungeon-quests/dungeon-quests.STAGE-Q60-HANDOFF.md, stage Q60-A; the Dungeon
quests section of docs/dungeons/scholomance-rework.md, approved 2026-12-28): the one quest NPC, the
`scholomance_quests` slice (source/ids.yaml).

    302452  Maelin of Caer Darrow   the entrance, for the whole dungeon (one Dungeon Finder entry): gives and ends 5529
                                    Plagued Hatchlings, 4771 Dawn's Gambit and 90128 School's Out

A ghost of Caer Darrow, seen by everyone: the see-through look is the stock Caer Darrow Citizen's (11277) model itself
(CreatureDisplayInfo alpha 178), so she needs no aura. The stock citizens carry Caer Darrow Ghosts (17622) as well,
which hides them from anyone without the Spectral Essence: never give her a creature_template_addon with it. Level 60,
friendly to both factions (faction 35), a quest giver only (npcflag 2), civilian (flags_extra 2), standing still, with
no script, gossip or loot (shared doc section 14, Quest NPCs).

Heroic: normal only (`_NORMAL_ONLY_CREATURES` in source/world/dungeons/scholomance.py; its `extra=` lists her as an
npc, which gets no heroic template). The spawn (waiting for the designer's `.gps`), the starters and enders and the
quests are the hand-written data/sql/updates/pending_db_world/rev_dungeon_quests_scholomance.sql.
"""

from lib.dsl.registry import creature_model, creature_template

from ._common import FLAGS_EXTRA_CIVILIAN

MAELIN = 302452

FACTION_FRIENDLY = 35               # friendly to both factions (FactionTemplate hostileMask 0)
NPCFLAG_QUESTGIVER = 0x2
TYPE_UNDEAD = 6                     # as the stock Caer Darrow Citizen
UNIT_CLASS_WARRIOR = 1
QUEST_NPC_LEVEL = 60
CAER_DARROW_CITIZEN_DISPLAY = 11016  # 11277's second model, a human woman, see-through by itself

maelin_302452 = creature_template(
    MAELIN, 'Maelin of Caer Darrow', subname='',
    IconName='', exp=0, faction=FACTION_FRIENDLY, npcflag=NPCFLAG_QUESTGIVER, gossip_menu_id=0,
    minlevel=QUEST_NPC_LEVEL, maxlevel=QUEST_NPC_LEVEL, rank=0, unit_class=UNIT_CLASS_WARRIOR, speed_walk=1.0,
    speed_run=1.14286, speed_swim=1.0, speed_flight=1.0, detection_range=18.0, dmgschool=0, DamageModifier=1.0,
    BaseAttackTime=2000, RangeAttackTime=2000, BaseVariance=1.0, RangeVariance=1.0, unit_flags=0,
    unit_flags2=2048, dynamicflags=0, family=0, type=TYPE_UNDEAD, type_flags=0, lootid=0, pickpocketloot=0,
    skinloot=0, PetSpellDataId=0, VehicleId=0, mingold=0, maxgold=0, AIName='', MovementType=0, HoverHeight=1.0,
    HealthModifier=1.0, ManaModifier=1.0, ArmorModifier=1.0, ExperienceModifier=1.0, RacialLeader=0, movementId=0,
    RegenHealth=1, CreatureImmunitiesId=0, flags_extra=FLAGS_EXTRA_CIVILIAN, ScriptName='', VerifiedBuild=0,
)
creature_model(MAELIN, display_id=CAER_DARROW_CITIZEN_DISPLAY, idx=0)
