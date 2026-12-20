"""
Sunken Temple build F-1a (R-1 ruling 3 C, HANDOFF s10): map-109 copies of the two stock entries Sunken Temple shares
with map 0, so the four kept lair spawns get a level 60 heroic body.

The Mummified Atal'ai 5263 and the Atal'ai Priest 5269 also spawn in the open world (map 0: 17 and 8 spawns), so
source/world/dungeons/sunken_temple.py keeps them in `skip=` (no heroic template on a row map 0 uses). Four of their
map-109 spawns stay after the trash pass, in Jammal'an's lair packs: the Mummified 39828, 39833, 39840 and the Priest
39745 (R-1 FW Minor 1: level 46-47 stock elites in level 60 heroic packs). The two entries below are their copies
(kCreaturesHeroicClones in modules/mod-dungeon-bosses src/SunkenTemple/SunkenTempleRework.h): every column of the stock
row as it stands live (SELECT 2026-12-19), the same loot, models, spells and SmartAI, plus `difficulty_entry_1`. The
S0 rev (rev_skeleton_sunken_temple.sql) points the four spawns at them, and the world file lists them in `extra=`, so
the heroic run mints their level 60 heroic bodies (`_HEROIC_ID`, HEROIC_PREDICTED). On normal they are the stock units
(the stock lootid and pickpocket rows are shared, not copied); the open world keeps 5263 and 5269 untouched.

  302225  Mummified Atal'ai   5263's copy (spawns 39828, 39833, 39840)
  302226  Atal'ai Priest      5269's copy (spawn 39745; its guid SmartAI rows 0 and 1 stay on the spawn)
  302227-302229 spare.

The side rows the helpers here do not declare (creature_template_resistance, the Mummified's creature_template_addon,
the Priest's creature_equip_template row 1 and both entry SmartAI scripts) are the hand rev
data/sql/updates/pending_db_world/rev_heroic_clones_sunken_temple.sql (lib/test_sunk_heroic.py pins both halves).
"""

from lib.dsl.registry import creature_model, creature_spell, creature_template

from ._common import heroic_entry

NPC_MUMMIFIED_ATALAI_CLONE = 302225
NPC_ATALAI_PRIEST_CLONE = 302226

# The stock rows' columns (creature_template 5263 and 5269, SELECT 2026-12-19), minus entry, name and the difficulty
# columns. The shared part first, then each entry's own.
_STOCK_SHARED = dict(
    subname='', gossip_menu_id=0, minlevel=46, maxlevel=47, exp=0, faction=37, npcflag=0, speed_walk=1.0,
    speed_run=1.14286, speed_swim=1.0, speed_flight=1.0, detection_range=20.0, rank=1, dmgschool=0, BaseAttackTime=2000,
    RangeAttackTime=2000, BaseVariance=1.0, RangeVariance=1.0, unit_flags=32768, unit_flags2=2048, dynamicflags=0,
    family=0, type_flags=0, skinloot=0, PetSpellDataId=0, VehicleId=0, mingold=73, AIName='SmartAI', HoverHeight=1.0,
    HealthModifier=3.0, ManaModifier=1.0, ArmorModifier=1.0, ExperienceModifier=1.0, RacialLeader=0, movementId=0,
    RegenHealth=1, flags_extra=0, ScriptName='', KillCredit1=0, KillCredit2=0,
)
_STOCK_MUMMIFIED = dict(
    _STOCK_SHARED, DamageModifier=1.0, unit_class=1, type=6, lootid=5263, pickpocketloot=5263, maxgold=511,
    MovementType=0, CreatureImmunitiesId=-93,
)
_STOCK_PRIEST = dict(
    _STOCK_SHARED, DamageModifier=2.4, unit_class=2, type=7, lootid=5269, pickpocketloot=5269, maxgold=509,
    MovementType=1, CreatureImmunitiesId=0,
)

mummified_atalai_302225 = creature_template(
    NPC_MUMMIFIED_ATALAI_CLONE, "Mummified Atal'ai",
    **_STOCK_MUMMIFIED, difficulty_entry_1=heroic_entry(NPC_MUMMIFIED_ATALAI_CLONE),
)
creature_model(NPC_MUMMIFIED_ATALAI_CLONE, display_id=4769, idx=0)
creature_model(NPC_MUMMIFIED_ATALAI_CLONE, display_id=4770, idx=1)
creature_spell(NPC_MUMMIFIED_ATALAI_CLONE, 0, 8600)

atalai_priest_302226 = creature_template(
    NPC_ATALAI_PRIEST_CLONE, "Atal'ai Priest",
    **_STOCK_PRIEST, difficulty_entry_1=heroic_entry(NPC_ATALAI_PRIEST_CLONE),
)
creature_model(NPC_ATALAI_PRIEST_CLONE, display_id=4776, idx=0)
creature_model(NPC_ATALAI_PRIEST_CLONE, display_id=4777, idx=1)
creature_spell(NPC_ATALAI_PRIEST_CLONE, 0, 11660)
creature_spell(NPC_ATALAI_PRIEST_CLONE, 1, 8600)
