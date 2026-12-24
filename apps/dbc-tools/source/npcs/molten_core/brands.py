"""
Molten Core build WP KT-MC: the seven carried brands, the shared kit's looks and the trash pack's owner
(.agents/plans/molten-core-build/molten-core-build.HANDOFF.md s3.11, s3.12, s3.13, s10 #21 A; build spec: the brand
sections of the docs/dungeons/molten-core-*-rework.md files). Spells 224820-224844 and creatures 302254-302258 of the
slice shared with S0 (224800-224899, 302250-302264). The C++ twin is modules/mod-dungeon-bosses
src/MoltenCore/MoltenCoreKitIds.h (the ids) and BrandsLogic.h (the numbers); lib/test_mcore_brands.py pins both sides.
The standard's spell click is KT-MC's rev (data/sql/updates/pending_db_world/rev_brands_molten_core.sql).

Creatures (health by script; no loot, no XP; none swings):
- 302254 a stalker (invisible, not selectable): pool looks, the ends of a chain.
- 302255 the brand's Firesworn: marches on its goal, held at 1 health when it is put down (npc_mcore_brand_firesworn).
- 302256 the standing spear: faction 35 and selectable, so a player clicks it (npc_spellclick_spells, 224837).
- 302257 the trash pack's owner: an invisible stalker that owns the pack's encounter (npc_mcore_pack_owner).
- 302258 one portal of the brand of Mazj; the script sets the pair color and the scale 0.3.

Spells. Every percent hit is a copy of the registry's resolve spell. "Shared" looks are for every boss file; the rest
are the brands' own (rule 12: a boss's own bomb, curse, spear or chain is a spell of its own slice).

  224820  Kindling              Kress: the 4 s mark (orange ring)
  224821  Kindling              Kress: the pool, 25% a second (Fire)
  224822  Burning Ground        shared: a burning pool on a stalker, until removed (Flame Zone 6 yd)
  224823  Gehennas' Curse       Mohn: -10% healing received a stack, 5 at most; a Curse
  224824  Firesworn             shared: a Firesworn rises
  224825  Self Destruct         shared: the look of the 5 s channel
  224826  Kneeling              shared: put down first, it kneels
  224827  Self Destruct         Blaz: 60% or 40% within 15 yd (Fire)
  224828  Marked by Fire        Blaz: the ring under the player it marches on (yellow)
  224829  Living Bomb           Zeth: the 8 s fuse, its own id (never Geddon's bomb)
  224830  Living Bomb           Zeth: 60% within 15 yd (Fire)
  224831  Living Bomb           Zeth: 30% to its carrier (Fire)
  224832  Gate                  Mazj: marked 4 s ahead, hard mode phase only (purple ring)
  224833  Gate                  Mazj: 40% within 10 yd of a portal (Arcane)
  224834  Flame Spear           Koro: 40% within 8 yd (Fire)
  224835  Burning Standard      Koro: 10% every 2 s within 10 yd (Fire)
  224836  Inspired              Koro: an enemy near a standard: twice the attack and cast speed, +25% damage done
  224837  Pull the Spear        Koro: a player's 2 s cast at the standard (the click)
  224838  Pull the Spear        Koro: 30% to the puller (Fire)
  224839  Flame Spear           shared: the spear's flight (missile look)
  224840  Pierced               Koro: +10% damage taken for 10 s
  224841  Burning Chain         Theri: on both ends of the chain, 10 s (no look of its own)
  224842  Burning Chain         Theri: 40% to whoever crosses it (Fire)
  224843  Burning Chain         shared: the chain, a channel from one unit to another
  224844  Burning Chain         shared: the same chain while it is cold, thin iron
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import ATTR2_IGNORE_LINE_OF_SIGHT
from lib.dsl.registry import creature_model, creature_template, scripted_by, spell

from ._common import (
    ATTR0_AURA_IS_DEBUFF,
    ATTR0_NO_IMMUNITIES,
    ATTR1_NO_REDIRECTION,
    ATTR1_NO_REFLECTION,
    ATTR1_NO_THREAT,
    ATTR3_IGNORE_CASTER_MODIFIERS,
    ATTR4_NO_CAST_LOG,
    KIT_CREATURE,
    KIT_HELPER,
    TARGET_UNIT_CASTER,
    TARGET_UNIT_TARGET_ANY,
    aura_text,
    kit_raw,
    resolve_copy,
    self_visual,
)
from ._visuals import (
    BRAND_CDI_KORO_STANDARD,
    BRAND_CDI_MAZJ_PORTAL_BLUE,
    BRAND_SV_BLAZ_SPAWN,
    BRAND_SV_KORO_SPEAR,
    BRAND_SV_KRESS_POOL,
    BRAND_SV_MARKER_ORANGE,
    BRAND_SV_MARKER_PURPLE,
    BRAND_SV_MARKER_YELLOW,
    BRAND_SV_MOHN_CURSE,
    BRAND_SV_THERI_CHAIN,
    BRAND_SV_ZETH_BOMB,
    CDI_INVISIBLE_STALKER,
    GAR_CDI_FIRESWORN,
    GAR_SV_ERUPT,
    GAR_SV_KNEEL,
    GAR_SV_SELF_DESTRUCT,
    SUL_SV_INSPIRE,
)

_KT = 'Molten Core WP KT-MC'

# --- ids (MoltenCoreKitIds.h: the same names; the test pins them) -----------------------------------------------------

SPELL_BRAND_KINDLING_MARK = 224820
SPELL_BRAND_KINDLING_BURN = 224821
SPELL_POOL_LOOK = 224822
SPELL_BRAND_CURSE = 224823
SPELL_FIRESWORN_RISE = 224824
SPELL_FIRESWORN_CHANNEL = 224825
SPELL_FIRESWORN_KNEEL = 224826
SPELL_BRAND_FIRESWORN_BURST = 224827
SPELL_BRAND_FIRESWORN_MARK = 224828
SPELL_BRAND_BOMB = 224829
SPELL_BRAND_BOMB_BLAST = 224830
SPELL_BRAND_BOMB_SELF = 224831
SPELL_BRAND_GATE_MARK = 224832
SPELL_BRAND_GATE_BURST = 224833
SPELL_BRAND_SPEAR_HIT = 224834
SPELL_BRAND_STANDARD_BURN = 224835
SPELL_BRAND_INSPIRE = 224836
SPELL_BRAND_SPEAR_PULL = 224837
SPELL_BRAND_SPEAR_PULL_HIT = 224838
SPELL_SPEAR_FLIGHT = 224839
SPELL_BRAND_PIERCED = 224840
SPELL_BRAND_CHAIN_BOND = 224841
SPELL_BRAND_CHAIN_HIT = 224842
SPELL_CHAIN_LOOK = 224843
SPELL_CHAIN_LOOK_COLD = 224844

NPC_KIT_STALKER = 302254
NPC_BRAND_FIRESWORN = 302255
NPC_BRAND_STANDARD = 302256
NPC_PACK_OWNER = 302257
NPC_BRAND_PORTAL = 302258

SCRIPT_FIRESWORN = 'npc_mcore_brand_firesworn'
SCRIPT_PACK_OWNER = 'npc_mcore_pack_owner'
SCRIPT_CURSE = 'spell_mcore_burnable_curse'

# --- numbers (BrandsLogic.h BrandTune, MoltenCoreKitLogic.h, MoltenCoreKit.h: the test pins each pair) ----------------

KINDLING_MARK_MS = 4000
CURSE_HEALING_PCT = -10             # a stack
CURSE_MAX_STACKS = 5
CURSE_MS = 600000                   # a safety net: the fight's end takes it off, a map change too
FIRESWORN_CHANNEL_MS = 5000
FIRESWORN_KNEEL_MS = 3000
BOMB_MS = 8000
GATE_MARK_MS = 4000
INSPIRE_MS = 5000                   # put back while the unit stands near a standard
INSPIRE_SPEED_PCT = 100
INSPIRE_DAMAGE_PCT = 25
PULL_MS = 2000
PULL_RANGE_YD = 10.0
PULL_MARKER_MS = 2000               # the click's hidden aura on the standard (the job polls it)
FLIGHT_SPEED = 24.0
PIERCED_PCT = 10
PIERCED_MS = 10000
PIERCED_MAX_STACKS = 10             # the script caps it: a brand's at one
CHAIN_MS = 10000

# --- engine values (SharedDefines.h, SpellAuraDefines.h) --------------------------------------------------------------

_DISPEL_CURSE = 2
_SCHOOL_MASK_ALL = 127
_ATTR1_IS_CHANNELED = 0x00000004
_ATTR5_ALLOW_ACTION_DURING_CHANNEL = 0x00000001     # it may move while it channels
_AURA_INTERRUPT_CHANGE_MAP = 0x00080000     # leaving Molten Core drops it
_INTERRUPT_MOVE_INTERRUPT = 13              # movement, the interrupt, the auto attack (no pushback)
_FACTION_FRIENDLY = 35
_TYPE_NOT_SPECIFIED = 10
_FLAGS_EXTRA_NO_XP = 0x40
_FLAGS_EXTRA_NO_ASSIST = 0x02000000 | 0x04000000    # neither calls for help nor answers a call

# The cold chain: stock SV 11919, one ChannelKit (11590), silent, on chain effect 458: Beam_ChainIron, 0.23 yd wide
# (Chain Heat: Beam_FireRed, 0.70), the same attachments as Chain Heat [verified: the stock DBCs; not seen in game].
_SV_CHAIN_COLD = 11919

# Stock icons (client Spell.dbc).
_ICON_CURSE = 173                   # Gehennas' Curse 19716
_ICON_LIVING_BOMB = 1646            # Living Bomb 20475
_ICON_INSPIRE = 456                 # Inspire 19779
_ICON_FLAME_SPEAR = 251             # Flame Spear 19781
_ICON_ERUPTION = 1137               # Eruption 19497
_ICON_KINDLING = 37                 # Lava Bomb 19411
_ICON_CHAIN = 174                   # Magma Shackles 19496
_ICON_FIRE = 937                    # Conflagration 23023

_FIXED_PCT = f'{_KT}: a flat percent the design fixes, not a damage or healing value'


# --- the creatures ----------------------------------------------------------------------------------------------------

def _stalker(entry: int, name: str, script: str = '') -> dict:
    row = creature_template(entry, name, **{**KIT_HELPER, 'minlevel': 63, 'maxlevel': 63, 'rank': 0, 'unit_class': 1,
                                            'ScriptName': script})
    creature_model(entry, display_id=CDI_INVISIBLE_STALKER)
    return row


kit_stalker_302254 = _stalker(NPC_KIT_STALKER, 'Molten Core Stalker')

brand_firesworn_302255 = creature_template(
    NPC_BRAND_FIRESWORN, 'Firesworn',
    **{**KIT_CREATURE, 'unit_flags': 0, 'minlevel': 61, 'maxlevel': 61, 'rank': 1, 'unit_class': 1,
       'HealthModifier': 1.0, 'DamageModifier': 0.0, 'lootid': 0, 'pickpocketloot': 0, 'skinloot': 0, 'mingold': 0,
       'maxgold': 0, 'detection_range': 0.0, 'RegenHealth': 0,
       'flags_extra': _FLAGS_EXTRA_NO_XP | _FLAGS_EXTRA_NO_ASSIST, 'ScriptName': SCRIPT_FIRESWORN},
)
creature_model(NPC_BRAND_FIRESWORN, display_id=GAR_CDI_FIRESWORN)

brand_standard_302256 = creature_template(
    NPC_BRAND_STANDARD, 'Burning Standard',
    **{**KIT_CREATURE, 'faction': _FACTION_FRIENDLY, 'type': _TYPE_NOT_SPECIFIED, 'unit_flags': 0, 'minlevel': 60,
       'maxlevel': 60, 'rank': 0, 'unit_class': 1, 'HealthModifier': 1.0, 'DamageModifier': 0.0, 'lootid': 0,
       'pickpocketloot': 0, 'skinloot': 0, 'mingold': 0, 'maxgold': 0, 'detection_range': 0.0, 'RegenHealth': 0,
       'flags_extra': _FLAGS_EXTRA_NO_XP | _FLAGS_EXTRA_NO_ASSIST, 'ScriptName': ''},
)
creature_model(NPC_BRAND_STANDARD, display_id=BRAND_CDI_KORO_STANDARD)

pack_owner_302257 = _stalker(NPC_PACK_OWNER, 'Molten Core Pack Owner', SCRIPT_PACK_OWNER)

brand_portal_302258 = creature_template(
    NPC_BRAND_PORTAL, 'Gate',
    **{**KIT_HELPER, 'minlevel': 63, 'maxlevel': 63, 'rank': 0, 'unit_class': 1, 'ScriptName': ''},
)
creature_model(NPC_BRAND_PORTAL, display_id=BRAND_CDI_MAZJ_PORTAL_BLUE)


# --- builders ---------------------------------------------------------------------------------------------------------

def _mark(spell_id: int, name: str, duration_ms: int, visual: int, text: str, notes: str, *, icon: int,
          school: School = School.FIRE):
    """A mark on a player: a DUMMY debuff, no dispel, not dodged by an immunity (the mechanic is the registry's)."""
    raw = kit_raw(text, aura_text(text), instant=True, AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG,
                  AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP)
    if visual:
        raw['SpellVisualID_1'] = visual
    return spell(
        id=spell_id, name=name, school=school, dispel=0, mechanic=0,
        attributes=ATTR0_AURA_IS_DEBUFF | ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
        mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=duration_ms,
        effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                        implicit_target_a=TARGET_UNIT_TARGET_ANY)],
        spell_icon_id=icon, notes=notes, raw_overrides=raw,
    )


