"""
Dire Maul dungeon quests (docs/plans/dungeon-quests/dungeon-quests.STAGE-Q60-HANDOFF.md, stage Q60-B; "Dungeon quests
added" in docs/dungeons/dire-maul-rework.md, approved 2026-12-28): the three quest NPCs, one at each wing's entrance, in
the `dire_maul_quests` slice 302455-302457 (source/ids.yaml).

    302455  Keeper Thalwen        East: gives and ends 7441 Pusillin and the Elder Azj'Tordin and 90130 The Root of the
                                  Rot
    302456  Archivist Ildreth     West: gives and ends 7461 The Madness Within, and gives 7462 and 7877 The Treasure of
                                  the Shen'dralar (its chest ends them)
    302457  Grubnok the Unkinged  North: gives and ends 90131 A Crown for Nobody

Level 60, friendly to both factions (faction 35), quest givers only (npcflag 2), civilians (flags_extra 2), standing
still, with no script, gossip or loot (shared doc section 14, Quest NPCs). The looks are placeholders: Keeper Thalwen,
a Cenarion Circle druid, has a Cenarion Hold Infantry model (15184); Archivist Ildreth, a Shen'dralar survivor,
Lorekeeper Mykos's (14382); Grubnok, a thrown-out Gordok ogre, the Gordok Brute's (11441). No dungeon quest NPC uses
any of them yet.

Heroic: normal only (`_NORMAL_ONLY_CREATURES` in source/world/dungeons/dire_maul.py; its `extra=` lists them as npcs,
which get no heroic template). The spawns (waiting for the designer's `.gps`), the starters and enders and the quests
are the hand-written data/sql/updates/pending_db_world/rev_dungeon_quests_dire_maul_60.sql (rev_dungeon_quests_dire_maul
.sql is the live Lethtendris's Web stage).
"""

from lib.dsl.registry import creature_model, creature_template

THALWEN = 302455
ILDRETH = 302456
GRUBNOK = 302457

FACTION_FRIENDLY = 35               # friendly to both factions (FactionTemplate hostileMask 0)
NPCFLAG_QUESTGIVER = 0x2
FLAGS_EXTRA_CIVILIAN = 0x2
TYPE_HUMANOID = 7
UNIT_CLASS_WARRIOR = 1
QUEST_NPC_LEVEL = 60
CENARION_INFANTRY_DISPLAY = 15306   # 15184's model, a night elf woman
LOREKEEPER_MYKOS_DISPLAY = 14421    # 14382's model, a night elf woman
GORDOK_BRUTE_DISPLAY = 12473        # 11441's model, an ogre

_QUEST_NPC = dict(
    IconName='', exp=0, faction=FACTION_FRIENDLY, npcflag=NPCFLAG_QUESTGIVER, gossip_menu_id=0,
    minlevel=QUEST_NPC_LEVEL, maxlevel=QUEST_NPC_LEVEL, rank=0, unit_class=UNIT_CLASS_WARRIOR,
    speed_walk=1.0, speed_run=1.14286, speed_swim=1.0, speed_flight=1.0, detection_range=18.0, dmgschool=0,
    DamageModifier=1.0, BaseAttackTime=2000, RangeAttackTime=2000, BaseVariance=1.0, RangeVariance=1.0, unit_flags=0,
    unit_flags2=2048, dynamicflags=0, family=0, type_flags=0, lootid=0, pickpocketloot=0, skinloot=0,
    PetSpellDataId=0, VehicleId=0, mingold=0, maxgold=0, AIName='', MovementType=0, HoverHeight=1.0,
    HealthModifier=1.0, ManaModifier=1.0, ArmorModifier=1.0, ExperienceModifier=1.0, RacialLeader=0, movementId=0,
    RegenHealth=1, CreatureImmunitiesId=0, flags_extra=FLAGS_EXTRA_CIVILIAN, ScriptName='', VerifiedBuild=0,
)

keeper_thalwen_302455 = creature_template(THALWEN, 'Keeper Thalwen', subname='Cenarion Circle',
                                            type=TYPE_HUMANOID, **_QUEST_NPC)
creature_model(THALWEN, display_id=CENARION_INFANTRY_DISPLAY, idx=0)

archivist_ildreth_302456 = creature_template(ILDRETH, 'Archivist Ildreth', subname="House of Shen'dralar",
                                            type=TYPE_HUMANOID, **_QUEST_NPC)
creature_model(ILDRETH, display_id=LOREKEEPER_MYKOS_DISPLAY, idx=0)

grubnok_the_unkinged_302457 = creature_template(GRUBNOK, 'Grubnok the Unkinged', subname='',
                                            type=TYPE_HUMANOID, **_QUEST_NPC)
creature_model(GRUBNOK, display_id=GORDOK_BRUTE_DISPLAY, idx=0)
