"""
Uldaman build: shared constants for the per-boss declaration files of this package (not loaded on its own: the leading
underscore keeps the package loader from treating it as a declaration file; siblings import it with
`from ._common import ...`). Owned by WP-S0 (.agents/plans/uldaman-build/uldaman-build.HANDOFF.md s3.2 item 8, s4.1
row S0) until it reports, then by the orchestrator; a boss WP asks for a change here in its report. The visual ids are
WP-V's ._visuals.

The generic part (text masks, attribute bits, targets, the stun immunity set, the boss-kit creature and helper
columns, the spell builders) is the shared dungeon kit, lib/dsl/dungeon_kit.py; this file keeps Uldaman's own values
and the names the boss files import.

Files and owners (one per WP; spell slices in modules/mod-dungeon-bosses src/Uldaman/UldamanRework.h, creature ids in
its UldamanCreatures enum, gameobject ids in UldamanGameObjects; ids.yaml reservation `uldaman`):

  instance.py                S0    the shared slice 214720-214739 (214720 reserved: a Weakened copy; 214721 Stoned,
                                   F-2e)
  revelosh.py                D1    spells 214740-214779, creatures 301210, 301211 (S0 bound 6910)
  lost_dwarves.py            D2    spells 214780-214819, creature 301205 (S0 bound 6906, 6907, 6908); gossip 5300023,
                                   npc_text 900030
  ironaya.py                 D3    spells 214820-214869 (the Makers' Lights included: 214820 / 214821 the Infusion
                                   auras, MakersLightsLogic.h), creatures 301220, 301221 (S0 bound 7228)
  obsidian_sentinel.py       D4    spells 214870-214909, creatures 301225, 301226; binds 7023 itself
  ancient_stone_keeper.py    D5    spells 214910-214949, creature 301230; binds 7206 itself
  galgann_firehammer.py      D6    spells 214950-214989, creatures 301235, 301236; binds 7291 itself
  grimlok.py                 D7    spells 214990-215029, creatures 301240-301245; binds 4854 itself
  stone_keepers.py           D8    spells 215030-215069 (215030 the trial's credit), creatures 301250, 301251
                                   (gameobjects 301400, 301401: hand SQL in D8's rev); binds 4857 itself
  archaedas.py               D9    spells 215070-215119, creature 301255; binds 2748 itself
  archaedas_hard_mode.py     D9H   spells 215120-215159, creature 301256
  dungeon_quests.py          Q     spells 215160-215199 if any, creature 301290 (the quest NPC)
  The gear's `uldaman_items` reservation (214680-214719, 301200-301204) is source/items/uldaman*.py and
  npcs/uldaman/hard_mode_items.py; its spell script names `spell_uldaman_item_*` and its namespace
  UldamanHardModeItems are taken. Spare creatures 301206-301209 (shared), 301212-301219, 301222-301224, 301227-301229,
  301231-301234, 301237-301239, 301246-301249, 301252-301254, 301257-301289, 301291-301299; spare gameobjects
  301402-301419: ask the orchestrator.

Section 1 (D1-D3) is bound by S0 (this package's revelosh.py, lost_dwarves.py and ironaya.py) and its stock SmartAI is
dropped by the S0 rev (data/sql/updates/pending_db_world/rev_skeleton_uldaman.sql). Sections 2 and 3 stay stock until
their WPs land: each such WP binds its own boss here with boss_columns and drops its own SmartAI in its own rev (user
ruling 2026-11-27: this half builds the framework and section 1 only).

New boss-kit combat adds that WP-H lists in source/world/dungeons/uldaman.py's `extra=` get their heroic template in
the same run (lib/dungeon_heroic.py with_declared_templates); their full creature_template() row names that heroic
entry itself: `difficulty_entry_1` = heroic_entry(<entry>) (H fills HEROIC_PREDICTED; INT reconciles). Stalkers,
helpers nobody targets and the quest NPC get none.

Not flex: the 5-player values are the template values (HealthModifier on the normal rows, WP-H's heroic overrides).
"""

from pathlib import Path

from lib.dsl.dungeon_kit import (  # noqa: F401 - re-exported for the boss files
    ATTR0_AURA_IS_DEBUFF,
    ATTR0_NO_IMMUNITIES,
    ATTR3_IGNORE_CASTER_MODIFIERS,
    ATTR4_NO_CAST_LOG,
    IMMUNITY_BOSS_STUN,
    TARGET_UNIT_CASTER,
    TARGET_UNIT_TARGET_ANY,
    TEXT_MASKS,
    cast_bar,
    kit_creature,
    kit_helper,
    kit_raw,
    resolve_copy,
)

# Uldaman's factions (read-only SELECTs 2026-11-27): 59 the troggs (Revelosh, Grimlok, the Stone Keepers) and Ironaya,
# 54 the Shadowforge dwarves and the Obsidian Sentinel, 415 the Ancient Stone Keeper and the Stone Stewards, 14
# Archaedas, 122 the Lost Dwarves (friendly to Alliance, hostile to Horde: D2 changes it, s7 #12 A). The quest NPC is
# 35 (Q).
FACTION_TROGG = 59
FACTION_SHADOWFORGE = 54
FACTION_STONEVAULT = 415
FACTION_MONSTER = 14
FACTION_LOST_DWARVES_STOCK = 122
FACTION_FRIENDLY = 35

