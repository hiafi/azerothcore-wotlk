"""
Dire Maul build: shared constants for the per-boss declaration files of this package (not loaded on its own: the
leading underscore keeps the package loader from treating it as a declaration file; siblings import it with
`from ._common import ...`). Owned by WP-S0 (.agents/plans/dire-maul-build/dire-maul-build.HANDOFF.md s3.2, s3.3)
until it reports, then by the orchestrator; a boss WP asks for a change here in its report. The visual ids are WP-V's
._visuals.

The generic part (text masks, attribute bits, targets, the stun immunity set, the boss-kit creature and helper
columns, the spell builders) is the shared dungeon kit, lib/dsl/dungeon_kit.py; this file keeps Dire Maul's own values
and the names the boss files import.

Files and owners (one per WP; the spell slices are DireMaulRework.h's kSpells*, mirrored in SPELL_SLICES below and
pinned by lib/test_dire_maul_kit.py; creature ids in its DireMaulCreatures enum, gameobject ids in DireMaulGameObjects;
ids.yaml reservation `dire_maul`):

  instance.py                S0     the shared slice 217160-217219 (the favor buffs, the pods), creature 301620
  zevrim_thornhoof.py        D1     ... (each WP's own slice; see SPELL_SLICES)
  hydrospawn.py              D2
  lethtendris.py             D3
  alzzin.py                  D4
  alzzin_hard_mode.py        D4H
  tendris_warpwood.py        D5
  illyanna_ravenoak.py       D6
  magister_kalendris.py      D7
  prince_tortheldrin.py      D8
  immolthar.py               D9
  immolthar_hard_mode.py     D9H
  guard_moldar.py            D10
  stomper_kreeg.py           D11
  guard_fengus.py            D12
  guard_slipkik.py           D13
  captain_kromcrush.py       D14
  king_gordok.py             D15
  gordok_hard_mode.py        D15H
  dungeon_quests.py          Q60-B  the quest NPCs, creatures 302455-302457 (the `dire_maul_quests` reservation)
  The KT-DM kit (Turned, the dwell channel) shares creatures 301620-301629 with S0 (S0 takes 301620) and owns spells
  217220-217249. The gear's `dire_maul_items` reservation (217040-217159, 301355-301359) is source/items/dire_maul*.py
  and npcs/dire_maul/items.py.

The game objects S0 declares (hand SQL in the S0 rev: data/sql/updates/pending_db_world/rev_*.sql, the "Dire Maul
build WP-S0" one): the yield chests 301490-301494, the hard mode chests 301495-301497, the Fel-ripe Pod 301501 and its
used look 301502, the Arcane Limiter 301509; gossip menus 5300031-5300033 and npc_text 900100-900111.

New boss-kit combat adds get their heroic template from WP-H (source/world/dungeons/dire_maul.py `extra=`); their full
creature_template() row names that heroic entry itself: `difficulty_entry_1` = heroic_entry(<entry>) (HEROIC_PREDICTED
below until the write run mints the lock lines). Stalkers and helpers nobody targets get none.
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

MAP_DIRE_MAUL = 429

# Dire Maul's factions (FACTS-STOCK section 1): 14 the monsters (the Prince after the S0 rev, s7 #9 A), 45 the ogres of
# Gordok, 35 friendly (a yielded henchman, DireMaulKit ApplyYieldedState).
FACTION_MONSTER = 14
FACTION_OGRE = 45
FACTION_FRIENDLY = 35

TYPE_BEAST = 1
TYPE_DEMON = 3
TYPE_ELEMENTAL = 4
TYPE_GIANT = 5
TYPE_UNDEAD = 6
TYPE_HUMANOID = 7

# The boss-kit creature columns every new Dire Maul creature shares: faction 14, humanoid, unit_flags2 2048, exp 0,
# standing still (MovementType 0: the scripts place and move them), no SmartAI. An add sets its own faction and type.
KIT_CREATURE = kit_creature(faction=FACTION_MONSTER, type=TYPE_HUMANOID)

# Summoned helpers the players never target (stalkers, markers): not selectable and not attackable, hostile faction
# 14, no loot, no XP (flags_extra 0x40), no melee (lib/dsl/dungeon_kit.py kit_helper).
KIT_HELPER = kit_helper(KIT_CREATURE)

# The stalker skin every kit helper wears.
DISPLAY_INVISIBLE_STALKER = 11686

# creature_template.flags_extra bits (CreatureData.h). The bosses neither make nor answer assist calls (section 3.5 rule
# 29): DONT_CALL_ASSISTANCE stops only the first call, so every boss's UpdateAI also runs DireMaulRework::NoAssist(me)
# before UpdateVictim() (LESSONS L1; tests/dire_maul_test.cpp checks every listed boss file).
FLAGS_EXTRA_INSTANCE_BIND = 0x00000001
FLAGS_EXTRA_DONT_CALL_ASSISTANCE = 0x02000000
FLAGS_EXTRA_IGNORE_ALL_ASSISTANCE_CALLS = 0x04000000
BOSS_FLAGS_EXTRA = (FLAGS_EXTRA_INSTANCE_BIND | FLAGS_EXTRA_DONT_CALL_ASSISTANCE
                    | FLAGS_EXTRA_IGNORE_ALL_ASSISTANCE_CALLS)

# The aggro radius of every reworked boss (the Ragefire, Zul'Farrak, Gnomeregan and Uldaman precedent). A boss WP that
# needs another passes `detection_range=` to boss_columns.
BOSS_DETECTION_RANGE = 12.0

# The slices of DireMaulRework.h (kSpellSlices; lib/test_dire_maul_kit.py pins both sides and the reservation).
SPELL_SLICES = {
    'shared': (217160, 217219), 'kit': (217220, 217249), 'zevrim': (217250, 217309),
    'hydrospawn': (217310, 217369), 'lethtendris': (217370, 217429), 'alzzin': (217430, 217499),
    'nightmare_grove': (217500, 217599), 'tendris': (217600, 217659), 'illyanna': (217660, 217719),
    'kalendris': (217720, 217779), 'prince': (217780, 217839), 'immolthar': (217840, 217899),
    'chain_him': (217900, 217959), 'moldar': (217960, 218019), 'kreeg': (218020, 218079),
    'fengus': (218080, 218139), 'slipkik': (218140, 218199), 'kromcrush': (218200, 218269),
    'gordok': (218270, 218339), 'da_court': (218340, 218459), 'spare': (218460, 218559),
}
CREATURE_RESERVATION = (301620, 301749)
CREATURE_SHARED = (301620, 301629)          # S0 and KT-DM
GAMEOBJECT_RESERVATION = (301490, 301539)

# S0's ids (DireMaulRework.h)
SPELL_WEAKENED_COPY = 217160                # reserved (rule 22)
SPELL_MOLDARS_MOXIE = 217161                # the favor buffs, by favor order (s7 #16 A)
SPELL_KREEGS_ROUND = 217162
SPELL_FENGUS_FEROCITY = 217163
SPELL_SLIPKIKS_SAVVY = 217164
SPELL_KROMCRUSHS_ORDERS = 217165
SPELL_FEL_RIPE_GLOW = 217166                # the ripe pod's fel ring (on the glow stalker)
SPELL_FEL_RIPE_BURST = 217167               # the pod's use
NPC_FEL_RIPE_GLOW = 301620

GO_YIELD_CHESTS = (301490, 301491, 301492, 301493, 301494)      # Mol'dar, Kreeg, Fengus, Slip'kik, Kromcrush
GO_HARD_MODE_CHESTS = (301495, 301496, 301497)                  # East, West, North
GO_FEL_RIPE_POD = 301501
GO_FEL_RIPE_POD_USED = 301502
GO_ARCANE_LIMITER = 301509
POD_GOSSIP_MENU = 5300031
LIMITER_GOSSIP_MENU = 5300032
KROMCRUSH_GOSSIP_MENU = 5300033
NPC_TEXT_FIRST = 900100
NPC_TEXT_LAST = 900111

# The heroic entries the first write run mints for the build's kit units (WP-H's prediction: source/world/dungeons/
# dire_maul.py `_HEROIC_ID`, the kit part; never move one once shipped; lib/test_dire_maul_heroic.py pins the two
# together). A unit not listed here has no heroic body and runs on its normal entry.
HEROIC_PREDICTED: dict[int, int] = {
    301630: 310721,     # Thorn Bindings (D1)
    301645: 310722,     # Felvine Node (D4)
    301655: 310723,     # Warpwood Sapling (D5)
    301656: 310724,     # Ironbark Protector (D5)
    301670: 310725,     # Shade of Kalendris (D7)
    301681: 310726,     # Eye of Immol'thar (D9)
    301730: 310727,     # Lightning Totem (D15)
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


def boss_columns(script_name: str, health_modifier: float | None = None, *, damage_modifier: float | None = None,
                 **more) -> dict:
    """The normal-row columns every reworked Dire Maul boss sets (handoff s3.2): the C++ script, SmartAI off (each WP's
    rev drops its boss's stock smart_scripts rows), the kit's stun immunity set (stun, no silence, no interrupt),
    INSTANCE_BIND with both assist flags, and detection range 12. HealthModifier and DamageModifier only when given
    (s3.6 is each WP's). `more` adds or overrides columns."""
    columns = {
        'ScriptName': script_name,
        'AIName': '',
        'CreatureImmunitiesId': IMMUNITY_BOSS_STUN,
        'flags_extra': BOSS_FLAGS_EXTRA,
        'detection_range': BOSS_DETECTION_RANGE,
    }
    if health_modifier is not None:
        columns['HealthModifier'] = health_modifier
    if damage_modifier is not None:
        columns['DamageModifier'] = damage_modifier
    columns.update(more)
    return columns
