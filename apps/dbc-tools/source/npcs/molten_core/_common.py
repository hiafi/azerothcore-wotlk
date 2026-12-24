"""
Molten Core build: shared constants for the per-boss declaration files of this package (not loaded on its own: the
leading underscore keeps the package loader from treating it as a declaration file; siblings import it with
`from ._common import ...`). Owned by WP-S0 (.agents/plans/molten-core-build/molten-core-build.HANDOFF.md s3.2, s3.3)
until it reports, then by the orchestrator; a boss WP asks for a change here in its report. The visual ids are WP V's
`._visuals`; the map's rows (raid heroic, encounters, heroic templates) are WP H's source/world/dungeons/molten_core.py;
the loot is WP L's; the gear's files (source/items/molten_core_*.py, this package's hydraxis_vendor.py) are the gear
stage's and never import this file.

The generic part (text masks, attribute bits, targets, the boss-kit creature and helper columns, the spell builders)
is the shared dungeon kit, lib/dsl/dungeon_kit.py; this file keeps Molten Core's own values, the names the boss files
import and the creature_text helpers.

Files and owners (one per WP; the slices mirror modules/mod-dungeon-bosses src/MoltenCore/MoltenCoreRework.h, ids.yaml
reservation `molten_core`):

  lucifron.py             D1    spells 224900-224999, creatures 302265-302274
  magmadar.py             D2    spells 225000-225079, creatures 302275-302279
  gehennas.py             D3    spells 225080-225159, creatures 302280-302284
  garr.py                 D4    spells 225160-225239, creatures 302285-302294
  shazzrah.py             D5    spells 225240-225319, creatures 302295-302309, gameobjects 301655-301659
  geddon.py               D6    spells 225320-225399, creatures 302310-302319
  sulfuron.py             D7    spells 225400-225479, creatures 302320-302334, gameobjects 301660-301664
  golemagg.py             D8    spells 225480-225559, creatures 302335-302339
  majordomo.py            D9    spells 225560-225679, creatures 302340-302354, gameobjects 301665-301669
  ragnaros.py             D10   spells 225680-225799, creatures 302355-302374, gameobjects 301670-301679
  ragnaros_hard_mode.py   D10H  spells 225800-225879, creatures 302375-302384, gameobjects 301680-301684
  trash_a.py              T1    spells 225880-225959, creatures 302385-302394
  trash_b.py              T2    spells 225960-226039, creatures 302395-302404
  The shared slice (spells 224800-224899, creatures 302250-302264, gameobjects 301651-301654) is KT-MC's; gameobject
  301650, the brand chest, is S0's hand SQL (rev_skeleton_molten_core.sql). Spares (spells 226040-226199, creatures
  302405-302449, gameobjects 301685-301699): ask the orchestrator.

No stock boss is bound yet: each boss WP binds its own entry in its own file with boss_binding(), and its trash WP the
twelve kinds. Until then the stock scripts run against this build's instance.

Raid health is set by script (the raid frame: health per player x the held count), so boss_columns() owns no
HealthModifier. `flags_extra` is never named here: every boss keeps its stock INSTANCE_BIND (a row edit replaces the
whole column), and NoAssist runs in McRaidBossAI. The immunity rows are WP H's (HANDOFF s3.3: creature_immunities 1983
on, one row per need); a boss that needs one passes `CreatureImmunitiesId=`. A kit add with a heroic body names
`difficulty_entry_2` (the raid heroic column, not `_1`).
"""

import re

