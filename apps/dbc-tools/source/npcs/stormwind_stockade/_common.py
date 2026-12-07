"""
Stormwind Stockade build: shared constants for the per-boss declaration files of this package (not loaded on its own:
the leading underscore keeps the package loader from treating it as a declaration file; siblings import it with
`from ._common import ...`). Owned by WP-S0 (.agents/plans/stormwind-stockade-build/stormwind-stockade-build.HANDOFF.md
s3.2, s4.1 row S0) until it reports, then by the orchestrator; a boss WP asks for a change here in its report. The
visual ids are WP-V's ._visuals.

The generic part (text masks, attribute bits, targets, the stun immunity set, the boss-kit creature and helper
columns, the spell builders) is the shared dungeon kit, lib/dsl/dungeon_kit.py; this file keeps the Stockade's own
values and the names the boss files import.

Files and owners (one per WP; spell slices in modules/mod-dungeon-bosses src/Stockade/StockadeRework.h, creature ids
in its StockadeCreatures enum; ids.yaml reservation `stormwind_stockade`: spells 216540-217039, creatures
301520-301619):

  instance.py                S0    the shared slice 216540-216579 (216540 reserved: a Weakened copy; 216541 Shackled,
                                   216542 Broken Chains, 216543 Chained), creatures 301520 (Captured Stockade Guard),
                                   301527 (Rescued Stockade Guard), 301528 (the dialogue guard), 301536-301539 (the
                                   shared plain stalkers: chain anchor, cloud, fire, room smoke)
  targorr.py                 D1    spells 216580-216639 (the Execution trick's included); S0 bound 1696
  bruegal_ironknuckle.py     D2    spells 216640-216689; S0 bound 1720
  dextren_ward.py            D3    spells 216690-216749 (the Gnaw trick's included), creatures 301521, 301522; S0
                                   bound 1663
  kam_deepfury.py            D4    spells 216750-216809 (the keg trick's included), creatures 301523, 301524; S0
                                   bound 1666
  hamhock.py                 D5    spells 216810-216869 (the toss trick's included), creature 301525; S0 bound 1717
  bazil_thredd.py            D6    spells 216870-216929, creature 301526; S0 bound 1716
  bazil_hard_mode.py         D6H   spells 216930-217009, creatures 301529-301534 and 301540 (a lantern stalker if used)
  dungeon_quests.py          Q     creature 301535 (Guard Sergeant Marlowe), the quest rewards
  The gear's `stormwind_stockade_items` reservation (216500-216539, 301350-301354) is
  source/items/stormwind_stockade*.py and npcs/stormwind_stockade/hard_mode_items.py (self-contained; never edited by
  the build). Spare spells 217010-217039 and creatures 301541-301619: ask the orchestrator.

All six bosses are bound by S0 (each boss's file above, with boss_columns: the script, SmartAI off, the normal
HealthModifier, the stun immunity set 1972, INSTANCE_BIND with both assist flags, detection 12); the S0 rev
(data/sql/updates/pending_db_world/rev_skeleton_stormwind_stockade.sql) drops their stock SmartAI rows.

New boss-kit combat adds that WP-H lists in source/world/dungeons/stormwind_stockade.py's `extra=` get their heroic
template in the same run (lib/dungeon_heroic.py with_declared_templates); their full creature_template() row names that
heroic entry itself: `difficulty_entry_1` = heroic_entry(<entry>) (H fills HEROIC_PREDICTED; INT reconciles).
Stalkers, helpers nobody targets and the quest NPC get none.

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
    self_visual,
    timer_aura,
)

# The Stockade's factions (read-only SELECT 2026-12-06): 41 Targorr, Kam and Dextren; 17 Defias (Bazil, Hamhock,
# Bruegal, the rioters, lieutenants, Risen and Marzon keep it so fights start, s7 #10 A); 35 friendly to everyone (the
# bound hostages, the door roster, the dialogue guard, the quest NPC); 495 escortee, friendly to both factions (a
# fighting guard: KT-S GuardRoster switches him, s7 #10 A, the Zul'Farrak crew's faction).
FACTION_STOCKADE_BOSS = 41
FACTION_DEFIAS = 17
FACTION_FRIENDLY = 35
FACTION_ESCORTEE = 495

TYPE_HUMANOID = 7
TYPE_UNDEAD = 6
TYPE_NOT_SPECIFIED = 10

# Unit flags (UnitDefines.h).
UNIT_FLAG_NON_ATTACKABLE = 0x00000002
UNIT_FLAG_IMMUNE_TO_PC = 0x00000100
UNIT_FLAG_IMMUNE_TO_NPC = 0x00000200
UNIT_FLAG_NOT_SELECTABLE = 0x02000000

# The boss-kit creature columns every new Stockade combat unit shares: faction 17 (Defias), humanoid, unit_flags2 2048,
# exp 0, standing still (MovementType 0: the scripts place and move them), no SmartAI. An add sets its own faction and
# type (the Risen are undead).
KIT_CREATURE = kit_creature(faction=FACTION_DEFIAS, type=TYPE_HUMANOID)

# Summoned helpers the players never target (stalkers, markers): not selectable and not attackable, hostile faction
# 14, no loot, no XP (flags_extra 0x40), no melee (lib/dsl/dungeon_kit.py kit_helper).
KIT_HELPER = kit_helper(KIT_CREATURE)

# creature_template.flags_extra bits (CreatureData.h). Section 3.2 item 9: the bosses neither make nor answer assist
# calls, so nothing near them is pulled with them (trash close to them is pre-cleared by the bots). The flags are half
# of it: DONT_CALL_ASSISTANCE stops only the first call (Unit::Attack), and the engine calls again every
# CreatureFamilyAssistancePeriod (3 s) whatever the flag says, so every boss's UpdateAI runs
# StockadeRework::NoAssist(me) before UpdateVictim() (LESSONS L1; tests/stockade_test.cpp checks every boss file).
# CREATURE_FLAG_EXTRA_DUNGEON_BOSS (0x10000000) is set by the core from instance_encounters and must never be in the DB
# (CreatureData.h): Bruegal, who has no encounter row (ruling 3), is a boss through his script, his slot and WP-H's DT
# role, not through that flag.
FLAGS_EXTRA_INSTANCE_BIND = 0x00000001
FLAGS_EXTRA_CIVILIAN = 0x00000002
FLAGS_EXTRA_NO_XP = 0x00000040
FLAGS_EXTRA_DONT_CALL_ASSISTANCE = 0x02000000
FLAGS_EXTRA_IGNORE_ALL_ASSISTANCE_CALLS = 0x04000000
BOSS_FLAGS_EXTRA = (FLAGS_EXTRA_INSTANCE_BIND | FLAGS_EXTRA_DONT_CALL_ASSISTANCE
                    | FLAGS_EXTRA_IGNORE_ALL_ASSISTANCE_CALLS)

# The aggro radius of every reworked boss (stock 20; the Ragefire, Zul'Farrak, Gnomeregan and Uldaman precedent 12). A
# boss WP that needs another passes `detection_range=` to boss_columns.
BOSS_DETECTION_RANGE = 12.0

# The normal HealthModifier of each boss (StockadeRework.h `HealthModifier`, s3.6, s7 #2 A: the spec x2.0 on the class
# and level base: warrior 651 at 24, 699 at 25; paladin 610 at 25). The heroic and hard mode numbers are WP-H's
# overrides (StockadeRework.h `Health`). lib/test_stormwind_stockade_npcs.py pins the two files together.
HEALTH_MODIFIER = {
    1696: 56.84,    # Targorr the Dread: 37,003 (spec 18,500 x2.0)
    1720: 38.34,    # Bruegal Ironknuckle: 26,800 (13,400 x2.0)
    1663: 51.50,    # Dextren Ward: 35,999 (18,000 x2.0)
    1666: 57.22,    # Kam Deepfury: 39,997 (20,000 x2.0)
    1717: 72.13,    # Hamhock: 44,000 (22,000 x2.0)
    1716: 60.09,    # Bazil Thredd: 42,003 (21,000 x2.0)
}

# The heroic entries the first write run mints for the build's units (WP-H fills this from
# source/world/dungeons/stormwind_stockade.py `_HEROIC_ID`, the kit part; predictions until the write run mints the lock
# lines; never move one once shipped; lib/test_stormwind_stockade_heroic.py pins the two together). A unit not listed
# here has no heroic body: stalkers, helpers, the kegs and sparks, the hard mode's units, the dialogue guard and the
# quest NPC run on their normal entry.
HEROIC_PREDICTED: dict[int, int] = {
    301520: 310651,
    301521: 310652,
    301526: 310653,
    301527: 310654,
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
    """The normal-row columns WP-S0's skeleton sets on every reworked boss (handoff s3.2 item 9, s4.1 row S0): the C++
    script, SmartAI off (the stock smart_scripts rows are dropped by the S0 rev), the normal HealthModifier of s3.6
    (StockadeRework.h `HealthModifier`), the kit's stun immunity set 1972 (stun, no silence, no interrupt; s7 #9 A; the
    stock set -93 replaced), INSTANCE_BIND with both assist flags, and detection range 12. The DamageModifier stays
    stock (s3.6: the stock tank hits on normal; Kam's 3.0 is set with his tuning) unless `damage_modifier` is given.
    `more` adds or overrides columns."""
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
