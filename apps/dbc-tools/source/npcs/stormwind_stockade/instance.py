"""
Stormwind Stockade build WP-S0: the instance's own ids (.agents/plans/stormwind-stockade-build/
stormwind-stockade-build.HANDOFF.md s3.2, s3.3, s7 #10 A, #12 A, #13 A). The shared slice 216540-216579
(kSpellsShared of modules/mod-dungeon-bosses src/Stockade/StockadeRework.h) is S0's, then the orchestrator's:

  216540         reserved: a script-applied Weakened copy (s3.5 rule 22), if a WP needs one beyond the registry's own
  216541         Shackled: the bound hostage's aura (DUMMY on itself, NO_IMMUNITIES; StockadeKit BindHostage keeps it,
                 ReleaseShackles removes it; the kneel is the stand state, not the aura)
  216542         Broken Chains: the freeing flash (SV 4343), the freed guard casts it on himself
  216543         Chained: the chain beam, a DUMMY aura whose State (SV 12156, Obedience Chains' iron chain) draws from
                 its caster to its holder: the trio's anchor (or a Kam keg, D4) AddAuras it on each bound hostage
  216544-216579  spare

Creatures (the instance summons each; StockadeRework.h StockadeCreatures):

  301520  Captured Stockade Guard   the 12 hostages: faction 35, not selectable, immune to players, passive; level 24
                                    (WP-H gives the heroic body); swings deal nothing (DamageModifier 0: a freed guard's
                                    damage on his boss is KT-S GuardRoster's scripted hitPerSec, 45 / 625 per s);
                                    npc_stockade_captured_guard
  301527  Rescued Stockade Guard    the door roster (s7 #12 A): faction 35, immune to players and creatures (N and H:
                                    "cannot be hurt"); the hard mode frees them (faction 495, D6H with KT-S
                                    GuardRoster); swings deal nothing (HM3's 190 per s is scripted); level 25;
                                    npc_stockade_rescued_guard
  301528  the dialogue guard        heroic only (s7 #30 h A), faction 35, gossip (npcflag 1), level 30, the fixed guard
                                    look; npc_stockade_dialogue_guard; his npc_text 900031-900033 and creature_text
                                    groups 0-2 are the S0 rev's. Name: a placeholder until the designer says otherwise
  301536  Chain Anchor              the chains' caster (one per trio but Kam's, whose kegs cast it): a plain stalker,
                                    visible to the client (no trigger flag: the beam needs its caster drawn) but
                                    invisible by display 11686
  301537  Cloud Stalker             shared plain stalkers any WP may summon for a persistent zone's owner and look (rule
  301538  Fire Stalker              31): smoke and dust clouds (D3, D6, D6H), keg fire and burning floor (D4, D6H),
  301539  Room Smoke Stalker        Lights Out's room smoke (D6H). No script; the summoner owns them

Every encounter is a kill credit on its boss (instance_encounters creditType 0, stock rows 536-540; WP-H's heroic
copies 1135-1139). Bruegal 1720 has no encounter row (ruling 3); slot 6 (Storm the Room's kill) has no DBC row: the
instance writes it inside Bazil's DONE.

The skeleton's other data (the S0 rev, data/sql/updates/pending_db_world/rev_skeleton_stormwind_stockade.sql): the six
bosses' stock SmartAI dropped, Bazil's spawn and his two companions deleted (the instance summons them at Hamhock's
DONE, s7 #11 A), Hamhock's two Insurgents deleted (s7 #14 A), the Inmate 79054 moved up the corridor (s7 #17 A), the
dialogue guard's texts and npc_text.
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import ATTR1_NO_THREAT
from lib.dsl.registry import creature_model, creature_template, spell

from ._common import (
    ATTR0_NO_IMMUNITIES,
    ATTR4_NO_CAST_LOG,
    FACTION_FRIENDLY,
    FLAGS_EXTRA_CIVILIAN,
    FLAGS_EXTRA_NO_XP,
    KIT_HELPER,
    TARGET_UNIT_CASTER,
    TARGET_UNIT_TARGET_ANY,
    TYPE_HUMANOID,
    TYPE_NOT_SPECIFIED,
    UNIT_FLAG_IMMUNE_TO_NPC,
    UNIT_FLAG_IMMUNE_TO_PC,
    UNIT_FLAG_NOT_SELECTABLE,
    heroic_entry,
    kit_raw,
    self_visual,
)
from ._visuals import DISPLAY_GUARD_FIXED, DISPLAY_GUARDS, DISPLAY_INVISIBLE_STALKER, HS_BREAK_FREE, HS_CHAIN

_S0 = 'Stormwind Stockade build, the shared slice'
_ICON_SHACKLE = 1                               # generic icon (the auras are never shown to players as theirs)
_ATTR0_NO_AURA_CANCEL = 0x80000000
_ATTR5_DO_NOT_DISPLAY_DURATION = 0x00000400
_AURA_INTERRUPT_CHANGE_MAP = 0x00080000

SHACKLED = 216541
BROKEN_CHAINS = 216542
CHAINED = 216543

CAPTURED_GUARD = 301520
RESCUED_GUARD = 301527
DIALOGUE_GUARD = 301528
CHAIN_ANCHOR = 301536
CLOUD_STALKER = 301537
FIRE_STALKER = 301538
ROOM_SMOKE_STALKER = 301539


def _held_aura(spell_id: int, name: str, aura_desc: str, notes: str, *, visual: int = 0, target: int):
    """A lasting DUMMY aura (no handler) the instance or a boss puts on a guard: NO_IMMUNITIES (the stun-immune sets of
    nothing here, but a guard's own immunities never refuse it), not cancelable, no duration shown, gone on a map
    change, no threat, no cast log. `visual` (a SpellVisual id) only when non-zero."""
    raw = kit_raw('', aura_desc, instant=True, AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG,
                  AttributesEx5=_ATTR5_DO_NOT_DISPLAY_DURATION, AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP)
    if visual:
        raw['SpellVisualID_1'] = visual
    return spell(
        id=spell_id, name=name, school=School.NORMAL, dispel=0, mechanic=0,
        attributes=ATTR0_NO_IMMUNITIES | _ATTR0_NO_AURA_CANCEL, cast_time_ms=0, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0,
        range_yards=RANGE_SELF if target == TARGET_UNIT_CASTER else 100.0, duration_ms=-1,
        effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                        implicit_target_a=target)],
        spell_icon_id=_ICON_SHACKLE, notes=notes, raw_overrides=raw,
    )


shackled_216541 = _held_aura(
    SHACKLED, 'Shackled', 'Bound in irons.',
    f'{_S0}: the bound Captured Stockade Guard\'s state (rule 39: the hostages\' state is the instance\'s). Put on by '
    'StockadeRework::BindHostage (the instance\'s summon, a boss putting a saved guard back in the row), removed by '
    'ReleaseShackles (a boss freeing his trio, a toss). No handler: the kneel is the stand state and the guard\'s AI '
    'is passive. NO_IMMUNITIES, gone on a map change.',
    target=TARGET_UNIT_CASTER,
)

chained_216543 = _held_aura(
    CHAINED, 'Chained', 'Chained to the wall.',
    f'{_S0}: the chain beam (VR: SV 12156, Obedience Chains\' StateKit Beam_ChainIron drawn from the aura\'s caster to '
    'its holder; SV 68 draws no chain). The trio\'s Chain Anchor 301536 AddAuras it on each bound hostage (Targorr\'s '
    'wall, Dextren\'s corner, Hamhock\'s pile); Kam\'s Powder Kegs 301524 cast it on their guards (D4). Removed by '
    'ReleaseShackles (any caster). No handler.',
    visual=HS_CHAIN, target=TARGET_UNIT_TARGET_ANY,
)

broken_chains_216542 = self_visual(
    BROKEN_CHAINS, 'Broken Chains', HS_BREAK_FREE,
    f'{_S0}: the freeing flash (VR: SV 4343, the Dispel Magic ring; SV 1305 is a banish glow), cast by a freed guard '
    'on himself (StockadeRework::ReleaseShackles: Targorr\'s TG5 break free, a toss). Visual only.',
)

# --- creatures -------------------------------------------------------------------------------------------------------

# The friendly guards' columns: the stock Stockade Guard 4995's humanoid warrior look and speeds, faction 35, no loot,
# no XP, swings dealing nothing (the scripts deal their damage), no SmartAI.
_GUARD = dict(
    subname='', IconName='', exp=0, faction=FACTION_FRIENDLY, npcflag=0, speed_walk=1.0, speed_run=1.14286,
    speed_swim=1.0, speed_flight=1.0, detection_range=0.0, dmgschool=0, BaseAttackTime=2000, RangeAttackTime=2000,
    BaseVariance=1.0, RangeVariance=1.0, unit_flags2=2048, dynamicflags=0, family=0, type=TYPE_HUMANOID, type_flags=0,
    PetSpellDataId=0, VehicleId=0, MovementType=0, HoverHeight=1.0, HealthModifier=1.0, ManaModifier=1.0,
    ArmorModifier=1.0, DamageModifier=0.0, ExperienceModifier=1.0, RacialLeader=0, movementId=0, RegenHealth=1,
    CreatureImmunitiesId=0, AIName='', VerifiedBuild=0, lootid=0, pickpocketloot=0, skinloot=0, mingold=0, maxgold=0,
    rank=0, unit_class=1, gossip_menu_id=0,
)

captured_guard_301520 = creature_template(
    CAPTURED_GUARD, 'Captured Stockade Guard', **{
        **_GUARD, 'minlevel': 24, 'maxlevel': 24,
        'unit_flags': UNIT_FLAG_NOT_SELECTABLE | UNIT_FLAG_IMMUNE_TO_PC, 'flags_extra': FLAGS_EXTRA_NO_XP,
        'ScriptName': 'npc_stockade_captured_guard',
        'difficulty_entry_1': heroic_entry(CAPTURED_GUARD),
    },
)
rescued_guard_301527 = creature_template(
    RESCUED_GUARD, 'Rescued Stockade Guard', **{
        **_GUARD, 'minlevel': 25, 'maxlevel': 25,
        'unit_flags': UNIT_FLAG_IMMUNE_TO_PC | UNIT_FLAG_IMMUNE_TO_NPC, 'flags_extra': FLAGS_EXTRA_NO_XP,
        'ScriptName': 'npc_stockade_rescued_guard',
        'difficulty_entry_1': heroic_entry(RESCUED_GUARD),
    },
)
for _idx, _display in enumerate(DISPLAY_GUARDS):
    creature_model(CAPTURED_GUARD, display_id=_display, idx=_idx)
    creature_model(RESCUED_GUARD, display_id=_display, idx=_idx)

dialogue_guard_301528 = creature_template(
    DIALOGUE_GUARD, 'Watch Sergeant Hale', **{
        **_GUARD, 'subname': 'Stockade Guard', 'minlevel': 30, 'maxlevel': 30, 'npcflag': 1,
        'unit_flags': UNIT_FLAG_IMMUNE_TO_PC | UNIT_FLAG_IMMUNE_TO_NPC,
        'flags_extra': FLAGS_EXTRA_NO_XP | FLAGS_EXTRA_CIVILIAN, 'ScriptName': 'npc_stockade_dialogue_guard',
    },
)
creature_model(DIALOGUE_GUARD, display_id=DISPLAY_GUARD_FIXED)

_STALKER = {**KIT_HELPER, 'minlevel': 25, 'maxlevel': 25, 'rank': 0, 'unit_class': 1, 'type': TYPE_NOT_SPECIFIED}

chain_anchor_301536 = creature_template(CHAIN_ANCHOR, 'Chain Anchor', **_STALKER)
cloud_stalker_301537 = creature_template(CLOUD_STALKER, 'Stockade Cloud', **_STALKER)
fire_stalker_301538 = creature_template(FIRE_STALKER, 'Stockade Fire', **_STALKER)
room_smoke_stalker_301539 = creature_template(ROOM_SMOKE_STALKER, 'Stockade Room Smoke', **_STALKER)
for _stalker in (CHAIN_ANCHOR, CLOUD_STALKER, FIRE_STALKER, ROOM_SMOKE_STALKER):
    creature_model(_stalker, display_id=DISPLAY_INVISIBLE_STALKER)