from lib.dsl.dungeon_kit import (  # noqa: F401 - re-exported for the boss files
    ATTR0_AURA_IS_DEBUFF,
    ATTR0_NO_IMMUNITIES,
    ATTR1_NO_REDIRECTION,
    ATTR1_NO_REFLECTION,
    ATTR1_NO_THREAT,
    ATTR2_CANT_CRIT,
    ATTR3_ALWAYS_HIT,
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

# creature_template.type
TYPE_BEAST = 1
TYPE_ELEMENTAL = 4
TYPE_GIANT = 5
TYPE_HUMANOID = 7

# Molten Core's faction (read-only SELECT 2026-12-23): 54, every boss and add but Magmadar (14) and Ragnaros (1081).
# The boss-kit creature columns every new creature of the build shares: an elemental of faction 54. A humanoid or a
# beast sets its own type.
FACTION_MOLTEN_CORE = 54
KIT_CREATURE = kit_creature(faction=FACTION_MOLTEN_CORE, type=TYPE_ELEMENTAL)

# Summoned helpers the players never target (stalkers, markers): not selectable and not attackable, no loot, no XP, no
# melee (lib/dsl/dungeon_kit.py kit_helper).
KIT_HELPER = kit_helper(KIT_CREATURE)

# The ScriptNames the boss WPs bind (the stubs register them already). A trash kind is npc_mcore_<kind>.
SCRIPT_NAMES = {
    12118: 'boss_lucifron_rework',
    11982: 'boss_magmadar_rework',
    12259: 'boss_gehennas_rework',
    12057: 'boss_garr_rework',
    12264: 'boss_shazzrah_rework',
    12056: 'boss_baron_geddon_rework',
    12098: 'boss_sulfuron_rework',
    11988: 'boss_golemagg_rework',
    12018: 'boss_majordomo_rework',
    11502: 'boss_ragnaros_rework',
}

# The slices of MoltenCoreRework.h by declaration file (lib/test_mcore_npcs.py pins both sides).
SPELL_SLICES = {
    'lucifron': (224900, 224999),
    'magmadar': (225000, 225079),
    'gehennas': (225080, 225159),
    'garr': (225160, 225239),
    'shazzrah': (225240, 225319),
    'geddon': (225320, 225399),
    'sulfuron': (225400, 225479),
    'golemagg': (225480, 225559),
    'majordomo': (225560, 225679),
    'ragnaros': (225680, 225799),
    'ragnaros_hard_mode': (225800, 225879),
    'trash_a': (225880, 225959),
    'trash_b': (225960, 226039),
}
CREATURE_RANGES = {
    'lucifron': (302265, 302274),
    'magmadar': (302275, 302279),
    'gehennas': (302280, 302284),
    'garr': (302285, 302294),
    'shazzrah': (302295, 302309),
    'geddon': (302310, 302319),
    'sulfuron': (302320, 302334),
    'golemagg': (302335, 302339),
    'majordomo': (302340, 302354),
    'ragnaros': (302355, 302374),
    'ragnaros_hard_mode': (302375, 302384),
    'trash_a': (302385, 302394),
    'trash_b': (302395, 302404),
}
GAMEOBJECT_RANGES = {
    'shazzrah': (301655, 301659),
    'sulfuron': (301660, 301664),
    'majordomo': (301665, 301669),
    'ragnaros': (301670, 301679),
    'ragnaros_hard_mode': (301680, 301684),
}


def boss_columns(script_name: str, **more) -> dict:
    """The normal-row columns of a reworked stock boss: the C++ script and SmartAI off. Health, flags_extra and
    immunities as the header says. `more` adds columns (a WP's own)."""
    return {'ScriptName': script_name, 'AIName': '', **more}


def boss_binding(entry: int, **more) -> dict:
    """boss_columns() for a boss entry of SCRIPT_NAMES."""
    return boss_columns(SCRIPT_NAMES[entry], **more)


def add_binding(script_name: str, **more) -> dict:
    """The columns a WP sets on a stock add or trash creature it has a script for: the script and SmartAI off."""
    return {'ScriptName': script_name, 'AIName': '', **more}


# --- creature_text. dbc-tools has no creature_text table: a WP's texts are hand SQL in its own rev, rendered by
# creature_text_sql so the rev and its DT test agree. Every line reaches the whole raid (TextRange 3): the rooms are
# large and a boss's words matter at their far end.

TEXT_TYPE_SAY = 12
TEXT_TYPE_YELL = 14
TEXT_TYPE_BOSS_EMOTE = 41
TEXT_RANGE_MAP = 3
LANG_UNIVERSAL = 0

CREATURE_TEXT_COLUMNS = ('CreatureID', 'GroupID', 'ID', 'Text', 'Type', 'Language', 'Probability', 'Emote',
                         'Duration', 'Sound', 'BroadcastTextId', 'TextRange', 'comment')


def _line(group: int, text: str, text_type: int, *, sound: int = 0, emote: int = 0, line_id: int = 0) -> dict:
    if not text or text != text.strip():
        raise ValueError(f"creature text {text!r}: empty or padded")
    return {'group': group, 'id': line_id, 'text': text, 'type': text_type, 'sound': sound, 'emote': emote}


def yell(group: int, text: str, **kw) -> dict:
    """A boss yell (type 14)."""
    return _line(group, text, TEXT_TYPE_YELL, **kw)


def say(group: int, text: str, **kw) -> dict:
    """A plain say (type 12)."""
    return _line(group, text, TEXT_TYPE_SAY, **kw)


def boss_emote(group: int, text: str, **kw) -> dict:
    """A raid-warning boss emote (type 41). The text is what is shown: write "%s " (the speaker) or "$n" (the target)
    where the line wants one."""
    return _line(group, text, TEXT_TYPE_BOSS_EMOTE, **kw)


def aura_text(text: str) -> str:
    """An aura or tooltip line for a new spell: number-free, so a retune never makes it lie. Raises on a digit or a $
    token."""
    if re.search(r'[0-9$]', text):
        raise ValueError(f"aura text {text!r} carries a number")
    return text


def _sql_str(text: str) -> str:
    return "'" + text.replace('\\', '\\\\').replace("'", "''") + "'"


def creature_text_sql(entry: int, lines: list[dict], comment: str) -> str:
    """The DELETE and INSERT of one creature's new texts for a hand rev (every group the lines name is deleted first,
    so a rerun is clean). Probability 100, BroadcastTextId 0, TextRange 3. A line past 120 columns breaks after
    `Emote` (the column list) or after the text (a row)."""
    if not lines:
        raise ValueError(f"creature_text_sql({entry}): no lines")
    groups = sorted({line['group'] for line in lines})
    keys = [(line['group'], line['id']) for line in lines]
    if len(keys) != len(set(keys)):
        raise ValueError(f"creature_text_sql({entry}): a (GroupID, ID) pair repeats")
    where = (f"`GroupID` = {groups[0]}" if len(groups) == 1
             else f"`GroupID` IN ({', '.join(str(g) for g in groups)})")
    names = [f'`{c}`' for c in CREATURE_TEXT_COLUMNS]
    cut = CREATURE_TEXT_COLUMNS.index('Emote') + 1
    columns = f"{', '.join(names[:cut])},\n    {', '.join(names[cut:])}"
    rows = []
    for line in lines:
        head = f"({entry}, {line['group']}, {line['id']}, {_sql_str(line['text'])},"
        tail = (f"{line['type']}, {LANG_UNIVERSAL}, 100, {line['emote']}, 0, {line['sound']}, 0, {TEXT_RANGE_MAP}, "
                f"{_sql_str(comment)})")
        gap = ' ' if len(head) + len(tail) + 2 <= 120 else '\n    '    # 2: the space and the row's own comma
        rows.append(f'{head}{gap}{tail}')
    values = ',\n'.join(rows)
    return (f"DELETE FROM `creature_text` WHERE `CreatureID` = {entry} AND {where};\n"
            f"INSERT INTO `creature_text` ({columns}) VALUES\n{values};\n")
