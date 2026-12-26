"""
Classless enchants W2, Solar Flare (Fire Mage x Balance; working name): ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md` section 5, Fire Mage x Balance). The spells are
`source/world/mystic_enchants_solar_flare.py`, the server side `src/server/game/Entities/Player/EnchantSolarFlare.h` and
`src/server/scripts/Custom/custom_enchant_solar_flare.cpp`.

Spells 226700-226719 (`reservations.mystic_enchants_2`).

Clause 1 feeds Hot Streak through `MysticEnchants::HotStreak::CountHit`, which keeps the talent's rule: every direct
Wrath hit counts, so a Wrath that does not crit clears Heating Up, as a Fireball that does not crit does. Clause 2 is
`MysticEnchants::SolarFlare::ApplySolarFire`, one line in `Druid::ApplyDoneDamagePctMods`.
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of

ENCHANT_SOLAR_FLARE = 34
SPELL_SOLAR_FLARE_AURA = 226700     # the enchant; clause 1: its proc row is a direct Wrath hit
ITEM_SCROLL_SOLAR_FLARE = 79224

# The player spells the enchant names (first ranks).
WRATH = 5176                    # Wrath
HOT_STREAK = 44445              # Hot Streak, the talent (Fire row 8)
STARFIRE = 2912                 # Starfire: its hits enter Solar Eclipse
ECLIPSE = 48516                 # Eclipse, the talent (Balance row 8)

ICON = 3449                     # Ability_Druid_EclipseOrange (Solar Eclipse's)
TEXTURE = 'Interface\\Icons\\Ability_Druid_EclipseOrange'

HOT_STREAK_TEXT = ('Your Wrath hits count toward Hot Streak as Fire spells do: two critical strikes in a row grant it, '
                   'and a Wrath that does not crit clears Heating Up.')
SOLAR_FIRE_TEXT = ('Solar Eclipse also raises your Fire damage by its own amount, so a Fire and Arcane spell such as '
                   'Astral Flare is raised by either Eclipse.')

ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_SOLAR_FLARE, name='Solar Flare', item=ITEM_SCROLL_SOLAR_FLARE,
        aura=SPELL_SOLAR_FLARE_AURA, icon=TEXTURE,
        clauses=(
            Clause(HOT_STREAK_TEXT, all_of(WRATH, HOT_STREAK)),
            Clause(SOLAR_FIRE_TEXT, all_of(STARFIRE, ECLIPSE)),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
