"""
Wailing Caverns build D6, the Deviate Faerie Dragon (5912), the 15% rare, "Phase Shift", normal and heroic (.agents/
plans/wailing-caverns-build/wailing-caverns-build.HANDOFF.md s3.5 D6 digest, s3.6, s7 #15 A and #21 A; build spec
docs/dungeons/wailing-caverns-rework.md "Deviate Faerie Dragon (rare)", FD1 and FD2). WP-D6 owns this file: its spells
sit in kSpellsFaerieDragon 219710-219729 and its creature is 301785 of 301785-301789 (modules/mod-dungeon-bosses
src/WailingCaverns/WailingCavernsRework.h); DeviateFaerieDragonLogic.h names the same ids.

- 5912 Deviate Faerie Dragon: boss_deviate_faerie_dragon_rework, bound by WP-S0 (boss_columns: SmartAI off, the S0 rev
  drops its one SmartAI row, the 85% despawn at AI init; HealthModifier 35.64 = 16,003 on the level 19 warrior base 449,
  s3.6 x2.0; heroic 235,000 is WP-H's override; stun immunity 1977 in place of the stock -93; INSTANCE_BIND with both
  assist flags; detection 12). The stock DamageModifier 1.7 stays (his melee is the stock tank and spank between the
  two mechanics). His 15% roll is the instance's (s7 #15 A, saved once per instance), not this file's: his Reset()
  and respawn read it and send him away when it is absent.
- Role `boss` (WP-H's world/dungeons/wailing_caverns.py, S0 set it) with no encounter row: no credit, no lockout.

Spells. Both hits are a percent of the reference row (the tank row on the tank) through the registry: resolve copies
of the resolve spell, so the damage is set per target by the registry's script and nothing here carries a number.
Weakened is the registry's own (rule 22). The lingering heroic mist reuses the breath's copy.

  219710  Phase Shift       FD1 the blink look, out and in (SV 263), a one-shot DUMMY on him
  219711  Phase Shift       FD1 the circle's hit: 20% (heroic 50%) and Weakened to everyone in the 6 yd circle (Arcane)
  219712  Dream Mist        FD2 the 2 s breath bar (Nature, not kickable: it must land), the breath's look (SV 94052)
  219713  Dream Mist        FD2 the cone's hit, 30% (heroic 60%), and heroic's lingering 20% a second (Nature)
  219714  Dream Mist        FD2 heroic: the fog that hangs in the cone (SV 7320), cast by the stalker
  219715-219729 spare.

Creature 301785 Dream Mist: a plain invisible stalker the heroic fog look hangs on (no heroic copy: nobody targets it).

Visual ids are WP-V's (._visuals; every look is unconfirmed until seen in game).
"""

from lib.dsl import School
from lib.dsl.registry import creature_model, creature_template, creature_template_columns

from ._common import (
    KIT_HELPER,
    TYPE_NOT_SPECIFIED,
    boss_binding,
    cast_bar,
    resolve_copy,
    self_visual,
)
from ._visuals import DISPLAY_INVISIBLE_STALKER, FD_BLINK, FD_FOG, FD_MIST

FAERIE_DRAGON = 5912

deviate_faerie_dragon_5912 = creature_template_columns(FAERIE_DRAGON, **boss_binding(FAERIE_DRAGON))

_D6 = 'Wailing Caverns build WP-D6 (the Deviate Faerie Dragon)'

# The spell ids (DeviateFaerieDragonLogic.h DragonSpells: kSpellsFaerieDragon.first + n) and the creature.
PHASE_SHIFT = 219710
PHASE_SHIFT_HIT = 219711
DREAM_MIST_CAST = 219712
DREAM_MIST_HIT = 219713
DREAM_MIST_FOG = 219714
DREAM_MIST_STALKER = 301785

# DeviateFaerieDragonLogic.h Tune: kMistWarnMs (the bar and the cone's warning).
MIST_CAST_MS = 2000

