"""
Uldaman build, the quests WP (Q; handoff 4.Q, section 7 #33 A; the DQ PLAN section 6): the Explorers' League quest
giver, in the `uldaman` creature reservation (301290, source/ids.yaml).

    301290  Prospector Durga Copperdig  "Explorers' League"  starts and ends 2398 The Lost Dwarves, 2240 The Hidden
                                        Chamber, 2418 Power Stones, 704 Agmond's Fate, 709 Solution to Doom, 1360
                                        Reclaimed Treasures and 17 Uldaman Reagent Run

One entry for both spots (handoff s7 #33 A): the entrance (a static spawn, rev_quests_uldaman.sql) and the End spot
(summoned by the instance when Archaedas dies on normal and restored after a restart: instance_uldaman_rework.cpp
`NPC_EXPLORER`, `RefreshEndNpc`), so both give and end the same seven quests. A quest giver (npcflag 2) only, friendly
to both factions (faction 35 is hostile to nobody, so no one attacks him; the stock Explorers' League dwarves carry
faction 55, Ironforge, which a Horde player cannot talk to), a civilian (flags_extra 2: he never aggroes), level 40
(the dungeon's Finder target), no AI, no gossip, no loot, standing still. The look is a stock Explorers' League dwarf's:
Chief Archaeologist Greywhisker's display 1665 for the entrance and Archaeologist Flagongut's 1650 for the End spot
(_visuals.py QN). `creature` has no per-spawn display column, so the template carries both and the engine picks one at
random per spawn (the same two for the summon): the "own look per spot" of #33 A is a playtest line, not a guarantee.
The name "Prospector Durga Copperdig" and the subname are the handoff's placeholders until the designer says otherwise.
The row follows the Gnomeregan, Zul'Farrak, Ragefire Chasm, Deadmines and Shadowfang Keep quest givers' column set
(source/npcs/gnomeregan/dungeon_quests.py). He stays normal only: `normal_only_creatures=(301290,)` in
source/world/dungeons/uldaman.py (S0 / H), and the instance summons the End spot on normal only. The quest starter and
ender rows and the entrance spawn are the hand-written data/sql/updates/pending_db_world/rev_quests_uldaman.sql.
"""

from lib.dsl.registry import creature_model, creature_template

from ._visuals import DISPLAY_EXPLORER_END, DISPLAY_EXPLORER_ENTRANCE

EXPLORER = 301290

# Greywhisker's look first, Flagongut's second. Equal weight (creature_template_model rows without a probability).
_EXPLORER_DISPLAYS = (DISPLAY_EXPLORER_ENTRANCE, DISPLAY_EXPLORER_END)

_GIVER = dict(
    IconName='', exp=0, faction=35, npcflag=2, minlevel=40, maxlevel=40, rank=0, unit_class=1, speed_walk=1.0,
    speed_run=1.14286, speed_swim=1.0, speed_flight=1.0, detection_range=18.0, dmgschool=0, DamageModifier=1.0,
    BaseAttackTime=2000, RangeAttackTime=2000, BaseVariance=1.0, RangeVariance=1.0, unit_flags=0, unit_flags2=2048,
    dynamicflags=0, family=0, type=7, type_flags=0, lootid=0, pickpocketloot=0, skinloot=0, PetSpellDataId=0,
    VehicleId=0, mingold=0, maxgold=0, AIName='', MovementType=0, HoverHeight=1.0, HealthModifier=1.0,
    ManaModifier=1.0, ArmorModifier=1.0, ExperienceModifier=1.0, RacialLeader=0, movementId=0, RegenHealth=1,
    CreatureImmunitiesId=0, flags_extra=2, ScriptName='', VerifiedBuild=0, gossip_menu_id=0,
)

explorer_giver_301290 = creature_template(
    EXPLORER, 'Prospector Durga Copperdig', subname="Explorers' League", **_GIVER,
)
for _idx, _display in enumerate(_EXPLORER_DISPLAYS):
    creature_model(EXPLORER, display_id=_display, idx=_idx)
