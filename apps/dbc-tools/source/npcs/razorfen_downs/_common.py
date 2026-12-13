"""
Razorfen Downs build: shared constants for the per-boss declaration files of this package (not loaded on its own: the
leading underscore keeps the package loader from treating it as a declaration file; siblings import it with
`from ._common import ...`). Owned by WP-S0 (.agents/plans/razorfen-downs-build/razorfen-downs-build.HANDOFF.md s3.2,
s4 row S0) until it reports, then by the orchestrator; a boss WP asks for a change here in its report. The visual ids
are WP V's `._visuals` (never edited here).

The generic part (text masks, attribute bits, targets, the boss-kit creature and helper columns, the spell builders)
is the shared dungeon kit, lib/dsl/dungeon_kit.py; this file keeps Razorfen Downs's own values, the names the boss
files import and the creature_text helpers (rule 99: yells type 14, boss emotes type 41, number-free aura text).

Files and owners (one per WP; spell slices and creature ids in modules/mod-dungeon-bosses
src/RazorfenDowns/RazorfenDownsRework.h; ids.yaml reservation `razorfen_downs`: spells 221600-222199, creatures
301970-302019, GOs 301590-301599):

  the_idol.py                    D1   spells 221600-221699, creatures 301970-301975; S0 bound Plaguemaw 7356 and
                                      Belnistrasz 8516 (the controller: gossip 5300066)
  tutenkash.py                   D2   spells 221700-221759, creatures 301976-301978; S0 bound 7355
  mordresh_fire_eye.py           D3   spells 221760-221819, creatures 301979-301981; S0 bound 7357
  glutton.py                     D4   spells 221820-221879, creatures 301982-301987; S0 bound 8567
  ragglesnout.py                 D5   spells 221880-221899, creature 301988; S0 bound 7354 (the rare)
  amnennar_the_coldbringer.py    D6   spells 221900-221979, creatures 301989-301991; S0 bound 7358
  amnennar_hard_mode.py          D6H  spells 221980-222079, creatures 301992-301995 (The Long Cold; the Coldbringer's
                                      Phylactery GO 301590 is the S0 rev's)
  Q's file                       Q    the entrance NPC 301996 and the end NPC 301997; Malcin 12865's template
  The shared slice 222080-222129 (S0 and KT), the quests' 222130-222159 and the spare 222160-222199 and creatures
  301998-302019: ask the orchestrator. KT-RFD's kit files are lib/dsl and MDB src/Kit (never this package). The gear's
  `razorfen_downs_items` reservation (218860-218939, 301375-301379) is source/items/razorfen_downs*.py (never edited
  by the build).

The six stock bosses are bound by S0 (each boss's file above, with boss_binding: the script, SmartAI off, the normal
HealthModifier, the immunity set 1977, INSTANCE_BIND with both assist flags, detection 12); the S0 rev
(data/sql/updates/pending_db_world/rev_skeleton_razorfen_downs.sql) drops their stock SmartAI rows. The factions and
levels stay stock (152, level 37; Ragglesnout keeps his rare elite rank).

New boss-kit combat adds that WP-H lists in source/world/dungeons/razorfen_downs.py's `extra=` get their heroic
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

# The bosses' immunity set (handoff s7 #35 A): every reworked boss and the Chef reuse Wailing Caverns' 1977 (-229 +
# STUN + HORROR: fear, horror and stun immune). dbc-tools has no creature_immunities table;
# lib/test_razorfen_downs_npcs.py pins the mask against the header.
IMMUNITY_RFD_BOSS = 1977
IMMUNITY_RFD_BOSS_MECHANICS = 1234599078              # creature_immunities 1977 MechanicsMask (SELECT 2026-12-12)

# Razorfen Downs's boss faction (SELECT 2026-12-12): 152, every boss (the quilboar and the Scourge alike).
FACTION_RAZORFEN = 152
FACTION_MONSTER = 16
FACTION_FRIENDLY = 35

TYPE_BEAST = 1
TYPE_UNDEAD = 6
TYPE_HUMANOID = 7
TYPE_NOT_SPECIFIED = 10

# npcflag bits (UnitDefines.h)
NPCFLAG_GOSSIP = 0x1
NPCFLAG_QUESTGIVER = 0x2

# Unit flags (UnitDefines.h).
UNIT_FLAG_NON_ATTACKABLE = 0x00000002
UNIT_FLAG_IMMUNE_TO_PC = 0x00000100
UNIT_FLAG_IMMUNE_TO_NPC = 0x00000200
UNIT_FLAG_NOT_SELECTABLE = 0x02000000

# The boss-kit creature columns every new Razorfen Downs combat unit shares: faction 152, humanoid, unit_flags2 2048,
# exp 0, standing still (MovementType 0: the scripts place and move them), no SmartAI. An add sets its own faction and
# type (the Scourge's undead, beasts).
KIT_CREATURE = kit_creature(faction=FACTION_RAZORFEN, type=TYPE_HUMANOID)

# Summoned helpers the players never target (stalkers): not selectable and not attackable, hostile faction 14, no
# loot, no XP (flags_extra 0x40), no melee (lib/dsl/dungeon_kit.py kit_helper).
KIT_HELPER = kit_helper(KIT_CREATURE)

# creature_template.flags_extra bits (CreatureData.h). Rule 29: the bosses neither make nor answer assist calls, so
# nothing near them is pulled with them. The flags are half of it: the engine calls again every
# CreatureFamilyAssistancePeriod whatever the flag says, so every boss's and boss add's UpdateAI runs
# RazorfenDownsRework::NoAssist(me) before UpdateVictim() (tests/razorfen_downs_test.cpp checks every boss file).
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

# The normal HealthModifier of each boss (RazorfenDownsRework.h `HealthModifier`, handoff s3.6: the spec x2.0 on the
# class and level base, creature_classlevelstats basehp0 at level 37, SELECT 2026-12-12: warrior 1,336, paladin 1,093,
# mage 970). The heroic and hard mode numbers are WP-H's and D6H's (RazorfenDownsRework.h `Health`).
# lib/test_razorfen_downs_npcs.py pins the two files together.
HEALTH_MODIFIER = {
    7355: 74.851,    # Tuten'kash (warrior 37): 100,001
    7357: 90.722,    # Mordresh Fire Eye (mage 37): 88,001
    8567: 92.815,    # Glutton (warrior 37): 124,001
    7358: 131.748,   # Amnennar the Coldbringer (paladin 37): 144,001
    7356: 59.881,    # Plaguemaw the Rotting (warrior 37; the Idol's last unit): 80,002
    7354: 82.475,    # Ragglesnout (mage 37; the rare): 80,001
}

# The ScriptNames S0 binds (RazorfenDownsRework.h kScriptBindings).
SCRIPT_NAMES = {
    7355: 'boss_tutenkash_rework',
    7357: 'boss_mordresh_fire_eye_rework',
    8567: 'boss_glutton_rework',
    7358: 'boss_amnennar_the_coldbringer_rework',
    7356: 'boss_plaguemaw_rework',
    7354: 'boss_ragglesnout_rework',
}

# Belnistrasz 8516, the Idol's controller (s3.2 "Spawns", s7 #16 A): his script, SmartAI off, npcflag 1 (gossip only:
# he gives no quest, s4 Q and ruling 35; Q turned his stock quest giver flag off) and the gossip menu 5300066 (Q writes
# the menu's text, rev_dungeon_quests_razorfen_downs.sql; D1 its "Begin the ritual" option). The S0 rev moves his spawn
# to the channel point.
BELNISTRASZ = 8516
BELNISTRASZ_SCRIPT = 'npc_belnistrasz_rework'
BELNISTRASZ_GOSSIP_MENU = 5300066

# The heroic entries the first write run mints for the build's units (WP-H's prediction:
# source/world/dungeons/razorfen_downs.py, the kit part; predictions until the write run mints the lock lines;
# never move one once shipped). The same numbers as `_HEROIC_ID` there (lib/test_razorfen_downs_heroic.py pins them).
HEROIC_PREDICTED: dict[int, int] = {
    301970: 310871,
    301971: 310872,
    301972: 310873,
    301973: 310874,
    301979: 310875,
    301980: 310876,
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


def boss_columns(script_name: str, health_modifier: float, *, immunity: int = IMMUNITY_RFD_BOSS,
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
    """boss_columns for a boss entry from the two tables above (levels, ranks and factions stay stock)."""
    return boss_columns(SCRIPT_NAMES[entry], HEALTH_MODIFIER[entry], **more)


def belnistrasz_binding(**more) -> dict:
    """The controller's columns on Belnistrasz 8516: his script, SmartAI off, the gossip flag (no quest giver flag: he
    gives no quest, s4 Q) and the gossip menu. No boss columns: he is friendly (faction 35, stock) and never fights."""
    columns = {
        'ScriptName': BELNISTRASZ_SCRIPT,
        'AIName': '',
        'npcflag': NPCFLAG_GOSSIP,
        'gossip_menu_id': BELNISTRASZ_GOSSIP_MENU,
    }
    columns.update(more)
    return columns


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
    possessive, "%s's Frost Nova ...")."""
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