# Icons of the stock spells each one stands in for (stock Spell.dbc SpellIconID, read 2026-12-09).
_ICON_BLINK = 1499              # Blink 1953
_ICON_POISON_BREATH = 263       # Poison Breath 48133

# --- FD1 Phase Shift -------------------------------------------------------------------------------------------------

phase_shift_219710 = self_visual(
    PHASE_SHIFT, 'Phase Shift', FD_BLINK,
    f'{_D6}, FD1: the blink look he casts on himself, triggered, as he vanishes and again as he returns (V FD_BLINK, '
    'Blink 1953\'s blink_impact_chest, an instant area kit). Visual only: the vanish itself is script state '
    '(unselectable, unattackable, hidden: his stun immunity set cannot strip it).',
    icon=_ICON_BLINK,
)

phase_shift_hit_219711 = resolve_copy(
    PHASE_SHIFT_HIT, 'Phase Shift', School.ARCANE, 'Caught where the dragon returns.',
    f'{_D6}, FD1: the circle\'s hit on every player inside the 6 yd circle at the spot he returns to, the tank '
    'included (its own row): 20% (heroic 50%) of the reference row plus Weakened, 2 s after he vanishes, through the '
    'registry Circle (tag 736). Copy of the resolve spell 205001 (here Arcane). The burst is the blink look on him '
    '(219710).',
    icon=_ICON_BLINK,
)

# --- FD2 Dream Mist --------------------------------------------------------------------------------------------------

dream_mist_cast_219712 = cast_bar(
    DREAM_MIST_CAST, 'Dream Mist', MIST_CAST_MS, 'Breathes a cloud of dream mist.',
    f'{_D6}, FD2: his 2 s bar as soon as he has reappeared, turned to a random player (the tank included). He stands '
    'still; Nature and not interruptible (InterruptFlags 0, PreventionType 0: it must land, and he has no kickable '
    'cast to share a school with, rule 26). The registry cone fixed at his spot (60 degrees, 25 yd, tag 737) owns the '
    'hit (219713). The breath look is V FD_MIST (SV 94052, the stock breath with its cloud at scale 2: the stock cloud '
    'reaches about 12 yd and the cone is 25; fallback SV 10683).',
    icon=_ICON_POISON_BREATH, visual=FD_MIST, school=School.NATURE,
)

dream_mist_hit_219713 = resolve_copy(
    DREAM_MIST_HIT, 'Dream Mist', School.NATURE, 'Choked by the dream mist.',
    f'{_D6}, FD2: the cone\'s hit on every player inside it, the tank included (its own row): 30% (heroic 60%) of the '
    'reference row plus Weakened. Heroic: the mist then hangs in the same cone 5 s, 20% a second (a persistent cone, '
    'tag 738, Weakened once a player), the same copy. Copy of the resolve spell 205001 (here Nature).',
    icon=_ICON_POISON_BREATH,
)

dream_mist_fog_219714 = self_visual(
    DREAM_MIST_FOG, 'Dream Mist', FD_FOG,
    f'{_D6}, FD2 heroic: the fog that hangs in the cone (V FD_FOG, SV 7320\'s instant area kit, blue-green), cast once '
    'by the stalker 301785 at the cone\'s middle when the mist starts to linger. Visual only.',
    icon=_ICON_POISON_BREATH, school=School.NATURE,
)

# --- the stalker -----------------------------------------------------------------------------------------------------

# A plain invisible stalker at the dragon's level (the S0 stalkers' columns), no script and no heroic copy: the
# dragon's AI summons it (a summon of his, despawned by his Cleanup) and it plays the fog look once.
_STALKER = {**KIT_HELPER, 'minlevel': 19, 'maxlevel': 19, 'rank': 0, 'unit_class': 1, 'type': TYPE_NOT_SPECIFIED}

dream_mist_stalker_301785 = creature_template(DREAM_MIST_STALKER, 'Dream Mist', **_STALKER)
creature_model(DREAM_MIST_STALKER, display_id=DISPLAY_INVISIBLE_STALKER)
