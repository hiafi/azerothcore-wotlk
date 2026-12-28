"""
Blackrock Spire dungeon quests (docs/plans/dungeon-quests/dungeon-quests.STAGE-Q60-HANDOFF.md, stage Q60-B; the
Dungeon quests section of docs/dungeons/blackrock-spire-rework.md, approved 2026-12-28): the two quest NPCs, in the
`blackrock_spire_quests` slice 302453-302454 (source/ids.yaml).

    302453  Rixi Cogfang  the Lower Spire's entrance: gives and ends 5081 Maxwell's Mission, 4701 Put Her Down and
                          4862 En-Ay-Es-Tee-Why
    302454  Azurelle      the Upper Spire's entrance: gives and ends 4768 The Darkstone Tablet and 90129 The False
                          Warchief

Level 60, friendly to both factions (faction 35), quest givers only (npcflag 2), civilians (flags_extra 2), standing
still, with no script, gossip or loot (shared doc section 14, Quest NPCs). The looks are placeholders: Rixi, a goblin
adventurer and partner of Kibler and Bijou, has Umi Rumplesnicker's model (10305); Azurelle, a blue dragon in high elf
form (creature type Dragonkin, as Haleh and Awbee are), the High Elf Refugee's (19076). No dungeon quest NPC uses
either yet.

Heroic: normal only (`_NORMAL_ONLY_CREATURES` in source/world/dungeons/blackrock_spire.py; its `extra=` lists them as
npcs, which get no heroic template). The spawns (waiting for the designer's `.gps`), the starters and enders and the
quests are the hand-written data/sql/updates/pending_db_world/rev_dungeon_quests_blackrock_spire.sql.
"""

from lib.dsl.registry import creature_model, creature_template

RIXI = 302453
AZURELLE = 302454

FACTION_FRIENDLY = 35               # friendly to both factions (FactionTemplate hostileMask 0)
NPCFLAG_QUESTGIVER = 0x2
FLAGS_EXTRA_CIVILIAN = 0x2
TYPE_DRAGONKIN = 2
TYPE_HUMANOID = 7
UNIT_CLASS_WARRIOR = 1
QUEST_NPC_LEVEL = 60
UMI_RUMPLESNICKER_DISPLAY = 9780    # 10305's model, a goblin woman
HIGH_ELF_REFUGEE_DISPLAY = 18521    # 19076's model, a high elf woman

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

rixi_cogfang_302453 = creature_template(RIXI, 'Rixi Cogfang', subname='', type=TYPE_HUMANOID, **_QUEST_NPC)
creature_model(RIXI, display_id=UMI_RUMPLESNICKER_DISPLAY, idx=0)

azurelle_302454 = creature_template(AZURELLE, 'Azurelle', subname='', type=TYPE_DRAGONKIN, **_QUEST_NPC)
creature_model(AZURELLE, display_id=HIGH_ELF_REFUGEE_DISPLAY, idx=0)
