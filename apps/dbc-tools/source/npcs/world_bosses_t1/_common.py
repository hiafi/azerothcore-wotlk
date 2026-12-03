"""
T1 world bosses build: shared constants and builders for the per-boss declaration files of this package (not loaded on
its own: the leading underscore keeps the package loader from treating it as a declaration file; siblings import it
with `from ._common import ...`). Owned by WP-WS0 (.agents/plans/world-bosses-t1-build/world-bosses-t1-build.HANDOFF.md
s3.1, s3.2, s4.1 row WS0) until it reports, then by the orchestrator; a boss WP asks for a change here in its report.
The visual ids are WP-V's ._visuals.

The C++ twin of these numbers is modules/mod-dungeon-bosses src/WorldBosses/WorldBossesRework.h (entries, slices,
health per player, respawn, text group starts); keep them equal.

Files and owners (one per WP; ids.yaml reservation `world_bosses_t1`, scope `world_bosses_t1` shared with the gear
stage's source/items/world_bosses_t1.py):

  azuregos.py        W1    spells 215220-215289, creatures 301305-301314; binds 6109 with boss_columns
  lord_kazzak.py     W2    spells 215290-215369, creatures 301315-301334 (301315 Harvested Soul, 301316 death shade,
                           301317 Kazzak's Infernal, 301318 fel rift stalker); binds 12397 with boss_columns
  (shared)           WS0   spells 215200-215219 and creatures 301300-301304: none used (spare; ask the orchestrator)
  (fix parts)        F-n   spells 215370-215399

The ScriptNames are also set by the WS0 rev (data/sql/updates/pending_db_world, the same values), so the frame runs
before the boss files bind; the spawn rows' 3 day respawn is that rev's too. Kazzak's SmartAI rows are W2's rev.

Not an instance: no heroic entries, no INSTANCE_BIND, no flex. Health is set at the pull from the held raid count
(C++ WorldBossKit, KT-W RaidCount), so HealthModifier only shows out of combat.
"""

