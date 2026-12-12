"""
Blackfathom Deeps build, the dungeon quests WP (Q;
.agents/plans/blackfathom-deeps-build/blackfathom-deeps-build.HANDOFF.md 4.Q and section 7 #30 to #33 A; the Dungeon
quests walkthrough of docs/dungeons/blackfathom-deeps-rework.md, rulings 59 to 63): the entrance shaman in Q's
creature slice 301957 (source/ids.yaml; _common.py's file table) and the column edits on Morridune, the altar's quest
NPC.

    301957  the entrance shaman   an Earthen Ring shaman 16 yd from the zone-in (the designer's spot; ruling 62): gives
                                  971, 1199, 1275, 6565, 6921 and 90123 and ends them and 6922 (the Strange Water Globe
                                  still starts 6922)
      6729  Morridune             the altar's summon after Aku'mai (stock SmartAI, kept): faction 80 (Darnassus) becomes
                                  35 and his npcflag gains the quest giver bit, so he ends every dungeon quest (ruling
                                  61); his teleport to Darnassus is kept for the Alliance only (section 7 #32 A: a
                                  condition on his gossip option, in the SQL rev)

The shaman wears Earthmender Torlok's look (CDI 20004, _visuals.DISPLAY_SHAMAN; Je'neu Sancrea of the Earthen Ring sent
the Horde here). A quest giver only (npcflag 2: no gossip, no AI, no loot; shared doc section 14, Quest NPCs), friendly
to both factions (faction 35), civilian (flags_extra 2), level 25, standing still. His row follows Razorfen Kraul's and
Wailing Caverns' (source/npcs/razorfen_kraul/dungeon_quests.py). He stays normal only: `_NORMAL_ONLY_CREATURES` in
source/world/dungeons/blackfathom_deeps.py (WP-H) lists 4787, 6729 and 301957, and no heroic body is declared. The
spawn, the starter and ender rows, the gossip condition and the quests are the hand-written
data/sql/updates/pending_db_world/rev_dungeon_quests_blackfathom_deeps.sql.
"""

from lib.dsl.registry import creature_model, creature_template, creature_template_columns

from ._common import FLAGS_EXTRA_CIVILIAN, TYPE_HUMANOID
from ._visuals import DISPLAY_SHAMAN

ENTRANCE_SHAMAN = 301957
MORRIDUNE = 6729

# Hostile to nobody, friendly to both factions (Argent Guard Thaelrid's faction).
FACTION_FRIENDLY = 35

NPCFLAG_GOSSIP = 0x1
NPCFLAG_QUESTGIVER = 0x2

tarug_deepcaller_301957 = creature_template(
    ENTRANCE_SHAMAN, 'Tarug Deepcaller', subname='The Earthen Ring',
    IconName='', exp=0, faction=FACTION_FRIENDLY, npcflag=NPCFLAG_QUESTGIVER, gossip_menu_id=0, minlevel=25,
    maxlevel=25, rank=0, unit_class=2, speed_walk=1.0, speed_run=1.14286, speed_swim=1.0, speed_flight=1.0,
    detection_range=18.0, dmgschool=0, DamageModifier=1.0, BaseAttackTime=2000, RangeAttackTime=2000,
    BaseVariance=1.0, RangeVariance=1.0, unit_flags=0, unit_flags2=2048, dynamicflags=0, family=0, type=TYPE_HUMANOID,
    type_flags=0, lootid=0, pickpocketloot=0, skinloot=0, PetSpellDataId=0, VehicleId=0, mingold=0, maxgold=0,
    AIName='', MovementType=0, HoverHeight=1.0, HealthModifier=1.0, ManaModifier=1.0, ArmorModifier=1.0,
    ExperienceModifier=1.0, RacialLeader=0, movementId=0, RegenHealth=1, CreatureImmunitiesId=0,
    flags_extra=FLAGS_EXTRA_CIVILIAN, ScriptName='', VerifiedBuild=0,
)
creature_model(ENTRANCE_SHAMAN, display_id=DISPLAY_SHAMAN, idx=0)

# Morridune: friendly to both factions and a quest ender (gossip stays: his menu 321 and its Darnassus teleport).
morridune_6729 = creature_template_columns(
    MORRIDUNE, faction=FACTION_FRIENDLY, npcflag=NPCFLAG_GOSSIP | NPCFLAG_QUESTGIVER,
)
