"""
Sunken Temple build, the dungeon quests WP (Q; .agents/plans/sunken-temple-build/sunken-temple-build.HANDOFF.md 4.Q;
the Dungeon quests walkthrough of docs/dungeons/sunken-temple-rework.md, decisions 66 A, 67, 68, 69 A, 70 and 71,
Build spec gap 16): the one quest NPC, in Q's creature slice 302220-302224 (source/ids.yaml `sunken_temple`;
_common.py's file table; SunkenTempleRework.h kCreaturesQuests).

    302220  Jin'zakk, Atal'ai Exile   at the zone-in, serving both sections (the designer's point, map 109
                                      (-323.8841, 91.74792, -131.85), orientation 1.37057): gives 1445, 1446, 1475,
                                      3446, 4143 and 90126 The Dreamers' Watch; ends 1445, 1446, 1475, 4143 and 90126
                                      (3446 ends at the Altar of Hakkar, 3447 at the Idol, 3373 at the Essence Font)

    302221-302224 spare.

An Atal'ai exile, a troll cast out by Jammal'an (decision 68): the stock Atal'ai Exile 5598's look (display 6590), level
(45) and class row (warrior), friendly to both factions (faction 35), a quest giver only (npcflag 2), civilian
(flags_extra 2), standing still, with no script, gossip or loot (shared doc section 14, Quest NPCs). The name is a
placeholder (designer question 1 of the STAGE-Q report).

Heroic: normal only (`_NORMAL_ONLY_CREATURES` in source/world/dungeons/sunken_temple.py; its `extra=` lists him as an
npc, which gets no heroic template). The spawn, the starters and enders and the quests are the hand-written
data/sql/updates/pending_db_world/rev_dungeon_quests_sunken_temple.sql.
"""

from lib.dsl.registry import creature_model, creature_template

from ._common import FLAGS_EXTRA_CIVILIAN, NPCFLAG_QUESTGIVER, TYPE_HUMANOID

NPC_ENTRANCE_EXILE = 302220

FACTION_FRIENDLY = 35               # friendly to both factions (FactionTemplate hostileMask 0)
QUEST_NPC_LEVEL = 45                # the stock Atal'ai Exile 5598's level
UNIT_CLASS_WARRIOR = 1              # 5598's class row
EXILE_DISPLAY = 6590                # 5598's model (creature_template_model idx 0)
NAME = "Jin'zakk"                   # placeholder (designer question 1)
SUBNAME = "Atal'ai Exile"

entrance_exile_302220 = creature_template(
    NPC_ENTRANCE_EXILE, NAME, subname=SUBNAME,
    IconName='', exp=0, faction=FACTION_FRIENDLY, npcflag=NPCFLAG_QUESTGIVER, gossip_menu_id=0,
    minlevel=QUEST_NPC_LEVEL, maxlevel=QUEST_NPC_LEVEL, rank=0, unit_class=UNIT_CLASS_WARRIOR, speed_walk=1.0,
    speed_run=1.14286, speed_swim=1.0, speed_flight=1.0, detection_range=18.0, dmgschool=0, DamageModifier=1.0,
    BaseAttackTime=2000, RangeAttackTime=2000, BaseVariance=1.0, RangeVariance=1.0, unit_flags=0,
    unit_flags2=2048, dynamicflags=0, family=0, type=TYPE_HUMANOID, type_flags=0, lootid=0, pickpocketloot=0,
    skinloot=0, PetSpellDataId=0, VehicleId=0, mingold=0, maxgold=0, AIName='', MovementType=0, HoverHeight=1.0,
    HealthModifier=1.0, ManaModifier=1.0, ArmorModifier=1.0, ExperienceModifier=1.0, RacialLeader=0, movementId=0,
    RegenHealth=1, CreatureImmunitiesId=0, flags_extra=FLAGS_EXTRA_CIVILIAN, ScriptName='', VerifiedBuild=0,
)
creature_model(NPC_ENTRANCE_EXILE, display_id=EXILE_DISPLAY, idx=0)
