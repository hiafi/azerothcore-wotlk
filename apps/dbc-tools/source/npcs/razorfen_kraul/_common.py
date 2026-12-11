"""
Razorfen Kraul build: shared constants for the per-boss declaration files of this package (not loaded on its own: the
leading underscore keeps the package loader from treating it as a declaration file; siblings import it with
`from ._common import ...`). Owned by WP-S0 (.agents/plans/razorfen-kraul-build/razorfen-kraul-build.HANDOFF.md s3.2,
s4 row S0) until it reports, then by the orchestrator; a boss WP asks for a change here in its report. The visual ids
are WP V's `._visuals` (never edited here).

The generic part (text masks, attribute bits, targets, the boss-kit creature and helper columns, the spell builders)
is the shared dungeon kit, lib/dsl/dungeon_kit.py; this file keeps Razorfen Kraul's own values, the names the boss
files import and the creature_text helpers (rule 99: yells type 14, boss emotes type 41, number-free aura text).

Files and owners (one per WP; spell slices and creature ids in modules/mod-dungeon-bosses
src/RazorfenKraul/RazorfenKraulRework.h; ids.yaml reservation `razorfen_kraul`: spells 220400-220999, creatures
301870-301919, GOs 301570-301579):

  roogug.py                  D1     spells 220440-220489, creatures 301880-301881; S0 bound 6168
  death_speaker_jargba.py    D2     spells 220490-220549, creatures 301882-301883; S0 bound 4428
  aggem_thorncurse.py        D3     spells 220550-220589, creature 301884; S0 bound 4424 and the Boar Spirit 6021
  overlord_ramtusk.py        D4     spells 220590-220649, creatures 301885-301888; S0 bound 4420 and Spearhide 4438
  earthcaller_halmgar.py     D5     spells 220650-220669, creatures 301889-301890; S0 bound 4842
  agathelos_the_raging.py    D6     spells 220670-220709; S0 bound 4422
  blind_hunter.py            D7     spells 220710-220729; S0 bound 4425
  charlga_razorflank.py      D8     spells 220730-220789, creatures 301891-301893; S0 bound 4421 (immunity 1978)
  charlga_hard_mode.py       D8H    spells 220790-220849, creatures 301894-301897
  the_tainted_blood.py       D9     spells 220850-220879, creatures 301898-301900; S0 declared 301898
  KT-RFK's own file          KT     spells 220430-220439
  Q's file                   Q      spells 220880-220899, creatures 301875-301879 (the goblins 301875, 301876)
  S0's shared slice 220400-220429 and creatures 301870-301874 (301870 the generic patch stalker, a header constant
  only): declared by the WP that first needs one, through the orchestrator. Spare spells 220900-220999 and creatures
  301901-301919: ask the orchestrator. The gear's `razorfen_kraul_items` reservation (218660-218759, 301365-301369)
  is source/items/razorfen_kraul*.py (never edited by the build).

The eight stock bosses are bound by S0 (each boss's file above, with boss_binding: the script, SmartAI off, the normal
HealthModifier, the immunity set (1977, Charlga 1978), INSTANCE_BIND with both assist flags, detection 12); the S0 rev
(data/sql/updates/pending_db_world/rev_skeleton_razorfen_kraul.sql) drops their stock SmartAI rows and the
Spearhides'. The factions stay stock (152 the quilboar, 16 Agathelos and the Blind Hunter).

New boss-kit combat adds that WP-H lists in source/world/dungeons/razorfen_kraul.py's `extra=` get their heroic
template in the same run; their full creature_template() row names that heroic entry itself: `difficulty_entry_1` =
heroic_entry(<entry>) (H fills HEROIC_PREDICTED; INT reconciles). Stalkers, helpers nobody targets and the quest NPCs
get none.
"""

import re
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

