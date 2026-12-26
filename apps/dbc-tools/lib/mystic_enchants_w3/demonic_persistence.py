"""
Classless enchants W3, Demonic Persistence: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md` section 5, Demonic Persistence). The spells are
`source/world/mystic_enchants_demonic_persistence.py`, the server side
`src/server/game/Entities/Player/EnchantDemonicPersistence.h` and
`src/server/scripts/Custom/custom_enchant_demonic_persistence.cpp`.

Spells 226860-226879 (`reservations.mystic_enchants_2`).

- Clause 1: a Wild Imp's critical Fel Firebolt takes 1 sec off Hand of Gul'dan's cooldown, at most once per second
  (a UnitScript sees the crit; the cut waits past a running GCD, as every enchant cooldown cut does).
- Clause 2: Incinerate and Mind Blast hits sacrifice the Wild Imp with the fewest casts left. The sacrifice deals 40%
  of spell power as Fire damage to the target (orchestrator default 4), rolls Molten Core as an Implosion does, and
  gives the main demon (the pet, if it is a demon; never the imps) 5% more damage for 15 sec, stacking up to 4 times,
  each sacrifice refreshing it. The mapping's decay clause is dropped (our imps burn out after 5 casts).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of, any_of

ENCHANT_DEMONIC_PERSISTENCE = 45
SPELL_DEMONIC_PERSISTENCE_AURA = 226860     # the slotted enchant; its proc row sees every direct spell hit
SPELL_DEMONIC_SACRIFICE = 226861            # the sacrifice's Fire hit on the target
SPELL_DEMONIC_PERSISTENCE_BUFF = 226862     # the main demon's damage stacks
ITEM_SCROLL_DEMONIC_PERSISTENCE = 79232

# The player spells the enchant names (first ranks).
HAND_OF_GULDAN = 200820         # Hand of Gul'dan, the Wild Imps' summon
INCINERATE = 29722              # Incinerate
MIND_BLAST = 8092               # Mind Blast

# Stock spells the scripts use.
FEL_FIREBOLT = 200824           # the Wild Imps' bolt

# The numbers (CASTER-MAPPING section 5; [start], first guesses for feel).
CUT_MS = 1000
CUT_LIMIT_MS = 1000             # once per second
SACRIFICE_POTENCY = 40.0
DEMON_DAMAGE_PCT_PER_STACK = 5
MAX_STACKS = 4
BUFF_DURATION_S = 15            # not in the spec: orchestrator default 4, refreshed by each sacrifice

ICON_SACRIFICE = 215            # Spell_Shadow_SummonImp
ICON_BUFF = 3174                # Ability_Warlock_DemonicEmpowerment
TEXTURE = 'Interface\\Icons\\Spell_Shadow_SummonImp'

CLAUSE_CUT_TEXT = (f"Critical strikes of your Wild Imps take {CUT_MS // 1000} sec off the cooldown of Hand of "
                   f"Gul'dan, at most once per second.")
CLAUSE_SACRIFICE_TEXT = (
    'Incinerate and Mind Blast sacrifice your Wild Imp with the fewest casts left. It deals Fire damage to the target, '
    'can trigger Molten Core as an Implosion does, and makes your demon deal '
    f'{DEMON_DAMAGE_PCT_PER_STACK}% more damage for {BUFF_DURATION_S} sec, stacking up to {MAX_STACKS} times.')

ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_DEMONIC_PERSISTENCE, name='Demonic Persistence', item=ITEM_SCROLL_DEMONIC_PERSISTENCE,
        aura=SPELL_DEMONIC_PERSISTENCE_AURA, icon=TEXTURE,
        clauses=(
            Clause(CLAUSE_CUT_TEXT, all_of(HAND_OF_GULDAN)),
            Clause(CLAUSE_SACRIFICE_TEXT, all_of(any_of(INCINERATE, MIND_BLAST), HAND_OF_GULDAN)),
        ),
    ),
)

# The enchant adds no spell the player learns, and none that counts as another.
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
