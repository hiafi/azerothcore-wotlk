"""
Razorfen Kraul build, the dungeon quests WP (Q; .agents/plans/razorfen-kraul-build/razorfen-kraul-build.HANDOFF.md
4.Q and section 7 #37 to #40 A; the Dungeon quests walkthrough of docs/dungeons/razorfen-kraul-rework.md, rulings 37
to 40): the two quest goblins in Q's creature slice 301875-301879 (source/ids.yaml; _common.py's file table), and the
column edits on the two stock quest NPCs inside.

    301875  the entrance goblin   Mebok Mizzyrix's field buyer, 17 yd from the zone-in (the designer's spot; ruling 39):
                                  gives 1142 Mortality Wanes, 1109 Going, Going, Guano!, 1221 Blueleaf Tubers, 90121
                                  The Kraul's War Band and 90122 Blood Gone Bad, and ends them all; hands out the
                                  Blueleaf Tubers kit (npc_rfk_quest_goblin_rework's gossip option)
    301876  the end goblin        his partner, summoned by the instance at Charlga's death on normal (RefreshEndGoblin,
                                  kEndGoblinSpot); ends 1142, 1109, 90121 and 90122
     4508   Willix the Importer   his stock SmartAI escort becomes the defense (npc_willix_defense_rework; ruling 37)
     4510   Heralath Fallowbrook  faction 80 (hostile to the Horde) becomes 35, so both factions take 1142 (check 1)

The goblins look like Ratchet's (Ranik 3499 wears 7099, Liv Rizzlefix 8496 7909; SELECT 2026-12-11). A quest giver
(the entrance one with gossip too, for the kit option and his greeting, gossip_menu 5300064), friendly to both
factions (faction 35), civilian (flags_extra 2), level 27, standing still; the shared AI is passive. Their rows follow
Wailing Caverns' (source/npcs/wailing_caverns/dungeon_quests.py). They stay normal only: `_NORMAL_ONLY_CREATURES` in
source/world/dungeons/razorfen_kraul.py (WP-H) lists 4508, 4510, 301875 and 301876, and no heroic body is declared.
The spawn, the gossip rows, the starter and ender rows and the quests are the hand-written
data/sql/updates/pending_db_world/rev_dungeon_quests_razorfen_kraul.sql.
"""

from lib.dsl.registry import creature_model, creature_template, creature_template_columns

from ._common import FLAGS_EXTRA_CIVILIAN, TYPE_HUMANOID

ENTRANCE_GOBLIN = 301875
END_GOBLIN = 301876
WILLIX = 4508
HERALATH = 4510

GOBLIN_SCRIPT = 'npc_rfk_quest_goblin_rework'
WILLIX_SCRIPT = 'npc_willix_defense_rework'
GOBLIN_GOSSIP_MENU = 5300064

# Hostile to nobody, friendly to both factions (the Wailing Caverns disciples' faction).
FACTION_FRIENDLY = 35

# Ratchet's goblins (SELECT 2026-12-11): Ranik (3499) wears 7099, Liv Rizzlefix (8496) 7909.
DISPLAY_ENTRANCE_GOBLIN = 7099
DISPLAY_END_GOBLIN = 7909

NPCFLAG_GOSSIP = 0x1
NPCFLAG_QUESTGIVER = 0x2

_GOBLIN = dict(
    IconName='', exp=0, faction=FACTION_FRIENDLY, minlevel=27, maxlevel=27, rank=0, unit_class=1,
    speed_walk=1.0, speed_run=1.14286, speed_swim=1.0, speed_flight=1.0, detection_range=18.0, dmgschool=0,
    DamageModifier=1.0, BaseAttackTime=2000, RangeAttackTime=2000, BaseVariance=1.0, RangeVariance=1.0, unit_flags=0,
    unit_flags2=2048, dynamicflags=0, family=0, type=TYPE_HUMANOID, type_flags=0, lootid=0, pickpocketloot=0,
    skinloot=0, PetSpellDataId=0, VehicleId=0, mingold=0, maxgold=0, AIName='', MovementType=0, HoverHeight=1.0,
    HealthModifier=1.0, ManaModifier=1.0, ArmorModifier=1.0, ExperienceModifier=1.0, RacialLeader=0, movementId=0,
    RegenHealth=1, CreatureImmunitiesId=0, flags_extra=FLAGS_EXTRA_CIVILIAN, ScriptName=GOBLIN_SCRIPT,
    VerifiedBuild=0,
)

kizzik_bramblegrind_301875 = creature_template(
    ENTRANCE_GOBLIN, 'Kizzik Bramblegrind', subname="Mebok's Field Buyer",
    npcflag=NPCFLAG_GOSSIP | NPCFLAG_QUESTGIVER, gossip_menu_id=GOBLIN_GOSSIP_MENU, **_GOBLIN,
)
creature_model(ENTRANCE_GOBLIN, display_id=DISPLAY_ENTRANCE_GOBLIN, idx=0)

zazzi_bramblegrind_301876 = creature_template(
    END_GOBLIN, 'Zazzi Bramblegrind', subname="Mebok's Field Buyer",
    npcflag=NPCFLAG_QUESTGIVER, gossip_menu_id=0, **_GOBLIN,
)
creature_model(END_GOBLIN, display_id=DISPLAY_END_GOBLIN, idx=0)

# Willix: his SmartAI escort is off (the SQL rev drops its rows, its condition and path 4508); the defense is C++.
willix_the_importer_4508 = creature_template_columns(WILLIX, AIName='', ScriptName=WILLIX_SCRIPT)

# Heralath: friendly to both factions (check 1).
heralath_fallowbrook_4510 = creature_template_columns(HERALATH, faction=FACTION_FRIENDLY)
