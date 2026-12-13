"""
Razorfen Downs build, the dungeon quests WP (Q; .agents/plans/razorfen-downs-build/razorfen-downs-build.HANDOFF.md 4.Q
and section 7 #39 to #42 A; the Dungeon quests walkthrough of docs/dungeons/razorfen-downs-rework.md, rulings 5, 17
and 31 to 35): the two quest NPCs in Q's creature slice 301996-301997 (source/ids.yaml `razorfen_downs`; _common.py's
file table) and Ambassador Malcin's template (ruling 17: a level 37 elite inside, at the foot of Mordresh's mound).

    301996  the entrance NPC   a red dragonflight agent in mortal guise, come looking for Belnistrasz (ruling 32), 16
                               yd from the zone-in at the designer's spot: gives 3341, 3525, 6521 and 90124 and ends
                               them; npcflag 3 (HANDOFF 4.Q: a greeting, gossip menu 5300067, and the quests)
    301997  the end NPC        the agent's partner (ruling 33): the instance summons it at the summit when Amnennar
                               dies, on both difficulties (section 7 #41 A; instance_razorfen_downs_rework.cpp
                               RefreshEndNpc); ends the four dungeon quests; npcflag 2 (a quest ender only)
     12865  Ambassador Malcin  level 35 normal -> level 37 elite, with the health of two of the dungeon's elite trash
                               (ruling 17) and their DamageModifier 1.7 (the user, F-Q); his stock SmartAI (Shadow
                               Bolt, Curse of Blood), loot and faction stay; his spawn is the S0 rev's (moved in from
                               the Barrens, spawnMask 1; F-Q moved it about 10 yd farther from the mound)

The looks are WP V's (_visuals.py; user GM check 3a and 3b, HANDOFF section 10): the entrance NPC wears Kandrostrasz's
mortal look (CDI 15481), the end NPC Krasus's (CDI 24976, whose CreatureModelScale 1.9 END_NPC_SCALE offsets to 1.0).
Both are friendly to both factions (faction 35), civilian (flags_extra 2), level 40, standing still, with no AI, script
or loot (shared doc section 14, Quest NPCs). The names are placeholders until the designer names them.

Heroic: the entrance NPC and Malcin stay normal only (`_NORMAL_ONLY_CREATURES` and `skip=` in
source/world/dungeons/razorfen_downs.py, WP-H); the end NPC is a summon and takes no heroic body (a friendly ender on
both difficulties). The spawn, the starters and enders, the gossip and the quests are the hand-written
data/sql/updates/pending_db_world/rev_dungeon_quests_razorfen_downs.sql.
"""

from lib.dsl.registry import creature_model, creature_template, creature_template_columns

from ._common import (
    FACTION_FRIENDLY,
    FLAGS_EXTRA_CIVILIAN,
    NPCFLAG_GOSSIP,
    NPCFLAG_QUESTGIVER,
    TYPE_HUMANOID,
)
from ._visuals import DISPLAY_END_NPC, DISPLAY_ENTRANCE_NPC, END_NPC_SCALE

ENTRANCE_NPC = 301996
END_NPC = 301997
MALCIN = 12865

ENTRANCE_GOSSIP_MENU = 5300067      # the greeting (npc_text 900129, the SQL rev); 5300066 is Belnistrasz's
QUEST_NPC_LEVEL = 40
SUBNAME = 'Brood of Alexstrasza'    # Kandrostrasz's subname, the dragonflight's agents in mortal guise
UNIT_CLASS_MAGE = 8

# Ambassador Malcin (ruling 17): level 37, elite, the health of two elite trash. The dungeon's elite trash is about
# 3,750 (Withered Quilguard 7329, warrior, HealthModifier 3: level 35 1,220 x 3 = 3,660, level 36 1,277 x 3 = 3,831;
# creature_classlevelstats SELECT 2026-12-13), so two are about 7,500; Malcin is a paladin-class row (unit_class 2,
# level 37 basehp0 1,093): 1,093 x 7.0 = 7,651.
MALCIN_LEVEL = 37
MALCIN_RANK_ELITE = 1
MALCIN_HEALTH_MODIFIER = 7.0
# The user (STAGE-Q Q10 B, recorded in HANDOFF s10 as "Q9 B"): his damage as the dungeon's elite trash (Withered
# Quilguard 7329 and Boneflayer Ghoul 7347 carry DamageModifier 1.7; live SELECT 2026-12-13); stock 1.0.
MALCIN_DAMAGE_MODIFIER = 1.7


def _quest_npc(entry: int, name: str, npcflag: int, gossip_menu_id: int):
    return creature_template(
        entry, name, subname=SUBNAME,
        IconName='', exp=0, faction=FACTION_FRIENDLY, npcflag=npcflag, gossip_menu_id=gossip_menu_id,
        minlevel=QUEST_NPC_LEVEL, maxlevel=QUEST_NPC_LEVEL, rank=0, unit_class=UNIT_CLASS_MAGE, speed_walk=1.0,
        speed_run=1.14286, speed_swim=1.0, speed_flight=1.0, detection_range=18.0, dmgschool=0, DamageModifier=1.0,
        BaseAttackTime=2000, RangeAttackTime=2000, BaseVariance=1.0, RangeVariance=1.0, unit_flags=0,
        unit_flags2=2048, dynamicflags=0, family=0, type=TYPE_HUMANOID, type_flags=0, lootid=0, pickpocketloot=0,
        skinloot=0, PetSpellDataId=0, VehicleId=0, mingold=0, maxgold=0, AIName='', MovementType=0, HoverHeight=1.0,
        HealthModifier=1.0, ManaModifier=1.0, ArmorModifier=1.0, ExperienceModifier=1.0, RacialLeader=0, movementId=0,
        RegenHealth=1, CreatureImmunitiesId=0, flags_extra=FLAGS_EXTRA_CIVILIAN, ScriptName='', VerifiedBuild=0,
    )


# The entrance NPC: a greeting and the quests (gossip plus quest giver).
rhenstrasz_301996 = _quest_npc(ENTRANCE_NPC, 'Rhenstrasz', NPCFLAG_GOSSIP | NPCFLAG_QUESTGIVER, ENTRANCE_GOSSIP_MENU)
creature_model(ENTRANCE_NPC, display_id=DISPLAY_ENTRANCE_NPC, idx=0)

# The end NPC: a quest ender only (its template's quest giver flag is the mark; the instance's kActionEndNpcArrive
# reaches no AI, since the template has no script).
selastrasz_301997 = _quest_npc(END_NPC, 'Selastrasz', NPCFLAG_QUESTGIVER, 0)
creature_model(END_NPC, display_id=DISPLAY_END_NPC, scale=END_NPC_SCALE, idx=0)

# Ambassador Malcin: inside now, a level 37 elite pulled on his own before Mordresh (ruling 17).
malcin_12865 = creature_template_columns(
    MALCIN, minlevel=MALCIN_LEVEL, maxlevel=MALCIN_LEVEL, rank=MALCIN_RANK_ELITE,
    HealthModifier=MALCIN_HEALTH_MODIFIER, DamageModifier=MALCIN_DAMAGE_MODIFIER,
)