def _self_state(spell_id: int, name: str, duration_ms: int, visual: int, notes: str, *, icon: int, **raw):
    """A look a unit wears (a DUMMY aura on itself, the visual's State or channel kit): no effect, no dispel."""
    return spell(
        id=spell_id, name=name, school=School.FIRE, dispel=0, mechanic=0, attributes=ATTR0_NO_IMMUNITIES,
        cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
        duration_ms=duration_ms,
        effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                        implicit_target_a=TARGET_UNIT_CASTER)],
        spell_icon_id=icon, notes=notes,
        raw_overrides=kit_raw(instant=True, **{'AttributesEx': ATTR1_NO_THREAT, 'AttributesEx4': ATTR4_NO_CAST_LOG,
                                               'SpellVisualID_1': visual, 'InterruptFlags': 0, **raw}),
    )


def _pct(aura: AuraType, amount: int, *, misc: int = 0) -> Effect:
    return Effect(type=EffectType.APPLY_AURA, apply_aura=aura, base_points=amount, die_sides=0, misc_value=misc,
                  implicit_target_a=TARGET_UNIT_TARGET_ANY, potency_excluded=_FIXED_PCT)


# --- Kress: Kindling --------------------------------------------------------------------------------------------------

kindling_mark_224820 = _mark(
    SPELL_BRAND_KINDLING_MARK, 'Kindling', KINDLING_MARK_MS, BRAND_SV_MARKER_ORANGE,
    'Fire gathers under you.',
    f'{_KT}, the brand of Kress: 1 per 5 players carry it for 4 s; a pool lands where they stand then. The orange '
    'ring.',
    icon=_ICON_KINDLING,
)