# The bosses' immunity sets (handoff s7 #8): every reworked boss reuses Wailing Caverns' 1977 (-229 + STUN + HORROR:
# fear, horror and stun immune; the stock -229 was not stun immune, the Blind Hunter had none). Charlga takes the new
# 1978 = 1977 without SNARE (MECHANIC_SNARE 11), so slows work on her walks. The S0 rev inserts 1978; dbc-tools has no
# creature_immunities table. lib/test_razorfen_kraul_npcs.py pins the row's mask against these.
IMMUNITY_RFK_BOSS = 1977
IMMUNITY_CHARLGA = 1978
IMMUNITY_RFK_BOSS_MECHANICS = 1234599078              # creature_immunities 1977 MechanicsMask (SELECT 2026-12-10)
IMMUNITY_CHARLGA_MECHANICS = IMMUNITY_RFK_BOSS_MECHANICS & ~(1 << 11)

# Razorfen Kraul's factions (SELECT 2026-12-10): 152 the quilboar bosses, Spearhides and most trash; 16 Agathelos, the
# Blind Hunter and the Boar Spirit.
FACTION_QUILBOAR = 152
FACTION_MONSTER = 16

TYPE_BEAST = 1
TYPE_UNDEAD = 6
TYPE_HUMANOID = 7
TYPE_NOT_SPECIFIED = 10

# Unit flags (UnitDefines.h).
UNIT_FLAG_NON_ATTACKABLE = 0x00000002
UNIT_FLAG_IMMUNE_TO_PC = 0x00000100
UNIT_FLAG_IMMUNE_TO_NPC = 0x00000200
UNIT_FLAG_NOT_SELECTABLE = 0x02000000

# The boss-kit creature columns every new Razorfen Kraul combat unit shares: faction 152 (the quilboar), humanoid,
# unit_flags2 2048, exp 0, standing still (MovementType 0: the scripts place and move them), no SmartAI. An add sets
# its own faction and type (beasts, the undead of the hard mode).
KIT_CREATURE = kit_creature(faction=FACTION_QUILBOAR, type=TYPE_HUMANOID)

# Summoned helpers the players never target (stalkers): not selectable and not attackable, hostile faction 14, no
# loot, no XP (flags_extra 0x40), no melee (lib/dsl/dungeon_kit.py kit_helper).
KIT_HELPER = kit_helper(KIT_CREATURE)

# creature_template.flags_extra bits (CreatureData.h). Rule 29: the bosses neither make nor answer assist calls, so
# nothing near them is pulled with them. The flags are half of it: the engine calls again every
# CreatureFamilyAssistancePeriod whatever the flag says, so every boss's and boss add's UpdateAI runs
# RazorfenKraulRework::NoAssist(me) before UpdateVictim() (tests/razorfen_kraul_test.cpp checks every boss file).
# CREATURE_FLAG_EXTRA_DUNGEON_BOSS (0x10000000) is set by the core from instance_encounters and must never be in the DB.
FLAGS_EXTRA_INSTANCE_BIND = 0x00000001
FLAGS_EXTRA_CIVILIAN = 0x00000002
FLAGS_EXTRA_NO_XP = 0x00000040
FLAGS_EXTRA_DONT_CALL_ASSISTANCE = 0x02000000
FLAGS_EXTRA_IGNORE_ALL_ASSISTANCE_CALLS = 0x04000000
BOSS_FLAGS_EXTRA = (FLAGS_EXTRA_INSTANCE_BIND | FLAGS_EXTRA_DONT_CALL_ASSISTANCE
                    | FLAGS_EXTRA_IGNORE_ALL_ASSISTANCE_CALLS)

# The aggro radius of every reworked boss (stock 20; the built dungeons' 12). A boss WP that needs another passes
# `detection_range=` to boss_binding.
BOSS_DETECTION_RANGE = 12.0

