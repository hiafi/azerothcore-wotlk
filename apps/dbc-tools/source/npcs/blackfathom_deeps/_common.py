"""
Blackfathom Deeps build: shared constants for the per-boss declaration files of this package (not loaded on its own:
the leading underscore keeps the package loader from treating it as a declaration file; siblings import it with
`from ._common import ...`). Owned by WP-S0 (.agents/plans/blackfathom-deeps-build/blackfathom-deeps-build.HANDOFF.md
s3.2, s4 row S0) until it reports, then by the orchestrator; a boss WP asks for a change here in its report. The visual
ids are WP V's `._visuals` (never edited here).

The generic part (text masks, attribute bits, targets, the boss-kit creature and helper columns, the spell builders)
is the shared dungeon kit, lib/dsl/dungeon_kit.py; this file keeps Blackfathom Deeps's own values, the names the boss
files import and the creature_text helpers (rule 99: yells type 14, boss emotes type 41, number-free aura text).

Files and owners (one per WP; spell slices and creature ids in modules/mod-dungeon-bosses
src/BlackfathomDeeps/BlackfathomDeepsRework.h; ids.yaml reservation `blackfathom_deeps`: spells 221000-221599,
creatures 301920-301969, GOs 301580-301589):

  baron_aquanis.py           D1     spells 221000-221059, creatures 301922-301925; S0 bound 12876 (level 23, rank 1)
  ghamoora.py                D2     spells 221060-221119, creatures 301926-301929; S0 bound 4887
  lady_sarevess.py           D3     spells 221120-221179, creatures 301930-301933; S0 bound 4831
  gelihast.py                D4     spells 221180-221239, creatures 301934-301939; S0 bound 6243
  lorgus_jett.py             D5     spells 221240-221299, creatures 301940-301942; S0 bound 12902
  twilight_lord_kelris.py    D6     spells 221300-221359, creatures 301943-301946; S0 bound 4832
  old_serrakis.py            D7     spells 221360-221419, creatures 301947-301949; S0 bound 4830
  akumai.py                  D8     spells 221420-221479, creatures 301950-301956 (with D8H); S0 bound 4829
  akumai_hard_mode.py        D8H    spells 221480-221539 (The Void; the Twilight Reliquary GO 301580 is the S0 rev's)
  fires_of_akumai.py         S0     creatures 301920-301921 (the fire wave copies, s7 #17 A)
  dungeon_quests.py          Q      creature 301957 (the entrance shaman); Morridune 6729's faction and npcflag
  The shared slice 221540-221599 (S0, the instance, Q) and the spare creatures 301958-301969: ask the orchestrator.
  KT-BFD's kit files are lib/dsl and MDB src/Kit (never this package). The gear's `blackfathom_deeps_items`
  reservation (218760-218859, 301370-301374) is source/items/blackfathom_deeps*.py (never edited by the build).

The eight stock bosses are bound by S0 (each boss's file above, with boss_binding: the script, SmartAI off, the normal
HealthModifier, the immunity set 1977, INSTANCE_BIND with both assist flags, detection 12); the S0 rev
(data/sql/updates/pending_db_world/rev_skeleton_blackfathom_deeps.sql) drops their stock SmartAI rows. The factions
stay stock (128 most, 16 Serra'kis, 18 Gelihast, 91 Baron).

New boss-kit combat adds that WP-H lists in source/world/dungeons/blackfathom_deeps.py's `extra=` get their heroic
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

# The bosses' immunity set (handoff s3.2, s7 #29): every reworked boss reuses Wailing Caverns' 1977 (-229 + STUN +
# HORROR: fear, horror and stun immune; Ghamoo-ra had none, Baron -98). dbc-tools has no creature_immunities table;
# lib/test_blackfathom_deeps_npcs.py pins the mask against the header.
IMMUNITY_BFD_BOSS = 1977
IMMUNITY_BFD_BOSS_MECHANICS = 1234599078              # creature_immunities 1977 MechanicsMask (SELECT 2026-12-11)

# Blackfathom Deeps's factions (SELECT 2026-12-11): 128 the naga, the Twilight's Hammer, Aku'mai and the waves; 16 Old
# Serra'kis; 18 Gelihast; 91 Baron Aquanis.
FACTION_BLACKFATHOM = 128
FACTION_MONSTER = 16

TYPE_BEAST = 1
TYPE_ELEMENTAL = 4
TYPE_HUMANOID = 7
TYPE_NOT_SPECIFIED = 10

# Unit flags (UnitDefines.h).
UNIT_FLAG_NON_ATTACKABLE = 0x00000002
UNIT_FLAG_IMMUNE_TO_PC = 0x00000100
UNIT_FLAG_IMMUNE_TO_NPC = 0x00000200
UNIT_FLAG_NOT_SELECTABLE = 0x02000000

# The boss-kit creature columns every new Blackfathom Deeps combat unit shares: faction 128, humanoid, unit_flags2
# 2048, exp 0, standing still (MovementType 0: the scripts place and move them), no SmartAI. An add sets its own
# faction and type (beasts, elementals).
KIT_CREATURE = kit_creature(faction=FACTION_BLACKFATHOM, type=TYPE_HUMANOID)

# Summoned helpers the players never target (stalkers): not selectable and not attackable, hostile faction 14, no
# loot, no XP (flags_extra 0x40), no melee (lib/dsl/dungeon_kit.py kit_helper).
KIT_HELPER = kit_helper(KIT_CREATURE)

# creature_template.flags_extra bits (CreatureData.h). Rule 29: the bosses neither make nor answer assist calls, so
# nothing near them is pulled with them. The flags are half of it: the engine calls again every
# CreatureFamilyAssistancePeriod whatever the flag says, so every boss's and boss add's UpdateAI runs
# BlackfathomDeepsRework::NoAssist(me) before UpdateVictim() (tests/blackfathom_deeps_test.cpp checks every boss file).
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

# The normal HealthModifier of each boss (BlackfathomDeepsRework.h `HealthModifier`, handoff s3.6: the spec x2.0 on
# the class and level base, creature_classlevelstats basehp0 SELECT 2026-12-11: warrior 605 at 23, 651 at 24; paladin
# 533 at 23, 571 at 24). The heroic and hard mode numbers are WP-H's overrides (BlackfathomDeepsRework.h `Health`).
# lib/test_blackfathom_deeps_npcs.py pins the two files together.
HEALTH_MODIFIER = {
    12876: 67.55,    # Baron Aquanis (paladin 23, set from 24 by his binding): 36,005
    4887: 66.12,     # Ghamoo-ra (warrior 23): 40,003
    4831: 82.56,     # Lady Sarevess (paladin 23): 44,005
    6243: 49.16,     # Gelihast (warrior 24): 32,004
    12902: 60.25,    # Lorgus Jett (paladin 24): 34,403
    4832: 70.06,     # Twilight Lord Kelris (paladin 24): 40,005
    4830: 59.91,     # Old Serra'kis (warrior 24): 39,002
    4829: 67.59,     # Aku'mai (warrior 24): 44,002
}

# The ScriptNames S0 binds (BlackfathomDeepsRework.h kBossScriptNames).
SCRIPT_NAMES = {
    12876: 'boss_baron_aquanis_rework',
    4887: 'boss_ghamoora_rework',
    4831: 'boss_lady_sarevess_rework',
    6243: 'boss_gelihast_rework',
    12902: 'boss_lorgus_jett_rework',
    4832: 'boss_kelris_rework',
    4830: 'boss_old_serrakis_rework',
    4829: 'boss_akumai_rework',
}

# Baron Aquanis's stock template is level 24, rank 2 (rare elite); the spec makes him a level 23 elite (handoff s3.6).
BARON_LEVEL = 23
BARON_RANK = 1

# The heroic entries the first write run mints for the build's units (WP-H's prediction:
# source/world/dungeons/blackfathom_deeps.py, the kit part; predictions until the write run mints the lock lines;
# never move one once shipped). WP-H's: the kit part of `_HEROIC_ID` in that file (the test pins both).
HEROIC_PREDICTED: dict[int, int] = {
    301920: 310834,
    301921: 310835,
    301934: 310836,
    301935: 310837,
    301936: 310838,
    301940: 310839,
    301941: 310840,
    301945: 310841,
    301947: 310842,
    301951: 310843,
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


def boss_columns(script_name: str, health_modifier: float, *, immunity: int = IMMUNITY_BFD_BOSS,
                 damage_modifier: float | None = None, **more) -> dict:
    """The normal-row columns WP-S0's skeleton sets on every reworked boss (handoff s3.2): the C++ script, SmartAI
    off (the stock smart_scripts rows are dropped by the S0 rev), the normal HealthModifier of s3.6, the immunity set
    1977, INSTANCE_BIND with both assist flags and detection range 12. The DamageModifier stays stock (s3.6) unless
    `damage_modifier` is given. The faction is never touched. `more` adds or overrides columns."""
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
    """boss_columns for a boss entry from the two tables above. Baron also gets his spec level and rank (23, elite):
    his stock template is level 24 rare elite."""
    if entry == 12876:
        more.setdefault('minlevel', BARON_LEVEL)
        more.setdefault('maxlevel', BARON_LEVEL)
        more.setdefault('rank', BARON_RANK)
    return boss_columns(SCRIPT_NAMES[entry], HEALTH_MODIFIER[entry], **more)


def add_binding(entry: int, script_name: str, **more) -> dict:
    """The columns a boss WP sets on a stock add its stub registers a script for: the script and SmartAI off; the WP
    adds the rest (and lists the name in its report so the registered and bound sets stay equal)."""
    columns = {'ScriptName': script_name, 'AIName': ''}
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
    """A raid-warning boss emote (type 41): the text starts with "%s " (the speaker's name) or "%s'" (the speaker's
    possessive, "%s's Lightning Shield ...")."""
    if not text.startswith(('%s ', "%s'")):
        text = f'%s {text}'
    return _line(group, text, TEXT_TYPE_BOSS_EMOTE, **kw)


def aura_text(text: str) -> str:
    """An aura or tooltip line for a new spell: number-free (rule 99), so a retune never makes it lie. Raises on a
    digit or a $ token."""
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