TYPE_ELEMENTAL = 4
TYPE_HUMANOID = 7
TYPE_MECHANICAL = 9

# The boss-kit creature columns every new Uldaman creature shares: faction 14, elemental (the titan works: the Conduit,
# the shards, the stalkers), unit_flags2 2048, exp 0, standing still (MovementType 0: the scripts place and move them),
# no SmartAI. An add sets its own faction and type.
KIT_CREATURE = kit_creature(faction=FACTION_MONSTER, type=TYPE_ELEMENTAL)

# Summoned helpers the players never target (stalkers, markers): not selectable and not attackable, hostile faction
# 14, no loot, no XP (flags_extra 0x40), no melee (lib/dsl/dungeon_kit.py kit_helper).
KIT_HELPER = kit_helper(KIT_CREATURE)

# creature_template.flags_extra bits (CreatureData.h). Section 3.2 item 8: the bosses neither make nor answer assist
# calls, so nothing near them is pulled with them (trash close to them is pre-cleared by the bots). The flags are half
# of it: DONT_CALL_ASSISTANCE stops only the first call (Unit::Attack), and the engine calls again every
# CreatureFamilyAssistancePeriod (3 s) whatever the flag says, so every boss's UpdateAI runs
# UldamanRework::NoAssist(me) before UpdateVictim() (LESSONS L1; tests/uldaman_test.cpp checks every boss file).
FLAGS_EXTRA_INSTANCE_BIND = 0x00000001
FLAGS_EXTRA_DONT_CALL_ASSISTANCE = 0x02000000
FLAGS_EXTRA_IGNORE_ALL_ASSISTANCE_CALLS = 0x04000000
BOSS_FLAGS_EXTRA = (FLAGS_EXTRA_INSTANCE_BIND | FLAGS_EXTRA_DONT_CALL_ASSISTANCE
                    | FLAGS_EXTRA_IGNORE_ALL_ASSISTANCE_CALLS)

# The aggro radius of every reworked boss (stock 20; the Ragefire, Zul'Farrak and Gnomeregan precedent 12). A boss WP
# that needs another passes `detection_range=` to boss_columns.
BOSS_DETECTION_RANGE = 12.0

# The heroic entries the first write run mints for the build's units (WP-H filled this from
# source/world/dungeons/uldaman.py `_HEROIC_ID`, the lock's mint order from 310585: the stock set of 36 first, then the
# declared kit units in entry order; lib/test_uldaman_heroic.py pins the two tables together). INT reconciled both
# halves: D4 declares 301225, D7 301240-301244, and skipping Archaedas's four walker entries moved these six down from
# 310625-310630. Predictions until the write run mints the lock lines; never move one once shipped.
HEROIC_PREDICTED: dict[int, int] = {
    301225: 310621,     # Reforging Shard (D4)
    301240: 310622,     # Stoneskin Totem (D7)
    301241: 310623,     # Windfury Totem (D7)
    301242: 310624,     # Healing Spring Totem (D7)
    301243: 310625,     # Magma Totem (D7)
    301244: 310626,     # Grimlok's basilisk (D7)
}


def heroic_entry(entry: int) -> int:
    """The heroic entry of a build unit for its `difficulty_entry_1`: its line in source/world/heroic_ids.lock
    ("<normal> <heroic> <map> <name>") once a write run has minted it, else `HEROIC_PREDICTED`."""
    lock = Path(__file__).resolve().parents[2] / 'world' / 'heroic_ids.lock'
    if lock.exists():
        for line in lock.read_text(encoding='utf-8').splitlines():
            parts = line.split()
            if len(parts) >= 2 and parts[0] == str(entry) and parts[1].isdigit():
                return int(parts[1])
    return HEROIC_PREDICTED[entry]


def boss_columns(script_name: str, health_modifier: float, *, damage_modifier: float | None = None,
                 **more) -> dict:
    """The normal-row columns WP-S0's skeleton sets on every reworked boss (handoff s3.2 item 8): the C++ script,
    SmartAI off (the stock smart_scripts rows are dropped by the S0 rev for section 1, by each WP's rev for sections 2
    and 3), the normal HealthModifier of s3.6 (s7 #1 A: the spec x1.5 on the boss's class and level base,
    UldamanRework.h `HealthModifier`), the kit's stun immunity set 1972 (stun, no silence, no interrupt; s7 #10 A;
    Ironaya's -273 and the Keepers' 0 replaced), INSTANCE_BIND with both assist flags, and detection range 12. The
    DamageModifier stays stock (s3.6: the stock tank hits on normal until T) unless `damage_modifier` is given. `more`
    adds or overrides columns."""
    columns = {
        'ScriptName': script_name,
        'AIName': '',
        'HealthModifier': health_modifier,
        'CreatureImmunitiesId': IMMUNITY_BOSS_STUN,
        'flags_extra': BOSS_FLAGS_EXTRA,
        'detection_range': BOSS_DETECTION_RANGE,
    }
    if damage_modifier is not None:
        columns['DamageModifier'] = damage_modifier
    columns.update(more)
    return columns
