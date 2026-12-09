"""
Wailing Caverns build, the dungeon quests WP (Q; .agents/plans/wailing-caverns-build/wailing-caverns-build.HANDOFF.md
4.Q and section 7 #32 A; the Dungeon quests walkthrough of docs/dungeons/wailing-caverns-rework.md, rulings 67, 68 and
69): the two quest givers, in the `wailing_caverns` creature reservation's quest slice 301760-301764 (source/ids.yaml;
_common.py's file table names it Q's).

    301760  Disciple Tamra   the entrance (ruling 69): gives 1486 Deviate Hides, 1487 Deviate Eradication, 1491 Smart
                             Drinks and 1500 Waking Naralex; ends every dungeon quest
    301761  Disciple Halwen  the southern chasm (ruling 67): gives 1486, 90120 The Chasm's Brood, 1491, 959 Trouble at
                             the Docks, 962 Serpentbloom and 1500; ends every dungeon quest

Disciples of Naralex like the stock Nalpak (5767) and Ebru (5768) above the cave, whose looks they take (HANDOFF 4.Q:
Tamra Ebru's display 4290, Halwen Nalpak's 4289; their staff, item 1908, is the spawn's equipment in the SQL rev). A
quest giver (npcflag 2) only, friendly to both factions (faction 35 is hostile to nobody, so no mob attacks them),
civilian (flags_extra 2: they never aggro), level 20 (the walkthrough), no AI, no gossip, no loot, standing still. The
row follows the Stockade's and the earlier dungeons' quest givers (source/npcs/stormwind_stockade/dungeon_quests.py).
They stay normal only: `normal_only_creatures=(301760, 301761)` in source/world/dungeons/wailing_caverns.py (WP-H), and
no heroic body is declared (`difficulty_entry_1` 0; heroic is level 60 and its quest NPCs are absent, shared doc
section 14 rule 7). The stock Disciple of Naralex (3678) stays out of the quests: he is the awakening's (ruling 69).
The spawns, the starter and ender rows and the quests are the hand-written
data/sql/updates/pending_db_world/rev_dungeon_quests_wailing_caverns.sql.
"""

from lib.dsl.registry import creature_model, creature_template

from ._common import FACTION_FRIENDLY, FLAGS_EXTRA_CIVILIAN, TYPE_HUMANOID

TAMRA = 301760
HALWEN = 301761

# The stock Disciples of Naralex above the cave: Ebru (5768) wears 4290, Nalpak (5767) 4289.
DISPLAY_TAMRA = 4290
DISPLAY_HALWEN = 4289

_GIVER = dict(
    IconName='', exp=0, faction=FACTION_FRIENDLY, npcflag=2, minlevel=20, maxlevel=20, rank=0, unit_class=1,
    speed_walk=1.0, speed_run=1.14286, speed_swim=1.0, speed_flight=1.0, detection_range=18.0, dmgschool=0,
    DamageModifier=1.0, BaseAttackTime=2000, RangeAttackTime=2000, BaseVariance=1.0, RangeVariance=1.0, unit_flags=0,
    unit_flags2=2048, dynamicflags=0, family=0, type=TYPE_HUMANOID, type_flags=0, lootid=0, pickpocketloot=0,
    skinloot=0, PetSpellDataId=0, VehicleId=0, mingold=0, maxgold=0, AIName='', MovementType=0, HoverHeight=1.0,
    HealthModifier=1.0, ManaModifier=1.0, ArmorModifier=1.0, ExperienceModifier=1.0, RacialLeader=0, movementId=0,
    RegenHealth=1, CreatureImmunitiesId=0, flags_extra=FLAGS_EXTRA_CIVILIAN, ScriptName='', VerifiedBuild=0,
    gossip_menu_id=0,
)

disciple_tamra_301760 = creature_template(TAMRA, 'Disciple Tamra', subname="Disciple of Naralex", **_GIVER)
creature_model(TAMRA, display_id=DISPLAY_TAMRA, idx=0)

disciple_halwen_301761 = creature_template(HALWEN, 'Disciple Halwen', subname="Disciple of Naralex", **_GIVER)
creature_model(HALWEN, display_id=DISPLAY_HALWEN, idx=0)