from lib.dsl import AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import (  # noqa: F401 - re-exported for the boss files
    ATTR0_AURA_IS_DEBUFF,
    ATTR0_NO_IMMUNITIES,
    ATTR1_NO_REDIRECTION,
    ATTR1_NO_REFLECTION,
    ATTR3_IGNORE_CASTER_MODIFIERS,
    ATTR4_NO_CAST_LOG,
    ICON_GENERIC,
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
from lib.dsl.registry import spell

# --- The two bosses (HANDOFF s2.3, s3.6; SELECT 2026-12-02) -----------------------------------------------------------

AZUREGOS = 6109
LORD_KAZZAK = 12397
MAP_KALIMDOR = 1
MAP_EASTERN_KINGDOMS = 0

SCRIPT_AZUREGOS = 'boss_azuregos_rework'
SCRIPT_KAZZAK = 'boss_lord_kazzak_rework'

# The stock spawn rows (game event 202, bundle zul_gurub: closed, s7 #29 A) and their patrol paths.
SPAWN_GUID_AZUREGOS = 52349
SPAWN_GUID_KAZZAK = 5300002
PATH_AZUREGOS = 523490
PATH_KAZZAK = 53000020

# Ruling 51, s7 #28 A: both respawn exactly 3 days after a kill.
RESPAWN_SECONDS = 259200

# s3.6, ruling 44: max health per player in the fight (x the held count clamped to 10-40), set by the C++ frame.
HEALTH_PER_PLAYER_AZUREGOS = 335000
HEALTH_PER_PLAYER_KAZZAK = 198000

# creature_text: the stock groups stay untouched (Azuregos 0-2, Kazzak 0-7); new lines start here (s3.3). Raid emotes
# use TextRange 2 (zone): a type 41 emote otherwise reaches only ListenRange.TextEmote (40 yd) (s2.3, s7 #27 A).
FIRST_NEW_TEXT_GROUP_AZUREGOS = 3
FIRST_NEW_TEXT_GROUP_KAZZAK = 8
TEXT_RANGE_ZONE = 2

# --- Id slices (ids.yaml `world_bosses_t1`; HANDOFF s3.3) -------------------------------------------------------------

SPELLS_RESERVATION = (215200, 215399)
SPELLS_SHARED = (215200, 215219)
SPELLS_AZUREGOS = (215220, 215289)
SPELLS_KAZZAK = (215290, 215369)
SPELLS_FIX_PARTS = (215370, 215399)
CREATURES_RESERVATION = (301300, 301339)
CREATURES_SHARED = (301300, 301304)
CREATURES_AZUREGOS = (301305, 301314)
CREATURES_KAZZAK = (301315, 301334)
CREATURES_SPARE = (301335, 301339)

# The handoff's suggested lockout pairs (s3.3): the boss WP owns them (and passes its final ids to the C++ BossSpec).
SUGGESTED_MARK_OF_FROST = 215244
SUGGESTED_AURA_OF_FROST = 215245
SUGGESTED_SIPHONED_SOUL_MARK = 215313
SUGGESTED_SIPHONED_SOUL = 215314

# --- Attribute bits the lockout marks need (SharedDefines.h names) ----------------------------------------------------

ATTR2_ALLOW_DEAD_TARGET = 0x00000001        # the mark goes on at release, on a ghost
ATTR3_ALLOW_AURA_WHILE_DEAD = 0x00100000    # and stays through the corpse run

LOCKOUT_MARK_MS = 15 * 60 * 1000


def boss_columns(script_name: str, *, immunities: int | None = None, **more) -> dict:
    """The creature_template columns every reworked world boss sets (HANDOFF s3.1, s3.2 item 1): the C++ script, SmartAI
    off, and the boss's own immunity set when given (s7 #26 A: Azuregos loses the Arcane school, Kazzak gains grip; each
    by a new positive creature_immunities id, never an edit of a negative set). No INSTANCE_BIND, no HealthModifier
    (health comes from the raid count at the pull), detection range stock unless `more` says. `more` adds or overrides
    columns."""
    columns = {'ScriptName': script_name, 'AIName': ''}
    if immunities is not None:
        columns['CreatureImmunitiesId'] = immunities
    columns.update(more)
    return columns


def lockout_mark(spell_id: int, name: str, desc: str, aura_desc: str, notes: str, *, icon: int = ICON_GENERIC,
                 visual: int = 0, school: School = School.NORMAL):
    """A graveyard lockout mark (HANDOFF s3.2 item 6; rulings 6, 21, 22, 28, 37): the C++ frame puts it on a player who
    died in the fight when the player releases (AddAura on the ghost), and the boss's 1 s scan swaps it for the effect
    when the marked player comes back within 50 yd while he fights. A DUMMY debuff, 15 min, death persistent
    (ALLOW_AURA_WHILE_DEAD) and allowed on a dead target (ALLOW_DEAD_TARGET: the ghost), NO_IMMUNITIES (it lands
    through Divine Shield), Dispel none (s3.5 rule 25), TARGET_UNIT_TARGET_ANY. `visual` (a SpellVisual id) only when
    non-zero."""
    raw = kit_raw(desc, aura_desc, CastingTimeIndex=1, AttributesEx2=ATTR2_ALLOW_DEAD_TARGET,
                  AttributesEx3=ATTR3_ALLOW_AURA_WHILE_DEAD)
    if visual:
        raw['SpellVisualID_1'] = visual
    return spell(
        id=spell_id, name=name, school=school, dispel=0, mechanic=0,
        attributes=ATTR0_AURA_IS_DEBUFF | ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
        mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=LOCKOUT_MARK_MS,
        effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                        implicit_target_a=TARGET_UNIT_TARGET_ANY)],
        spell_icon_id=icon, notes=notes, raw_overrides=raw,
    )
