"""
Maraudon build: shared constants for the per-boss declaration files of this package (not loaded on its own: the
leading underscore keeps the package loader from treating it as a declaration file; siblings import it with
`from ._common import ...`). Owned by WP-S0 (.agents/plans/maraudon-build/maraudon-build.HANDOFF.md s3.2, s4 row S0)
until it reports, then by the orchestrator; a boss WP asks for a change here in its report. The visual ids are WP V's
`._visuals` (never edited here). The gear's items.py and hard_mode_items.py share this package and never import this
file.

The generic part (text masks, attribute bits, targets, the boss-kit creature and helper columns, the spell builders)
is the shared dungeon kit, lib/dsl/dungeon_kit.py; this file keeps Maraudon's own values, the names the boss files
import and the creature_text helpers (rule 99: yells type 14, boss emotes type 41, number-free aura text).

Files and owners (one per WP; spell slices and creature ids in modules/mod-dungeon-bosses
src/Maraudon/MaraudonRework.h; ids.yaml reservation `maraudon`: spells 222300-223099, creatures 302020-302119, GOs
301600-301619):

  noxxion.py                     D1   spells 222300-222369, creatures 302030-302037 (302030 the Slime Puddle's
                                      stalker); S0 bound 13282; D1 binds the stock 13456 Noxxion's Spawn
  razorlash.py                   D2   spells 222370-222439, creatures 302038-302045; S0 bound 12258
  lord_vyletongue.py             D3   spells 222440-222509, creatures 302046-302053; S0 bound 12236
  meshlok.py                     D4   spells 222510-222549, creatures 302054-302059; S0 bound 12237 (the rare)
  celebras_the_cursed.py         D5   spells 222550-222619, creatures 302060-302069; S0 bound 12225
  rotgrip.py                     D6   spells 222620-222689, creatures 302070-302075; S0 bound 13596
  landslide.py                   D7   spells 222690-222759, creatures 302076-302083; S0 bound 12203
  tinkerer_gizlock.py            D8   spells 222760-222829, creatures 302084-302091 (302084 Hypertech Mine, 302085
                                      Bomb Blast); S0 bound 13601
  princess_theradras.py          D9   spells 222830-222909, creatures 302092-302099; S0 bound 12201; Zaetar's Remains
                                      GO 301600 is D9's
  theradras_hard_mode.py         D9H  spells 222910-223009, creatures 302100-302111 (Mother of the Centaur: the
                                      fight Khans, the War Standard, Zaetar Freed, Zaetar's Bound Spirit 302107 with
                                      ScriptName npc_zaetar_bound_spirit, the ghosts of Gelk, Kolk and Magra)
  dungeon_quests.py              Q    the dryads 302112-302115 (302112: the Orange end dryad the instance summons)
  The shared slice 223010-223049 (S0 and KT), the quests' 223050-223079, the spare 223080-223099 and creatures
  302020-302029 and 302118-302119: ask the orchestrator. KT-MAR's kit files are lib/dsl and MDB src/Kit (never this
  package). The gear's `maraudon_items` reservation (218940-218999, 301380-301384) is source/items/maraudon*.py and
  this package's items.py / hard_mode_items.py (never edited by the build).

The nine stock bosses are bound by S0 (each boss's file above, with boss_binding: the script, SmartAI off, the normal
HealthModifier, the immunity set of s3.5's kick table, INSTANCE_BIND with both assist flags, detection 12); the S0 rev
(data/sql/updates/pending_db_world/rev_skeleton_maraudon.sql) drops the stock SmartAI rows the C++ replaces. The
factions, levels and ranks stay stock (Meshlok keeps his rare elite rank).

New boss-kit combat adds that WP-H lists in source/world/dungeons/maraudon.py's `extra=` get their heroic template in
the same run; their full creature_template() row names that heroic entry itself: `difficulty_entry_1` =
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

# The bosses' immunity sets (handoff s3.5 kick table, s7 #5 A; MaraudonRework.h kImmunity*). 1972 (-229 + STUN, the
# Deadmines Pilot set) for Razorlash, Vyletongue, Celebras, Rotgrip and Landslide; Noxxion's -66 and Gizlock's -65
# kept (already stun immune). Meshlok and Theradras keep their stock sets (-231, -326) in S0: D4 writes row 1979 and
# D9 row 1980 in their revs and switch their own binding (IMMUNITY_MESHLOK / IMMUNITY_THERADRAS).
# lib/test_mara_npcs.py pins the map against the header.
IMMUNITY_MARA_BOSS = IMMUNITY_BOSS_STUN               # 1972
IMMUNITY_MARA_BOSS_MECHANICS = 1217821862             # creature_immunities 1972 MechanicsMask (SELECT 2026-12-17)
IMMUNITY_MESHLOK = 1979                               # D4's row (not written yet)
IMMUNITY_THERADRAS = 1980                             # D9's row (not written yet)

# The immunity set S0 binds per boss entry.
IMMUNITY = {
    13282: -66,                  # Noxxion (stock, kept)
    12258: IMMUNITY_MARA_BOSS,   # Razorlash
    12236: IMMUNITY_MARA_BOSS,   # Lord Vyletongue
    12237: 1979,                 # Meshlok the Harvester (D4: -231 + STUN)
    12225: IMMUNITY_MARA_BOSS,   # Celebras the Cursed
    13596: IMMUNITY_MARA_BOSS,   # Rotgrip
    12203: IMMUNITY_MARA_BOSS,   # Landslide
    13601: -65,                  # Tinkerer Gizlock (stock, kept)
    12201: 1980,                 # Princess Theradras (D9: -326 minus ROOT)
}

TYPE_BEAST = 1
TYPE_ELEMENTAL = 4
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

# creature_template.flags_extra bits (CreatureData.h). Rule 29: the bosses neither make nor answer assist calls, so
# nothing near them is pulled with them. The flags are half of it: the engine calls again every
# CreatureFamilyAssistancePeriod whatever the flag says, so every boss's and boss add's UpdateAI runs
# MaraudonRework::NoAssist(me) before UpdateVictim() (tests/mara_test.cpp checks every boss file).
# CREATURE_FLAG_EXTRA_DUNGEON_BOSS (0x10000000) is set by the core from instance_encounters and must never be in the DB.
FLAGS_EXTRA_INSTANCE_BIND = 0x00000001
FLAGS_EXTRA_CIVILIAN = 0x00000002
FLAGS_EXTRA_NO_XP = 0x00000040
FLAGS_EXTRA_DONT_CALL_ASSISTANCE = 0x02000000
FLAGS_EXTRA_IGNORE_ALL_ASSISTANCE_CALLS = 0x04000000
BOSS_FLAGS_EXTRA = (FLAGS_EXTRA_INSTANCE_BIND | FLAGS_EXTRA_DONT_CALL_ASSISTANCE
                    | FLAGS_EXTRA_IGNORE_ALL_ASSISTANCE_CALLS)

# The aggro radius of every reworked boss (the built dungeons' 12). A boss WP that needs another passes
# `detection_range=` to boss_binding.
BOSS_DETECTION_RANGE = 12.0

# The normal HealthModifier of each boss (MaraudonRework.h `HealthModifier`, handoff s3.6: the spec x2.0 on the class
# and level base, creature_classlevelstats basehp0, SELECT 2026-12-17: warrior 44 1,782, warrior 46 1,919, paladin 46
# 1,535, warrior 48 2,062). The heroic and hard mode numbers are WP-H's and D9H's (MaraudonRework.h `Health`).
# lib/test_mara_npcs.py pins the two files together.
HEALTH_MODIFIER = {
    13282: 68.786,   # Noxxion (warrior 46): 132,001 (R-C3 B, user 2026-12-19, CLEAR3; was 91.715 = 176,002)
    12258: 104.221,  # Razorlash (warrior 46): 200,001
    12236: 87.543,   # Lord Vyletongue (warrior 44): 156,002
    12237: 67.744,   # Meshlok the Harvester (warrior 46; the rare): 130,001
    12225: 162.867,  # Celebras the Cursed (paladin 46): 250,001
    13596: 121.242,  # Rotgrip (warrior 48): 250,001
    12203: 82.445,   # Landslide (warrior 48): 170,002
    13601: 111.543,  # Tinkerer Gizlock (warrior 48): 230,002
    12201: 126.092,  # Princess Theradras (warrior 48): 260,002
}

# The ScriptNames S0 binds (MaraudonRework.h kScriptBindings).
SCRIPT_NAMES = {
    13282: 'boss_noxxion_rework',
    12258: 'boss_razorlash_rework',
    12236: 'boss_lord_vyletongue_rework',
    12237: 'boss_meshlok_rework',
    12225: 'boss_celebras_the_cursed_rework',
    13596: 'boss_rotgrip_rework',
    12203: 'boss_landslide_rework',
    13601: 'boss_tinkerer_gizlock_rework',
    12201: 'boss_princess_theradras_rework',
}

# D9H's trigger NPC (its creature_template is D9H's, in theradras_hard_mode.py; the script is registered by S0's
# npc_zaetar_bound_spirit.cpp stub).
ZAETAR_BOUND_SPIRIT = 302107
ZAETAR_BOUND_SPIRIT_SCRIPT = 'npc_zaetar_bound_spirit'

# The heroic entries the first write run mints for the build's units (WP-H's prediction:
# source/world/dungeons/maraudon.py, the kit part; predictions until the write run mints the lock lines; never move
# one once shipped). The same numbers as `_HEROIC_ID` there (lib/test_mara_heroic.py pins them): the four combat adds
# that landed (D2, D3, D4, D7) and D9H's three inside ghosts 302108-302110 (their heroic body applies once D9H's
# creature_template() rows exist; each row names its id through heroic_entry()).
HEROIC_PREDICTED: dict[int, int] = {
    302038: 310920,
    302046: 310921,
    302054: 310922,
    302076: 310923,
    302108: 310924,
    302109: 310925,
    302110: 310926,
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


def boss_columns(script_name: str, health_modifier: float, *, immunity: int = IMMUNITY_MARA_BOSS,
                 damage_modifier: float | None = None, **more) -> dict:
    """The normal-row columns WP-S0's skeleton sets on every reworked boss (handoff s3.2): the C++ script, SmartAI
    off (the S0 rev drops the stock smart_scripts rows the C++ replaces), the normal HealthModifier of s3.6, the
    immunity set, INSTANCE_BIND with both assist flags and detection range 12. The DamageModifier stays stock (s3.6)
    unless `damage_modifier` is given. The faction is never touched. `more` adds or overrides columns."""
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
    """boss_columns for a boss entry from the three tables above (levels, ranks and factions stay stock). A WP that
    switches its immunity row passes `immunity=`."""
    more.setdefault('immunity', IMMUNITY[entry])
    return boss_columns(SCRIPT_NAMES[entry], HEALTH_MODIFIER[entry], **more)


def add_binding(entry: int, script_name: str, **more) -> dict:
    """The columns a boss WP sets on a stock add its stub registers a script for: the script and SmartAI off; the WP
    adds the rest (and lists the name in its report so the registered and bound sets stay equal)."""
    columns = {'ScriptName': script_name, 'AIName': ''}
    columns.update(more)
    return columns


# --- creature_text (rule 99). dbc-tools has no creature_text table: a WP's texts are hand SQL in its own rev,
# rendered by creature_text_sql so the rev and its DT test agree. Columns: the live table's 13.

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
    possessive)."""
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