# The normal HealthModifier of each boss (RazorfenKraulRework.h `HealthModifier`, handoff s3.6: the spec x2.0 on the
# class and level base, creature_classlevelstats basehp0 SELECT 2026-12-10: warrior 800 at 27; paladin 651 at 26, 690
# at 27). The heroic and hard mode numbers are WP-H's overrides (RazorfenKraulRework.h `Health`).
# lib/test_razorfen_kraul_npcs.py pins the two files together.
HEALTH_MODIFIER = {
    6168: 64.52,     # Roogug (paladin 26): 42,003
    4428: 81.16,     # Death Speaker Jargba (paladin 27): 56,001
    4424: 81.16,     # Aggem Thorncurse (paladin 27): 56,001
    4420: 60.00,     # Overlord Ramtusk (warrior 27): 48,000
    4842: 49.28,     # Earthcaller Halmgar (paladin 27): 34,004
    4422: 87.50,     # Agathelos the Raging (warrior 27): 70,000
    4425: 42.50,     # Blind Hunter (warrior 27): 34,000
    4421: 110.15,    # Charlga Razorflank (paladin 27): 76,004
    301898: 50.00,   # The Tainted Blood (warrior 27, new): 40,000
}

# The ScriptNames S0 binds (RazorfenKraulRework.h kBossScriptNames; the Boar Spirit's and the Spearhides' are the
# D3 and D4 stubs' second AI).
SCRIPT_NAMES = {
    6168: 'boss_roogug_rework',
    4428: 'boss_death_speaker_jargba_rework',
    4424: 'boss_aggem_thorncurse_rework',
    4420: 'boss_overlord_ramtusk_rework',
    4842: 'boss_earthcaller_halmgar_rework',
    4422: 'boss_agathelos_the_raging_rework',
    4425: 'boss_blind_hunter_rework',
    4421: 'boss_charlga_razorflank_rework',
    301898: 'boss_the_tainted_blood_rework',
    6021: 'npc_rfk_boar_spirit_rework',
    4438: 'npc_rfk_spearhide_rework',
}

