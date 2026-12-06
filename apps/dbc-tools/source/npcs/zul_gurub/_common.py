"""
Zul'Gurub build: shared constants for the per-boss declaration files of this package (not loaded on its own: the
leading underscore keeps the package loader from treating it as a declaration file; siblings import it with
`from ._common import ...`). Owned by WP-S0 (.agents/plans/zul-gurub-build/zul-gurub-build.HANDOFF.md s3.1, s3.2.5,
s4.1 row S0) until it reports, then by the orchestrator; a boss WP asks for a change here in its report. The visual
ids are WP-V's ._visuals; the map's rows (raid heroic, encounters, heroic templates) are DT-RH's
source/world/dungeons/zul_gurub.py; the title is DT-T's source/world/zul_gurub/titles.py.

The generic part (text masks, attribute bits, targets, the boss-kit creature and helper columns, the spell builders)
is the shared dungeon kit, lib/dsl/dungeon_kit.py; this file keeps Zul'Gurub's own values and the names the boss
files import.

Files and owners (one per WP; spell slices and creature ranges in modules/mod-dungeon-bosses
src/ZulGurub/ZulGurubRework.h, mirrored by SPELL_SLICES / CREATURE_RANGES below; ids.yaml reservation `zul_gurub`):

  instance.py            S0    spells 216330-216369 (216330 the Blood Offering), creatures 301510-301519 (stalkers)
  wave 1, the five priests (bound now):
  jeklik.py              D1    spells 215400-215469, creatures 301400-301409 (shared with D1H, which takes the top)
  jeklik_hard_mode.py    D1H   spells 215470-215499
  venoxis.py             D2    spells 215500-215569, creatures 301410-301419
  venoxis_hard_mode.py   D2H   spells 215570-215599
  marli.py               D3    spells 215600-215669, creatures 301420-301434
  marli_hard_mode.py     D3H   spells 215670-215699
  thekal.py              D4    spells 215700-215769, creatures 301435-301444
  thekal_hard_mode.py    D4H   spells 215770-215799
  arlokk.py              D5    spells 215800-215869, creatures 301445-301456
  arlokk_hard_mode.py    D5H   spells 215870-215899
  wave 2 (behind BIND_WAVE_2):
  mandokir.py            D6    spells 215900-215969, creatures 301457-301466
  gahzranka.py           D7    spells 215970-216039, creatures 301467-301472
  edge.py                D8    spells 216040-216119 (216040 the encounter credit), creatures 301473-301480
  jindo.py               D9    spells 216120-216189, creatures 301481-301490
  hakkar.py              D10   spells 216190-216259, creatures 301491-301509 (shared with D10H)
  hakkar_hard_mode.py    D10H  spells 216260-216329
  Gameobjects 301420-301424 are the five altars (S0's hand SQL), 301425 the floor gong (D5's rev), 301426 the ladder
  chest (D10H's rev); 301427-301469 spare. Spare spells 216370-216399: ask the orchestrator.

The altars, their gossip and texts, the Edge brazier's permanent spawn, the Axe Thrower's move and the retired Hakkar
Power spells are S0's hand SQL (data/sql/updates/pending_db_world/rev_<epoch ns>.sql, "Zul'Gurub build WP-S0").

Raid health is set by script (the raid frame: health per player x the held count, s3.2.1), so boss_columns() owns no
HealthModifier; `flags_extra` keeps every boss's stock INSTANCE_BIND (s7 #1 B: the rev and these edits never clear it).
Kit adds with a heroic body go in source/world/dungeons/zul_gurub.py `_KIT_ADDS` (a shared-file request) and name
`difficulty_entry_2` (the raid heroic column, not `_1`).
"""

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
)

# The wave switch (handoff s3.2.5, s4.3 row W2-SETUP: wave 1 is the five priests, wave 2 Mandokir, Gahz'ranka, the
# Edge of Madness, Jin'do and Hakkar). Until it flips, the wave 2 boss files declare nothing: their bosses keep the
# stock ScriptName and the stock scripts run against the rework instance. The C++ twin is kWave2Bound in
# modules/mod-dungeon-bosses src/ZulGurub/ZulGurubRework.h; both sides must agree (lib/test_zul_gurub_kit.py).
# W2-SETUP flipped both in one commit (2026-12-04): every boss is bound.
BIND_WAVE_2 = True