kindling_burn_224821 = resolve_copy(
    SPELL_BRAND_KINDLING_BURN, 'Kindling', School.FIRE, 'The ground burns.',
    f'{_KT}, the brand of Kress: a 4 yd pool, 25% of the reference row every second inside, for 60 s (one ZoneSet for '
    'every pool). A copy of the resolve spell (Fire).',
    icon=_ICON_KINDLING,
)

pool_look_224822 = _self_state(
    SPELL_POOL_LOOK, 'Burning Ground', -1, BRAND_SV_KRESS_POOL,
    f'{_KT}, shared: the look of a burning pool, worn by the stalker 302254 (or the standard) until it goes. The '
    'shipped Flame Zone State, 6 yd (SV 90900); the registry\'s ring shows the exact edge. Look only.',
    icon=_ICON_FIRE,
)

# --- Mohn: Gehennas' Curse, carried -----------------------------------------------------------------------------------

curse_224823 = spell(
    id=SPELL_BRAND_CURSE, name="Gehennas' Curse", school=School.SHADOW, dispel=_DISPEL_CURSE, mechanic=0,
    attributes=ATTR0_AURA_IS_DEBUFF, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=100.0, duration_ms=CURSE_MS,
    effects=[_pct(AuraType.MOD_HEALING_PCT, CURSE_HEALING_PCT)],
    spell_icon_id=_ICON_CURSE,
    notes=f'{_KT}, the brand of Mohn: every player gains 2 stacks a firing, 10% less healing received each, 5 at most. '
          'A Fire hit burns one off (a damage hook that only queues; the director takes it), a curse removal takes '
          f'three ({SCRIPT_CURSE}). The fight\'s end clears it; the duration is a safety net. The curse\'s stock look '
          '(SV 561). Never cast in Gehennas\'s own fight: his curse is his own spell, 10 stacks at most.',
    raw_overrides=kit_raw('Reduces healing received by $s1%. Stacks.', aura_text('Healing received reduced. Fire burns '
                          'it away.'), instant=True, SpellVisualID_1=BRAND_SV_MOHN_CURSE,
                          CumulativeAura=CURSE_MAX_STACKS,
                          AttributesEx=ATTR1_NO_THREAT | ATTR1_NO_REDIRECTION | ATTR1_NO_REFLECTION,
                          AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx3=ATTR3_IGNORE_CASTER_MODIFIERS,
                          AttributesEx4=ATTR4_NO_CAST_LOG, AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)
scripted_by(curse_224823, SCRIPT_CURSE)

# --- Blaz: a marching Firesworn ---------------------------------------------------------------------------------------

firesworn_rise_224824 = self_visual(
    SPELL_FIRESWORN_RISE, 'Firesworn', BRAND_SV_BLAZ_SPAWN,
    f'{_KT}, shared: a Firesworn rises (Lava Spawn\'s SV 33). Look only.', icon=_ICON_FIRE, school=School.FIRE,
)

firesworn_channel_224825 = _self_state(
    SPELL_FIRESWORN_CHANNEL, 'Self Destruct', FIRESWORN_CHANNEL_MS, GAR_SV_SELF_DESTRUCT,
    f'{_KT}, shared: it touched its goal: the 5 s channel before it bursts (a channel on itself, SV 11642). Look only; '
    'the registry\'s circle owns the hit. Not interruptible.',
    icon=_ICON_ERUPTION, AttributesEx=_ATTR1_IS_CHANNELED | ATTR1_NO_THREAT, ChannelInterruptFlags=0,
    PreventionType=0,
)

firesworn_kneel_224826 = _self_state(
    SPELL_FIRESWORN_KNEEL, 'Kneeling', FIRESWORN_KNEEL_MS, GAR_SV_KNEEL,
    f'{_KT}, shared: put down before it touched anyone, it kneels 3 s, then bursts for less (SV 14427, the kneel '
    'State). Look only.',
    icon=_ICON_ERUPTION,
)

firesworn_burst_224827 = resolve_copy(
    SPELL_BRAND_FIRESWORN_BURST, 'Self Destruct', School.FIRE, 'The Firesworn bursts.',
    f'{_KT}, the brand of Blaz: within 15 yd, 60% of the reference row after a touch, 40% when it was put down first. '
    'A copy of the resolve spell (Fire), Eruption\'s SV 889.',
    icon=_ICON_ERUPTION, visual=GAR_SV_ERUPT,
)

firesworn_mark_224828 = _mark(
    SPELL_BRAND_FIRESWORN_MARK, 'Marked by Fire', -1, BRAND_SV_MARKER_YELLOW, 'A Firesworn marches on you.',
    f'{_KT}, the brand of Blaz: on the player the Firesworn marches on, taken off by the script. The yellow ring.',
    icon=_ICON_FIRE,
)

# --- Zeth: one Living Bomb --------------------------------------------------------------------------------------------

bomb_224829 = _mark(
    SPELL_BRAND_BOMB, 'Living Bomb', BOMB_MS, BRAND_SV_ZETH_BOMB, 'You are a living bomb.',
    f'{_KT}, the brand of Zeth: the 8 s fuse on one player. Its own id (rule 12; the bots\' trigger reads it by id), '
    'never Geddon\'s bomb: it does not jump. Living Bomb\'s State (SV 11840).',
    icon=_ICON_LIVING_BOMB,
)

bomb_blast_224830 = resolve_copy(
    SPELL_BRAND_BOMB_BLAST, 'Living Bomb', School.FIRE, 'The Living Bomb explodes.',
    f'{_KT}, the brand of Zeth: 60% of the reference row within 15 yd of the carrier, not to the carrier. A copy of '
    'the resolve spell (Fire).',
    icon=_ICON_LIVING_BOMB,
)

bomb_self_224831 = resolve_copy(
    SPELL_BRAND_BOMB_SELF, 'Living Bomb', School.FIRE, 'The Living Bomb explodes.',
    f'{_KT}, the brand of Zeth: 30% of the reference row to the carrier. A copy of the resolve spell (Fire).',
    icon=_ICON_LIVING_BOMB,
)

# --- Mazj: a pair of gates --------------------------------------------------------------------------------------------

gate_mark_224832 = _mark(
    SPELL_BRAND_GATE_MARK, 'Gate', GATE_MARK_MS, BRAND_SV_MARKER_PURPLE, 'A gate opens under you.',
    f'{_KT}, the brand of Mazj: the hard mode phase only, on both players 4 s before the pair opens, so they can take '
    'it to him. The purple ring.',
    icon=1, school=School.ARCANE,
)

gate_burst_224833 = resolve_copy(
    SPELL_BRAND_GATE_BURST, 'Gate', School.ARCANE, 'The gate bursts.',
    f'{_KT}, the brand of Mazj: 40% of the reference row within 10 yd of either portal, 3 s after they open; Weakened '
    '(s10 #21 A). A copy of the resolve spell (Arcane).',
)

# --- Koro: a spear, then a standard -----------------------------------------------------------------------------------

spear_hit_224834 = resolve_copy(
    SPELL_BRAND_SPEAR_HIT, 'Flame Spear', School.FIRE, 'A flame spear lands.',
    f'{_KT}, the brand of Koro: 40% of the reference row within 8 yd of the target, Weakened (s10 #21 A), and to the '
    'target itself. A copy of the resolve spell (Fire).',
    icon=_ICON_FLAME_SPEAR,
)

standard_burn_224835 = resolve_copy(
    SPELL_BRAND_STANDARD_BURN, 'Burning Standard', School.FIRE, 'The ground round the standard burns.',
    f'{_KT}, the brand of Koro: 10% of the reference row every 2 s within 10 yd of a standard. A copy of the resolve '
    'spell (Fire).',
    icon=_ICON_FLAME_SPEAR,
)

inspire_224836 = spell(
    id=SPELL_BRAND_INSPIRE, name='Inspired', school=School.NORMAL,
    dispel=0, mechanic=0, attributes=ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=INSPIRE_MS,
    effects=[_pct(AuraType.MOD_MELEE_HASTE, INSPIRE_SPEED_PCT),
             _pct(AuraType.MOD_CASTING_SPEED_NOT_STACK, INSPIRE_SPEED_PCT),
             _pct(AuraType.MOD_DAMAGE_PERCENT_DONE, INSPIRE_DAMAGE_PCT, misc=_SCHOOL_MASK_ALL)],
    spell_icon_id=_ICON_INSPIRE,
    notes=f'{_KT}, the brand of Koro: an enemy within 10 yd of a standard attacks and casts twice as fast and deals '
          '25% more, until 5 s after it left (the script puts the 5 s back). His percent hits ignore caster modifiers: '
          'a boss file multiplies its own. Inspire\'s look (SV 290). Not dispellable.',
    raw_overrides=kit_raw('Attack and cast speed increased by $s1%, damage done by $s3%.',
                          aura_text('Attack speed, cast speed and damage done increased.'), instant=True,
                          SpellVisualID_1=SUL_SV_INSPIRE, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx4=ATTR4_NO_CAST_LOG),
)

spear_pull_224837 = spell(
    id=SPELL_BRAND_SPEAR_PULL, name='Pull the Spear', school=School.FIRE, dispel=0, mechanic=0,
    attributes=ATTR0_NO_IMMUNITIES, cast_time_ms=PULL_MS, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=PULL_RANGE_YD, duration_ms=PULL_MARKER_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON_FLAME_SPEAR,
    notes=f'{_KT}, the brand of Koro: the creature-click job (DungeonKit::ClickJobs). A player clicks the standard '
          '(npc_spellclick_spells 302256, cast_flags 1, user_type 0) and casts this at it: 2 s, not triggered; moving '
          'or an interrupt breaks it, damage does not push it back (InterruptFlags 13). Its hidden 2 s aura on the '
          'standard, the player as caster, is the marker the kit polls. A bot takes the job by standing at it 2 s.',
    raw_overrides=kit_raw('Pull the spear out and send it into your target.', InterruptFlags=_INTERRUPT_MOVE_INTERRUPT,
                          AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG),
)

spear_pull_hit_224838 = resolve_copy(
    SPELL_BRAND_SPEAR_PULL_HIT, 'Pull the Spear', School.FIRE, 'The spear burns your hands.',
    f'{_KT}, the brand of Koro: 30% of the reference row to whoever pulled it (the job\'s price, never Weakened). A '
    'copy of the resolve spell (Fire).',
    icon=_ICON_FLAME_SPEAR,
)

spear_flight_224839 = spell(
    id=SPELL_SPEAR_FLIGHT, name='Flame Spear', school=School.FIRE, dispel=0, mechanic=0, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=200.0, duration_ms=0,
    effects=[Effect(type=EffectType.DUMMY, implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON_FLAME_SPEAR,
    notes=f'{_KT}, shared: a spear in flight, from the thrower to its target or from a pulled standard to an enemy: '
          'the missile of Flame Spear (SV 5421) at 24 yd a second (the script\'s own clock). A DUMMY with no handler: '
          'look only.',
    raw_overrides=kit_raw(instant=True, SpellVisualID_1=BRAND_SV_KORO_SPEAR, Speed=FLIGHT_SPEED,
                          AttributesEx=ATTR1_NO_THREAT | ATTR1_NO_REDIRECTION | ATTR1_NO_REFLECTION,
                          AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx4=ATTR4_NO_CAST_LOG),
)

pierced_224840 = spell(
    id=SPELL_BRAND_PIERCED, name='Pierced', school=School.FIRE, dispel=0, mechanic=0,
    attributes=ATTR0_AURA_IS_DEBUFF | ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=PIERCED_MS,
    effects=[_pct(AuraType.MOD_DAMAGE_PERCENT_TAKEN, PIERCED_PCT, misc=_SCHOOL_MASK_ALL)],
    spell_icon_id=_ICON_FLAME_SPEAR,
    notes=f'{_KT}, the brand of Koro: the enemy a pulled spear hits takes 10% more damage for 10 s, one stack (the '
          'script\'s cap). Not dispellable.',
    raw_overrides=kit_raw('Damage taken increased by $s1%.', aura_text('Damage taken increased.'), instant=True,
                          CumulativeAura=PIERCED_MAX_STACKS, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx4=ATTR4_NO_CAST_LOG),
)

# --- Theri: a burning chain -------------------------------------------------------------------------------------------

chain_bond_224841 = _mark(
    SPELL_BRAND_CHAIN_BOND, 'Burning Chain', CHAIN_MS, 0, 'A burning chain ties you to another player. Stay close.',
    f'{_KT}, the brand of Theri: on both ends for 10 s; the chain\'s hit spares its carriers. The chain itself is the '
    'mark.',
    icon=_ICON_CHAIN,
)

chain_hit_224842 = resolve_copy(
    SPELL_BRAND_CHAIN_HIT, 'Burning Chain', School.FIRE, 'The chain burns whoever crosses it.',
    f'{_KT}, the brand of Theri: 40% of the reference row to anyone but the pair who touches the chain, once each; '
    'Weakened (s10 #21 A). A copy of the resolve spell (Fire).',
    icon=_ICON_CHAIN,
)

def _chain_look(spell_id: int, visual: int, notes: str):
    """A chain between two units: a channel one stalker (302254) casts on another, each following its unit, until either
    goes. ALLOW_ACTION_DURING_CHANNEL (AttributesEx5 0x1) keeps the caster's end on its unit: without it a channel stops
    its caster (Creature::IsMovementPreventedByCasting) and the line is drawn from where it was cast."""
    return spell(
        id=spell_id, name='Burning Chain', school=School.FIRE, dispel=0, mechanic=0,
        attributes=ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
        mana_cost_pct=0, range_yards=200.0, duration_ms=-1,
        effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                        implicit_target_a=TARGET_UNIT_TARGET_ANY)],
        spell_icon_id=_ICON_CHAIN, notes=notes,
        raw_overrides=kit_raw(instant=True, InterruptFlags=0, ChannelInterruptFlags=0, PreventionType=0,
                              SpellVisualID_1=visual,
                              AttributesEx=_ATTR1_IS_CHANNELED | ATTR1_NO_THREAT,
                              AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx4=ATTR4_NO_CAST_LOG,
                              AttributesEx5=_ATTR5_ALLOW_ACTION_DURING_CHANNEL),
    )


chain_look_224843 = _chain_look(
    SPELL_CHAIN_LOOK, BRAND_SV_THERI_CHAIN,
    f'{_KT}, shared: a burning chain between two units (Chain Heat, SV 94013), a channel between two stalkers (302254) '
    'that follow them (MoltenCoreKit::ChainLook), so nobody\'s own casts are touched. Look only.',
)

chain_look_cold_224844 = _chain_look(
    SPELL_CHAIN_LOOK_COLD, _SV_CHAIN_COLD,
    f'{_KT}, shared: the same chain while it burns nobody (Golemagg\'s slack chain, the 2 s before any chain burns): '
    'a thin iron chain, no fire and no sound (SV 11919, stock). Look only.',
)