# The heroic entries the first write run mints for the build's units (WP-H's prediction:
# source/world/dungeons/razorfen_kraul.py `_HEROIC_ID`, the kit part; predictions until the write run mints the lock
# lines; never move one once shipped; lib/test_razorfen_kraul_heroic.py pins the two together). A unit not listed here
# has no heroic body: 301889 Stone Rumbler and 301890 Earthbind Totem (D5), 301898 The Tainted Blood and 301899 Clot
# (D9).
HEROIC_PREDICTED: dict[int, int] = {
    301889: 310799,
    301890: 310800,
    301898: 310801,
    301899: 310802,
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


def boss_columns(script_name: str, health_modifier: float, *, immunity: int = IMMUNITY_RFK_BOSS,
                 damage_modifier: float | None = None, **more) -> dict:
    """The normal-row columns WP-S0's skeleton sets on every reworked boss (handoff s3.2 item 9): the C++ script,
    SmartAI off (the stock smart_scripts rows are dropped by the S0 rev), the normal HealthModifier of s3.6, the
    immunity set (1977; Charlga 1978, s7 #8), INSTANCE_BIND with both assist flags and detection range 12. The
    DamageModifier stays stock (s3.6: stock boss melee on normal) unless `damage_modifier` is given. The faction is
    never touched. `more` adds or overrides columns."""
    columns = {
        'ScriptName': script_name,
        'AIName': '',
        'HealthModifier': health_modifier,
        'CreatureImmunitiesId': immunity,
        'flags_extra': BOSS_FLAGS_EXTRA,
        'detection_range': BOSS_DETECTION_RANGE,
    }
    if damage_modifier is not None:
        columns['DamageModifier'] = damage_modifier
    columns.update(more)
    return columns


def boss_binding(entry: int, **more) -> dict:
    """boss_columns for a boss entry from the two tables above (Charlga takes IMMUNITY_CHARLGA)."""
    if entry == 4421:
        more.setdefault('immunity', IMMUNITY_CHARLGA)
    return boss_columns(SCRIPT_NAMES[entry], HEALTH_MODIFIER[entry], **more)


def add_binding(entry: int, **more) -> dict:
    """The columns S0 sets on a stock add whose script a boss stub registers (the Boar Spirit 6021, the Spearhides
    4438): the script and SmartAI off; its WP adds the rest."""
    columns = {'ScriptName': SCRIPT_NAMES[entry], 'AIName': ''}
    columns.update(more)
    return columns


# --- creature_text (rule 99). dbc-tools has no creature_text table: a WP's texts are hand SQL in its own rev,
# rendered by creature_text_sql so the rev and its DT test agree. Columns: the live table's 13 (SELECT 2026-12-10).

TEXT_TYPE_SAY = 12
TEXT_TYPE_YELL = 14
TEXT_TYPE_EMOTE = 16
TEXT_TYPE_BOSS_EMOTE = 41
LANG_UNIVERSAL = 0

CREATURE_TEXT_COLUMNS = ('CreatureID', 'GroupID', 'ID', 'Text', 'Type', 'Language', 'Probability', 'Emote',
                         'Duration', 'Sound', 'BroadcastTextId', 'TextRange', 'comment')


def _line(group: int, text: str, text_type: int, *, sound: int = 0, emote: int = 0, line_id: int = 0) -> dict:
    if not text or text != text.strip():
        raise ValueError(f"creature text {text!r}: empty or padded")
    return {'group': group, 'id': line_id, 'text': text, 'type': text_type, 'sound': sound, 'emote': emote}


def yell(group: int, text: str, **kw) -> dict:
    """A boss yell (type 14), heard by the whole map."""
    return _line(group, text, TEXT_TYPE_YELL, **kw)


def say(group: int, text: str, **kw) -> dict:
    """A plain say (type 12)."""
    return _line(group, text, TEXT_TYPE_SAY, **kw)


def boss_emote(group: int, text: str, **kw) -> dict:
    """A raid-warning boss emote (type 41): the text starts with "%s " (the speaker's name)."""
    if not text.startswith('%s '):
        text = f'%s {text}'
    return _line(group, text, TEXT_TYPE_BOSS_EMOTE, **kw)


def aura_text(text: str) -> str:
    """An aura or tooltip line for a new spell: number-free (handoff rule 99, gap 12), so a retune never makes it
    lie. Raises on a digit or a $ token."""
    if re.search(r'[0-9$]', text):
        raise ValueError(f"aura text {text!r} carries a number")
    return text


def _sql_str(text: str) -> str:
    return "'" + text.replace('\\', '\\\\').replace("'", "''") + "'"


def creature_text_sql(entry: int, lines: list[dict], comment: str) -> str:
    """The DELETE and INSERT of one creature's new texts for a hand rev (every group the lines name is deleted
    first, so a rerun is clean). Probability 100, BroadcastTextId 0, TextRange 0."""
    if not lines:
        raise ValueError(f"creature_text_sql({entry}): no lines")
    groups = sorted({line['group'] for line in lines})
    keys = [(line['group'], line['id']) for line in lines]
    if len(keys) != len(set(keys)):
        raise ValueError(f"creature_text_sql({entry}): a (GroupID, ID) pair repeats")
    where = (f"`GroupID` = {groups[0]}" if len(groups) == 1
             else f"`GroupID` IN ({', '.join(str(g) for g in groups)})")
    columns = ', '.join(f'`{c}`' for c in CREATURE_TEXT_COLUMNS)
    values = ',\n'.join(
        f"({entry}, {line['group']}, {line['id']}, {_sql_str(line['text'])}, {line['type']}, {LANG_UNIVERSAL}, 100, "
        f"{line['emote']}, 0, {line['sound']}, 0, 0, {_sql_str(comment)})"
        for line in lines)
    return (f"DELETE FROM `creature_text` WHERE `CreatureID` = {entry} AND {where};\n"
            f"INSERT INTO `creature_text` ({columns}) VALUES\n{values};\n")