# Zul'Gurub's faction (read-only SELECT 2026-12-03): 28, the Gurubashi trolls (every boss but Arlokk 14, Gahz'ranka
# 107 and the Edge's four 37). The boss-kit creature columns every new Zul'Gurub creature shares: faction 28,
# humanoid, unit_flags2 2048, exp 0, standing still, no SmartAI. A beast or spirit add sets its own type and faction.
FACTION_GURUBASHI = 28
KIT_CREATURE = kit_creature(faction=FACTION_GURUBASHI, type=7)

# Summoned helpers the players never target (stalkers, markers): not selectable and not attackable, hostile faction
# 14, no loot, no XP, no melee (lib/dsl/dungeon_kit.py kit_helper).
KIT_HELPER = kit_helper(KIT_CREATURE)

# creature_text.TextRange (CreatureTextMgr.h): Df-27, raid-wide emotes and yells reach the whole instance.
TEXT_RANGE_MAP = 3

# The framework slice (ZulGurubRework.h kSpellsFramework): S0's ids.
SPELL_BLOOD_OFFERING = 216330           # the altar's offering (instance.py; spell_zg_blood_offering)
SPELL_INTOXICATING_VENOM = 216331       # the Venombrood's venom, drunk for 1 minute (instance.py)
# Df-17: the Edge's credit spell (D8 declares it; DT-RH's EDGE_CREDIT_SPELL in world/dungeons/zul_gurub.py; the
# instance reports it when the Edge's slot goes DONE: ZulGurubRework.h SPELL_EDGE_CREDIT).
SPELL_EDGE_CREDIT = 216040
# Godslayer (DT-T, world/zul_gurub/titles.py GODSLAYER_TITLE_ID): ZulGurubRework.h kGodslayerTitleId.
GODSLAYER_TITLE_ID = 178

# The altars' gossip and texts (S0's rev; ZulGurubRework.h kAltarGossipMenu, kAltarText*).
ALTAR_GOSSIP_MENU = 5300030
ALTAR_TEXT_FIRST = 900040               # + the loa (Hir'eek 0 .. Bethekk 4)
ALTAR_TEXT_NO_ANSWER = 900045
ALTAR_TEXT_ARMED = 900046
ALTAR_TEXT_SILENT = 900047
ALTAR_GAMEOBJECTS = {                   # loa: (gameobject entry, spawn guid)
    "Hir'eek": (301420, 3014200),
    "Hethiss": (301421, 3014210),
    "Shadra": (301422, 3014220),
    "Shirvallah": (301423, 3014230),
    "Bethekk": (301424, 3014240),
}

# The slices of ZulGurubRework.h (lib/test_zul_gurub_kit.py pins both sides and the reservation).
SPELL_SLICES = {
    'jeklik': (215400, 215469), 'jeklik_hard_mode': (215470, 215499),
    'venoxis': (215500, 215569), 'venoxis_hard_mode': (215570, 215599),
    'marli': (215600, 215669), 'marli_hard_mode': (215670, 215699),
    'thekal': (215700, 215769), 'thekal_hard_mode': (215770, 215799),
    'arlokk': (215800, 215869), 'arlokk_hard_mode': (215870, 215899),
    'mandokir': (215900, 215969), 'gahzranka': (215970, 216039), 'edge': (216040, 216119),
    'jindo': (216120, 216189), 'hakkar': (216190, 216259), 'hakkar_hard_mode': (216260, 216329),
    'instance': (216330, 216369),
}
CREATURE_RANGES = {
    'jeklik': (301400, 301409), 'venoxis': (301410, 301419), 'marli': (301420, 301434),
    'thekal': (301435, 301444), 'arlokk': (301445, 301456), 'mandokir': (301457, 301466),
    'gahzranka': (301467, 301472), 'edge': (301473, 301480), 'jindo': (301481, 301490),
    'hakkar': (301491, 301509), 'instance': (301510, 301519),
}


def boss_columns(script_name: str, **more) -> dict:
    """The normal-row columns WP-S0's skeleton sets on every reworked stock boss (handoff s3.2.5): the C++ script and
    SmartAI off (none of the ten has SmartAI rows; FACTS-STOCK 2.3). Health is the raid frame's (per player x the held
    count, by script), immunities stay stock (Df-12: Hakkar's and Gri'lek's copy of -274 is their WPs'), and
    `flags_extra` is never named here (s7 #1 B: INSTANCE_BIND stays). `more` adds columns (a WP's own)."""
    return {
        'ScriptName': script_name,
        'AIName': '',
        **more,
    }
