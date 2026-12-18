"""
Maraudon build, the dungeon quests WP (Q; .agents/plans/maraudon-build/maraudon-build.HANDOFF.md 4.Q and section 7
#29 A; the Dungeon quests walkthrough of docs/dungeons/maraudon-rework.md, decisions 44 to 50, and its Designer's
points): the four quest NPCs in Q's creature slice 302112-302117 (source/ids.yaml `maraudon`; _common.py's file table;
MaraudonRework.h NPC_ORANGE_END_DRYAD and NPC_DRYAD_*).

    302113  the Orange dryad     at the Orange Crystals start (the designer's point, MaraudonRework.h kDryadOrange):
                                 gives 7028, 7029, 7044 and 7067; ends 7028, 7029 and 7067
    302114  the Purple dryad     at the Purple Crystals start (kDryadPurple): gives 7028, 7044, 7067 and 7068; ends
                                 7028, 7067 and 7068
    302115  the Pristine dryad   at the Pristine Waters start (kDryadPristine): gives 7028, 7044, 7064, 7067 and 90125;
                                 ends 7028, 7064, 7067 and 90125
    302112  the Orange end dryad a copy of the Orange dryad (same name and look) that the instance summons where
                                 Razorlash falls, normal only (instance_maraudon_rework.cpp RefreshOrangeEndDryad; its
                                 kActionEndNpcArrive reaches SmartAI's DoAction, which no row handles): ends
                                 7028, 7029 and 7067, gives nothing

The section's other end NPCs are stock summons the instance makes on both difficulties: Celebras the Redeemed 13716
(Purple) and Zaetar's Spirit 12238 (Pristine); their quest rows are the SQL rev's.

Dryads, kin of Cavindra (decision 47 A): Cavindra's look (WP V's QU_DRYAD_CDI 14425), her level 45 and class row
(paladin), friendly to both factions (faction 35), civilian (flags_extra 2), standing still, with no script or loot
(shared doc section 14, Quest NPCs). The names are placeholders (designer ruling 1 A keeps them).

Quest givers with one gossip line (designer ruling 12 A, 2026-12-18): npcflag 3 (gossip + quest giver), the shared menu
5300070 (greeting 900194) and SmartAI. The menu's one option, "I have lost my Amulet of Spirits.", shows only to a
player who holds no Amulet of Spirits 17757 and gives one (D9H's ghosts do the same in C++); the menu, its condition
and the SmartAI rows are the SQL rev below, data only. The quest lists show under the greeting as before.

Heroic: all four are normal only (`_NORMAL_ONLY_CREATURES` in source/world/dungeons/maraudon.py, WP-H; rule 142). The
spawns of the three section dryads, the starters and enders and the quests are the hand-written
data/sql/updates/pending_db_world/rev_dungeon_quests_maraudon.sql.
"""

from lib.dsl.registry import creature_model, creature_template

from ._common import FLAGS_EXTRA_CIVILIAN, NPCFLAG_GOSSIP, NPCFLAG_QUESTGIVER, TYPE_HUMANOID
from ._visuals import QU_DRYAD_CDI

ORANGE_END_DRYAD = 302112
DRYAD_ORANGE = 302113
DRYAD_PURPLE = 302114
DRYAD_PRISTINE = 302115

FACTION_FRIENDLY = 35               # friendly to both factions (FactionTemplate hostileMask 0)
QUEST_NPC_LEVEL = 45                # Cavindra 13697's level
UNIT_CLASS_PALADIN = 2              # Cavindra's class row
SUBNAME = 'Kin of Cavindra'         # decision 47 A: dryads, kin of Cavindra (placeholder)

NAME_ORANGE = 'Aurindra'            # placeholder names (designer question 1)
NAME_PURPLE = 'Lavendra'
NAME_PRISTINE = 'Merindra'

AMULET_MENU = 5300070               # the replacement Amulet of Spirits menu (Q's first gossip id; text 900194)


def _dryad(entry: int, name: str):
    return creature_template(
        entry, name, subname=SUBNAME,
        IconName='', exp=0, faction=FACTION_FRIENDLY, npcflag=NPCFLAG_GOSSIP | NPCFLAG_QUESTGIVER,
        gossip_menu_id=AMULET_MENU,
        minlevel=QUEST_NPC_LEVEL, maxlevel=QUEST_NPC_LEVEL, rank=0, unit_class=UNIT_CLASS_PALADIN, speed_walk=1.0,
        speed_run=1.14286, speed_swim=1.0, speed_flight=1.0, detection_range=18.0, dmgschool=0, DamageModifier=1.0,
        BaseAttackTime=2000, RangeAttackTime=2000, BaseVariance=1.0, RangeVariance=1.0, unit_flags=0,
        unit_flags2=2048, dynamicflags=0, family=0, type=TYPE_HUMANOID, type_flags=0, lootid=0, pickpocketloot=0,
        skinloot=0, PetSpellDataId=0, VehicleId=0, mingold=0, maxgold=0, AIName='SmartAI', MovementType=0,
        HoverHeight=1.0,
        HealthModifier=1.0, ManaModifier=1.0, ArmorModifier=1.0, ExperienceModifier=1.0, RacialLeader=0, movementId=0,
        RegenHealth=1, CreatureImmunitiesId=0, flags_extra=FLAGS_EXTRA_CIVILIAN, ScriptName='', VerifiedBuild=0,
    )


# The Orange end dryad: the Orange dryad's copy, summoned where Razorlash falls (normal only).
orange_end_dryad_302112 = _dryad(ORANGE_END_DRYAD, NAME_ORANGE)
creature_model(ORANGE_END_DRYAD, display_id=QU_DRYAD_CDI, idx=0)

# The three section dryads (spawned by the SQL rev at the designer's points).
dryad_orange_302113 = _dryad(DRYAD_ORANGE, NAME_ORANGE)
creature_model(DRYAD_ORANGE, display_id=QU_DRYAD_CDI, idx=0)
dryad_purple_302114 = _dryad(DRYAD_PURPLE, NAME_PURPLE)
creature_model(DRYAD_PURPLE, display_id=QU_DRYAD_CDI, idx=0)
dryad_pristine_302115 = _dryad(DRYAD_PRISTINE, NAME_PRISTINE)
creature_model(DRYAD_PRISTINE, display_id=QU_DRYAD_CDI, idx=0)
