"""
Sunken Temple build: shared constants for the per-boss declaration files of this package (not loaded on its own: the
leading underscore keeps the package loader from treating it as a declaration file; siblings import it with
`from ._common import ...`). Owned by WP-S0 (.agents/plans/sunken-temple-build/sunken-temple-build.HANDOFF.md s3.2, s4
row S0) until it reports, then by the orchestrator; a boss WP asks for a change here in its report. The visual ids are
WP V's `._visuals` (never edited here). The gear's items.py and hard_mode_items.py share this package and never import
this file.

The generic part (text masks, attribute bits, targets, the boss-kit creature and helper columns, the spell builders)
is the shared dungeon kit, lib/dsl/dungeon_kit.py; this file keeps Sunken Temple's own values, the names the boss files
import and the creature_text helpers (rule 99: yells type 14, boss emotes type 41, number-free aura text).

Files and owners (one per WP; spell slices and creature ids in modules/mod-dungeon-bosses
src/SunkenTemple/SunkenTempleRework.h; ids.yaml reservation `sunken_temple`: spells 223600-224599, creatures
302120-302239, GOs 301620-301649):

  instance.py                    S0   spell 224500 (encounter 488's credit), the dreamers' stand-in 302124 (KT-ST)
  dreamscythe.py                 D1   spells 223600-223679, creatures 302125-302129; S0 bound 5721
  weaver.py                      D2   spells 223680-223759, creatures 302130-302134; S0 bound 5720
  morphaz_hazzas.py              D3   spells 223760-223859, creatures 302135-302144; S0 bound 5719, 5722
  jammalan_ogom.py               D4   spells 223860-223959, creatures 302145-302149; S0 bound 5710, 5711
  avatar_of_hakkar.py            D5   spells 223960-224059, creatures 302150-302159, GOs 301620-301622; S0 bound 8443
  shade_of_eranikus.py           D6   spells 224060-224159, creatures 302160-302174; S0 bound 5709
  shade_hard_mode.py             D6H  spells 224160-224239, creatures 302175-302189, GO 301629 (Wake the Dreamer; the
                                      Essence Font 148512's ScriptName go_essence_font_wake is the S0 rev's)
  atalalarion.py                 D7   spells 224240-224309, creatures 302190-302194, GOs 301623-301628; S0 bound 8580
  atalalarion_hard_mode.py       D7H  spells 224370-224449, creatures 302195-302209 (The Wardens Return)
  defenders.py                   D8   spells 224310-224369, creatures 302210-302219; S0 bound 5712-5717
  dungeon_quests.py              Q    creatures 302220-302224 (302220 the entrance NPC), GO 301630 (the map-109
                                      tablet chest, a group-loot copy of 37099: the quest SQL rev; F-Q), GOs
                                      301631-301639 and spells inside 224510-224559 unused
  heroic_clones.py               F-1a creatures 302225-302229 (the lair's map-109 copies of 5263 and 5269, ruling 3 C)
  The shared slice 224450-224499 (S0 and KT), the spare 224560-224599, creatures 302120-302123 and 302230-302239 and
  GOs 301640-301649: ask the orchestrator. KT-ST's kit files are lib/dsl and MDB src/Kit (never this package). The
  gear's reservation is source/items/sunken_temple*.py and this package's items.py / hard_mode_items.py (never edited
  by the build).

The fifteen stock bosses are bound by S0 (each boss's file above, with boss_binding: the script, SmartAI off, the
normal HealthModifier, the immunity set of s3.5's kick table, INSTANCE_BIND with both assist flags, detection 12); the
S0 rev (data/sql/updates/pending_db_world/rev_skeleton_sunken_temple.sql) drops the stock SmartAI rows the instance
replaces (the statues, the trash's data couplings); each boss's own SmartAI rows are its WP's rev (rule 151). The
factions, levels and ranks stay stock.

New boss-kit combat adds that WP-H lists in source/world/dungeons/sunken_temple.py's `extra=` get their heroic template
in the same run; their full creature_template() row names that heroic entry itself: `difficulty_entry_1` =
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

# The bosses' immunity sets (handoff s3.5 kick table, rule 152; SunkenTempleRework.h kImmunity*). The S0 rev writes
# rows 1981 and 1982. lib/test_sunk_npcs.py pins the map against the header and the rev.
IMMUNITY_STOCK_BOSS = -325                    # the four drakes and the Avatar (no kick): the stock set, kept
IMMUNITY_KICKABLE = 1981                      # -325 minus INTERRUPT and SILENCE: Jammal'an, Ogom, the Shade
IMMUNITY_DEFENDER = 1982                      # -93 plus STUN: the six statue Defenders
# Atal'alarion: the Wailing Caverns row (1972 + HORROR; a superset of 1982 with SNARE, ROOT, FREEZE and DAZE, kicks
# and silences open). CLEAR2 (2026-12-20, STAGE-CLEAR2-DIAG-ATAL-REPORT.md): a -60% Frostbolt chill held him at 3.2
# yd/s, so he could not reach the next seal after a bind, and a player root's end cut Bound short.
IMMUNITY_ATALALARION = 1977
IMMUNITY_KICKABLE_MECHANICS = 1226210494      # 1293319870 (-325, SELECT 2026-12-19) less 1 << 9 and 1 << 26
IMMUNITY_DEFENDER_MECHANICS = 16781344        # 16777248 (-93, SELECT 2026-12-19) plus 1 << 12

# The immunity set S0 binds per boss entry.
IMMUNITY = {
    5721: IMMUNITY_STOCK_BOSS,   # Dreamscythe
    5720: IMMUNITY_STOCK_BOSS,   # Weaver
    5719: IMMUNITY_STOCK_BOSS,   # Morphaz
    5722: IMMUNITY_STOCK_BOSS,   # Hazzas
    5710: IMMUNITY_KICKABLE,     # Jammal'an the Prophet (stock -325)
    5711: IMMUNITY_KICKABLE,     # Ogom the Wretched (stock -127)
    8443: IMMUNITY_STOCK_BOSS,   # Avatar of Hakkar
    5709: IMMUNITY_KICKABLE,     # Shade of Eranikus (stock -325)
    8580: IMMUNITY_ATALALARION,  # Atal'alarion (stock -93)
    5713: IMMUNITY_DEFENDER,     # Gasher (stock -93)
    5716: IMMUNITY_DEFENDER,     # Zul'Lor
    5712: IMMUNITY_DEFENDER,     # Zolo
    5714: IMMUNITY_DEFENDER,     # Loro
    5715: IMMUNITY_DEFENDER,     # Hukku
    5717: IMMUNITY_DEFENDER,     # Mijan
}

TYPE_BEAST = 1
TYPE_DRAGONKIN = 2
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
# SunkenTempleRework::NoAssist(me) before UpdateVictim() (tests/sunk_test.cpp checks every boss
# file).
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

# The normal HealthModifier of each boss (SunkenTempleRework.h `HealthModifier`, handoff s3.6, on the class and level
# base, creature_classlevelstats basehp0, SELECT 2026-12-19: warrior 49 2,138, warrior 50 2,215, paladin 49 1,710,
# paladin 50 1,772, mage 49 1,497). The heroic and hard mode numbers are WP-H's, D6H's and D7H's
# (SunkenTempleRework.h `Health`). lib/test_sunk_npcs.py pins the two files together.
HEALTH_MODIFIER = {
    5721: 126.411,   # Dreamscythe (warrior 50): 280,001
    5720: 126.411,   # Weaver (warrior 50): 280,001
    5719: 153.499,   # Morphaz (warrior 50; the pair's pool): 340,001
    5722: 153.499,   # Hazzas (warrior 50; the pair's pool): 340,001
    5710: 84.651,    # Jammal'an the Prophet (paladin 50): 150,002
    5711: 87.720,    # Ogom the Wretched (paladin 49): 150,002
    8443: 126.411,   # Avatar of Hakkar (warrior 50): 280,001
    5709: 135.441,   # Shade of Eranikus (warrior 50): 300,002
    8580: 173.059,   # Atal'alarion (warrior 49): 370,001
    5713: 17.774,    # Gasher (warrior 49): 38,001
    5716: 17.774,    # Zul'Lor (warrior 49): 38,001
    5712: 22.223,    # Zolo (paladin 49): 38,002
    5714: 17.774,    # Loro (warrior 49): 38,001
    5715: 25.385,    # Hukku (mage 49): 38,002
    5717: 22.223,    # Mijan (paladin 49): 38,002
}

# The ScriptNames S0 binds (SunkenTempleRework.h kScriptBindings).
DEFENDER_SCRIPT = 'boss_atalai_defender_rework'
SCRIPT_NAMES = {
    5721: 'boss_dreamscythe_rework',
    5720: 'boss_weaver_rework',
    5719: 'boss_morphaz_rework',
    5722: 'boss_hazzas_rework',
    5710: 'boss_jammalan_rework',
    5711: 'boss_ogom_rework',
    8443: 'boss_avatar_of_hakkar_rework',
    5709: 'boss_shade_of_eranikus_rework',
    8580: 'boss_atalalarion_rework',
    5713: DEFENDER_SCRIPT,
    5716: DEFENDER_SCRIPT,
    5712: DEFENDER_SCRIPT,
    5714: DEFENDER_SCRIPT,
    5715: DEFENDER_SCRIPT,
    5717: DEFENDER_SCRIPT,
}

# The GameObject ScriptNames the S0 rev binds (gameobject_template; dbc-tools has no GO template edit): the six
# Atal'ai statues and the Essence Font (D6H's trigger); the Avatar's start object 301620 is D5's own
# gameobject_template INSERT (rev_avatar_of_hakkar_sunken_temple.sql).
GO_SCRIPT_NAMES = {
    148830: 'go_sunk_atalai_statue',
    148831: 'go_sunk_atalai_statue',
    148832: 'go_sunk_atalai_statue',
    148833: 'go_sunk_atalai_statue',
    148834: 'go_sunk_atalai_statue',
    148835: 'go_sunk_atalai_statue',
    148512: 'go_essence_font_wake',
    301620: 'go_sunk_avatar_focus',
}

# The instance's units (instance.py): encounter 488's credit spell and KT-ST's dreamer stand-in (D3 passes it as
# DreamStandIns' StandInSpec::entry).
SPELL_JAMMALAN_CREDIT = 224500
NPC_SLEEPING_DREAMER = 302124

# The heroic entries the first write run mints for the build's units (WP-H's prediction:
# source/world/dungeons/sunken_temple.py, the kit part; predictions until the write run mints the lock lines; never move
# one once shipped). The same numbers as `_HEROIC_ID` there (lib/test_sunk_heroic.py pins them): the build units that
# fight on heroic with a body of their own.
HEROIC_PREDICTED: dict[int, int] = {
    302150: 310962,
    302160: 310963,
    302161: 310964,
    302162: 310965,
    302175: 310966,
    302176: 310967,
    302177: 310968,
    302195: 310969,
    302196: 310970,
    302197: 310971,
    302198: 310972,
    302199: 310973,
    302200: 310974,
    302210: 310975,
    302211: 310976,
    302212: 310977,
    302213: 310978,
    302214: 310979,
    302215: 310980,
    302225: 310981,     # F-1a: the lair's map-109 copies (heroic_clones.py, R-1 ruling 3 C)
    302226: 310982,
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


def boss_columns(script_name: str, health_modifier: float, *, immunity: int = IMMUNITY_STOCK_BOSS,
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
