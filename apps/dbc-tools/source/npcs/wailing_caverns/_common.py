"""
Wailing Caverns build: shared constants for the per-boss declaration files of this package (not loaded on its own: the
leading underscore keeps the package loader from treating it as a declaration file; siblings import it with
`from ._common import ...`). Owned by WP-S0 (.agents/plans/wailing-caverns-build/wailing-caverns-build.HANDOFF.md s3.2,
s4.1 row S0) until it reports, then by the orchestrator; a boss WP asks for a change here in its report. The visual
ids are WP V's ._visuals; KT-WC's dream spells are its own file (kit.py).

The generic part (text masks, attribute bits, targets, the stun immunity set, the boss-kit creature and helper
columns, the spell builders) is the shared dungeon kit, lib/dsl/dungeon_kit.py; this file keeps the Wailing Caverns'
own values and the names the boss files import.

Files and owners (one per WP; spell slices and creature ids in modules/mod-dungeon-bosses
src/WailingCaverns/WailingCavernsRework.h; ids.yaml reservation `wailing_caverns`: spells 219400-219999, creatures
301750-301869, GOs 301540-301569):

  instance.py                S0     the shared slice 219400-219439 (219400 reserved: a Weakened copy; 219401 the
                                    Nightmare Fragment marker, 219402 the Disciple's Owl Form, 219403 his awakening
                                    channel, 219404 the ledge's Slow Fall), creatures 301750-301754 (the portal anchor,
                                    the dream and both-worlds stalkers, the ledge stalker, the Fragment of Nightmare)
  kit.py                     KT-WC  spells 219440-219469 (Dreaming x3 looks, portal use, wake, the click job)
  lady_anacondra.py          D1     spells 219470-219519, creatures 301765-301769; S0 bound 3671
  kresh.py                   D2     spells 219520-219559; S0 bound 3653 (faction 7 kept, s10 #14 B)
  lord_cobrahn.py            D3     spells 219560-219619, creatures 301770-301774; S0 bound 3669
  lord_pythas.py             D4     spells 219620-219669, creatures 301775-301779; S0 bound 3670
  skum.py                    D5     spells 219670-219709, creatures 301780-301784; S0 bound 3674
  deviate_faerie_dragon.py   D6     spells 219710-219729, creatures 301785-301789; S0 bound 5912
  lord_serpentis.py          D7     spells 219730-219789, creatures 301790-301804; S0 bound 3673
  verdan_the_everliving.py   D8     spells 219790-219829, creatures 301805-301809; S0 bound 5775
  mutanus_the_devourer.py    D9     spells 219830-219889, creatures 301810-301824; S0 bound 3654, the Disciple 3678,
                                    Naralex 3679 and Nightmare Ectoplasm 5763 (its SmartAI off; D9 adds its script)
  D9H's own file             D9H    spells 219890-219949, creatures 301825-301834
  Q's file                   Q      creatures 301760-301764 (Disciples Tamra 301760, Halwen 301761)
  Spare spells 219950-219999 and creatures 301835-301869: ask the orchestrator. The gear's `wailing_caverns_items`
  reservation (218560-218659, 301360-301364) is source/items/wailing_caverns*.py (never edited by the build).

All nine bosses are bound by S0 (each boss's file above, with boss_columns: the script, SmartAI off, the normal
HealthModifier, the immunity set IMMUNITY_WC_BOSS 1977 in place of the stock -93, INSTANCE_BIND with both assist flags,
detection 12); the S0 rev (data/sql/updates/pending_db_world/rev_skeleton_wailing_caverns.sql) drops their stock SmartAI
rows.

New boss-kit combat adds that WP-H lists in source/world/dungeons/wailing_caverns.py's `extra=` get their heroic
template in the same run; their full creature_template() row names that heroic entry itself: `difficulty_entry_1` =
heroic_entry(<entry>) (H fills HEROIC_PREDICTED; INT reconciles). Stalkers, helpers nobody targets, the Fragment (a
level 60 heroic-only body) and the quest NPCs get none.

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

# The bosses' immunity set (HANDOFF s10 U7 B: fear, horror and stun; the stock -93 was fear and horror): the kit's
# IMMUNITY_BOSS_STUN 1972 (-229 + STUN) plus HORROR, a new creature_immunities row because 1972 has other users. The S0
# rev (data/sql/updates/pending_db_world/rev_skeleton_wailing_caverns.sql) inserts it; dbc-tools has no
# creature_immunities table. lib/test_wailing_caverns_npcs.py pins the row's mask against this one.
IMMUNITY_WC_BOSS = 1977
IMMUNITY_WC_BOSS_MECHANICS = 1217821862 | (1 << 24)     # 1972's MechanicsMask + MECHANIC_HORROR (1 << mechanic)

# The Wailing Caverns' factions (SELECT 2026-12-08, FS 2.1): 270 the Fang lords, the rare, Mutanus and the Deviates;
# 14 Skum, the Ectoplasms, Mad Magglish; 7 Kresh (neutral to everyone, kept: s10 #14 B); 35 the Disciple and Naralex.
FACTION_FANG = 270
FACTION_MONSTER = 14
FACTION_KRESH = 7
FACTION_FRIENDLY = 35

TYPE_BEAST = 1
TYPE_HUMANOID = 7
TYPE_NOT_SPECIFIED = 10

# Unit flags (UnitDefines.h).
UNIT_FLAG_NON_ATTACKABLE = 0x00000002
UNIT_FLAG_IMMUNE_TO_PC = 0x00000100
UNIT_FLAG_IMMUNE_TO_NPC = 0x00000200
UNIT_FLAG_NOT_SELECTABLE = 0x02000000

# Phases (WailingCavernsRework.h kPhase*): the dream is phase 2, a both-world owner phase 3.
PHASE_AWAKE = 1
PHASE_DREAM = 2
PHASE_BOTH = 3

# The boss-kit creature columns every new Wailing Caverns combat unit shares: faction 270 (the Fang), humanoid,
# unit_flags2 2048, exp 0, standing still (MovementType 0: the scripts place and move them), no SmartAI. An add sets its
# own faction and type (beasts, the murloc).
KIT_CREATURE = kit_creature(faction=FACTION_FANG, type=TYPE_HUMANOID)

# Summoned helpers the players never target (stalkers, anchors): not selectable and not attackable, hostile faction 14,
# no loot, no XP (flags_extra 0x40), no melee (lib/dsl/dungeon_kit.py kit_helper).
KIT_HELPER = kit_helper(KIT_CREATURE)

# creature_template.flags_extra bits (CreatureData.h). Rule 29: the bosses neither make nor answer assist calls, so
# nothing near them is pulled with them. The flags are half of it: DONT_CALL_ASSISTANCE stops only the first call
# (Unit::Attack), and the engine calls again every CreatureFamilyAssistancePeriod (3 s) whatever the flag says, so every
# boss's UpdateAI runs WailingCavernsRework::NoAssist(me) before UpdateVictim() (LESSONS L1;
# tests/wailing_caverns_test.cpp checks every boss file). CREATURE_FLAG_EXTRA_DUNGEON_BOSS (0x10000000) is set by the
# core from instance_encounters and must never be in the DB: the rare, who has no encounter row, is a boss through his
# script, his slot and WP-H's DT role.
FLAGS_EXTRA_INSTANCE_BIND = 0x00000001
FLAGS_EXTRA_CIVILIAN = 0x00000002
FLAGS_EXTRA_NO_XP = 0x00000040
FLAGS_EXTRA_DONT_CALL_ASSISTANCE = 0x02000000
FLAGS_EXTRA_IGNORE_ALL_ASSISTANCE_CALLS = 0x04000000
BOSS_FLAGS_EXTRA = (FLAGS_EXTRA_INSTANCE_BIND | FLAGS_EXTRA_DONT_CALL_ASSISTANCE
                    | FLAGS_EXTRA_IGNORE_ALL_ASSISTANCE_CALLS)

# The aggro radius of every reworked boss (stock 20; the Ragefire, Zul'Farrak, Gnomeregan, Uldaman, Stockade
# precedent 12). Kresh is faction 7 and never aggroes (s10 #14 B): the group starts his fight. A boss WP that needs
# another passes `detection_range=` to boss_columns.
BOSS_DETECTION_RANGE = 12.0

# The normal HealthModifier of each boss (WailingCavernsRework.h `HealthModifier`, s3.6, s7 #5 A: the spec x2.0 on the
# class and level base: warrior 449 at 19, 484 at 20; paladin 433 at 20). The heroic and hard mode numbers are WP-H's
# overrides (WailingCavernsRework.h `Health`). lib/test_wailing_caverns_npcs.py pins the two files together.
HEALTH_MODIFIER = {
    3671: 64.67,    # Lady Anacondra: 28,003 (spec 14,000 x2.0)
    3653: 72.32,    # Kresh: 35,003 (17,500 x2.0)
    3669: 73.91,    # Lord Cobrahn: 32,004 (16,000 x2.0, the shared pool on normal)
    3670: 62.36,    # Lord Pythas: 27,002 (13,500 x2.0)
    3674: 61.99,    # Skum: 30,004 (15,000 x2.0)
    5912: 35.64,    # Deviate Faerie Dragon (level 19): 16,003 (8,000 x2.0)
    3673: 46.19,    # Lord Serpentis: 20,001 (10,000 x2.0)
    5775: 70.25,    # Verdan the Everliving: 34,001 (17,000 x2.0)
    3654: 78.52,    # Mutanus the Devourer: 38,004 (19,000 x2.0)
}

# The ScriptNames S0 binds (WailingCavernsRework.h kBossScriptNames, kDiscipleScriptName, kNaralexScriptName).
SCRIPT_NAMES = {
    3671: 'boss_lady_anacondra_rework',
    3669: 'boss_lord_cobrahn_rework',
    3653: 'boss_kresh_rework',
    3670: 'boss_lord_pythas_rework',
    3674: 'boss_skum_rework',
    3673: 'boss_lord_serpentis_rework',
    5775: 'boss_verdan_the_everliving_rework',
    3654: 'boss_mutanus_the_devourer_rework',
    5912: 'boss_deviate_faerie_dragon_rework',
    3678: 'npc_disciple_of_naralex_rework',
    3679: 'npc_naralex_rework',
}

# The Disciple's gossip (the S0 rev): the Waiting menu (the template's gossip_menu_id; D9's AI picks the menu by the
# awakening's state), the idle menu and the done menu; WailingCavernsRework.h kGossipMenu*.
GOSSIP_MENU_WAITING = 5300061
GOSSIP_MENU_IDLE = 5300062
GOSSIP_MENU_DONE = 5300063

# The heroic entries the first write run mints for the build's units (WP-H's prediction:
# source/world/dungeons/wailing_caverns.py `_HEROIC_ID`, the kit part; lib/test_wailing_caverns_heroic.py pins the two
# together; predictions until the write run mints the lock lines; never move one once shipped). A unit not listed here
# has no heroic body.
HEROIC_PREDICTED: dict[int, int] = {
    301770: 310751,     # Dream Serpent (D3)
    301790: 310752,     # Zephyra (D7)
    301791: 310753,     # Ripclaw (D7)
    301792: 310754,     # Old Coil (D7)
    301812: 310755,     # Nightmare Thorn (D9)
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
    """The normal-row columns WP-S0's skeleton sets on every reworked boss (handoff s3.2 item 11, s4.1 row S0): the
    C++ script, SmartAI off (the stock smart_scripts rows are dropped by the S0 rev), the normal HealthModifier of s3.6
    (WailingCavernsRework.h `HealthModifier`), the immunity set IMMUNITY_WC_BOSS (fear, horror and stun: s7 #28 A
    widened by s10 U7 B; the stock set -93 replaced, Kresh's empty set too), INSTANCE_BIND with both assist flags,
    and detection range 12. The DamageModifier stays stock (s3.6: the stock tank hits on normal) unless
    `damage_modifier` is given. The faction is never touched (Kresh stays 7, s10 #14 B). `more` adds or overrides
    columns."""
    columns = {
        'ScriptName': script_name,
        'AIName': '',
        'HealthModifier': health_modifier,
        'CreatureImmunitiesId': IMMUNITY_WC_BOSS,
        'flags_extra': BOSS_FLAGS_EXTRA,
        'detection_range': BOSS_DETECTION_RANGE,
    }
    if damage_modifier is not None:
        columns['DamageModifier'] = damage_modifier
    columns.update(more)
    return columns


def boss_binding(entry: int, **more) -> dict:
    """boss_columns for a stock boss entry from the two tables above."""
    return boss_columns(SCRIPT_NAMES[entry], HEALTH_MODIFIER[entry], **more)
