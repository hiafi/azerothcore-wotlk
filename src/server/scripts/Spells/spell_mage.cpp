/*
 * This file is part of the AzerothCore Project. See AUTHORS file for Copyright information
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful, but WITHOUT
 * ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or
 * FITNESS FOR A PARTICULAR PURPOSE. See the GNU General Public License for
 * more details.
 *
 * You should have received a copy of the GNU General Public License along
 * with this program. If not, see <http://www.gnu.org/licenses/>.
 */

#include "Cell.h"
#include "CellImpl.h"
#include "Containers.h"
#include "CreatureAI.h"
#include "CreatureScript.h"
#include "EnchantArugal.h" // Custom: classless enchants P1 (Shadow Missiles)
#include "EnchantHotHands.h" // Custom: classless enchants W1 (Hot Hands halves the Mastery bonus)
#include "EnchantHotStreak.h" // Custom: classless enchants W1 (the shared Hot Streak rule)
#include "EnchantThermalVoid.h" // Custom: classless enchants W11 (Ice Barrier over your own)
#include "GameTime.h"
#include "Generated/ShamanData.h" // Custom: gear-scaling GS5 S7 - the shared Elemental Mirror pair
#include "GridNotifiers.h"
#include "GridNotifiersImpl.h"
#include "MageMechanics.h"
#include "MysticEnchants.h" // Custom: classless-ui H4, the Evoker enchant
#include "Pet.h"
#include "Player.h"
#include "PlayerScript.h"
#include "ProcChanceCooldown.h" // Custom: gear-scaling GS2
#include "SpellAuraEffects.h"
#include "SpellHistory.h"
#include "SpellMgr.h"
#include "SpellScript.h"
#include "SpellScriptLoader.h"
#include "TemporarySummon.h"
/*
 * Scripts for spells with SPELLFAMILY_MAGE and SPELLFAMILY_GENERIC spells used by mage players.
 * Ordered alphabetically using scriptname.
 * Scriptnames of files in this file should be prefixed with "spell_mage_".
 */

enum MageSpells
{
    SPELL_MAGE_ARCANE_MISSILES_R1                = 5143,
    SPELL_MAGE_MAGIC_ABSORPTION_MANA             = 29442,
    SPELL_MAGE_BURNOUT_TRIGGER                   = 44450,
    SPELL_MAGE_IMPROVED_BLIZZARD_CHILLED         = 12486,
    SPELL_MAGE_COMBUSTION                        = 11129,
    SPELL_MAGE_COMBUSTION_PROC                   = 28682,
    SPELL_MAGE_COLD_SNAP                         = 11958,
    SPELL_MAGE_FOCUS_MAGIC_PROC                  = 54648,
    SPELL_MAGE_FROST_WARDING_R1                  = 11189,
    SPELL_MAGE_FROST_WARDING_TRIGGERED           = 57776,
    SPELL_MAGE_INCANTERS_ABSORBTION_R1           = 44394,
    SPELL_MAGE_INCANTERS_ABSORBTION_TRIGGERED    = 44413,
    SPELL_MAGE_IGNITE                            = 12654,
    SPELL_MAGE_MASTER_OF_ELEMENTS_ENERGIZE       = 29077,
    SPELL_MAGE_PERMAFROST_AURA                   = 68391,
    SPELL_MAGE_SQUIRREL_FORM                     = 32813,
    SPELL_MAGE_GIRAFFE_FORM                      = 32816,
    SPELL_MAGE_SERPENT_FORM                      = 32817,
    SPELL_MAGE_DRAGONHAWK_FORM                   = 32818,
    SPELL_MAGE_WORGEN_FORM                       = 32819,
    SPELL_MAGE_SHEEP_FORM                        = 32820,
    SPELL_MAGE_GLYPH_OF_ETERNAL_WATER            = 70937,
    SPELL_MAGE_SUMMON_WATER_ELEMENTAL_PERMANENT  = 70908,
    SPELL_MAGE_SUMMON_WATER_ELEMENTAL_TEMPORARY  = 70907,
    SPELL_MAGE_GLYPH_OF_BLAST_WAVE               = 62126,
    SPELL_MAGE_FINGERS_OF_FROST                  = 44543,
    SPELL_MAGE_FINGERS_OF_FROST_AURASTATE_AURA   = 44544,
    SPELL_MAGE_ARCANE_POTENCY_RANK_1             = 57529,
    SPELL_MAGE_ARCANE_POTENCY_RANK_2             = 57531,
    SPELL_MAGE_EMPOWERED_FIRE_PROC               = 67545,
    SPELL_MAGE_T10_2P_BONUS                      = 70752,
    SPELL_MAGE_T10_2P_BONUS_EFFECT               = 70753,
    SPELL_MAGE_T8_4P_BONUS                       = 64869,
    SPELL_MAGE_HOT_STREAK_PROC                   = 48108,
    SPELL_MAGE_HEATING_UP                        = 200044,
    SPELL_MAGE_CHILLED_R1                        = 12484,
    SPELL_MAGE_CHILLED_R2                        = 12485,
    SPELL_MAGE_CHILLED_R3                        = 12486,
    SPELL_MAGE_MANA_SURGE                        = 37445,
    SPELL_MAGE_FROST_NOVA                        = 122,
    SPELL_MAGE_LIVING_BOMB_R1                    = 44457,
    SPELL_MAGE_MISSILE_BARRAGE_PROC              = 44401,

    // Frost Mage rework (docs/frost-mage-redesign.md) - new spells, reserved block 200000-209999
    // (apps/dbc-tools/source/ids.yaml). See docs/frost-mage-implementation-plan.md.
    SPELL_MAGE_ICICLES                           = 200001,
    SPELL_MAGE_GLACIAL_SPIKE                     = 200002,
    SPELL_MAGE_SHATTERING_COLD                   = 200003,
    SPELL_MAGE_FLURRY                            = 200004,
    // Internal - one of Flurry's 3 sequential bolts (see spell_mage_flurry::FireBolts below).
    SPELL_MAGE_FLURRY_BOLT                       = 200037,
    SPELL_MAGE_REFRESHMENT                       = 200006,
    SPELL_MAGE_FROZEN_ORB                        = 200007,
    SPELL_MAGE_FROZEN_ORB_PULSE                  = 200008,
    // No longer cast by anything (see the Frozen Orb header comment near npc_mage_frozen_orb) -
    // kept only because the row itself is still present in spell_dbc.
    SPELL_MAGE_FROZEN_ORB_PERIODIC               = 200009,
    SPELL_MAGE_BITING_COLD_R3                    = 200012,
    SPELL_MAGE_BITING_COLD_BITE                  = 200013,
    SPELL_MAGE_GLACIAL_SPIKE_SHATTER             = 200014,
    // No longer cast by anything (see the Glacial Spike header comment near
    // spell_mage_glacial_spike) - the converging-icicles visual moved into 200002's own CastKit
    // (plays for the full 2.5s cast bar instead of two post-cast cosmetic hops), so these two
    // legs of the old 3-stage ramp are unused. Kept only because the rows are still present in
    // spell_dbc.
    SPELL_MAGE_GLACIAL_SPIKE_WINDUP_1            = 200025,
    SPELL_MAGE_GLACIAL_SPIKE_WINDUP_2            = 200026,
    SPELL_MAGE_GLACIAL_SPIKE_IMPACT              = 200027,
    // Cluster C (docs/frost-mage-talent-tree-content-handoff.md) - Permafrost, Frozen Core,
    // Improved Cone of Cold, Shattered Barrier, Empowering Frostbolt capstones/support spells.
    SPELL_MAGE_PERMAFROST_STACK                  = 200015,
    SPELL_MAGE_FROZEN_CORE_BUFF_R1                = 200016,
    SPELL_MAGE_FROZEN_CORE_BUFF_R2                = 200017,
    SPELL_MAGE_FROZEN_CORE_BUFF_R3                = 200018,
    SPELL_MAGE_FROZEN_CORE_PIERCE                 = 200019,
    SPELL_MAGE_IMPROVED_CONE_OF_COLD_BUFF         = 200020,
    SPELL_MAGE_SHATTERED_BARRIER_SLOW             = 200021,
    SPELL_MAGE_SHATTERED_BARRIER_HASTE            = 200022,
    SPELL_MAGE_EMPOWERING_FROSTBOLT_R1             = 200023,
    SPELL_MAGE_EMPOWERING_FROSTBOLT_R2             = 200024,
    // Not new spells - naming existing stock IDs this pass's scripts need by name.
    SPELL_MAGE_ICE_LANCE                          = 30455,
    SPELL_MAGE_ICE_BARRIER                        = 11426,
    SPELL_MAGE_FROZEN_CORE_R3                     = 31669,
    SPELL_MAGE_ENDURING_WINTER_R3                 = 44561, // Custom: gear-scaling GS5 S8
    SPELL_MAGE_WATER_ELEMENTAL_FREEZE             = 33395,
    // Not a new spell - naming the existing "Fingers of Frost" charge buff (already scripted
    // below as spell_mage_fingers_of_frost) for use by the frozen-state helpers.
    SPELL_MAGE_FINGERS_OF_FROST_CHARGES          = 74396,

    // Arcane Mage rework (docs/arcane-mage-rework-design.md) - new spells, reserved block
    // 200000-209999 (apps/dbc-tools/source/ids.yaml).
    SPELL_MAGE_BRILLIANCE_AURA                   = 200067,
    SPELL_MAGE_ARCANE_WARD                       = 200068,
    SPELL_MAGE_MASS_INVISIBILITY                 = 200069,
    SPELL_MAGE_TIME_WARP                         = 200070,
    // Not new spells - naming existing stock IDs this pass's scripts need by name. Plain
    // Invisibility, cast on each ally by spell_mage_mass_invisibility below.
    SPELL_MAGE_INVISIBILITY                      = 66,
    // Bloodlust/Heroism's own lockout debuffs (spell_shaman.cpp: SPELL_SHAMAN_SATED /
    // SPELL_SHAMAN_EXHAUSTION) - reused as-is rather than minting Time Warp its own pair, so
    // Time Warp and Bloodlust/Heroism share one shared lockout automatically (see
    // spell_mage_time_warp's own comment).
    SPELL_MAGE_TIME_WARP_SATED                   = 57724,
    SPELL_MAGE_TIME_WARP_EXHAUSTION              = 57723,

    // Phase 3 (Deferred to Phase 3 list) - real stock IDs the new talent-clause scripts below need
    // by name. Keep in sync with MageMechanics.cpp's own SPELL_ARCANE_BLAST_STACKS /
    // SPELL_ARCANE_POWER if either changes.
    SPELL_MAGE_ARCANE_BLAST_STACKS               = 36032,
    SPELL_MAGE_ARCANE_POWER                      = 12042,
    SPELL_MAGE_BLINK                             = 1953,
    SPELL_MAGE_COUNTERSPELL                      = 2139,

    // Phase 3 Batch B - new spells, reserved block 200000-209999.
    SPELL_MAGE_SPELL_POWER_SURGE                 = 200080,
    SPELL_MAGE_IMPROVED_BLINK_BUFF               = 200081,
    SPELL_MAGE_ARCANE_SHIELDING_BUFF_R1          = 200082,
    SPELL_MAGE_ARCANE_SHIELDING_BUFF_R2          = 200083,
    SPELL_MAGE_IMPROVED_COUNTERSPELL_SILENCE     = 200084,

    // Phase 3 Batch C - real stock IDs the new scripts need by name, plus new spells (reserved
    // block 200000-209999).
    SPELL_MAGE_SPELLSTEAL                        = 30449,
    SPELL_MAGE_REPLENISHMENT                     = 57669,
    SPELL_MAGE_ARCANE_MASTERY                    = 200085,
    SPELL_MAGE_INCANTERS_ABSORPTION_SHIELD       = 200086,
    SPELL_MAGE_SPELLBLADE_MANA                   = 200087,

    // Phase 3 Batch D - real stock IDs the new scripts need by name, plus new spells (reserved
    // block 200000-209999).
    SPELL_MAGE_SLOW                              = 31589,
    SPELL_MAGE_EVOCATION                         = 12051,
    SPELL_MAGE_NETHERWIND_PRESENCE_R1            = 200088,
    SPELL_MAGE_NETHERWIND_PRESENCE_R2            = 200089,
    SPELL_MAGE_NETHERWIND_PRESENCE_R3            = 200090,
    SPELL_MAGE_NETHERWIND_PRESENCE_ICD           = 200091,
    SPELL_MAGE_ARCANE_OVERLOAD                   = 200079,
    SPELL_MAGE_ARCANE_OVERLOAD_DAMAGE            = 200092,
    SPELL_MAGE_ARCANE_OVERLOAD_BUFF              = 200093,
    SPELL_MAGE_NETHERWIND_PRESENCE_CAPSTONE      = 200094,

    // Fire Mage rework (docs/reworks/fire-mage-rework.md) Phase 1 - new spells, reserved block
    // 200000-209999. Keep in sync with MageMechanics.cpp's own SPELL_IGNITE_TICK / SPELL_KINDLING.
    SPELL_MAGE_METEOR                            = 200095,
    SPELL_MAGE_METEOR_IMPACT                     = 200096,
    SPELL_MAGE_KINDLING                          = 200097,
    SPELL_MAGE_IGNITE_TICK                       = 200098,

    // Phase 3 - new spells, reserved block 200000-209999.
    SPELL_MAGE_FLAME_THROWING_LOCKOUT            = 200112,
    SPELL_MAGE_BLAZING_SPEED_ESCAPE              = 200113,
    SPELL_MAGE_BLAZING_SPEED_ESCAPE_ICD          = 200114,
    SPELL_MAGE_BURNOUT_DAMAGE_BUFF               = 200115,
    SPELL_MAGE_BURNOUT_EXPLOSION                 = 200116,
    SPELL_MAGE_BURNOUT_EXPLOSION_ICD             = 200117,
    SPELL_MAGE_FANNED_FLAMES_READY               = 200118,
    SPELL_MAGE_FANNED_FLAMES_ICD                 = 200120,
    SPELL_MAGE_FLASHPOINT_DAMAGE                 = 200119,

    // 2026-09-16 tree review - new spells, reserved block 200000-209999.
    SPELL_MAGE_SCORCHED_EARTH_VULN                = 200123,
    SPELL_MAGE_STOKING_THE_FIRE_R1                = 200124,
    SPELL_MAGE_STOKING_THE_FIRE_R2                = 200125,
    SPELL_MAGE_STOKING_THE_FIRE_R3                = 200126,
    SPELL_MAGE_STOKING_THE_FIRE_BUFF_R1           = 200127,
    SPELL_MAGE_STOKING_THE_FIRE_BUFF_R2           = 200128,
    SPELL_MAGE_STOKING_THE_FIRE_BUFF_R3           = 200129,

    // Phase 3 - real stock/talent-rank IDs the new scripts need by name.
    SPELL_MAGE_SCORCH                            = 2948,
    SPELL_MAGE_FLAMESTRIKE                       = 2120,
    SPELL_MAGE_FIREBALL                          = 133,
    SPELL_MAGE_FLAME_THROWING_R2                 = 12353,
    SPELL_MAGE_FLASHPOINT                        = 200111,
    SPELL_MAGE_PYROBLAST                          = 11366,
    SPELL_MAGE_DRAGONS_BREATH                    = 31661,
    SPELL_MAGE_FIRESTARTER_BUFF                  = 54741,
    SPELL_MAGE_HOT_STREAK_R1                     = 44445,
    SPELL_MAGE_CLEARCASTING                      = 12536,

    // Custom: gear-scaling GS5 M1 (2026-11-28): Mastery hooks are capstone-only, gated on these final ranks.
    SPELL_MAGE_HOT_STREAK_R3                     = 44448,
    SPELL_MAGE_ARCANE_CONCENTRATION_R3           = 200076,
    SPELL_MAGE_MISSILE_BARRAGE_R3                = 54488,

    // Custom: GS5 P2 (2026-11-29): a Fireball that consumes Brain Freeze's Fireball! deals the rank's EFFECT_1 % more.
    SPELL_MAGE_FIREBALL_PROC                     = 57761,
    SPELL_MAGE_BRAIN_FREEZE_R1                   = 44546,
    SPELL_MAGE_BRAIN_FREEZE_R2                   = 44548,
    SPELL_MAGE_BRAIN_FREEZE_R3                   = 44549,

    // Custom: GS5 S14 (2026-12-01, user ruling Arcane A) - Arcane Potency rank 2's Capstone Bonus, Arcane Echo.
    SPELL_MAGE_ARCANE_POTENCY_TALENT_R2          = 31572,
    SPELL_MAGE_ARCANE_ECHO                       = 205103
};

// Fire Mage rework sec 2 - Meteor "lands at the target location after 3 sec".
constexpr Milliseconds METEOR_IMPACT_DELAY = 3s;
// Custom: gear-scaling GS5 S12.
// Gear-scaling GS5 S12 (2026-12-01, user ruling Arcane) - Arcane Concentration rank 3's Capstone Bonus: Arcane
// Overload's damage is increased by this % of Mastery (the tooltip states "150% of your Mastery"; 150 -> 500 in
// GS5 S13, back to 150 in GS5 S14, user ruling Arcane A + C: the growth moved to the Arcane Echo capstone and the
// 175% Clearcasting / Missile Barrage clause).
constexpr float ARCANE_OVERLOAD_MASTERY_PCT = 150.0f;
// Custom: gear-scaling GS5 S14.
// Gear-scaling GS5 S14 (2026-12-01, user ruling Arcane A) - Arcane Potency rank 2's Capstone Bonus: an Arcane Blast
// critical strike has this % chance (x Proc Chance) to echo for ARCANE_ECHO_DAMAGE_PCT % of its damage.
constexpr float ARCANE_ECHO_CHANCE_PCT = 30.0f;
constexpr uint32 ARCANE_ECHO_DAMAGE_PCT = 50;
// How high above the impact point the falling-meteor visual
// creature (NPC_MAGE_METEOR_MISSILE) spawns - purely cosmetic, chosen only so its fall (timed to
// take exactly METEOR_IMPACT_DELAY - see npc_mage_meteor_missile) reads as "dropping from the sky"
// without spawning inside nearby terrain/geometry at typical outdoor combat heights.
constexpr float METEOR_MISSILE_FALL_HEIGHT = 40.0f;

enum FrostMageReworkCreatures
{
    NPC_MAGE_FROZEN_ORB = 300001
};

enum FireMageReworkCreatures
{
    // Fire Mage rework sec 2 - Meteor's falling-meteor visual (docs/reworks/fire-mage-rework.md).
    // Purely cosmetic - see npc_mage_meteor_missile below - carries no damage/aura of its own.
    NPC_MAGE_METEOR_MISSILE = 300002
};

enum MageSpellIcons
{
    MAGE_ICON_MAGIC_ABSORPTION                   = 459,
    MAGE_ICON_CLEARCASTING                       = 212,
    MAGE_ICON_PRESENCE_OF_MIND                   = 139,
    MAGE_ICON_LIVING_BOMB                        = 3000,

    // Arcane Mage rework, Phase 3 Batch B - marker-aura-by-icon idiom, each icon reused from the
    // talent's own real SpellIconID (apps/dbc-tools/source/spells/mage_talents.csv).
    MAGE_ICON_SPELL_POWER                        = 2281,
    MAGE_ICON_IMPROVED_BLINK                     = 1499,
    MAGE_ICON_IMPROVED_COUNTERSPELL              = 17,
    MAGE_ICON_ARCANE_SHIELDING                   = 209,

    // Phase 3 Batch C.
    MAGE_ICON_INCANTERS_ABSORPTION                = 2941,

    // Phase 3 Batch D.
    MAGE_ICON_NETHERWIND_PRESENCE                 = 2943,

    // Fire Mage rework (docs/reworks/fire-mage-rework.md) Phase 3 - marker-aura-by-icon idiom,
    // each icon reused from the talent's own real SpellIconID (apps/dbc-tools mage_trigger_spells.py).
    MAGE_ICON_IMPACT_CRATER                       = 1137,
    MAGE_ICON_TINDERBOX                           = 3170,
    MAGE_ICON_FANNED_FLAMES                       = 3173,
    MAGE_ICON_PYROMANIAC                          = 2128,
    MAGE_ICON_EMPOWERED_FIRE                      = 185,
    MAGE_ICON_BURNOUT                             = 2998,
    MAGE_ICON_BLAZING_SPEED                       = 2127,
    MAGE_ICON_HOT_STREAK                           = 2999,
    // talent-tooltip-audit, 2026-09-17: was 1899, swapped to Spell_Shaman_StormEarthFire (3063) in
    // apps/dbc-tools - keep this in sync with Scorched Earth's spell_icon_id, the lookup below reads it.
    MAGE_ICON_SCORCHED_EARTH                       = 3063
};

namespace
{
    // S22: a mage script that rolls its own chance multiplies it by the player's Proc Chance (Systems.md section 5),
    // capped at 100. A pet or totem caster rolls its owner's.
    float GetMageProcChanceMultiplier(Unit const* caster)
    {
        Player const* player = caster ? caster->GetSpellModOwner() : nullptr;
        return player ? 1.0f + player->GetProcChancePercentage() / 100.0f : 1.0f;
    }

    bool RollMageProcChance(Unit const* caster, float chancePct)
    {
        return roll_chance_f(std::min(chancePct * GetMageProcChanceMultiplier(caster), 100.0f));
    }

    // S22 (user ruling 7): the Fingers of Frost proc as the scripts roll it - the known talent rank's eff0 chance
    // (12/24%) x `chanceScale` x Proc Chance. Frozen Orb's pulses roll at scale 1, Blizzard's ticks at 0.5; the
    // talent's own spell_proc row rolls the Frostbolt / Frostfire Bolt / Cone of Cold casts. A success grants the
    // charges (74396, the same grant Frozen Orb's cast makes). Ice Lance never reaches any of these rolls.
    bool TryGrantFingersOfFrost(Unit* mage, float chanceScale)
    {
        AuraEffect const* talent = mage ? mage->GetAuraEffectOfRankedSpell(SPELL_MAGE_FINGERS_OF_FROST, EFFECT_0) :
            nullptr;
        if (!talent || !RollMageProcChance(mage, float(talent->GetAmount()) * chanceScale))
            return false;

        mage->CastSpell(mage, SPELL_MAGE_FINGERS_OF_FROST_CHARGES, true);
        return true;
    }

    // Blizzard rolls Fingers of Frost on each tick at half the talent's chance (an explicit exception to "a cast
    // rolls once", like Frozen Orb's pulses).
    constexpr float FINGERS_OF_FROST_BLIZZARD_SCALE = 0.5f;
}

/*
 * Frost Mage rework (docs/frost-mage-redesign.md, docs/frost-mage-implementation-plan.md).
 * Phase 1, first slice: the shared frozen-state check, Icicles, Glacial Spike, and Flurry.
 * Frozen Orb, Deep Freeze's conversion, the talent-row auras, and the rest of Phase 1 are not
 * part of this slice - see the implementation plan's "Suggested starting order".
 */

namespace FrostMageRework
{
    // A real freeze/root/stun Frost effect (Frost Nova, Deep Freeze's stun, Water Elemental's
    // Freeze) sets AURA_STATE_FROZEN globally: SharedDefines.h's PER_CASTER_AURA_STATE_MASK does
    // *not* include AURA_STATE_FROZEN (only AURA_STATE_CONFLAGRATE / AURA_STATE_DEADLY_POISON
    // are per-caster), so it benefits any caster once present - correct here, since anyone can
    // Shatter a target someone else froze.
    bool HasRealFreeze(Unit const* target)
    {
        return target && target->HasAuraState(AURA_STATE_FROZEN);
    }

    // Shattering Cold is caster-scoped by design ("Only the caster who applied it benefits"), so
    // - unlike the real-freeze case above - it's checked by caster GUID rather than the global
    // aura-state flag.
    bool HasShatteringCold(Unit const* target, ObjectGuid casterGuid)
    {
        return target && target->HasAura(SPELL_MAGE_SHATTERING_COLD, casterGuid);
    }

    // Fingers of Frost ("Your spells and abilities treat the target as if it were Frozen") is a
    // personal charge buff: it's the *caster* who needs the charge, not the target.
    bool HasFingersOfFrostCharge(Unit const* caster)
    {
        return caster && caster->HasAura(SPELL_MAGE_FINGERS_OF_FROST_CHARGES);
    }

    // The unified "frozen" check from the redesign's Interaction Rules section: a real freeze, a
    // Fingers of Frost charge, or Shattering Cold - the *only* thing "frozen" ever means in this
    // rework. Every frozen-state check in the codebase goes through this definition, either via
    // this wrapper or by calling Mage::IsFrozenTarget directly (Ice Lance's triple damage and
    // Permafrost in MageMechanics.cpp, Shatter's crit bonus in Unit.cpp, Frozen Core's capstone
    // below) - none of them fall back to the engine's native AURA_STATE_FROZEN alone. Delegates to
    // Mage::IsFrozenTarget (MageMechanics.h, core) rather than reimplementing - that's the
    // canonical copy now; kept as a thin wrapper
    // here (rather than switching every caller in this file to Mage::IsFrozenTarget directly) so
    // this namespace's existing call sites don't need to change.
    bool IsFrozenFor(Unit const* target, Unit const* caster)
    {
        return Mage::IsFrozenTarget(caster, target);
    }

    // Consumes one Fingers of Frost charge from `caster`, but only if Fingers of Frost was the
    // *sole* reason the target counted as frozen - docs/frost-mage-redesign.md: Glacial Spike
    // "Consumes a Fingers of Frost charge if one is available and the target is not otherwise
    // frozen"; Fingers of Frost's own entry has the same "Shattering Cold guard".
    void ConsumeFingersOfFrostIfSoleSource(Unit* caster, Unit const* target)
    {
        if (!caster || HasRealFreeze(target) || HasShatteringCold(target, caster->GetGUID()))
            return;

        if (Aura* fof = caster->GetAura(SPELL_MAGE_FINGERS_OF_FROST_CHARGES))
            fof->DropCharge();
    }
}

namespace
{
    // Shared by the three Icicle-granting scripts below (Frostbolt/Frostfire Bolt casts,
    // every 4th Blizzard pulse) - docs/frost-mage-redesign.md sec 1 (Icicles): "Generation is
    // enabled only when the Glacial Spike talent is learned."
    void GrantIcicleIfGlacialSpikeKnown(Unit* caster)
    {
        Player* player = caster ? caster->ToPlayer() : nullptr;
        if (player && player->HasSpell(SPELL_MAGE_GLACIAL_SPIKE))
            player->CastSpell(player, SPELL_MAGE_ICICLES, true);
    }
}

// 116 - Frostbolt
// Custom: gear-scaling GS5 S8.
// Also carries the Enduring Winter capstone (44561, rank 3): "While your Water Elemental is active, each Frostbolt
// you cast extends its duration by 2 sec." GS5 S8 (2026-12-01) moved it here from the talent aura's proc: that proc
// shares the -44557 spell_proc row's 6 s Replenishment cooldown, and it moved the TempSummon timer, which a Pet never
// reads (Pet::Update counts down m_duration), so the elemental always left at its base duration.
class spell_mage_frostbolt_icicles : public SpellScript
{
    PrepareSpellScript(spell_mage_frostbolt_icicles);

    static constexpr Milliseconds ENDURING_WINTER_EXTEND = 2s;

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_MAGE_ICICLES, SPELL_MAGE_GLACIAL_SPIKE, SPELL_MAGE_ENDURING_WINTER_R3 });
    }

    void GrantIcicle()
    {
        GrantIcicleIfGlacialSpikeKnown(GetCaster());
    }

    void ExtendWaterElemental()
    {
        Player* caster = GetCaster() ? GetCaster()->ToPlayer() : nullptr;
        if (!caster || !caster->HasAura(SPELL_MAGE_ENDURING_WINTER_R3))
            return;

        // The permanent (Glyph of Eternal Water) elemental has no duration to extend.
        Pet* pet = caster->GetPet();
        if (!pet || pet->GetEntry() != NPC_WATER_ELEMENTAL_TEMP || pet->GetDuration() <= 0ms)
            return;

        pet->SetDuration(pet->GetDuration() + ENDURING_WINTER_EXTEND);
    }

    void Register() override
    {
        AfterCast += SpellCastFn(spell_mage_frostbolt_icicles::GrantIcicle);
        AfterCast += SpellCastFn(spell_mage_frostbolt_icicles::ExtendWaterElemental); // Custom: gear-scaling GS5 S8
    }
};

// 44614 - Frostfire Bolt
class spell_mage_frostfire_bolt_icicles : public SpellScript
{
    PrepareSpellScript(spell_mage_frostfire_bolt_icicles);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_MAGE_ICICLES, SPELL_MAGE_GLACIAL_SPIKE });
    }

    void GrantIcicle()
    {
        GrantIcicleIfGlacialSpikeKnown(GetCaster());
    }

    void Register() override
    {
        AfterCast += SpellCastFn(spell_mage_frostfire_bolt_icicles::GrantIcicle);
    }
};

// 10 - Blizzard
class spell_mage_blizzard_icicles : public AuraScript
{
    PrepareAuraScript(spell_mage_blizzard_icicles);

    uint8 _pulseCount = 0;

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_MAGE_ICICLES, SPELL_MAGE_GLACIAL_SPIKE });
    }

    void CountPulse(AuraEffect const* /*aurEff*/)
    {
        // S22: one Fingers of Frost roll per tick (not per target hit), at half the talent's chance. A Blizzard
        // channelled out of combat rolls nothing.
        Unit* caster = GetCaster();
        if (caster && caster->IsInCombat())
            TryGrantFingersOfFrost(caster, FINGERS_OF_FROST_BLIZZARD_SCALE);

        if (++_pulseCount < 4)
            return;

        _pulseCount = 0;
        GrantIcicleIfGlacialSpikeKnown(caster);
    }

    void Register() override
    {
        OnEffectPeriodic += AuraEffectPeriodicFn(spell_mage_blizzard_icicles::CountPulse, EFFECT_1, SPELL_AURA_PERIODIC_TRIGGER_SPELL);
    }
};

// 200002 - Glacial Spike
// The button/cast-bar spell (2.5s cast). Effect1 is a no-op DUMMY with Speed removed - it deals no
// damage and travels nowhere itself; it only gates the cast (CheckIcicles) and, on hit (instant,
// since it no longer travels), immediately casts the real damage-dealing leg,
// SPELL_MAGE_GLACIAL_SPIKE_IMPACT - see spell_mage_glacial_spike_impact below for icicle/
// Fingers-of-Frost consumption and the Arctic Winds shatter-cleave, both handled there since
// that's the stage that represents the spell actually landing.
//
// The "icicles converging" visual (previously a 2-stage, ~800ms post-cast cosmetic ramp fired via
// SPELL_MAGE_GLACIAL_SPIKE_WINDUP_1/_2 - see those enum entries' comment) now instead plays as a
// WorldEffect on 200002's own CastKit (patch_mage_vfx_models.py's KIT_GLACIALSPIKE_CAST), so it
// runs for the full visible 2.5s cast bar instead of after it - the icicles visibly build up while
// the player is casting, and the spike launches the instant the cast bar finishes.
class spell_mage_glacial_spike : public SpellScript
{
    PrepareSpellScript(spell_mage_glacial_spike);

    static constexpr uint8 REQUIRED_ICICLES = 5;

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_MAGE_ICICLES, SPELL_MAGE_GLACIAL_SPIKE_IMPACT });
    }

    SpellCastResult CheckIcicles()
    {
        Aura* icicles = GetCaster()->GetAura(SPELL_MAGE_ICICLES);
        if (!icicles || icicles->GetStackAmount() < REQUIRED_ICICLES)
            return SPELL_FAILED_NO_COMBO_POINTS;

        return SPELL_CAST_OK;
    }

    void LaunchImpact()
    {
        Unit* caster = GetCaster();
        Unit* target = GetHitUnit();
        if (!caster || !target)
            return;

        caster->CastSpell(target, SPELL_MAGE_GLACIAL_SPIKE_IMPACT, true);
    }

    void Register() override
    {
        OnCheckCast += SpellCheckCastFn(spell_mage_glacial_spike::CheckIcicles);
        OnHit += SpellHitFn(spell_mage_glacial_spike::LaunchImpact);
    }
};

// 200027 - Glacial Spike (Impact)
// The real damage-dealing leg of the 3-stage ramp above - a plain single-target Frost nuke at the
// real target, the same shape 200002 itself used to have before the ramp redesign. Icicle/
// Fingers-of-Frost consumption and the Arctic Winds shatter-cleave both moved here, since this is
// the stage that represents the spell actually landing.
class spell_mage_glacial_spike_impact : public SpellScript
{
    PrepareSpellScript(spell_mage_glacial_spike_impact);

    static constexpr uint8 MAX_SHATTER_TARGETS = 5;
    static constexpr float SHATTER_RADIUS = 8.0f;

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_MAGE_ICICLES, SPELL_MAGE_SHATTERING_COLD, SPELL_MAGE_FINGERS_OF_FROST_CHARGES, SPELL_MAGE_GLACIAL_SPIKE_SHATTER });
    }

    void ConsumeIciclesAndFrostCharge()
    {
        Unit* caster = GetCaster();
        Unit* target = GetHitUnit();
        if (!target)
            return;

        caster->RemoveAurasDueToSpell(SPELL_MAGE_ICICLES);
        FrostMageRework::ConsumeFingersOfFrostIfSoleSource(caster, target);

        // Arctic Winds capstone (docs/frost-mage-redesign.md sec 4 Row 9 / sec 1 Glacial Spike,
        // rank 3 only) - "the spike shatters on impact, striking up to 5 additional enemies within
        // 8 yards." Icon 2131 is Arctic Winds' own (mage_talents.csv), EFFECT_2 only present on its
        // rank-3 spell - same "top-rank-only dummy marker" idiom as Frostbite/Ice Shards. The
        // shattered hit deals its own independent damage (SPELL_MAGE_GLACIAL_SPIKE_SHATTER, same
        // 1500 base + 1.2 SP coeff as Glacial Spike itself) rather than re-triggering Glacial Spike
        // proper, which would re-run icicle/Fingers-of-Frost consumption per additional target.
        if (!caster->GetAuraEffect(SPELL_AURA_DUMMY, SPELLFAMILY_MAGE, 2131, EFFECT_2))
            return;

        std::list<Unit*> nearby;
        Acore::AnyUnfriendlyUnitInObjectRangeCheck check(target, caster, SHATTER_RADIUS);
        Acore::UnitListSearcher<Acore::AnyUnfriendlyUnitInObjectRangeCheck> searcher(target, nearby, check);
        Cell::VisitObjects(target, searcher, SHATTER_RADIUS);
        nearby.remove(target);
        if (nearby.empty())
            return;

        Acore::Containers::RandomResize(nearby, MAX_SHATTER_TARGETS);

        for (Unit* shatterTarget : nearby)
            caster->CastSpell(shatterTarget, SPELL_MAGE_GLACIAL_SPIKE_SHATTER, true);
    }

    void Register() override
    {
        OnHit += SpellHitFn(spell_mage_glacial_spike_impact::ConsumeIciclesAndFrostCharge);
    }
};

// 200001 - Icicles
// No fixed duration (see the CSV row's notes) - cleared here on combat-leave; consumption on
// Glacial Spike impact is handled above in spell_mage_glacial_spike_impact.
class FrostMageIcicleCombatReset : public PlayerScript
{
public:
    FrostMageIcicleCombatReset() : PlayerScript("FrostMageIcicleCombatReset", { PLAYERHOOK_ON_PLAYER_LEAVE_COMBAT }) { }

    void OnPlayerLeaveCombat(Player* player) override
    {
        player->RemoveAurasDueToSpell(SPELL_MAGE_ICICLES);
    }
};

// 200004 - Flurry
// The button spell - no damage/travel of its own (effect1 is a no-op DUMMY). On hit (instant),
// fires 3 separate SPELL_MAGE_FLURRY_BOLT casts at the real target, 0.2s apart, so the missile
// visual plays as a genuine burst of 3 sequential bolts instead of one bolt carrying 3x damage
// (previously 3 simultaneous SCHOOL_DAMAGE effects on this same entry - see 200037's notes for
// why the damage/bonus math moved to a separate triggered spell). Target is carried across the
// ~400ms sequence by GUID + ObjectAccessor (re-resolved and alive-checked per bolt), same pattern
// Glacial Spike's old ramp used for the same reason - a raw Unit* isn't safe to hold across a
// delayed event.
class spell_mage_flurry : public SpellScript
{
    PrepareSpellScript(spell_mage_flurry);

    static constexpr uint8 BOLT_COUNT = 3;
    static constexpr uint32 BOLT_INTERVAL_MS = 200;

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_MAGE_FLURRY_BOLT, SPELL_MAGE_SHATTERING_COLD });
    }

    void FireBolts()
    {
        Unit* caster = GetCaster();
        Unit* target = GetHitUnit();
        if (!caster || !target)
            return;

        ObjectGuid const targetGuid = target->GetGUID();
        caster->CastSpell(target, SPELL_MAGE_FLURRY_BOLT, true);

        for (uint8 bolt = 1; bolt < BOLT_COUNT; ++bolt)
        {
            bool const isLastBolt = (bolt == BOLT_COUNT - 1);
            caster->m_Events.AddEventAtOffset([caster, targetGuid, isLastBolt]()
            {
                Unit* target = ObjectAccessor::GetUnit(*caster, targetGuid);
                if (!target || !target->IsAlive())
                    return;

                caster->CastSpell(target, SPELL_MAGE_FLURRY_BOLT, true);
                // Applied once, right after the last bolt is cast (not from 200037 itself) -
                // best-effort preservation of "Flurry's own bolts do not benefit from Shattering
                // Cold" (see 200037's notes for why this is cast-order, not hit-order, and why
                // that's fine today).
                if (isLastBolt)
                    caster->CastSpell(target, SPELL_MAGE_SHATTERING_COLD, true);
            }, Milliseconds(bolt * BOLT_INTERVAL_MS));
        }
    }

    void Register() override
    {
        OnHit += SpellHitFn(spell_mage_flurry::FireBolts);
    }
};

// 200012 - Biting Cold (rank 3 capstone only; ranks 1-2 are a plain SPELL_AURA_DUMMY read
// straight out of Unit::SpellDamageBonusDone, no script needed for those).
// docs/frost-mage-redesign.md sec 4 Row 2: "Dealing direct Frost damage to a chilled enemy has a
// 15% chance to bite into a nearby enemy within 8 yards, dealing Frost damage and chilling them.
// Cannot occur more than once every 6 sec."
class spell_mage_biting_cold : public AuraScript
{
    PrepareAuraScript(spell_mage_biting_cold);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_MAGE_BITING_COLD_BITE });
    }

    // The native ProcChance/ProcTypeMask/AttributesEx3 (copied from Brain Freeze, see
    // mage_talents.csv notes on 200012) already gate this to direct Frost/spell damage the mage
    // deals; the only thing left to check here is "was the struck target already chilled".
    bool CheckProc(ProcEventInfo& eventInfo)
    {
        Unit* target = eventInfo.GetProcTarget();
        return target && target->HasAuraWithMechanic(1ULL << MECHANIC_SNARE);
    }

    void HandleProc(AuraEffect const* aurEff, ProcEventInfo& eventInfo)
    {
        PreventDefaultAction();

        std::chrono::steady_clock::time_point now = Acore::Time::SteadyNow(); // Custom: sim clock aware (mod-dpssim)
        if (_cooldownEnd > now)
            return;

        Unit* caster = GetTarget();
        Unit* target = eventInfo.GetProcTarget();
        if (!caster || !target)
            return;

        // Search near the struck target (not the caster) for another enemy within 8 yards.
        std::list<Unit*> nearby;
        Acore::AnyUnfriendlyUnitInObjectRangeCheck check(target, caster, 8.0f);
        Acore::UnitListSearcher<Acore::AnyUnfriendlyUnitInObjectRangeCheck> searcher(target, nearby, check);
        Cell::VisitObjects(target, searcher, 8.0f);
        nearby.remove(target);
        if (nearby.empty())
            return;

        _cooldownEnd = now + std::chrono::seconds(6);

        Unit* biteTarget = Acore::Containers::SelectRandomContainerElement(nearby);
        caster->CastSpell(biteTarget, SPELL_MAGE_BITING_COLD_BITE, true, nullptr, aurEff);
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_mage_biting_cold::CheckProc);
        OnEffectProc += AuraEffectProcFn(spell_mage_biting_cold::HandleProc, EFFECT_1, SPELL_AURA_PROC_TRIGGER_SPELL);
    }

private:
    std::chrono::steady_clock::time_point _cooldownEnd = std::chrono::steady_clock::time_point::min();
};

// 11071, 12496, 12497 - Frostbite (docs/frost-mage-redesign.md sec 4 Row 1)
// "Dealing direct Frost damage has a 5/10/15% chance to freeze the target for 5 sec. The freeze
// breaks on damage." Freezing and breaking on damage both come for free from native data on the
// triggered spell (12494): its Frost-school MOD_ROOT effect already satisfies
// SpellInfo::GetAuraState's generic "Frost school + stun/root effect -> AURA_STATE_FROZEN" check
// (SpellInfo.cpp), the same mechanism Frost Nova's own root relies on, so Shatter/Ice Lance/Deep
// Freeze's usability gate all recognize it with no extra wiring; its AuraInterruptFlags now
// includes AURA_INTERRUPT_FLAG_TAKE_DAMAGE (same flag Polymorph uses), so it breaks on any damage
// natively too. The only thing left to check here is that the damage which procced this was
// actually Frost school - the pulled data's EffectSpellClassMask scoped the old ADD_TARGET_TRIGGER
// version to a handful of named "chill" spells (and, being a classmask, could never reach a
// no-SpellFamilyFlags scripted trigger spell like Frozen Orb - same reachability hole as Chilled to
// the Bone's), so the effect was converted to a plain SPELL_AURA_PROC_TRIGGER_SPELL (no classmask)
// and the school check moved here, matching Biting Cold/Brain Freeze's existing "school check in
// CheckProc" idiom instead.
class spell_mage_frostbite : public AuraScript
{
    PrepareAuraScript(spell_mage_frostbite);

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        SpellInfo const* spellInfo = eventInfo.GetSpellInfo();
        return spellInfo && (spellInfo->GetSchoolMask() & SPELL_SCHOOL_MASK_FROST) != 0;
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_mage_frostbite::CheckProc);
    }
};

// 200006 - Refreshment (Conjure Refreshment's item, 43518 "Conjured Mana Pie")
// docs/frost-mage-redesign.md sec 2: "Restores 100% of max health and 100% of max mana over
// 30 sec." Built on the real native Food/Drink mechanism (SPELL_AURA_MOD_REGEN/MOD_POWER_REGEN,
// the same aura types the pulled 61829/61830 use) rather than a dedicated periodic heal/energize
// aura - this gets the real "eating/drinking" emote for free (Player.cpp's food-emote code
// specifically looks for these two aura types) at the cost of precision: MOD_REGEN's health
// contribution only applies on the player's global 2-sec regen tick, whose phase isn't reset on
// aura apply, so the number of ticks across a fixed 30s window isn't exactly 15 every time.
// Deliberately not chasing exactness here - CalcAmount below targets 105% instead of 100%, and
// both RegenerateHealth() and Regenerate(POWER_MANA) already clamp at max (see their `curValue ==
// maxValue` early-outs), so overshooting the math just means "reliably reaches full before the
// duration runs out" rather than any real overheal.
class spell_mage_refreshment : public AuraScript
{
    PrepareAuraScript(spell_mage_refreshment);

    // MOD_REGEN's own formula (Player::RegenerateHealth()) adds `modifier * 0.4` on each 2-sec
    // regen tick while out of combat - 15 nominal ticks over this aura's 30-sec duration, so
    // total = modifier * 6. Solving `modifier * 6 = maxStat * TARGET_PCT` gives the divisor below.
    // (MOD_POWER_REGEN's mana math works out to the same "* 6" shape - see
    // Player::UpdateManaRegen()/Regenerate(POWER_MANA) - and mana regen isn't tick-quantized the
    // way health is, so it's the more reliable of the two either way.)
    static constexpr float TARGET_PCT = 1.05f;
    static constexpr float NOMINAL_TICKS_TIMES_POINT_FOUR = 6.0f;

    void CalcHeal(AuraEffect const* /*aurEff*/, int32& amount, bool& /*canBeRecalculated*/)
    {
        if (Unit* target = GetUnitOwner())
            amount = int32(target->GetMaxHealth() * TARGET_PCT / NOMINAL_TICKS_TIMES_POINT_FOUR);
    }

    void CalcMana(AuraEffect const* /*aurEff*/, int32& amount, bool& /*canBeRecalculated*/)
    {
        if (Unit* target = GetUnitOwner())
            amount = int32(target->GetMaxPower(POWER_MANA) * TARGET_PCT / NOMINAL_TICKS_TIMES_POINT_FOUR);
    }

    void Register() override
    {
        DoEffectCalcAmount += AuraEffectCalcAmountFn(spell_mage_refreshment::CalcHeal, EFFECT_0, SPELL_AURA_MOD_REGEN);
        DoEffectCalcAmount += AuraEffectCalcAmountFn(spell_mage_refreshment::CalcMana, EFFECT_1, SPELL_AURA_MOD_POWER_REGEN);
    }
};

/*
 * Frozen Orb (docs/frost-mage-redesign.md sec 1; full design/gotchas in
 * docs/frost-mage-implementation-plan.md's dedicated "Frozen Orb Implementation" section).
 * 200007 is a SPELL_EFFECT_SCRIPT_EFFECT that summons the trigger creature (npc_mage_frozen_orb,
 * NPC_MAGE_FROZEN_ORB) at the caster's position; the creature's own AI drives everything else -
 * movement, the once-a-second pulse (the OWNING PLAYER casting 200008 at an explicit dest = the
 * orb's live position - see IsSummonedBy/UpdateAI's EVENT_FROZEN_ORB_PULSE). Fingers of Frost (S22):
 * the cast grants it once, then each pulse rolls the proc (spell_mage_frozen_orb_pulse). The pulse
 * used to be a self-cast periodic aura on the orb (200009), which
 * silently attributed all damage/threat/combat-log entries to the orb instead of the player -
 * root-caused via live playtest (FoF procced, the pulse showed in the combat log, but never in
 * the player's own damage meter) and fixed by having the AI drive the cast itself instead of
 * relying on AuraEffect::HandlePeriodicTriggerSpellAuraTick's native dispatch, which has no way to
 * attribute a self-cast aura's trigger to anyone but the aura's own caster. 200009 is no longer
 * cast by anything; left as an orphaned spell_dbc row rather than deleted.
 */
namespace
{
    constexpr uint32 POINT_FROZEN_ORB_END = 1;
    constexpr uint32 EVENT_FROZEN_ORB_PULSE = 2;
    // Matches the orb's TEMPSUMMON_TIMED_DESPAWN lifetime, so its 10th and final pulse (one per
    // second, first at 1s) lands right as it expires.
    constexpr uint32 FROZEN_ORB_DURATION = 10000;
    // Travel distance, yards - not yet modified by Arctic Reach (that talent isn't built; see the
    // Frost talent tree item in docs/frost-mage-handoff.md).
    constexpr float FROZEN_ORB_TRAVEL_DISTANCE = 30.0f;
    constexpr float FROZEN_ORB_SPEED_RATE = 0.55f;
    // After its first pulse connects the orb keeps drifting toward its destination at this fraction
    // of its travel speed ("slows down significantly", 20% of the normal speed) instead of stopping.
    constexpr float FROZEN_ORB_SLOWED_SPEED_PCT = 0.2f;
}

// 300001 - Frozen Orb (the projectile itself). Display is CreatureDisplayID 90001, a custom row
// pointing at the stock "Ice Nuke Missile" model. NOTE this comment used to say the custom model
// was reverted back to a stock display (Ulduar's "Charged Sphere", 26753) after rendering
// invisible post-client-restart, with the invisibility blamed on the .mdx asset itself - that
// turned out to be a misdiagnosis, corrected the very next day: the real cause was
// CREATURE_FLAG_EXTRA_TRIGGER left set on this creature's flags_extra (see
// docs/bugs-and-fixes.md's CREATURE_FLAG_EXTRA_TRIGGER entry), which makes a creature invisible to
// players regardless of a byte-correct model/DBC pipeline. Once that bit was cleared
// (data/sql/updates/db_world/2026_09_01_01.sql, same migration that put CreatureDisplayID back to
// 90001), the "broken" custom model rendered fine after all - see git history on this comment for
// the full chain (stock invisible-stalker 1126 first, then Charged Sphere, then this).
// The Mage VFX pass adds a purpose-built orb model as a new row
// (90002, via patch_mage_vfx_models.py) rather than overwriting 90001 in place, and repoints this
// creature's creature_template_model.CreatureDisplayID from 90001 to 90002 via pending SQL - see
// that migration for the actual current value, not this comment.
class npc_mage_frozen_orb : public CreatureAI
{
public:
    explicit npc_mage_frozen_orb(Creature* creature) : CreatureAI(creature) { }

    // Used by spell_mage_frozen_orb_pulse to (a) find the owning player's own aura state for the
    // Chilled to the Bone check, and (b) confirm a
    // nearby orb found via a grid search actually belongs to the player who just cast 200008 -
    // 200008 is now cast by the player directly (see this file's Frozen Orb header comment for
    // why), so GetCaster() inside that script is the player, not this orb, and there's no other
    // cheap way to get back from "player who just cast a pulse" to "which of their orbs" without
    // this.
    ObjectGuid GetOwnerGUID() const { return _ownerGUID; }

    // The faction-35 trap (implementation plan): a trigger left on its default friendly-to-
    // everyone faction finds zero targets for its own TARGET_UNIT_SRC_AREA_ENEMY pulse cast.
    void IsSummonedBy(WorldObject* summoner) override
    {
        Unit* owner = summoner->ToUnit();
        if (!owner)
            return;

        _ownerGUID = owner->GetGUID();
        me->SetFaction(owner->GetFaction());
        // Without this, Unit::_IsValidAttackTarget takes the CvC branch (neither side has
        // UNIT_FLAG_PLAYER_CONTROLLED) and requires the two factions to be genuinely *hostile*
        // (GetReactionTo <= REP_HOSTILE) - practice-dummy-style targets (e.g. this project's own
        // 900001-900003 "Training Dummy", faction template 31) are deliberately faction-*neutral*
        // instead, precisely so real players of either faction can already hit them via the more
        // permissive PvC path below (a neutral target is attackable unless explicitly at-war
        // reputation says otherwise). The orb is a plain Creature, not a Guardian/Totem, so it
        // never gets that flag automatically the way a real pet does. Setting it here makes the
        // orb resolve attackability exactly like the owning player would - both against neutral
        // training dummies and real hostile mobs (already-hostile reactions are unaffected, see
        // the PvC branch's own REP_HOSTILE short-circuit). Root-caused via targeted logging that
        // found the AoE search returning 0 targets even with the orb standing right on top of the
        // dummy - see this session's Frozen Orb debugging notes.
        // Ablation-tested (2026-08-31): temporarily removed this line to check whether it was
        // causing the orb's model to render invisible (it was suspected because a plain,
        // unrelated creature using the same display ID rendered fine). Confirmed NOT the cause -
        // the model stayed invisible with this flag removed too - so it's restored here; the
        // rendering bug is still open and being investigated elsewhere.
        me->SetUnitFlag(UNIT_FLAG_PLAYER_CONTROLLED);
        // Left at the creature_template's default level 1 otherwise: Unit::MagicSpellHitResult
        // special-cases IsTrigger() creatures to floor their effective level at the triggered
        // spell's own SpellLevel (200008's is 0, so that does nothing), not at the owner's level,
        // and the resulting ~79-level gap against any real target pushes 200008's hit chance down
        // to the hard 1% floor - the pulse "hits" mechanically but almost always resists, which
        // reads in-game as "no damage" even though targeting/faction/summon are all fine. Same
        // fix pet_priest.cpp's Lightwell applies in its own IsSummonedBy-equivalent.
        // showLevelChange=false: true (the default) marks UNIT_FIELD_LEVEL dirty for the next
        // update packet, which nearby clients render as a level-up flash/sound on the orb - a
        // purely cosmetic side effect of a level correction that has nothing to do with leveling
        // up, since the orb was never visibly at level 1 to begin with (this runs at summon,
        // before the client has rendered anything).
        me->SetLevel(owner->GetLevel(), false);

        me->SetDisableGravity(true);
        me->SetHover(true);
        me->SetSpeedRate(MOVE_RUN, FROZEN_ORB_SPEED_RATE);

        // Walks the line from the owner's position along their facing, clamped at the first wall
        // or terrain collision - called on the owner (not `me`) because that's whose facing at
        // cast time determines the orb's direction.
        Position dest = owner->GetFirstCollisionPosition(FROZEN_ORB_TRAVEL_DISTANCE, 0.0f);
        _dest = dest;
        // generatePath=false: with pathfinding on, the orb curves around obstacles like a mob
        // giving chase, which looks wrong for a projectile. Issued once - re-issuing every tick
        // would resend SMSG_MONSTER_MOVE every tick and make the client visibly stutter.
        me->GetMotionMaster()->MovePoint(POINT_FROZEN_ORB_END, dest, FORCED_MOVEMENT_NONE, 0.0f, false);

        // First pulse at 1s, matching a SPELL_AURA_PERIODIC_TRIGGER_SPELL's own amplitude timing
        // (which this replaces - see this file's Frozen Orb header comment) - ticks don't start
        // immediately at cast.
        _events.ScheduleEvent(EVENT_FROZEN_ORB_PULSE, 1s);
    }

    // Called from spell_mage_frozen_orb_pulse::NotifyOrb (OnEffectHitTarget on 200008) whenever a
    // pulse actually connects with an enemy: the "slows down significantly after dealing damage"
    // travel change (the orb keeps moving at 20% of its speed, it does not stop). The Fingers of
    // Frost grant chain that used to start here is gone (S22): the cast grants once and each pulse
    // rolls (spell_mage_frozen_orb::GrantFingersOfFrost, spell_mage_frozen_orb_pulse::NotifyOrb).
    void NotifyPulseHit()
    {
        if (_slowed)
            return;
        _slowed = true;

        // Not Kill() (fires death events/loot/combat log noise for a trigger) and not setting
        // speed to 0 (divide-by-zero paths in movement code, desyncs the client) - see the
        // implementation plan's notes. The orb used to stop dead here (MoveIdle); the spec is
        // "slows to 20% speed", so lower the run speed and re-issue the same point move once (the
        // spline is built with the speed current at issue time, so changing the rate alone would
        // not affect a move already in flight). Issued exactly once, guarded by _slowed, for the
        // same resend-stutter reason as the initial MovePoint.
        me->SetSpeedRate(MOVE_RUN, FROZEN_ORB_SPEED_RATE * FROZEN_ORB_SLOWED_SPEED_PCT);
        me->GetMotionMaster()->Clear();
        me->GetMotionMaster()->MovePoint(POINT_FROZEN_ORB_END, _dest, FORCED_MOVEMENT_NONE, 0.0f, false);
    }

    void UpdateAI(uint32 diff) override
    {
        _events.Update(diff);

        while (uint32 eventId = _events.ExecuteEvent())
        {
            if (eventId == EVENT_FROZEN_ORB_PULSE)
            {
                DoPulse();
                // Rescheduled unconditionally - TEMPSUMMON_TIMED_DESPAWN removes `me` at the
                // 10s mark regardless, so this naturally stops ticking rather than needing its
                // own countdown to match FROZEN_ORB_DURATION.
                _events.ScheduleEvent(EVENT_FROZEN_ORB_PULSE, 1s);
            }
        }
    }

private:
    // The owning player casts 200008 directly, targeted at an explicit dest = the orb's own live
    // position, instead of the orb self-casting a periodic aura - see this file's Frozen Orb
    // header comment for why (damage/threat/combat-log attribution). 200008's own implicit
    // targets are TARGET_UNIT_DEST_AREA_ENEMY (not SRC) specifically so this works: SRC would
    // resolve relative to the player's own (stationary, far-away) position instead of the orb's.
    void DoPulse()
    {
        if (Unit* owner = ObjectAccessor::GetUnit(*me, _ownerGUID))
            owner->CastSpell(me->GetPositionX(), me->GetPositionY(), me->GetPositionZ(), SPELL_MAGE_FROZEN_ORB_PULSE, true);
    }

    ObjectGuid _ownerGUID;
    EventMap _events;
    Position _dest;
    bool _slowed = false;
};

// 200007 - Frozen Orb
class spell_mage_frozen_orb : public SpellScript
{
    PrepareSpellScript(spell_mage_frozen_orb);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_MAGE_FROZEN_ORB_PULSE, SPELL_MAGE_FINGERS_OF_FROST_CHARGES });
    }

    void SummonOrb(SpellEffIndex /*effIndex*/)
    {
        if (Unit* caster = GetCaster())
            caster->SummonCreature(NPC_MAGE_FROZEN_ORB, *caster, TEMPSUMMON_TIMED_DESPAWN, FROZEN_ORB_DURATION);
    }

    // S22 (user ruling 7): the cast grants Fingers of Frost once; after that every pulse that strikes an enemy rolls
    // the proc (spell_mage_frozen_orb_pulse). It used to grant on the first strike and then every 3 sec.
    void GrantFingersOfFrost()
    {
        if (Unit* caster = GetCaster())
            caster->CastSpell(caster, SPELL_MAGE_FINGERS_OF_FROST_CHARGES, true);
    }

    void Register() override
    {
        OnEffectHit += SpellEffectFn(spell_mage_frozen_orb::SummonOrb, EFFECT_0, SPELL_EFFECT_SCRIPT_EFFECT);
        AfterCast += SpellCastFn(spell_mage_frozen_orb::GrantFingersOfFrost);
    }
};

// 200008 - Frozen Orb Pulse. Damage/slow is native DBC data (see mage.csv's notes on this ID).
// Cast by the owning mage directly (not the orb - see this file's Frozen Orb header comment for
// why), so this script's two jobs are (a) tell the orb's AI a pulse actually landed, and (b) fold
// Chilled to the Bone's slow boost in, same as before.
class spell_mage_frozen_orb_pulse : public SpellScript
{
    PrepareSpellScript(spell_mage_frozen_orb_pulse);

    // GetCaster() is already the player casting this pulse - no indirection needed.
    Player* GetOwningMage()
    {
        Unit* caster = GetCaster();
        return caster ? caster->ToPlayer() : nullptr;
    }

    // GetCaster() is the player, not an orb, so the orb that actually needs to know about this
    // hit (to slow its movement) has to be found separately. It must be
    // within 200008's own 10-yard pulse radius of whatever got hit, so search a bit wider than
    // that around the hit target and match by owner GUID, in case another mage's orb happens to
    // be pulsing nearby too.
    void NotifyOrb(SpellEffIndex /*effIndex*/)
    {
        Player* mage = GetOwningMage();
        Unit* hitUnit = GetHitUnit();
        if (!mage || !hitUnit)
            return;

        // S22 (user ruling 7): one Fingers of Frost roll per pulse that strikes an enemy, on its first target (this
        // runs once per target hit; each pulse is its own Spell, so the flag resets every pulse).
        if (!_fingersOfFrostRolled)
        {
            _fingersOfFrostRolled = true;
            TryGrantFingersOfFrost(mage, 1.0f);
        }

        std::list<Creature*> orbs;
        hitUnit->GetCreatureListWithEntryInGrid(orbs, NPC_MAGE_FROZEN_ORB, 15.0f);
        for (Creature* orb : orbs)
            if (npc_mage_frozen_orb* ai = dynamic_cast<npc_mage_frozen_orb*>(orb->AI()))
                if (ai->GetOwnerGUID() == mage->GetGUID())
                    ai->NotifyPulseHit();
    }

    // Chilled to the Bone base effect (docs/frost-mage-redesign.md sec 4 Row 10) - "Reduces the
    // movement speed of targets affected by Frostbolt, Cone of Cold and Frozen Orb by an
    // additional 4/7/10%." The talent's own slow boost is a classmask-scoped SpellMod
    // (EffectSpellClassMaskA_2: 544 on 44566-44568) that can never reach this spell - 200008 has no
    // SpellFamilyFlags of its own to match against, same reachability hole flagged on the talent's
    // own CSV row. Applied by hand instead: read the owning mage's own copy of that effect (icon
    // 2965, EFFECT_1 - present on every rank) and fold its amount into this pulse's slow before it
    // applies, same "boost a live effect value" idiom as spell_warr_vigilance_redirect_threat.
    void BoostChillEffect(SpellEffIndex /*effIndex*/)
    {
        Player* mage = GetOwningMage();
        if (!mage)
            return;

        if (AuraEffect const* chilledToTheBone = mage->GetAuraEffect(SPELL_AURA_ADD_FLAT_MODIFIER, SPELLFAMILY_MAGE, 2965, EFFECT_1))
            SetEffectValue(GetEffectValue() + chilledToTheBone->GetAmount());
    }

    void Register() override
    {
        OnEffectHitTarget += SpellEffectFn(spell_mage_frozen_orb_pulse::NotifyOrb, EFFECT_0, SPELL_EFFECT_SCHOOL_DAMAGE);
        OnEffectLaunchTarget += SpellEffectFn(spell_mage_frozen_orb_pulse::BoostChillEffect, EFFECT_1, SPELL_EFFECT_APPLY_AURA);
    }

private:
    bool _fingersOfFrostRolled = false;
};

// 44566, 44567, 44568 - Chilled to the Bone capstone (rank 3 only, EFFECT_2)
// docs/frost-mage-redesign.md sec 4 Row 10: "Your Frostbolt and Ice Lance casts versus monsters
// reduce the cooldown of your Frozen Orb by 1 sec, and your Blizzard reduces it by 1 sec every 3
// ticks." Frostbolt/Ice Lance are identified by their own SpellFamilyFlags bits (32 | 131072 -
// matches Improved Frostbolt's own classmask this session), Blizzard by its (524416 - matches
// Improved Blizzard's own classmask). "Versus monsters" excludes players and player-controlled
// pets/guardians (PvP), not just non-hostile targets. Frozen Orb has no cooldown of its own to
// reduce until it's actually been cast, so SpellHistory::ModifyCooldown's no-op-if-not-cooling-down
// behavior is exactly right here - nothing to guard for.
class spell_mage_chilled_to_the_bone : public AuraScript
{
    PrepareAuraScript(spell_mage_chilled_to_the_bone);

    static constexpr uint32 FROSTBOLT_ICE_LANCE_MASK = 131104; // Frostbolt (32) | Ice Lance (131072)
    static constexpr uint32 BLIZZARD_MASK = 524416;

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_MAGE_FROZEN_ORB });
    }

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        Unit* target = eventInfo.GetProcTarget();
        if (!target || !target->IsCreature() || target->IsControlledByPlayer())
            return false;

        SpellInfo const* spellInfo = eventInfo.GetSpellInfo();
        return spellInfo && spellInfo->SpellFamilyName == SPELLFAMILY_MAGE
            && (spellInfo->SpellFamilyFlags[0] & (FROSTBOLT_ICE_LANCE_MASK | BLIZZARD_MASK)) != 0;
    }

    void HandleProc(AuraEffect const* /*aurEff*/, ProcEventInfo& eventInfo)
    {
        Player* caster = GetTarget()->ToPlayer();
        if (!caster)
            return;

        SpellInfo const* spellInfo = eventInfo.GetSpellInfo();
        bool reduce;
        if (spellInfo->SpellFamilyFlags[0] & FROSTBOLT_ICE_LANCE_MASK)
            reduce = true;
        else // Blizzard - only every 3rd tick
            reduce = (++_blizzardTicks % 3) == 0;

        if (reduce)
            caster->GetSpellHistory()->ModifyCooldown(SPELL_MAGE_FROZEN_ORB, -1000);
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_mage_chilled_to_the_bone::CheckProc);
        OnEffectProc += AuraEffectProcFn(spell_mage_chilled_to_the_bone::HandleProc, EFFECT_2, SPELL_AURA_DUMMY);
    }

private:
    uint32 _blizzardTicks = 0;
};

/*
 * Talent Tree Step 3, Cluster C (docs/frost-mage-talent-tree-content-handoff.md) - Permafrost,
 * Frozen Core, Enduring Winter's capstone. Improved Cone of Cold's capstone (200020) and
 * Empowering Frostbolt's buff (200023/200024) are pure native data (ProcCharges/proc-trigger,
 * no script) and Shattered Barrier's capstone lives on the existing spell_mage_ice_barrier_aura
 * class below rather than a new one, since it needs that class's own AfterEffectAbsorb hook.
 */

// 12571 - Permafrost (rank 3 capstone only; ranks 1-2's duration+slow bonus on Frostbolt/Cone of
// Cold are pure classmask SpellMods, no script - see mage_talents.csv's notes on this row).
// docs/frost-mage-redesign.md sec 4 Row 2: "Each 1 sec you spend moving grants Permafrost,
// increasing the damage of your next Ice Lance by 20%. Stacks up to 5 times." Ticks every 1 sec
// (EFFECT_2, SPELL_AURA_PERIODIC_DUMMY) and only grants a stack on a tick where the caster was
// actually moving - not a stock aura shape, so tracked here instead of as a plain periodic proc.
class spell_mage_permafrost : public AuraScript
{
    PrepareAuraScript(spell_mage_permafrost);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_MAGE_PERMAFROST_STACK });
    }

    void OnPeriodic(AuraEffect const* /*aurEff*/)
    {
        Unit* caster = GetTarget();
        if (caster && caster->isMoving())
            caster->CastSpell(caster, SPELL_MAGE_PERMAFROST_STACK, true);
    }

    void Register() override
    {
        OnEffectPeriodic += AuraEffectPeriodicFn(spell_mage_permafrost::OnPeriodic, EFFECT_2, SPELL_AURA_PERIODIC_DUMMY);
    }
};

// 30455 - Ice Lance. Consumes the *entire* Permafrost buff (200015) in one cast, however many
// stacks are banked - the damage bonus itself is read in Mage::ApplyDoneDamagePctMods
// (MageMechanics.cpp) *before* this fires (damage calc happens ahead of OnHit's post-processing,
// same relative ordering Biting Cold and Flurry already rely on), so reading-then-consuming here
// is safe. Playtest bugfix (2026-08-26, user call): originally consumed 1 stack per cast for a
// flat +20% regardless of banked count - changed to clear-all-at-once so banking up multiple
// stacks before casting is actually worth doing (the damage bonus now scales with stack count to
// match, see MageMechanics.cpp).
class spell_mage_ice_lance : public SpellScript
{
    PrepareSpellScript(spell_mage_ice_lance);

    void ConsumePermafrost()
    {
        if (Unit* caster = GetCaster())
            caster->RemoveAurasDueToSpell(SPELL_MAGE_PERMAFROST_STACK);
    }

    void Register() override
    {
        OnHit += SpellHitFn(spell_mage_ice_lance::ConsumePermafrost);
    }
};

// 6136 (Frost Armor) / 7321 (Ice Armor) - "Chilled", the melee-reactive slow both armors proc
// onto whoever hits the mage. Permafrost's duration+slow bonus (talent 65, 11175/12569/12571)
// can't reach these via classmask - like Frozen Orb before it, they're npc.csv trigger-only
// spells with no SpellFamilyFlags of their own to match against. Boosted by hand instead: read
// the mage's own Permafrost SpellMod amounts (icon 143) live and fold them into this cast before
// it applies - same "boost a live effect value" idiom as spell_mage_frozen_orb_pulse's Chilled to
// the Bone fix. GetCaster() here is the mage (the defender self-casts this reactive proc onto the
// attacker), not the attacker.
class spell_mage_chilled : public SpellScript
{
    PrepareSpellScript(spell_mage_chilled);

    void BoostSlow(SpellEffIndex /*effIndex*/)
    {
        Unit* caster = GetCaster();
        if (!caster)
            return;

        if (AuraEffect const* slowMod = caster->GetAuraEffect(SPELL_AURA_ADD_FLAT_MODIFIER, SPELLFAMILY_MAGE, 143, EFFECT_1))
            SetEffectValue(GetEffectValue() + slowMod->GetAmount());
    }

    void ExtendDuration()
    {
        Unit* caster = GetCaster();
        if (!caster)
            return;

        AuraEffect const* durationMod = caster->GetAuraEffect(SPELL_AURA_ADD_FLAT_MODIFIER, SPELLFAMILY_MAGE, 143, EFFECT_0);
        if (!durationMod)
            return;

        if (Aura* hitAura = GetHitAura())
            hitAura->SetDuration(hitAura->GetDuration() + durationMod->GetAmount());
    }

    void Register() override
    {
        OnEffectLaunchTarget += SpellEffectFn(spell_mage_chilled::BoostSlow, EFFECT_0, SPELL_EFFECT_APPLY_AURA);
        OnHit += SpellHitFn(spell_mage_chilled::ExtendDuration);
    }
};

// 31667/31668/31669 - Frozen Core (docs/frost-mage-redesign.md sec 4 Row 5). effect1 (magic
// damage taken -2/4/6%) and effect2 (taking magic damage grants a Frost-damage buff, all 3 ranks)
// are both pure native data, no script. This class exists only for rank 3's capstone (effect3):
// "Your Ice Lance critical strikes against frozen targets pierce to the target's core, dealing
// Frost damage over 8 sec." effect2 and effect3 share this spell's one spell-wide ProcFlags
// (confirmed by reading Aura::GetProcEffectMask/AuraEffect::CheckEffectProc/
// SpellMgr::CanSpellTriggerProcOnEvent directly - native PROC_TRIGGER_SPELL effects on the same
// entry can't have independently-scoped ProcTypeMask/HitMask/SpellFamilyMask), so both handlers
// discriminate their own event manually instead of relying on the native default action for
// either.
class spell_mage_frozen_core : public AuraScript
{
    PrepareAuraScript(spell_mage_frozen_core);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_MAGE_FROZEN_CORE_PIERCE });
    }

    // effect2 (buff grant) - this spell's shared ProcFlags also admits DONE-direction events
    // (needed for effect3 below), so a plain Ice Lance cast would otherwise also fire this
    // effect's native default action. Gate it here instead.
    void HandleBuffProc(AuraEffect const* /*aurEff*/, ProcEventInfo& eventInfo)
    {
        if (!(eventInfo.GetTypeMask() & (PROC_FLAG_TAKEN_SPELL_MAGIC_DMG_CLASS_NEG | PROC_FLAG_TAKEN_PERIODIC)))
            PreventDefaultAction();
    }

    void HandleCapstoneProc(AuraEffect const* aurEff, ProcEventInfo& eventInfo)
    {
        PreventDefaultAction();

        SpellInfo const* spellInfo = eventInfo.GetSpellInfo();
        if (!spellInfo || spellInfo->SpellFamilyName != SPELLFAMILY_MAGE
            || !(spellInfo->SpellFamilyFlags[0] & 0x20000)) // Ice Lance
            return;

        if (!(eventInfo.GetHitMask() & PROC_HIT_CRITICAL))
            return;

        Unit* caster = GetTarget();
        Unit* target = eventInfo.GetProcTarget();
        if (!caster || !target || !Mage::IsFrozenTarget(caster, target))
            return;

        caster->CastSpell(target, SPELL_MAGE_FROZEN_CORE_PIERCE, true, nullptr, aurEff);
    }

    void Register() override
    {
        OnEffectProc += AuraEffectProcFn(spell_mage_frozen_core::HandleBuffProc, EFFECT_1, SPELL_AURA_PROC_TRIGGER_SPELL);
        OnEffectProc += AuraEffectProcFn(spell_mage_frozen_core::HandleCapstoneProc, EFFECT_2, SPELL_AURA_PROC_TRIGGER_SPELL);
    }
};

class spell_mage_arcane_blast : public SpellScript
{
    PrepareSpellScript(spell_mage_arcane_blast);

    bool Load() override { _triggerSpellId = 0; return true; }

    // Root cause of the "Arcane Blast grants 2 stacks of Netherwind Presence" bug (playtest
    // reports, 2026-09-09/10; confirmed live via debug instrumentation - see
    // docs/bugs-and-fixes.md): EFFECT_1's own DBC data (30451) implicit-targets TARGET_UNIT_CASTER
    // (self), same as any normal self-buff effect. Even though HandleTriggerSpell below prevents
    // that effect's own default action, target *resolution* happens earlier, before any script
    // hook runs - so the caster still lands in the spell's own m_UniqueTargetInfo as a second,
    // separate target alongside the real enemy target. Engine confirmed (debug logging on
    // Spell::DoAllEffectOnTarget) to run its full per-target hit/proc pipeline for *both* targets
    // on a single real (non-triggered) Arcane Blast cast - once for the enemy, once for the
    // caster - each one independently satisfying any aura's classmask-based CheckProc that
    // listens for Arcane Blast (Netherwind Presence, Missile Barrage), doubling their procs.
    // Clearing the target here (before it's ever added) is the fix - EFFECT_1's real work is
    // entirely manual already (HandleAfterCast, below), so it never needed a real unit target.
    void ClearSelfTarget(WorldObject*& target)
    {
        target = nullptr;
    }

    void HandleTriggerSpell(SpellEffIndex effIndex)
    {
        _triggerSpellId = GetSpellInfo()->Effects[effIndex].TriggerSpell;
        PreventHitDefaultEffect(effIndex);
    }

    void HandleAfterCast()
    {
        GetCaster()->CastSpell(GetCaster(), _triggerSpellId, TRIGGERED_FULL_MASK);
    }

    // Custom: gear-scaling GS5 S14 - Arcane Echo (DidHitCrit, HandleAfterHit and its AfterHit registration).
    bool DidHitCrit(Unit const* target)
    {
        for (TargetInfo const& info : *GetSpell()->GetUniqueTargetInfo())
            if (info.targetGUID == target->GetGUID())
                return info.crit;
        return false;
    }

    // GS5 S14 (2026-12-01, user ruling Arcane A) - Arcane Potency rank 2's Capstone Bonus, Arcane Echo: "Your Arcane
    // Blast critical strikes have a 30% chance to echo, dealing 50% of their damage again as Arcane damage." One roll
    // per enemy hit (the self target is cleared above), chance x Proc Chance. 31572 is a passive talent rank, so it is
    // checked with HasAura (Player::HasSpell is false for passive talent ranks). The echo (205103) cannot crit, takes
    // no caster-side modifiers and triggers no procs (its own attributes); its amount is bp0 only.
    void HandleAfterHit()
    {
        Unit* caster = GetCaster();
        Unit* target = GetHitUnit();
        if (!caster || !target || target == caster || !caster->HasAura(SPELL_MAGE_ARCANE_POTENCY_TALENT_R2))
            return;

        int32 const damage = GetHitDamage();
        if (damage <= 0 || !DidHitCrit(target) || !RollMageProcChance(caster, ARCANE_ECHO_CHANCE_PCT))
            return;

        int32 const echo = int32(CalculatePct(uint32(damage), ARCANE_ECHO_DAMAGE_PCT));
        if (echo > 0)
            caster->CastCustomSpell(SPELL_MAGE_ARCANE_ECHO, SPELLVALUE_BASE_POINT0, echo, target, TRIGGERED_FULL_MASK);
    }

    void Register() override
    {
        OnObjectTargetSelect += SpellObjectTargetSelectFn(spell_mage_arcane_blast::ClearSelfTarget, EFFECT_1, TARGET_UNIT_CASTER);
        OnEffectLaunch += SpellEffectFn(spell_mage_arcane_blast::HandleTriggerSpell, EFFECT_1, SPELL_EFFECT_TRIGGER_SPELL);
        AfterCast += SpellCastFn(spell_mage_arcane_blast::HandleAfterCast);
        AfterHit += SpellHitFn(spell_mage_arcane_blast::HandleAfterHit); // Custom: gear-scaling GS5 S14
    }

private:
    uint32 _triggerSpellId;
};

// 1449 - Arcane Explosion: "Each cast adds a stack of Arcane Blast." Baseline, no talent, at Arcane Explosion's normal
// cost (36032's cost mod stays scoped to Arcane Blast). Adds the stack the way spell_mage_arcane_blast does (triggered
// self-cast of 36032 after the cast, so this cast's damage sees the stacks it found). The triggered cast is skipped by
// the Netherwind Presence and Missile Barrage proc checks. (2026-11-15, AoE round 1 on the Normal-tier kits, user
// ruling: Arcane Explosion builds Arcane Blast stacks baseline.)
class spell_mage_arcane_explosion : public SpellScript
{
    PrepareSpellScript(spell_mage_arcane_explosion);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_MAGE_ARCANE_BLAST_STACKS });
    }

    void HandleAfterCast()
    {
        Unit* caster = GetCaster();
        caster->CastSpell(caster, SPELL_MAGE_ARCANE_BLAST_STACKS, TRIGGERED_FULL_MASK);
    }

    void Register() override
    {
        AfterCast += SpellCastFn(spell_mage_arcane_explosion::HandleAfterCast);
    }
};

class spell_mage_burning_determination : public AuraScript
{
    PrepareAuraScript(spell_mage_burning_determination);

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        if (!eventInfo.GetSpellInfo() || !eventInfo.GetActionTarget())
            return false;

        // Need Interrupt or Silenced mechanic
        if (!(eventInfo.GetSpellInfo()->GetAllEffectsMechanicMask() & ((1ULL << MECHANIC_INTERRUPT) | (1ULL << MECHANIC_SILENCE))))
            return false;

        Unit* target = eventInfo.GetActionTarget();

        // This hook runs while the proc engine iterates the target's aura map; removing an
        // aura inline would invalidate the live iterator (aura containers are flat_multimaps).
        // Defer removals to the target's event queue so they run outside the proc walk.
        // Xinef: immuned effect should just eat charge
        if (eventInfo.GetHitMask() & PROC_EX_IMMUNE)
        {
            target->m_Events.AddEventAtOffset([target]() { target->RemoveAurasDueToSpell(54748); }, 1ms);
            return false;
        }
        if (Aura* aura = target->GetAura(54748))
        {
            if (aura->GetDuration() < aura->GetMaxDuration())
                target->m_Events.AddEventAtOffset([target]() { target->RemoveAurasDueToSpell(54748); }, 1ms);
            return false;
        }

        return true;
    }

    void HandleProc(ProcEventInfo&  /*eventInfo*/)
    {
        PreventDefaultAction();
        GetUnitOwner()->CastSpell(GetUnitOwner(), 54748, true);
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_mage_burning_determination::CheckProc);
        OnProc += AuraProcFn(spell_mage_burning_determination::HandleProc);
    }
};

class spell_mage_molten_armor : public AuraScript
{
    PrepareAuraScript(spell_mage_molten_armor);

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        SpellInfo const* spellInfo = eventInfo.GetSpellInfo();
        if (!spellInfo || (eventInfo.GetTypeMask() & PROC_FLAG_TAKEN_MELEE_AUTO_ATTACK))
            return true;

        if (!eventInfo.GetActionTarget())
        {
            return false;
        }

        // Xinef: Molten Shields talent
        // Custom: S22 - the roll multiplies by the mage's Proc Chance (Systems.md section 5)
        if (AuraEffect* aurEff = eventInfo.GetActionTarget()->GetAuraEffect(SPELL_AURA_ADD_FLAT_MODIFIER, SPELLFAMILY_MAGE, 16, EFFECT_0))
            return RollMageProcChance(eventInfo.GetActionTarget(), float(aurEff->GetSpellInfo()->GetRank() * 50));

        return false;
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_mage_molten_armor::CheckProc);
    }
};

class spell_mage_mirror_image : public AuraScript
{
    PrepareAuraScript(spell_mage_mirror_image)

    void HandleEffectApply(AuraEffect const* aurEff, AuraEffectHandleModes /*mode*/)
    {
        GetTarget()->CastSpell((Unit*)nullptr, GetSpellInfo()->Effects[aurEff->GetEffIndex()].TriggerSpell, true);
    }

    void CalcPeriodic(AuraEffect const* /*effect*/, bool& isPeriodic, int32&  /*amplitude*/)
    {
        isPeriodic = false;
    }

    void Register() override
    {
        OnEffectApply += AuraEffectApplyFn(spell_mage_mirror_image::HandleEffectApply, EFFECT_2, SPELL_AURA_PERIODIC_DUMMY, AURA_EFFECT_HANDLE_REAL);
        DoEffectCalcPeriodic += AuraEffectCalcPeriodicFn(spell_mage_mirror_image::CalcPeriodic, EFFECT_2, SPELL_AURA_PERIODIC_DUMMY);
    }
};

class spell_mage_burnout : public AuraScript
{
    PrepareAuraScript(spell_mage_burnout);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_MAGE_BURNOUT_TRIGGER });
    }

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        return eventInfo.GetSpellInfo() != nullptr;
    }

    void HandleProc(AuraEffect const* aurEff, ProcEventInfo& eventInfo)
    {
        PreventDefaultAction();

        int32 mana = int32(eventInfo.GetSpellInfo()->CalcPowerCost(GetTarget(), eventInfo.GetSchoolMask()));
        mana = CalculatePct(mana, aurEff->GetAmount());

        GetTarget()->CastCustomSpell(SPELL_MAGE_BURNOUT_TRIGGER, SPELLVALUE_BASE_POINT0, mana, GetTarget(), true, nullptr, aurEff);
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_mage_burnout::CheckProc);
        OnEffectProc += AuraEffectProcFn(spell_mage_burnout::HandleProc, EFFECT_1, SPELL_AURA_DUMMY);
    }
};

class spell_mage_burnout_trigger : public SpellScript
{
    PrepareSpellScript(spell_mage_burnout_trigger);

    void HandleDummy(SpellEffIndex effIndex)
    {
        PreventHitDefaultEffect(effIndex);
        if (Unit* target = GetHitUnit())
        {
            int32 newDamage = -(target->ModifyPower(POWER_MANA, -GetEffectValue()));
            GetSpell()->ExecuteLogEffectTakeTargetPower(effIndex, target, POWER_MANA, newDamage, 0.0f);
        }
    }

    void Register() override
    {
        OnEffectHitTarget += SpellEffectFn(spell_mage_burnout_trigger::HandleDummy, EFFECT_0, SPELL_EFFECT_POWER_BURN);
    }
};

class spell_mage_pet_scaling : public AuraScript
{
    PrepareAuraScript(spell_mage_pet_scaling);

    void CalculateResistanceAmount(AuraEffect const* aurEff, int32& amount, bool& /*canBeRecalculated*/)
    {
        // xinef: mage pet inherits 40% of resistance from owner and 35% of armor (guessed)
        if (Unit* owner = GetUnitOwner()->GetOwner())
        {
            SpellSchoolMask schoolMask = SpellSchoolMask(aurEff->GetSpellInfo()->Effects[aurEff->GetEffIndex()].MiscValue);
            int32 modifier = schoolMask == SPELL_SCHOOL_MASK_NORMAL ? 35 : 40;
            amount = CalculatePct(std::max<int32>(0, owner->GetResistance(schoolMask)), modifier);
        }
    }

    void CalculateStatAmount(AuraEffect const* aurEff, int32& amount, bool& /*canBeRecalculated*/)
    {
        // xinef: mage pet inherits 30% of intellect / stamina
        if (Unit* owner = GetUnitOwner()->GetOwner())
        {
            Stats stat = Stats(aurEff->GetSpellInfo()->Effects[aurEff->GetEffIndex()].MiscValue);
            amount = CalculatePct(std::max<int32>(0, owner->GetStat(stat)), 30);
        }
    }

    void CalculateAPAmount(AuraEffect const*  /*aurEff*/, int32&   /*amount*/, bool& /*canBeRecalculated*/)
    {
        // xinef: mage pet inherits 0% AP
    }

    void CalculateSPAmount(AuraEffect const*  /*aurEff*/, int32& amount, bool& /*canBeRecalculated*/)
    {
        // xinef: mage pet inherits 33% of SP
        if (Unit* owner = GetUnitOwner()->GetOwner())
        {
            int32 frost = owner->SpellBaseDamageBonusDone(SPELL_SCHOOL_MASK_FROST);
            amount = CalculatePct(std::max<int32>(0, frost), 33);

            // xinef: Update appropriate player field
            if (owner->IsPlayer())
                owner->SetUInt32Value(PLAYER_PET_SPELL_POWER, (uint32)amount);
        }
    }

    void HandleEffectApply(AuraEffect const* aurEff, AuraEffectHandleModes /*mode*/)
    {
        if (GetUnitOwner()->IsPet())
            return;

        GetUnitOwner()->ApplySpellImmune(0, IMMUNITY_STATE, aurEff->GetAuraType(), true, SPELL_BLOCK_TYPE_POSITIVE);
        if (aurEff->GetAuraType() == SPELL_AURA_MOD_ATTACK_POWER)
            GetUnitOwner()->ApplySpellImmune(0, IMMUNITY_STATE, SPELL_AURA_MOD_ATTACK_POWER_PCT, true, SPELL_BLOCK_TYPE_POSITIVE);
        else if (aurEff->GetAuraType() == SPELL_AURA_MOD_STAT)
            GetUnitOwner()->ApplySpellImmune(0, IMMUNITY_STATE, SPELL_AURA_MOD_TOTAL_STAT_PERCENTAGE, true, SPELL_BLOCK_TYPE_POSITIVE);
    }

    void CalcPeriodic(AuraEffect const* /*aurEff*/, bool& isPeriodic, int32& amplitude)
    {
        if (!GetUnitOwner()->IsPet())
            return;

        isPeriodic = true;
        amplitude = 2 * IN_MILLISECONDS;
    }

    void HandlePeriodic(AuraEffect const* aurEff)
    {
        PreventDefaultAction();
        if (aurEff->GetAuraType() == SPELL_AURA_MOD_STAT && (aurEff->GetMiscValue() == STAT_STAMINA || aurEff->GetMiscValue() == STAT_INTELLECT))
        {
            int32 currentAmount = aurEff->GetAmount();
            int32 newAmount = GetEffect(aurEff->GetEffIndex())->CalculateAmount(GetCaster());
            if (newAmount != currentAmount)
            {
                if (aurEff->GetMiscValue() == STAT_STAMINA)
                {
                    uint32 actStat = GetUnitOwner()->GetHealth();
                    GetEffect(aurEff->GetEffIndex())->ChangeAmount(newAmount, false);
                    GetUnitOwner()->SetHealth(std::min<uint32>(GetUnitOwner()->GetMaxHealth(), actStat));
                }
                else
                {
                    uint32 actStat = GetUnitOwner()->GetPower(POWER_MANA);
                    GetEffect(aurEff->GetEffIndex())->ChangeAmount(newAmount, false);
                    GetUnitOwner()->SetPower(POWER_MANA, std::min<uint32>(GetUnitOwner()->GetMaxPower(POWER_MANA), actStat));
                }
            }
        }
        else
            GetEffect(aurEff->GetEffIndex())->RecalculateAmount();
    }

    void Register() override
    {
        if (m_scriptSpellId != 35657)
            DoEffectCalcAmount += AuraEffectCalcAmountFn(spell_mage_pet_scaling::CalculateResistanceAmount, EFFECT_ALL, SPELL_AURA_MOD_RESISTANCE);

        if (m_scriptSpellId == 35657 || m_scriptSpellId == 35658)
            DoEffectCalcAmount += AuraEffectCalcAmountFn(spell_mage_pet_scaling::CalculateStatAmount, EFFECT_ALL, SPELL_AURA_MOD_STAT);

        if (m_scriptSpellId == 35657)
        {
            DoEffectCalcAmount += AuraEffectCalcAmountFn(spell_mage_pet_scaling::CalculateAPAmount, EFFECT_ALL, SPELL_AURA_MOD_ATTACK_POWER);
            DoEffectCalcAmount += AuraEffectCalcAmountFn(spell_mage_pet_scaling::CalculateSPAmount, EFFECT_ALL, SPELL_AURA_MOD_DAMAGE_DONE);
        }

        OnEffectApply += AuraEffectApplyFn(spell_mage_pet_scaling::HandleEffectApply, EFFECT_ALL, SPELL_AURA_ANY, AURA_EFFECT_HANDLE_REAL);
        DoEffectCalcPeriodic += AuraEffectCalcPeriodicFn(spell_mage_pet_scaling::CalcPeriodic, EFFECT_ALL, SPELL_AURA_ANY);
        OnEffectPeriodic += AuraEffectPeriodicFn(spell_mage_pet_scaling::HandlePeriodic, EFFECT_ALL, SPELL_AURA_ANY);
    }
};

// Custom: gear-scaling GS5 S7 (user ruling 2026-12-01) - 35657 Mage Pet Scaling 01, a second script next to the stock
// spell_mage_pet_scaling: on the Water Elemental (510 temporary, 37994 Glyph of Eternal Water) the mage adds the
// shaman's Elemental Mirror pair (202285 / 202286), so it inherits the mage's crit, haste and Versatility;
// spell_gen_owner_stat_mirror sets and refreshes the amounts (the treant / elemental precedent, S6). Other mage
// summons that carry 35657 (Mirror Image) are left alone.
class spell_mage_water_elemental_mirror : public AuraScript
{
    PrepareAuraScript(spell_mage_water_elemental_mirror);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo(
            { ShamanData::SPELL_ELEMENTAL_MIRROR, ShamanData::SPELL_ELEMENTAL_MIRROR_VERSATILITY });
    }

    void HandleApply(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        Unit* elemental = GetUnitOwner();
        if (elemental->GetEntry() != NPC_WATER_ELEMENTAL_TEMP && elemental->GetEntry() != NPC_WATER_ELEMENTAL_PERM)
            return;

        Unit* ownerUnit = elemental->GetOwner();
        Player* owner = ownerUnit ? ownerUnit->ToPlayer() : nullptr;
        if (!owner)
            return;

        for (uint32 spellId : { ShamanData::SPELL_ELEMENTAL_MIRROR, ShamanData::SPELL_ELEMENTAL_MIRROR_VERSATILITY })
            if (!elemental->HasAura(spellId, owner->GetGUID()))
                owner->AddAura(spellId, elemental);
    }

    void Register() override
    {
        AfterEffectApply += AuraEffectApplyFn(spell_mage_water_elemental_mirror::HandleApply, EFFECT_0, SPELL_AURA_ANY,
            AURA_EFFECT_HANDLE_REAL);
    }
};

class spell_mage_brain_freeze : public AuraScript
{
    PrepareAuraScript(spell_mage_brain_freeze);

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        SpellInfo const* spellInfo = eventInfo.GetSpellInfo();
        if (!spellInfo)
            return false;

        // xinef: Improved Blizzard, generic chilled check
        if (spellInfo->SpellFamilyFlags[0] & 0x100000)
            return spellInfo->Id == SPELL_MAGE_IMPROVED_BLIZZARD_CHILLED;

        return true;
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_mage_brain_freeze::CheckProc);
    }
};

class spell_mage_glyph_of_eternal_water : public AuraScript
{
    PrepareAuraScript(spell_mage_glyph_of_eternal_water);

    void OnRemove(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        if (Unit* target = GetTarget())
            if (Player* player = target->ToPlayer())
                if (Pet* pet = player->GetPet())
                    if (pet->GetEntry() == NPC_WATER_ELEMENTAL_PERM)
                        pet->Remove(PET_SAVE_NOT_IN_SLOT);
    }

    void Register() override
    {
        OnEffectRemove += AuraEffectRemoveFn(spell_mage_glyph_of_eternal_water::OnRemove, EFFECT_0, SPELL_AURA_DUMMY, AURA_EFFECT_HANDLE_REAL);
    }
};

// Fire Mage rework sec 5 (6,1) Combustion - spell_mage_combustion_proc (bound to the old
// 3-charge stack buff, 28682) removed alongside spell_mage_combustion for the same reason; its
// spell_script_names row ships in the same hand-written DELETE.

// Incanter's Absorbtion
class spell_mage_incanters_absorbtion_base_AuraScript : public AuraScript
{
public:
    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_MAGE_INCANTERS_ABSORBTION_TRIGGERED, SPELL_MAGE_INCANTERS_ABSORBTION_R1 });
    }

    void Trigger(AuraEffect* aurEff, DamageInfo& /*dmgInfo*/, uint32& absorbAmount)
    {
        Unit* target = GetTarget();

        if (AuraEffect* talentAurEff = target->GetAuraEffectOfRankedSpell(SPELL_MAGE_INCANTERS_ABSORBTION_R1, EFFECT_0))
        {
            int32 bp = CalculatePct(absorbAmount, talentAurEff->GetAmount());
            if (AuraEffect* currentAura = target->GetAuraEffect(SPELL_AURA_MOD_DAMAGE_DONE, SPELLFAMILY_MAGE, 2941, EFFECT_0))
            {
                bp += int32(currentAura->GetAmount() * (currentAura->GetBase()->GetDuration() / (float)currentAura->GetBase()->GetMaxDuration()));
                currentAura->ChangeAmount(bp);
                currentAura->GetBase()->RefreshDuration();
            }
            else
                target->CastCustomSpell(target, SPELL_MAGE_INCANTERS_ABSORBTION_TRIGGERED, &bp, nullptr, nullptr, true, nullptr, aurEff);
        }
    }
};

// -11113 - Blast Wave
// Custom: Fire Mage rework sec 3.2 removed Blast Wave's knockback (stock EFFECT_2), so the stock
// Glyph of Blast Wave handler that cancelled it had nothing to bind to and was dropped.
class spell_mage_blast_wave : public SpellScript
{
    PrepareSpellScript(spell_mage_blast_wave);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_MAGE_KINDLING });
    }

    // Fire Mage rework sec 4.2: "Blast Wave consumes all stacks on cast regardless of how many
    // enemies are hit." Kindling's own +9%/stack SPELLMOD_DAMAGE has already been applied to every
    // target's damage by the time AfterCast runs, so removing it here can't shortchange the hit.
    void ConsumeKindling()
    {
        GetCaster()->RemoveAurasDueToSpell(SPELL_MAGE_KINDLING);
    }

    void Register() override
    {
        AfterCast += SpellCastFn(spell_mage_blast_wave::ConsumeKindling);
    }
};

// 11958 - Cold Snap
class spell_mage_cold_snap : public SpellScript
{
    PrepareSpellScript(spell_mage_cold_snap);

    bool Load() override
    {
        return GetCaster()->IsPlayer();
    }

    void HandleDummy(SpellEffIndex /*effIndex*/)
    {
        // immediately finishes the cooldown on Frost spells
        GetCaster()->GetSpellHistory()->ResetCooldowns([](SpellHistory::CooldownStorageType::iterator itr) -> bool
        {
            SpellInfo const* spellInfo = sSpellMgr->GetSpellInfo(itr->first);
            return spellInfo && spellInfo->SpellFamilyName == SPELLFAMILY_MAGE && (spellInfo->GetSchoolMask() & SPELL_SCHOOL_MASK_FROST) &&
                spellInfo->Id != SPELL_MAGE_COLD_SNAP && spellInfo->GetRecoveryTime() > 0;
        }, true);
    }

    void Register() override
    {
        OnEffectHit += SpellEffectFn(spell_mage_cold_snap::HandleDummy, EFFECT_0, SPELL_EFFECT_DUMMY);
    }
};

// -543  - Fire Ward
// -6143 - Frost Ward
class spell_mage_fire_frost_ward : public spell_mage_incanters_absorbtion_base_AuraScript
{
    PrepareAuraScript(spell_mage_fire_frost_ward);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_MAGE_FROST_WARDING_TRIGGERED, SPELL_MAGE_FROST_WARDING_R1 });
    }

    void CalculateAmount(AuraEffect const* aurEff, int32& amount, bool& canBeRecalculated)
    {
        canBeRecalculated = false;
        if (Unit* caster = GetCaster())
        {
            // Custom: potency-system - was a hard-coded 0.8068. SCHOOL_ABSORB gets no engine
            // spell-power bonus, so this is the only place the coefficient applies; read the
            // generated EffectBonusMultiplier (sp_potency in apps/dbc-tools) instead.
            float bonus = GetSpellInfo()->Effects[aurEff->GetEffIndex()].BonusMultiplier;

            bonus *= caster->SpellBaseDamageBonusDone(GetSpellInfo()->GetSchoolMask());
            bonus *= caster->CalculateLevelPenalty(GetSpellInfo());

            amount += int32(bonus);
        }
    }

    void Absorb(AuraEffect* aurEff, DamageInfo& dmgInfo, uint32& absorbAmount)
    {
        Unit* target = GetTarget();
        if (AuraEffect* talentAurEff = target->GetAuraEffectOfRankedSpell(SPELL_MAGE_FROST_WARDING_R1, EFFECT_0))
        {
            int32 chance = talentAurEff->GetSpellInfo()->Effects[EFFECT_1].CalcValue(); // SPELL_EFFECT_DUMMY with NO_TARGET

            // Custom: S22 - the roll multiplies by the mage's Proc Chance (Systems.md section 5)
            if (RollMageProcChance(target, float(chance)))
            {
                int32 bp = dmgInfo.GetDamage();
                target->CastCustomSpell(target, SPELL_MAGE_FROST_WARDING_TRIGGERED, &bp, nullptr, nullptr, true, nullptr, aurEff);
                absorbAmount = 0;

                // Xinef: trigger Incanters Absorbtion
                uint32 damage = dmgInfo.GetDamage();
                Trigger(aurEff, dmgInfo, damage);

                // Xinef: hack for chaos bolt
                if (!dmgInfo.GetSpellInfo() || dmgInfo.GetSpellInfo()->SpellIconID != 3178)
                    dmgInfo.AbsorbDamage(bp);

                PreventDefaultAction();
            }
        }
    }

    void Register() override
    {
        DoEffectCalcAmount += AuraEffectCalcAmountFn(spell_mage_fire_frost_ward::CalculateAmount, EFFECT_0, SPELL_AURA_SCHOOL_ABSORB);
        OnEffectAbsorb += AuraEffectAbsorbFn(spell_mage_fire_frost_ward::Absorb, EFFECT_0);
        AfterEffectAbsorb += AuraEffectAbsorbFn(spell_mage_fire_frost_ward::Trigger, EFFECT_0);
    }
};

// 54646 - Focus Magic
class spell_mage_focus_magic : public AuraScript
{
    PrepareAuraScript(spell_mage_focus_magic);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_MAGE_FOCUS_MAGIC_PROC });
    }

    bool Load() override
    {
        _procTargetGUID.Clear();
        return true;
    }

    bool CheckProc(ProcEventInfo& /*eventInfo*/)
    {
        Unit* caster = GetCaster();
        if (caster && caster->IsAlive())
        {
            _procTargetGUID = caster->GetGUID();
            return true;
        }
        return false;
    }

    void HandleProc(AuraEffect const* aurEff, ProcEventInfo& /*eventInfo*/)
    {
        PreventDefaultAction();
        Unit* procTarget = ObjectAccessor::GetUnit(*GetTarget(), _procTargetGUID);
        if (!procTarget)
            return;

        GetTarget()->CastSpell(procTarget, SPELL_MAGE_FOCUS_MAGIC_PROC, true, nullptr, aurEff);
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_mage_focus_magic::CheckProc);
        OnEffectProc += AuraEffectProcFn(spell_mage_focus_magic::HandleProc, EFFECT_0, SPELL_AURA_MOD_SPELL_CRIT_CHANCE);
    }

private:
    ObjectGuid _procTargetGUID;
};

namespace
{
    // Frost Mage rework (docs/frost-mage-redesign.md sec 2, Ice Barrier): "Flat absorb value
    // replaced with a scaling formula: 2000 base plus 1.0 spell power coefficient." Used to carry
    // a separate hand-rolled 0.8068 coefficient (a pre-rework, pre-single-rank-spell-system relic
    // - SCHOOL_ABSORB auras get no automatic spell_bonus_data/SpellDamageBonusDone scaling
    // anywhere in this engine, confirmed by reading AuraEffect::CalculateAmount's SCHOOL_ABSORB
    // case and every SpellBonusEntry consumer in Unit.cpp, so a manual bonus here has always been
    // the *only* source of Ice Barrier's spell power scaling, not a second one stacked on top of
    // spell_bonus_data as the last handoff worried - that entry is simply inert for this aura
    // type). Factored out of its two previously duplicated copies (spell_mage_ice_barrier_aura and
    // spell_mage_ice_barrier both had their own identical copy) into this one shared helper.
    // Custom: potency-system - the coefficient was a hard-coded 1.0; it now reads the generated
    // EffectBonusMultiplier (sp_potency in apps/dbc-tools, 1.5 as of 2026-10-03), so the value the
    // tooltip shows is the one that applies.
    int32 ApplyIceBarrierSpellPowerBonus(Unit* caster, int32 amount, SpellInfo const* spellInfo, AuraEffect const* aurEff)
    {
        float bonus = spellInfo->Effects[aurEff->GetEffIndex()].BonusMultiplier;
        bonus *= caster->SpellBaseDamageBonusDone(spellInfo->GetSchoolMask());

        // Glyph of Ice Barrier: its weird having a SPELLMOD_ALL_EFFECTS here but its blizzards doing :)
        // Glyph of Ice Barrier is only applied at the spell damage bonus because it was already applied to the base value in CalculateSpellDamage
        bonus = caster->ApplyEffectModifiers(spellInfo, aurEff->GetEffIndex(), bonus);

        bonus *= caster->CalculateLevelPenalty(spellInfo);

        amount += int32(bonus);
        return amount;
    }
}

// -11426 - Ice Barrier
class spell_mage_ice_barrier_aura : public spell_mage_incanters_absorbtion_base_AuraScript
{
    PrepareAuraScript(spell_mage_ice_barrier_aura);

    void CalculateAmount(AuraEffect const* aurEff, int32& amount, bool& canBeRecalculated)
    {
        canBeRecalculated = false;
        if (Unit* caster = GetCaster())
            amount = ApplyIceBarrierSpellPowerBonus(caster, amount, GetSpellInfo(), aurEff);
    }

    // Shattered Barrier capstone (Frost Mage rework, docs/frost-mage-redesign.md sec 4 Row 7,
    // rank 2) - "Your Ice Barrier shatters when destroyed, slowing all enemies within 10 yards by
    // 70% for 4 sec and granting you 8% haste for 8 sec." Fires only when this hit's absorb
    // (absorbAmount, already clamped/finalized by the caller - Unit::CalcAbsorbResist) consumes
    // the shield's entire remaining amount, not when the shield simply expires on its own -
    // gated on a rank-2-only dummy marker (talent 2214's own icon 2945, EFFECT_1).
    void HandleShatter(AuraEffect* aurEff, DamageInfo& /*dmgInfo*/, uint32& absorbAmount)
    {
        if (absorbAmount < aurEff->GetAmount())
            return; // shield still has amount left - not actually destroyed by this hit

        Unit* caster = GetTarget();
        if (!caster)
            return;

        if (!caster->GetAuraEffect(SPELL_AURA_DUMMY, SPELLFAMILY_MAGE, 2945, EFFECT_1))
            return;

        caster->CastSpell(caster, SPELL_MAGE_SHATTERED_BARRIER_SLOW, true);
        caster->CastSpell(caster, SPELL_MAGE_SHATTERED_BARRIER_HASTE, true);
    }

    void Register() override
    {
        DoEffectCalcAmount += AuraEffectCalcAmountFn(spell_mage_ice_barrier_aura::CalculateAmount, EFFECT_0, SPELL_AURA_SCHOOL_ABSORB);
        AfterEffectAbsorb += AuraEffectAbsorbFn(spell_mage_ice_barrier_aura::Trigger, EFFECT_0);
        AfterEffectAbsorb += AuraEffectAbsorbFn(spell_mage_ice_barrier_aura::HandleShatter, EFFECT_0);
    }
};

class spell_mage_ice_barrier : public SpellScript
{
    PrepareSpellScript(spell_mage_ice_barrier);

    SpellCastResult CheckCast()
    {
        Unit* caster = GetCaster();

        if (AuraEffect* aurEff = caster->GetAuraEffect(SPELL_AURA_SCHOOL_ABSORB, (SpellFamilyNames)GetSpellInfo()->SpellFamilyName, GetSpellInfo()->SpellIconID, EFFECT_0))
        {
            if (MysticEnchants::ThermalVoid::MayRecastBarrier(caster, aurEff)) // Custom: classless enchants W11
                return SPELL_CAST_OK;

            int32 newAmount = GetSpellInfo()->Effects[EFFECT_0].CalcValue(caster, nullptr, nullptr);
            newAmount = ApplyIceBarrierSpellPowerBonus(caster, newAmount, GetSpellInfo(), aurEff);

            if (aurEff->GetAmount() > newAmount)
                return SPELL_FAILED_AURA_BOUNCED;
        }

        return SPELL_CAST_OK;
    }

    void Register() override
    {
        OnCheckCast += SpellCheckCastFn(spell_mage_ice_barrier::CheckCast);
    }
};

// -11119 - Ignite (the talent). Fire Mage rework sec 4.1/4.1a: a direct-damage Fire critical
// strike banks a share of its damage into the accumulator in MageMechanics (Mage::AddIgniteDamage)
// - no more re-applied DoT, no more "Xinef: implement ignite bug" delayed cast. The share is the
// talent rank's own EFFECT_0 DUMMY amount (apps/dbc-tools mage_trigger_spells.py carries the
// percentage there), not 8 * rank, so Phase 2's 3-rank 17/33/50 restructure is data-only.
class spell_mage_ignite : public AuraScript
{
    PrepareAuraScript(spell_mage_ignite);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_MAGE_IGNITE });
    }

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        if (!eventInfo.GetActor() || !eventInfo.GetProcTarget())
            return false;

        DamageInfo* damageInfo = eventInfo.GetDamageInfo();
        if (!damageInfo || !damageInfo->GetSpellInfo() || !damageInfo->GetDamage())
            return false;

        // Sec 4.1a "General rule: direct damage critical strikes only. Periodic damage never
        // applies Ignite, even when talented to crit" - the talent's own DBC ProcTypeMask still
        // carries PROC_FLAG_DONE_PERIODIC from stock, so reject the periodic ones here.
        if (eventInfo.GetTypeMask() & PROC_FLAG_DONE_PERIODIC)
            return false;

        // "direct damage critical strikes only" - the crit-requirement half of the same rule.
        // Bug found via playtest 2026-09-16: this was missing, so every non-periodic hit (crit or
        // not) was banking Ignite. Fanned Flames (7,1) is the sole, deliberate exception to
        // "crit-only" and is handled entirely outside this proc (spell_mage_scorch's own
        // HandleFannedFlamesBanking), not by loosening this check.
        if (!(eventInfo.GetHitMask() & PROC_HIT_CRITICAL))
            return false;

        SpellInfo const* spellInfo = damageInfo->GetSpellInfo();
        // Molten Armor
        if (spellInfo->SpellFamilyFlags[1] & 0x8)
            return false;
        // The bank's own payout (Ignite tick, 200098) can't crit, but belt and braces - it must
        // never feed itself.
        if (spellInfo->Id == SPELL_MAGE_IGNITE_TICK)
            return false;

        // Fanned Flames (7,1) - a buffed Scorch banks 100% of its damage itself
        // (spell_mage_scorch), regardless of crit. Excluded here so a crit on that same cast
        // doesn't ALSO bank the normal 17/33/50% share on top - sec 6 (7,1): "the rate is
        // unconditional, not the amount."
        if (spellInfo->Id == SPELL_MAGE_SCORCH && eventInfo.GetActor()->HasAura(SPELL_MAGE_FANNED_FLAMES_READY))
            return false;

        return true;
    }

    void HandleProc(AuraEffect const* aurEff, ProcEventInfo& eventInfo)
    {
        PreventDefaultAction();
        uint32 amount = CalculatePct(eventInfo.GetDamageInfo()->GetDamage(), aurEff->GetAmount());

        // Fire Mage rework sec 5 (9,1) Pyromaniac - "Your Fireball critical strikes contribute an
        // additional 25/50/75% to your Ignite." Multiplies the share this Fireball crit just
        // banked; doesn't change Ignite's own duration/tick count (sec 6, (9,1) as originally
        // filed under "Burnout" heading - content matched by talent name, see sec 5 vs 6 note).
        SpellInfo const* triggerSpell = eventInfo.GetDamageInfo()->GetSpellInfo();
        if (triggerSpell->SpellFamilyFlags[0] & 0x1) // Fireball
            if (AuraEffect const* pyromaniac = eventInfo.GetActor()->GetAuraEffect(SPELL_AURA_DUMMY, SPELLFAMILY_MAGE, MAGE_ICON_PYROMANIAC, EFFECT_1))
                amount += CalculatePct(amount, pyromaniac->GetAmount());

        Mage::AddIgniteDamage(eventInfo.GetActor(), eventInfo.GetProcTarget(), amount);
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_mage_ignite::CheckProc);
        OnEffectProc += AuraEffectProcFn(spell_mage_ignite::HandleProc, EFFECT_0, SPELL_AURA_DUMMY);
    }
};

// 12654 - Ignite (the aura on the target). Fire Mage rework sec 4.1: PERIODIC_DUMMY timing/display
// vehicle for the bank in MageMechanics. Each tick asks the bank for this tick's payout and deals
// it through the Ignite tick spell (200098 - can't crit, ignores caster modifiers, since the banked
// damage already went through all of them once); removal of the aura for any reason drops the bank.
class spell_mage_ignite_dot : public AuraScript
{
    PrepareAuraScript(spell_mage_ignite_dot);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_MAGE_IGNITE_TICK });
    }

    void HandlePeriodic(AuraEffect const* aurEff)
    {
        Unit* caster = GetCaster();
        Unit* target = GetTarget();
        if (!caster || !target)
            return;

        int32 damage = int32(Mage::TakeIgniteTick(caster, target, GetAura()));
        if (damage > 0)
        {
            caster->CastCustomSpell(SPELL_MAGE_IGNITE_TICK, SPELLVALUE_BASE_POINT0, damage, target, true, nullptr, aurEff);

            // Fire Mage rework sec 5 (5,0) Tinderbox - "Each time your Ignite deals damage, it has
            // a 5/10% chance to grant Kindling," rolled per Ignite instance (i.e. per target,
            // sec 4.2's "multi-dotted targets each roll independently"). Proc Chance applies (S22).
            if (AuraEffect const* tinderbox = caster->GetAuraEffect(SPELL_AURA_DUMMY, SPELLFAMILY_MAGE, MAGE_ICON_TINDERBOX, EFFECT_2))
                if (RollMageProcChance(caster, float(tinderbox->GetAmount())))
                    Mage::GrantKindling(caster, 1);
        }
    }

    void AfterRemove(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        Mage::ClearIgnite(GetCasterGUID(), GetTarget()->GetGUID());
    }

    void Register() override
    {
        OnEffectPeriodic += AuraEffectPeriodicFn(spell_mage_ignite_dot::HandlePeriodic, EFFECT_0, SPELL_AURA_PERIODIC_DUMMY);
        AfterEffectRemove += AuraEffectRemoveFn(spell_mage_ignite_dot::AfterRemove, EFFECT_0, SPELL_AURA_PERIODIC_DUMMY, AURA_EFFECT_HANDLE_REAL);
    }
};

// 300002 - Meteor's falling-meteor visual (docs/reworks/fire-mage-rework.md). Purely cosmetic:
// no damage, no aura, no interaction with any player - it exists only to visibly fall from
// METEOR_MISSILE_FALL_HEIGHT above the impact point down to the ground over exactly
// METEOR_IMPACT_DELAY, landing right as spell_mage_meteor's own event fires the real impact
// (200096). Same SummonCreature + SetDisableGravity + GetMotionMaster()->MovePoint mechanism
// Frozen Orb's own orb already proves works (see npc_mage_frozen_orb above and its own comment on
// CREATURE_FLAG_EXTRA_TRIGGER) - just falling instead of flying level. This creature's
// creature_template.flags_extra clears CREATURE_FLAG_EXTRA_TRIGGER from the start (see the
// accompanying pending SQL) specifically so it doesn't repeat that exact bug.
class npc_mage_meteor_missile : public CreatureAI
{
public:
    explicit npc_mage_meteor_missile(Creature* creature) : CreatureAI(creature) { }

    void IsSummonedBy(WorldObject* /*summoner*/) override
    {
        me->SetDisableGravity(true);
        me->SetHover(true);

        Position const dest(me->GetPositionX(), me->GetPositionY(),
                             me->GetPositionZ() - METEOR_MISSILE_FALL_HEIGHT, me->GetOrientation());
        // Explicit speed (yards/sec) rather than SetSpeedRate: this creature has no "base" run
        // speed that a rate multiplier would meaningfully scale, so the fall time is derived
        // directly from METEOR_MISSILE_FALL_HEIGHT / METEOR_IMPACT_DELAY instead - if either
        // constant changes, the fall duration stays correct automatically. generatePath=false:
        // pathfinding would curve this around obstacles like a mob giving chase, which looks
        // wrong for a straight vertical drop through open air (same reasoning as Frozen Orb's own
        // MovePoint call above).
        float const fallSeconds = std::chrono::duration<float>(METEOR_IMPACT_DELAY).count();
        me->GetMotionMaster()->MovePoint(0, dest, FORCED_MOVEMENT_NONE, METEOR_MISSILE_FALL_HEIGHT / fallSeconds, false);
    }

    // Pure virtual on CreatureAI/UnitAI - every subclass must implement it even when, like here,
    // there's nothing to tick. All of this creature's behavior is the one-shot MovePoint issued in
    // IsSummonedBy above; TEMPSUMMON_TIMED_DESPAWN handles cleanup without any per-tick logic here.
    void UpdateAI(uint32 /*diff*/) override { }
};

// 200095 - Meteor (Fire Mage rework sec 2). The cast itself is an instant ground-targeted dummy;
// the impact + ground burn (200096, Flamestrike-shaped) lands at that spot METEOR_IMPACT_DELAY later
// via an event on the caster - a missile's flight time scales with distance, this must not. The
// falling-meteor visual (npc_mage_meteor_missile) is summoned alongside that same scheduled event,
// spawned METEOR_MISSILE_FALL_HEIGHT above the impact point so its own fall lands in sync.
class spell_mage_meteor : public SpellScript
{
    PrepareSpellScript(spell_mage_meteor);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_MAGE_METEOR_IMPACT });
    }

    void HandleDummy(SpellEffIndex /*effIndex*/)
    {
        WorldLocation const* dest = GetExplTargetDest();
        if (!dest)
            return;

        Unit* caster = GetCaster();
        Position const impact = dest->GetPosition();

        Position const missileSpawn(impact.GetPositionX(), impact.GetPositionY(),
                                     impact.GetPositionZ() + METEOR_MISSILE_FALL_HEIGHT, impact.GetOrientation());
        caster->SummonCreature(NPC_MAGE_METEOR_MISSILE, missileSpawn, TEMPSUMMON_TIMED_DESPAWN,
                                static_cast<uint32>(METEOR_IMPACT_DELAY.count()));

        // The lambda is owned by the caster's own event processor, which is destroyed with the
        // caster - so `caster` can't dangle here (same pattern as the rest of m_Events use).
        caster->m_Events.AddEventAtOffset([caster, impact]()
        {
            caster->CastSpell(impact.GetPositionX(), impact.GetPositionY(), impact.GetPositionZ(), SPELL_MAGE_METEOR_IMPACT, true);
        }, METEOR_IMPACT_DELAY);
    }

    void Register() override
    {
        OnEffectHit += SpellEffectFn(spell_mage_meteor::HandleDummy, EFFECT_0, SPELL_EFFECT_DUMMY);
    }
};

// 200096 - Meteor Impact
// Fire Mage rework sec 5 (2,1) Impact Crater - "Your Meteor grants 1 Kindling for each enemy it
// strikes, up to 5/10... Stacks are granted on impact only, not on the ground burn" (sec 6, (2,1)).
// Counts real hits on the SCHOOL_DAMAGE impact effect (EFFECT_0) during this one cast, then grants
// min(hits, cap) once the cast is fully resolved - not per-target-as-hit, so a cap of 5 against 8
// targets grants exactly 5, not 8 capped-per-call (which GrantKindling's own signature already
// supports directly, but counting first keeps this cast's grant a single, atomic call).
class spell_mage_meteor_impact : public SpellScript
{
    PrepareSpellScript(spell_mage_meteor_impact);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_MAGE_KINDLING });
    }

    void CountHit(SpellEffIndex /*effIndex*/)
    {
        ++_hits;
    }

    void GrantKindlingOnCast()
    {
        if (!_hits)
            return;

        Unit* caster = GetCaster();
        if (!caster)
            return;

        AuraEffect const* marker = caster->GetAuraEffect(SPELL_AURA_DUMMY, SPELLFAMILY_MAGE, MAGE_ICON_IMPACT_CRATER, EFFECT_1);
        if (!marker)
            return;

        Mage::GrantKindling(caster, std::min<uint32>(_hits, uint32(marker->GetAmount())));
    }

    void Register() override
    {
        OnEffectHitTarget += SpellEffectFn(spell_mage_meteor_impact::CountHit, EFFECT_0, SPELL_EFFECT_SCHOOL_DAMAGE);
        AfterCast += SpellCastFn(spell_mage_meteor_impact::GrantKindlingOnCast);
    }

private:
    uint32 _hits = 0;
};

// 12353 - Flame Throwing (rank 2)
// Fire Mage rework sec 5 (2,0) Flame Throwing capstone - "The cast time of your Fireball is
// reduced by 20%. This effect becomes inactive for 12 sec after use" (user call 2026-09-15:
// consumed by a Fireball that actually benefited, not any Fireball cast). EFFECT_1's -20%
// SPELLMOD_CASTING_TIME (Phase 2 data) is a normal aura effect, but Player::ApplySpellMod reads a
// *cached* SpellModifier::value (set by AuraEffect::CalculateSpellMod, itself only re-run when
// ChangeAmount()/RecalculateAmount() actually fires) rather than live-reading GetAmount() per cast
// - unlike the read-only DUMMY-marker idiom used everywhere else in this file. This script's
// DoEffectCalcAmount makes that cached value track the lockout live; spell_mage_fireball (below)
// is what actually triggers the two recalculations (lockout applied / lockout expired).
class spell_mage_flame_throwing_capstone : public AuraScript
{
    PrepareAuraScript(spell_mage_flame_throwing_capstone);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_MAGE_FLAME_THROWING_LOCKOUT });
    }

    void CalcCastTimeReduction(AuraEffect const* /*aurEff*/, int32& amount, bool& /*canBeRecalculated*/)
    {
        if (Unit* target = GetUnitOwner())
            if (target->HasAura(SPELL_MAGE_FLAME_THROWING_LOCKOUT))
                amount = 0;
    }

    void Register() override
    {
        DoEffectCalcAmount += AuraEffectCalcAmountFn(spell_mage_flame_throwing_capstone::CalcCastTimeReduction, EFFECT_1, SPELL_AURA_ADD_PCT_MODIFIER);
    }
};

// 133 - Fireball
class spell_mage_fireball : public SpellScript
{
    PrepareSpellScript(spell_mage_fireball);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_MAGE_FLAME_THROWING_R2, SPELL_MAGE_FLAME_THROWING_LOCKOUT,
            SPELL_MAGE_FIREBALL_PROC, SPELL_MAGE_BRAIN_FREEZE_R1, SPELL_MAGE_BRAIN_FREEZE_R2,
            SPELL_MAGE_BRAIN_FREEZE_R3 });
    }

    // AfterCast (not OnCast/before-cast) - m_casttime for THIS cast was already fixed at
    // Spell::prepare() using whatever the rank 2 aura's cached SpellModifier said at that moment.
    // If the lockout wasn't up then (and still isn't now, since only this hook ever applies it),
    // this cast must have benefited from the -20% - apply the lockout and force the rank 2 aura's
    // cached value to recalculate to 0 for the *next* cast attempt.
    void ApplyFlameThrowingLockout()
    {
        Unit* caster = GetCaster();
        if (!caster || !caster->HasAura(SPELL_MAGE_FLAME_THROWING_R2) || caster->HasAura(SPELL_MAGE_FLAME_THROWING_LOCKOUT))
            return;

        caster->CastSpell(caster, SPELL_MAGE_FLAME_THROWING_LOCKOUT, true);
        if (Aura* rank2 = caster->GetAura(SPELL_MAGE_FLAME_THROWING_R2))
            if (AuraEffect* castTimeEffect = rank2->GetEffect(EFFECT_1))
                castTimeEffect->RecalculateAmount();
    }

    // Custom: GS5 P2 (2026-11-29) Brain Freeze - "A Fireball cast this way deals 10/20/30% more direct damage." OnCast
    // runs before Spell::_cast drops the applied spell mods, so m_appliedMods still says whether this Fireball consumed
    // Fireball! (57761). The percent is the Brain Freeze rank's own EFFECT_1 (tooltip $s2), read once here.
    void CheckBrainFreeze()
    {
        _brainFreezePct = 0;
        Unit* caster = GetCaster();
        if (!caster)
            return;

        // Match by pointer only: m_appliedMods can hold auras that were removed (and freed) during the cast time, so
        // dereferencing its entries crashes (GS5 C4 Fire sim segfault). The live Fireball! aura is still on the caster
        // here when this cast consumes it.
        Aura* proc = caster->GetAura(SPELL_MAGE_FIREBALL_PROC);
        if (!proc || !GetSpell()->m_appliedMods.count(proc))
            return;

        MysticEnchants::OnBrainFreezeFireball(caster); // Custom: classless-ui H4 Evoker clause 2 (H4 ruling 199A)
        for (uint32 rank : { SPELL_MAGE_BRAIN_FREEZE_R3, SPELL_MAGE_BRAIN_FREEZE_R2, SPELL_MAGE_BRAIN_FREEZE_R1 })
        {
            if (AuraEffect const* bonus = caster->GetAuraEffect(rank, EFFECT_1))
            {
                _brainFreezePct = bonus->GetAmount();
                return;
            }
        }
    }

    void ApplyBrainFreezeBonus()
    {
        if (_brainFreezePct > 0)
            SetHitDamage(CalculatePct(GetHitDamage(), 100 + _brainFreezePct));
    }

    void Register() override
    {
        AfterCast += SpellCastFn(spell_mage_fireball::ApplyFlameThrowingLockout);
        OnCast += SpellCastFn(spell_mage_fireball::CheckBrainFreeze);
        OnHit += SpellHitFn(spell_mage_fireball::ApplyBrainFreezeBonus);
    }

private:
    int32 _brainFreezePct = 0;
};

// 200112 - Flame Throwing Lockout
// The other half of spell_mage_flame_throwing_capstone's live recalculation: when the 12s lockout
// naturally expires, force rank 2's cast-time effect to recalculate back to -20% for the mage's
// next Fireball. Nothing else watches for this aura's expiry.
class spell_mage_flame_throwing_lockout : public AuraScript
{
    PrepareAuraScript(spell_mage_flame_throwing_lockout);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_MAGE_FLAME_THROWING_R2 });
    }

    void OnExpire(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        Unit* target = GetTarget();
        if (!target)
            return;
        if (Aura* rank2 = target->GetAura(SPELL_MAGE_FLAME_THROWING_R2))
            if (AuraEffect* castTimeEffect = rank2->GetEffect(EFFECT_1))
                castTimeEffect->RecalculateAmount();
    }

    void Register() override
    {
        AfterEffectRemove += AuraEffectRemoveFn(spell_mage_flame_throwing_lockout::OnExpire, EFFECT_0, SPELL_AURA_DUMMY, AURA_EFFECT_HANDLE_REAL);
    }
};

// -31638 - Playing with Fire
// Fire Mage rework sec 5 (4,0) Playing with Fire - "Each spell you cast that deals direct magic
// damage reduces the cooldown of your Dragon's Breath by 1 sec, doubled when dealing a critical
// strike. Dragon's Breath cannot reduce its own cooldown" (also sec 6, (4,0): "once per cast, not
// once per target hit"). Bound to the whole 3-rank chain (any rank grants this, magnitude doesn't
// scale with rank) via -31638; anchored on EFFECT_0 (MOD_DAMAGE_PERCENT_DONE) purely as a dispatch
// point, same "any real effect on the spell works as the anchor" idiom this file already uses for
// Master of Elements/Empowered Fire.
class spell_mage_playing_with_fire : public AuraScript
{
    PrepareAuraScript(spell_mage_playing_with_fire);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_MAGE_DRAGONS_BREATH });
    }

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        DamageInfo* damageInfo = eventInfo.GetDamageInfo();
        if (!damageInfo || !damageInfo->GetSpellInfo() || !damageInfo->GetDamage())
            return false;
        if (eventInfo.GetTypeMask() & PROC_FLAG_DONE_PERIODIC)
            return false;

        SpellInfo const* spellInfo = damageInfo->GetSpellInfo();
        if (spellInfo->DmgClass != SPELL_DAMAGE_CLASS_MAGIC)
            return false;
        // Dragon's Breath cannot reduce its own cooldown.
        if (spellInfo->Id == SPELL_MAGE_DRAGONS_BREATH)
            return false;

        return true;
    }

    // "once per cast, not once per target hit" - OnProc (once per Spell::cast(), regardless of how
    // many targets the ProcEventInfo's own damageInfo covers) rather than OnEffectProc, which would
    // fire once per matching effect per target for a multi-target spell like Flamestrike.
    void HandleProc(ProcEventInfo& eventInfo)
    {
        Player* caster = eventInfo.GetActor()->ToPlayer();
        if (!caster)
            return;

        int32 reduction = (eventInfo.GetHitMask() & PROC_HIT_CRITICAL) ? -2000 : -1000;
        caster->GetSpellHistory()->ModifyCooldown(SPELL_MAGE_DRAGONS_BREATH, reduction);
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_mage_playing_with_fire::CheckProc);
        OnProc += AuraProcFn(spell_mage_playing_with_fire::HandleProc);
    }
};

// -44449 - Burnout
// Fire Mage rework sec 5 (6,0) Burnout capstone (rank 3 only - EFFECT_1's DUMMY marker on THIS
// SAME aura instance is 0 on ranks 1/2, 1 on rank 3, so CheckProc rejects ranks 1/2 without an
// icon lookup): a direct Fire crit on a target with the caster's Ignite gives the 6% buff, a direct
// non-Fire magic crit on it the explosion. Crits only: the stock spell_proc row -44449 asks for them
// (HitMask 2), on purpose (user ruling 42, 2026-11-25).
class spell_mage_burnout_capstone : public AuraScript
{
    PrepareAuraScript(spell_mage_burnout_capstone);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_MAGE_BURNOUT_DAMAGE_BUFF, SPELL_MAGE_BURNOUT_EXPLOSION, SPELL_MAGE_BURNOUT_EXPLOSION_ICD });
    }

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        AuraEffect const* capstone = GetEffect(EFFECT_1);
        if (!capstone || !capstone->GetAmount())
            return false;

        DamageInfo* damageInfo = eventInfo.GetDamageInfo();
        if (!damageInfo || !damageInfo->GetSpellInfo() || !damageInfo->GetDamage())
            return false;
        if (eventInfo.GetTypeMask() & PROC_FLAG_DONE_PERIODIC)
            return false;

        return damageInfo->GetSpellInfo()->DmgClass == SPELL_DAMAGE_CLASS_MAGIC;
    }

    void HandleProc(AuraEffect const* /*aurEff*/, ProcEventInfo& eventInfo)
    {
        PreventDefaultAction();

        Unit* caster = eventInfo.GetActor();
        Unit* target = eventInfo.GetProcTarget();
        if (!caster || !target)
            return;

        // Both clauses require the target to actually be afflicted by the caster's own Ignite.
        if (!Mage::GetIgniteRemaining(caster, target))
            return;

        SpellInfo const* spellInfo = eventInfo.GetDamageInfo()->GetSpellInfo();
        if (spellInfo->GetSchoolMask() & SPELL_SCHOOL_MASK_FIRE)
        {
            caster->CastSpell(caster, SPELL_MAGE_BURNOUT_DAMAGE_BUFF, true);
            return;
        }

        // Non-Fire magic damage - the explosion, 6 sec ICD (user call 2026-09-15), 50% of the
        // bank, bank not consumed.
        if (caster->HasAura(SPELL_MAGE_BURNOUT_EXPLOSION_ICD))
            return;

        uint32 damage = CalculatePct(Mage::GetIgniteRemaining(caster, target), 50);
        if (!damage)
            return;

        caster->CastSpell(caster, SPELL_MAGE_BURNOUT_EXPLOSION_ICD, true);
        caster->CastCustomSpell(SPELL_MAGE_BURNOUT_EXPLOSION, SPELLVALUE_BASE_POINT0, int32(damage), target, true);
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_mage_burnout_capstone::CheckProc);
        // EFFECT_0 is a DUMMY since warlock-rework A1/A2 moved the crit-damage SpellMod onto the
        // hidden passives 200686-200688.
        OnEffectProc += AuraEffectProcFn(spell_mage_burnout_capstone::HandleProc, EFFECT_0, SPELL_AURA_DUMMY);
    }
};

// 200107 - Blazing Speed (rank 3)
// Fire Mage rework sec 5 (7,0) Blazing Speed capstone - "Taking direct damage while below 35%
// health dispels all movement impairing effects and increases your movement speed by 50% and your
// haste by 20% for 6 sec. While active, you can cast non-channeled Fire spells while moving. This
// effect can only occur every 30 sec." Bound to rank 3 alone (200107 is the only rank with proc
// fields set - Phase 3 data). The cast-while-moving half is Mage::CanCastWhileMoving (Spell.cpp
// hook), not this script.
class spell_mage_blazing_speed_capstone : public AuraScript
{
    PrepareAuraScript(spell_mage_blazing_speed_capstone);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_MAGE_BLAZING_SPEED_ESCAPE, SPELL_MAGE_BLAZING_SPEED_ESCAPE_ICD });
    }

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        DamageInfo* damageInfo = eventInfo.GetDamageInfo();
        if (!damageInfo || !damageInfo->GetDamage())
            return false;
        if (eventInfo.GetTypeMask() & PROC_FLAG_DONE_PERIODIC)
            return false;

        Unit* target = GetTarget();
        if (!target->HealthBelowPct(35))
            return false;

        return !target->HasAura(SPELL_MAGE_BLAZING_SPEED_ESCAPE_ICD);
    }

    void HandleProc(AuraEffect const* /*aurEff*/, ProcEventInfo& /*eventInfo*/)
    {
        PreventDefaultAction();

        Unit* target = GetTarget();
        target->RemoveMovementImpairingAuras(true);
        target->CastSpell(target, SPELL_MAGE_BLAZING_SPEED_ESCAPE, true);
        target->CastSpell(target, SPELL_MAGE_BLAZING_SPEED_ESCAPE_ICD, true);
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_mage_blazing_speed_capstone::CheckProc);
        OnEffectProc += AuraEffectProcFn(spell_mage_blazing_speed_capstone::HandleProc, EFFECT_2, SPELL_AURA_DUMMY);
    }
};

// 2948 - Scorch
// Fire Mage rework sec 5 (7,1) Fanned Flames - "This Scorch adds 100% of its damage to your
// Ignite even if it does not critically strike." Instant cast + 100% increased damage themselves
// are plain SpellMods on the buff (200118); this script only handles what SpellMods can't: the
// non-crit-conditional Ignite banking, and consuming the buff (ProcCharges=0, same as Firestarter/
// Hot Streak's Pyroblast - see those scripts' own comments).
class spell_mage_scorch : public SpellScript
{
    PrepareSpellScript(spell_mage_scorch);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_MAGE_FANNED_FLAMES_READY });
    }

    void HandleFannedFlamesBanking(SpellEffIndex /*effIndex*/)
    {
        Unit* caster = GetCaster();
        Unit* target = GetHitUnit();
        if (!caster || !target || !caster->HasAura(SPELL_MAGE_FANNED_FLAMES_READY))
            return;

        int32 damage = GetHitDamage();
        if (damage > 0)
            Mage::AddIgniteDamage(caster, target, uint32(damage));
    }

    void ConsumeFannedFlames()
    {
        Unit* caster = GetCaster();
        if (caster && caster->HasAura(SPELL_MAGE_FANNED_FLAMES_READY))
            caster->RemoveAurasDueToSpell(SPELL_MAGE_FANNED_FLAMES_READY);
    }

    void Register() override
    {
        OnEffectHitTarget += SpellEffectFn(spell_mage_scorch::HandleFannedFlamesBanking, EFFECT_0, SPELL_EFFECT_SCHOOL_DAMAGE);
        AfterCast += SpellCastFn(spell_mage_scorch::ConsumeFannedFlames);
    }
};

// 2120 - Flamestrike
// Fire Mage rework sec 5 (8,0) Firestarter capstone - the instant/free/+30% damage buff (54741) is
// plain SpellMods (ProcCharges=0), so this script's only job is consuming it after the cast it
// empowered - same pattern as spell_mage_scorch/spell_mage_pyroblast above.
class spell_mage_flamestrike : public SpellScript
{
    PrepareSpellScript(spell_mage_flamestrike);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_MAGE_FIRESTARTER_BUFF });
    }

    void ConsumeFirestarter()
    {
        Unit* caster = GetCaster();
        if (caster && caster->HasAura(SPELL_MAGE_FIRESTARTER_BUFF))
            caster->RemoveAurasDueToSpell(SPELL_MAGE_FIRESTARTER_BUFF);
    }

    void Register() override
    {
        AfterCast += SpellCastFn(spell_mage_flamestrike::ConsumeFirestarter);
    }
};

// 2120 - Flamestrike (AuraScript half - Flamestrike's own persistent-area periodic-damage aura,
// EFFECT_1, per flamestrike_2120's own DSL definition).
// 2026-09-16 tree review (1,1) Scorched Earth - "Enemies standing in your Flamestrike take 5/10%
// increased damage from your Fire spells." Bound as a SECOND spell_script_names row on 2120
// alongside spell_mage_flamestrike above (a SpellScript and an AuraScript on the same spell id is
// a normal, independently-loaded pair in this engine - see ObjectMgr::LoadSpellScripts). Hooking
// the persistent-area aura directly (rather than spell_mage_flamestrike's own OnEffectHitTarget)
// is deliberate: a DynamicObject-backed persistent area aura re-scans its radius for the rest of
// its duration and applies to later entrants too, not just the targets resolved at the original
// cast - OnEffectHitTarget only ever sees the latter.
class spell_mage_flamestrike_vulnerability : public AuraScript
{
    PrepareAuraScript(spell_mage_flamestrike_vulnerability);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_MAGE_SCORCHED_EARTH_VULN });
    }

    void ApplyVulnerability(AuraEffect const* aurEff, AuraEffectHandleModes /*mode*/)
    {
        Unit* caster = GetCaster();
        Unit* target = GetTarget();
        if (!caster || !target)
            return;

        // Scorched Earth's rank marker (200121/200122) - EFFECT_2 DUMMY carries the vulnerability
        // percentage (5/10). No aura, no talent invested, nothing to apply.
        AuraEffect const* marker = caster->GetAuraEffect(SPELL_AURA_DUMMY, SPELLFAMILY_MAGE, MAGE_ICON_SCORCHED_EARTH, EFFECT_2);
        if (!marker)
            return;

        int32 amount = marker->GetAmount();
        caster->CastCustomSpell(SPELL_MAGE_SCORCHED_EARTH_VULN, SPELLVALUE_BASE_POINT0, amount, target, true, nullptr, aurEff);
    }

    void Register() override
    {
        OnEffectApply += AuraEffectApplyFn(spell_mage_flamestrike_vulnerability::ApplyVulnerability, EFFECT_1, SPELL_AURA_PERIODIC_DAMAGE, AURA_EFFECT_HANDLE_REAL_OR_REAPPLY_MASK);
    }
};

// 200124/200125/200126 - Stoking the Fire (9,1), all 3 ranks bound to this one class.
// 2026-09-16 tree review - "Each Fire spell you cast increases your Fire damage by 1%, stacking
// up to 3/6/9 times." EFFECT_0 DUMMY + a spell_proc row (procs_on, dbc-tools) scoped to
// SchoolMask Fire + PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG + PROC_SPELL_PHASE_CAST - fires on
// every successful Fire-school damaging cast, not on hit (design call 2026-09-16: stacks apply on
// cast, matching Kindling/Hot Streak's own "trigger on the event, not on damage landing"
// convention). Internal vehicle casts (Ignite's tick payout, Flashpoint's detonation, Burnout's
// explosion) are all cast with the simple-bool `CastCustomSpell(..., true)` overload, which maps
// to TRIGGERED_FULL_MASK - TRIGGERED_DISALLOW_PROC_EVENTS is part of that mask, so none of them
// generate proc events here; nothing to filter out.
//
// **Explicit CastSpell here, not the native PROC_TRIGGER_SPELL aura type.** An earlier pass had
// each rank spell's own EFFECT_0 be PROC_TRIGGER_SPELL (trigger_spell = the matching buff),
// letting the engine auto-cast on proc with no C++ at all - the same zero-script shape stock
// Improved Scorch's own vulnerability proc (22959) uses. Live sim testing (2026-09-16,
// FireMageSim.20260916-025235.report.json's raw auraEvents) showed that path doesn't refresh-and-
// stack an existing CumulativeAura: every proc logged as an `applied: false` immediately followed
// by `applied: true`, both at stackAmount 1, never climbing toward the rank's cap.
// AuraEffect::HandleProcTriggerSpellAuraProc's own triggered CastSpell call looks identical in
// shape to any other triggered cast, so the exact reason isn't nailed down further here - but
// Kindling's own stacking buff (4.2), granted via an explicit Mage::GrantKindling() -> CastSpell
// rather than a native proc trigger, reaches 25 stacks correctly in the same sim harness. This
// class reproduces that same explicit-CastSpell shape instead of chasing the engine bug further.
class spell_mage_stoking_the_fire : public AuraScript
{
    PrepareAuraScript(spell_mage_stoking_the_fire);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_MAGE_STOKING_THE_FIRE_BUFF_R1, SPELL_MAGE_STOKING_THE_FIRE_BUFF_R2, SPELL_MAGE_STOKING_THE_FIRE_BUFF_R3 });
    }

    void HandleProc(AuraEffect const* aurEff, ProcEventInfo& /*eventInfo*/)
    {
        PreventDefaultAction();

        uint32 buffId;
        switch (GetId())
        {
            case SPELL_MAGE_STOKING_THE_FIRE_R1: buffId = SPELL_MAGE_STOKING_THE_FIRE_BUFF_R1; break;
            case SPELL_MAGE_STOKING_THE_FIRE_R2: buffId = SPELL_MAGE_STOKING_THE_FIRE_BUFF_R2; break;
            case SPELL_MAGE_STOKING_THE_FIRE_R3: buffId = SPELL_MAGE_STOKING_THE_FIRE_BUFF_R3; break;
            default:
                return;
        }

        GetTarget()->CastSpell(GetTarget(), buffId, true, nullptr, aurEff);
    }

    void Register() override
    {
        OnEffectProc += AuraEffectProcFn(spell_mage_stoking_the_fire::HandleProc, EFFECT_0, SPELL_AURA_DUMMY);
    }
};

// 200111 - Flashpoint
// Fire Mage rework sec 5 (10,1) Flashpoint - "Detonates your Ignite on the target, dealing 5 times
// its remaining damage instantly and half that amount to all enemies within 8 yards. This damage
// cannot be a critical strike... Consumes the Ignite entirely."
class spell_mage_flashpoint : public SpellScript
{
    PrepareSpellScript(spell_mage_flashpoint);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_MAGE_FLASHPOINT_DAMAGE });
    }

    void HandleDetonate(SpellEffIndex /*effIndex*/)
    {
        Unit* caster = GetCaster();
        Unit* target = GetHitUnit();
        if (!caster || !target)
            return;

        uint32 bank = Mage::ConsumeIgnite(caster, target);
        if (!bank)
            return;

        // EFFECT_0's BasePoints (200111, dbc-tools) is the Ignite multiplier, not a display
        // amount - GetEffectValue() is this spell's own damage member, populated from
        // Effects[EFFECT_0].CalcValue() before this hook runs (Spell::HandleEffects).
        int32 primary = int32(bank * GetEffectValue());
        int32 splash = primary / 2;
        caster->CastCustomSpell(target, SPELL_MAGE_FLASHPOINT_DAMAGE, &primary, &splash, nullptr, true);
    }

    void Register() override
    {
        OnEffectHitTarget += SpellEffectFn(spell_mage_flashpoint::HandleDetonate, EFFECT_0, SPELL_EFFECT_DUMMY);
    }
};

// -44457 - Living Bomb
class spell_mage_living_bomb : public AuraScript
{
    PrepareAuraScript(spell_mage_living_bomb);

    bool Validate(SpellInfo const* spell) override
    {
        if (!sSpellMgr->GetSpellInfo(uint32(spell->Effects[EFFECT_1].CalcValue())))
            return false;
        return ValidateSpellInfo({ SPELL_MAGE_FANNED_FLAMES_READY, SPELL_MAGE_FANNED_FLAMES_ICD });
    }

    void AfterRemove(AuraEffect const* aurEff, AuraEffectHandleModes /*mode*/)
    {
        AuraRemoveMode removeMode = GetTargetApplication()->GetRemoveMode();
        if (removeMode != AURA_REMOVE_BY_ENEMY_SPELL && removeMode != AURA_REMOVE_BY_EXPIRE)
            return;

        if (Unit* caster = GetCaster())
            caster->CastSpell(GetTarget(), uint32(aurEff->GetAmount()),
                TriggerCastFlags(TRIGGERED_FULL_MASK | TRIGGERED_DONT_ENTER_COMBAT), nullptr, aurEff);
    }

    // Fire Mage rework sec 5 (7,1) Fanned Flames - "Your Living Bomb periodic damage has a
    // 15/30/45% chance to make your next Scorch instant cast and deal 100% increased damage."
    // Icon 3173, 2.5 sec ICD (deliberately below Living Bomb's 3 sec tick interval - sec 6 (7,1) -
    // so consecutive ticks on the same target don't collide on one ICD window). Living Bomb has no
    // target cap, so per-target-per-tick rolling is itself the AoE throttle.
    void HandleFannedFlames(AuraEffect const* /*aurEff*/)
    {
        Unit* caster = GetCaster();
        if (!caster)
            return;

        AuraEffect const* marker = caster->GetAuraEffect(SPELL_AURA_DUMMY, SPELLFAMILY_MAGE, MAGE_ICON_FANNED_FLAMES, EFFECT_0);
        if (!marker || !marker->GetAmount())
            return;

        // Hidden self-buff ICD (200120, checked via HasAura), same idiom as Netherwind Presence's
        // own 30s marker (200091) - not a plain cooldown-check because this needs a *duration*
        // shorter than Living Bomb's own tick interval, not a per-spell-id cooldown.
        if (caster->HasAura(SPELL_MAGE_FANNED_FLAMES_ICD))
            return;

        // Proc Chance applies (S22; fire-mage-rework.md: Fanned Flames and Tinderbox scale with it)
        if (!RollMageProcChance(caster, float(marker->GetAmount())))
            return;

        caster->CastSpell(caster, SPELL_MAGE_FANNED_FLAMES_ICD, true);
        // Custom: gear-scaling GS2 (Systems.md section 5) - the 2.5 s marker lasts 2.5 s / (1 + Proc Chance).
        ProcChanceCooldown::ScaleMarkerAura(caster->GetAura(SPELL_MAGE_FANNED_FLAMES_ICD), float(marker->GetAmount()));
        caster->CastSpell(caster, SPELL_MAGE_FANNED_FLAMES_READY, true);
    }

    void Register() override
    {
        AfterEffectRemove += AuraEffectRemoveFn(spell_mage_living_bomb::AfterRemove, EFFECT_1, SPELL_AURA_DUMMY, AURA_EFFECT_HANDLE_REAL);
        OnEffectPeriodic += AuraEffectPeriodicFn(spell_mage_living_bomb::HandleFannedFlames, EFFECT_0, SPELL_AURA_PERIODIC_DAMAGE);
    }
};

// -1463 - Mana Shield
class spell_mage_mana_shield : public spell_mage_incanters_absorbtion_base_AuraScript
{
    PrepareAuraScript(spell_mage_mana_shield);

    void CalculateAmount(AuraEffect const* /*aurEff*/, int32& amount, bool& canBeRecalculated)
    {
        canBeRecalculated = false;
        if (Unit* caster = GetCaster())
        {
            // Custom: +80.53% from sp bonus x the potency rebase's spell power b (1.93, S7b) = 155.42%, like a
            // generated spell power coefficient; the base (1463's base points) took a (level60-stat-curve HANDOFF
            // 1.9, LS5b ruling 7).
            float bonus = 1.5542f;

            bonus *= caster->SpellBaseDamageBonusDone(GetSpellInfo()->GetSchoolMask());
            bonus *= caster->CalculateLevelPenalty(GetSpellInfo());

            amount += int32(bonus);
        }
    }

    void Register() override
    {
        DoEffectCalcAmount += AuraEffectCalcAmountFn(spell_mage_mana_shield::CalculateAmount, EFFECT_0, SPELL_AURA_MANA_SHIELD);
        AfterEffectManaShield += AuraEffectManaShieldFn(spell_mage_mana_shield::Trigger, EFFECT_0);
    }
};

// -29074 - Master of Elements
class spell_mage_master_of_elements : public AuraScript
{
    PrepareAuraScript(spell_mage_master_of_elements);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_MAGE_MASTER_OF_ELEMENTS_ENERGIZE, SPELL_MAGE_LIVING_BOMB_R1 });
    }

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        DamageInfo* damageInfo = eventInfo.GetDamageInfo();
        if (!damageInfo || !damageInfo->GetSpellInfo())
            return false;

        return true;
    }

    void HandleProc(AuraEffect const* aurEff, ProcEventInfo& eventInfo)
    {
        PreventDefaultAction();

        SpellInfo const* spellInfo = eventInfo.GetDamageInfo()->GetSpellInfo();

        // Living Bomb explosion has no mana cost, use the aura spell's cost instead
        if (spellInfo->SpellFamilyName == SPELLFAMILY_MAGE
            && spellInfo->SpellIconID == MAGE_ICON_LIVING_BOMB
            && !spellInfo->ManaCost && !spellInfo->ManaCostPercentage)
        {
            uint8 rank = sSpellMgr->GetSpellRank(spellInfo->Id);
            spellInfo = sSpellMgr->GetSpellInfo(
                sSpellMgr->GetSpellWithRank(SPELL_MAGE_LIVING_BOMB_R1, rank));
            if (!spellInfo)
                return;
        }

        // Use base mana cost (ManaCost + ManaCostPercentage) without spell mods,
        // as the talent refunds based on "base mana cost"
        int32 mana = spellInfo->ManaCost + int32(CalculatePct(GetTarget()->GetCreateMana(), spellInfo->ManaCostPercentage));
        mana = CalculatePct(mana, aurEff->GetAmount());

        if (mana > 0)
        {
            GetTarget()->CastCustomSpell(SPELL_MAGE_MASTER_OF_ELEMENTS_ENERGIZE, SPELLVALUE_BASE_POINT0, mana, GetTarget(), true, nullptr, aurEff);
        }
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_mage_master_of_elements::CheckProc);
        OnEffectProc += AuraEffectProcFn(spell_mage_master_of_elements::HandleProc, EFFECT_0, SPELL_AURA_DUMMY);
    }
};

enum SilvermoonPolymorph
{
    NPC_AUROSALIA   = 18744,
};

/// @todo move out of here and rename - not a mage spell
// 32826 - Polymorph (Visual)
class spell_mage_polymorph_cast_visual : public SpellScript
{
    PrepareSpellScript(spell_mage_polymorph_cast_visual);

    static const uint32 PolymorhForms[6];

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        // check if spell ids exist in dbc
        for (uint32 i = 0; i < 6; ++i)
            if (!sSpellMgr->GetSpellInfo(PolymorhForms[i]))
                return false;
        return true;
    }

    void HandleDummy(SpellEffIndex /*effIndex*/)
    {
        if (Unit* target = GetCaster()->FindNearestCreature(NPC_AUROSALIA, 30.0f))
            if (target->IsCreature())
                target->CastSpell(target, PolymorhForms[urand(0, 5)], true);
    }

    void Register() override
    {
        OnEffectHitTarget += SpellEffectFn(spell_mage_polymorph_cast_visual::HandleDummy, EFFECT_0, SPELL_EFFECT_DUMMY);
    }
};

const uint32 spell_mage_polymorph_cast_visual::spell_mage_polymorph_cast_visual::PolymorhForms[6] =
{
    SPELL_MAGE_SQUIRREL_FORM,
    SPELL_MAGE_GIRAFFE_FORM,
    SPELL_MAGE_SERPENT_FORM,
    SPELL_MAGE_DRAGONHAWK_FORM,
    SPELL_MAGE_WORGEN_FORM,
    SPELL_MAGE_SHEEP_FORM
};

// 31687 - Summon Water Elemental
class spell_mage_summon_water_elemental : public SpellScript
{
    PrepareSpellScript(spell_mage_summon_water_elemental)
    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo(
            {
                SPELL_MAGE_GLYPH_OF_ETERNAL_WATER,
                SPELL_MAGE_SUMMON_WATER_ELEMENTAL_TEMPORARY,
                SPELL_MAGE_SUMMON_WATER_ELEMENTAL_PERMANENT
            });
    }

    void HandleDummy(SpellEffIndex /*effIndex*/)
    {
        Unit* caster = GetCaster();

        if (Creature* pet = ObjectAccessor::GetCreature(*caster, caster->GetPetGUID()))
            if (!pet->IsAlive())
                pet->ToTempSummon()->UnSummon();

        // Glyph of Eternal Water
        if (caster->HasAura(SPELL_MAGE_GLYPH_OF_ETERNAL_WATER))
            caster->CastSpell(caster, SPELL_MAGE_SUMMON_WATER_ELEMENTAL_PERMANENT, true);
        else
            caster->CastSpell(caster, SPELL_MAGE_SUMMON_WATER_ELEMENTAL_TEMPORARY, true);

        if (Creature* pet = ObjectAccessor::GetCreature(*caster, caster->GetPetGUID()))
            if (pet->GetCharmInfo() && caster->ToPlayer())
            {
                pet->GetSpellHistory()->ResetAllCooldowns();
                SpellInfo const* spellInfo = sSpellMgr->GetSpellInfo(31707);
                pet->GetCharmInfo()->ToggleCreatureAutocast(spellInfo, true);
                pet->GetCharmInfo()->SetSpellAutocast(spellInfo, true);
                // the forced state above is the default the elemental always arrives with; a remembered off wins
                ApplySavedPetAutocast(caster->ToPlayer(), pet);
                caster->ToPlayer()->CharmSpellInitialize();
            }
    }

    void Register() override
    {
        OnEffectHit += SpellEffectFn(spell_mage_summon_water_elemental::HandleDummy, EFFECT_0, SPELL_EFFECT_DUMMY);
    }
};

// 33395 - Water Elemental: Freeze
// docs/frost-mage-redesign.md sec 2 ("Water Elemental: Freeze"): "Against targets immune to
// freeze effects, grants the owner 1 Fingers of Frost charge instead of applying the freeze."
// "Autocast: Removed" needed no code or data change here - 33395's pulled AttributesEx (see
// npc.csv's raw_overrides on this row) already carries SPELL_ATTR1_NO_AUTOCAST_AI, so
// SpellInfo::IsAutocastable() is already false and CharmInfo::InitCharmCreateSpells never calls
// ToggleCreatureAutocast for this spell - the pet already can't self-cast it. This script is only
// the immune-target half of the item.
class spell_mage_water_elemental_freeze : public SpellScript
{
    PrepareSpellScript(spell_mage_water_elemental_freeze);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_MAGE_FINGERS_OF_FROST_CHARGES });
    }

    void GrantFingersOfFrostOnImmune()
    {
        Unit* caster = GetCaster();
        Unit* target = GetHitUnit();
        if (!caster || !target)
            return;

        // Effect 1 is the SPELL_AURA_MOD_ROOT ("frozen in place") effect - Effect 0's damage
        // always lands regardless of freeze immunity, matching the live spell description ("Damage
        // caused may interrupt the effect").
        if (!target->IsImmunedToSpellEffect(GetSpellInfo(), EFFECT_1, caster))
            return;

        Unit* owner = caster->GetOwner();
        if (!owner)
            return;

        owner->CastSpell(owner, SPELL_MAGE_FINGERS_OF_FROST_CHARGES, true);
    }

    void Register() override
    {
        OnHit += SpellHitFn(spell_mage_water_elemental_freeze::GrantFingersOfFrostOnImmune);
    }
};

// 74396 - Fingers of Frost
class spell_mage_fingers_of_frost : public AuraScript
{
    PrepareAuraScript(spell_mage_fingers_of_frost);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_MAGE_FINGERS_OF_FROST_AURASTATE_AURA });
    }

    void PrepareProc(ProcEventInfo& eventInfo)
    {
        // A channel start (e.g. Blizzard) must not consume a charge; its triggered ticks do.
        if (Spell const* spell = eventInfo.GetProcSpell())
        {
            // Upstream #28609: the CAST-phase filter moved into spell_proc (SpellPhaseMask = 1 for 74396).
            bool prevent = !spell->IsTriggered() && spell->GetSpellInfo()->IsChanneled();

            // Custom: Shattering Cold guard (docs/frost-mage-redesign.md: "Not consumed while Shattering
            // Cold is active on the target") - same guard FrostMageRework::
            // ConsumeFingersOfFrostIfSoleSource applies for Glacial Spike's explicit consumption
            // path, mirrored here for the generic spell_proc-driven consumption every other Frost
            // spell goes through. GetTarget() is this aura's owner, i.e. the caster holding the
            // charge - Shattering Cold is caster-scoped, so it's checked by that caster's GUID.
            if (!prevent)
                if (Unit* target = eventInfo.GetProcTarget())
                    if (FrostMageRework::HasShatteringCold(target, GetTarget()->GetGUID()))
                        prevent = true;

            if (prevent)
                PreventDefaultAction();
        }
    }

    void OnRemove(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        GetTarget()->RemoveAurasDueToSpell(SPELL_MAGE_FINGERS_OF_FROST_AURASTATE_AURA);
    }

    void Register() override
    {
        DoPrepareProc += AuraProcFn(spell_mage_fingers_of_frost::PrepareProc);
        AfterEffectRemove += AuraEffectRemoveFn(spell_mage_fingers_of_frost::OnRemove, EFFECT_0, SPELL_AURA_DUMMY, AURA_EFFECT_HANDLE_REAL);
    }
};

// -31571 - Arcane Potency
class spell_mage_arcane_potency : public AuraScript
{
    PrepareAuraScript(spell_mage_arcane_potency);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo(
            {
                SPELL_MAGE_ARCANE_POTENCY_RANK_1,
                SPELL_MAGE_ARCANE_POTENCY_RANK_2
            });
    }

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        SpellInfo const* spellInfo = eventInfo.GetSpellInfo();
        if (!spellInfo)
            return false;

        // Only proc on Clearcasting or Presence of Mind
        if (spellInfo->SpellIconID != MAGE_ICON_CLEARCASTING && spellInfo->SpellIconID != MAGE_ICON_PRESENCE_OF_MIND)
            return false;

        return true;
    }

    void HandleProc(AuraEffect const* aurEff, ProcEventInfo& /*eventInfo*/)
    {
        PreventDefaultAction();
        uint32 spellId = GetSpellInfo()->GetRank() == 1 ? SPELL_MAGE_ARCANE_POTENCY_RANK_1 : SPELL_MAGE_ARCANE_POTENCY_RANK_2;
        GetTarget()->CastSpell(GetTarget(), spellId, true, nullptr, aurEff);
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_mage_arcane_potency::CheckProc);
        OnEffectProc += AuraEffectProcFn(spell_mage_arcane_potency::HandleProc, EFFECT_0, SPELL_AURA_DUMMY);
    }
};

// Fire Mage rework sec 5 (6,1) Combustion - "fully replaces the original charge-based version...
// the old 'lasts until 3 non-periodic critical strikes' behavior is removed" (sec 6, (6,1)).
// Combustion is now a fixed 10 sec buff (crit chance + crit damage bonus, both plain SpellMods on
// its own aura, Phase 2 data) with no stacking/consumption logic left to script - the old
// spell_mage_combustion class (and its dependency on SPELL_MAGE_COMBUSTION_PROC, 28682) is removed
// outright rather than left dead. Its spell_script_names row is base client data (not owned by the
// DSL); a hand-written DELETE for it ships in the same pending migration as this change.

// -31656 - Empowered Fire
class spell_mage_empowered_fire : public AuraScript
{
    PrepareAuraScript(spell_mage_empowered_fire);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_MAGE_EMPOWERED_FIRE_PROC });
    }

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        SpellInfo const* spellInfo = eventInfo.GetSpellInfo();
        if (!spellInfo)
            return false;

        // Only proc on Ignite - since the Fire Mage rework's accumulator the damage is dealt by the
        // Ignite tick spell (200098), not the aura (12654) itself. Sec 7.2's rework of this talent
        // (33/66/100% chance, 1% base mana) is a Phase 3 item; the stock behaviour is kept until
        // then.
        return spellInfo->Id == SPELL_MAGE_IGNITE || spellInfo->Id == SPELL_MAGE_IGNITE_TICK;
    }

    void HandleProc(AuraEffect const* aurEff, ProcEventInfo& /*eventInfo*/)
    {
        PreventDefaultAction();

        Unit* target = GetTarget();

        // Fire Mage rework sec 5 (7,2) Empowered Fire - "Each time your Ignite talent causes
        // damage, you have a 33/66/100% chance to regain 1% of your base mana." Chance is
        // EFFECT_1's DUMMY marker (Phase 2 data) on THIS SAME aura (whichever rank is actually
        // talented - GetEffect, not a separate icon lookup, since aurEff already IS that rank's
        // instance); 1% is fixed regardless of rank (sec 6 (7,2): "reduced from 2% to 1% of base
        // mana... because Ignite's tick rate doubled"). S22: this is the one roll, with Proc Chance; the
        // spell_proc row's Chance is 100, so the engine's own roll always passes.
        AuraEffect const* chanceMarker = GetEffect(EFFECT_1);
        if (!chanceMarker || !RollMageProcChance(target, float(chanceMarker->GetAmount())))
            return;

        int32 mana = int32(CalculatePct(target->GetCreateMana(), 1));
        target->CastCustomSpell(SPELL_MAGE_EMPOWERED_FIRE_PROC, SPELLVALUE_BASE_POINT0, mana, target, true, nullptr, aurEff);
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_mage_empowered_fire::CheckProc);
        // EFFECT_0 is the +7/14/20% direct damage modifier since balance 1107 (2026-11-07); it was the flat
        // BONUS_MULTIPLIER coefficient bonus before.
        OnEffectProc += AuraEffectProcFn(spell_mage_empowered_fire::HandleProc, EFFECT_0, SPELL_AURA_ADD_PCT_MODIFIER);
    }
};

// 48108 - Hot Streak, 57761 - Fireball!
class spell_mage_gen_extra_effects : public AuraScript
{
    PrepareAuraScript(spell_mage_gen_extra_effects);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo(
            {
                SPELL_MAGE_T8_4P_BONUS,
                SPELL_MAGE_T10_2P_BONUS,
                SPELL_MAGE_T10_2P_BONUS_EFFECT
            });
    }

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        Unit* caster = eventInfo.GetActor();
        // prevent double proc on Arcane Missiles
        if (GetSpellInfo()->Id == SPELL_MAGE_HOT_STREAK_PROC && caster->HasAura(SPELL_MAGE_T8_4P_BONUS))
        {
            SpellInfo const* spellInfo = eventInfo.GetSpellInfo();
            if (spellInfo && spellInfo->SpellFamilyName == SPELLFAMILY_MAGE &&
                (spellInfo->SpellFamilyFlags[0] & 0x00000800)) // Arcane Missiles
                return false;
        }

        // T8 4P bonus: chance to not consume the proc
        if (AuraEffect const* aurEff = caster->GetAuraEffect(SPELL_MAGE_T8_4P_BONUS, EFFECT_0))
            if (roll_chance_i(aurEff->GetAmount()))
                return false;

        return true;
    }

    void HandleProc(ProcEventInfo& eventInfo)
    {
        Unit* caster = eventInfo.GetActor();
        // T10 2P bonus: apply pushing the limit on proc consumption
        if (caster->HasAura(SPELL_MAGE_T10_2P_BONUS))
            caster->CastSpell(caster, SPELL_MAGE_T10_2P_BONUS_EFFECT, true);
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_mage_gen_extra_effects::CheckProc);
        OnProc += AuraProcFn(spell_mage_gen_extra_effects::HandleProc);
    }
};

// 56372 - Glyph of Ice Block
class spell_mage_glyph_of_ice_block : public AuraScript
{
    PrepareAuraScript(spell_mage_glyph_of_ice_block);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_MAGE_FROST_NOVA });
    }

    void HandleProc(AuraEffect const* /*aurEff*/, ProcEventInfo& /*eventInfo*/)
    {
        PreventDefaultAction();
        Player* player = GetTarget()->ToPlayer();
        if (!player)
            return;

        // Reset cooldowns on Frost Nova and all its ranks
        SpellInfo const* frostNovaInfo = sSpellMgr->GetSpellInfo(SPELL_MAGE_FROST_NOVA);
        if (!frostNovaInfo)
            return;

        PlayerSpellMap const& spellMap = player->GetSpellMap();
        for (auto const& itr : spellMap)
        {
            SpellInfo const* spellInfo = sSpellMgr->GetSpellInfo(itr.first);
            if (!spellInfo)
                continue;

            // Frost Nova spell family flags: 0x00000040
            if (spellInfo->SpellFamilyName == SPELLFAMILY_MAGE &&
                (spellInfo->SpellFamilyFlags[0] & 0x00000040))
            {
                player->GetSpellHistory()->ResetCooldown(spellInfo->Id, true);
            }
        }
    }

    void Register() override
    {
        OnEffectProc += AuraEffectProcFn(spell_mage_glyph_of_ice_block::HandleProc, EFFECT_0, SPELL_AURA_DUMMY);
    }
};

// 56374 - Glyph of Icy Veins
class spell_mage_glyph_of_icy_veins : public AuraScript
{
    PrepareAuraScript(spell_mage_glyph_of_icy_veins);

    void HandleProc(AuraEffect const* /*aurEff*/, ProcEventInfo& /*eventInfo*/)
    {
        PreventDefaultAction();
        Unit* target = GetTarget();

        // Remove attack speed slows and haste reducting auras
        target->RemoveAurasByType(SPELL_AURA_HASTE_SPELLS);
        target->RemoveAurasByType(SPELL_AURA_MOD_DECREASE_SPEED);
    }

    void Register() override
    {
        OnEffectProc += AuraEffectProcFn(spell_mage_glyph_of_icy_veins::HandleProc, EFFECT_0, SPELL_AURA_DUMMY);
    }
};

// 56375 - Glyph of Polymorph
class spell_mage_glyph_of_polymorph : public AuraScript
{
    PrepareAuraScript(spell_mage_glyph_of_polymorph);

    void HandleProc(AuraEffect const* /*aurEff*/, ProcEventInfo& eventInfo)
    {
        PreventDefaultAction();
        Unit* target = eventInfo.GetProcTarget();
        if (!target)
            return;

        // Remove DoTs from target
        target->RemoveAurasByType(SPELL_AURA_PERIODIC_DAMAGE, ObjectGuid::Empty, target->GetAura(32409), true); // SW:D shall not be removed.
        target->RemoveAurasByType(SPELL_AURA_PERIODIC_DAMAGE_PERCENT, ObjectGuid::Empty, nullptr, true);
        target->RemoveAurasByType(SPELL_AURA_PERIODIC_LEECH, ObjectGuid::Empty, nullptr, true);
    }

    void Register() override
    {
        OnEffectProc += AuraEffectProcFn(spell_mage_glyph_of_polymorph::HandleProc, EFFECT_0, SPELL_AURA_DUMMY);
    }
};

// -44445 - Hot Streak
class spell_mage_hot_streak : public AuraScript
{
    PrepareAuraScript(spell_mage_hot_streak);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_MAGE_HOT_STREAK_PROC, SPELL_MAGE_HEATING_UP });
    }

    void HandleProc(AuraEffect const* aurEff, ProcEventInfo& eventInfo)
    {
        PreventDefaultAction();

        // Custom: Stage HU (2026-10-06) - the streak lives in the visible Heating Up aura (Cataclysm style)
        // instead of a private counter, so players and the Fire bot can see it: a non-crit resets the streak, the
        // first crit shows Heating Up (10 sec, so an unconverted first crit expires), the second turns it into Hot
        // Streak.
        // Fire Mage rework sec 5 (3,2) Hot Streak - "Any time you score 2 non-periodic spell
        // criticals in a row..." is now unconditional (sec 6, (9,1)/Burnout note aside, this
        // talent's own aurEff->GetAmount() is repurposed as the Mastery-scaling % that
        // spell_mage_pyroblast's OnCast snapshot reads - not a proc-chance roll any more; the
        // always-crit is Mage::ApplySpellCritChanceMods).
        // Custom: classless enchants W1 - the rule lives in one place, which the enchants that let other spells count
        // (Hot Hands, Consumed by Fire, Controlled Burn) and Warden of Demonreach's block share.
        MysticEnchants::HotStreak::Advance(GetTarget(), (eventInfo.GetHitMask() & PROC_EX_CRITICAL_HIT) != 0, aurEff);
    }

    // Custom: Stage HU - no Heating Up may outlive the talent (unlearn / respec). The talent aura is
    // permanent, so its removal is never an expiry. A plain removal of a not-present aura is a no-op.
    void HandleRemove(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        GetTarget()->RemoveAurasDueToSpell(SPELL_MAGE_HEATING_UP);
    }

    void Register() override
    {
        OnEffectProc += AuraEffectProcFn(spell_mage_hot_streak::HandleProc, EFFECT_0, SPELL_AURA_DUMMY);
        AfterEffectRemove += AuraEffectRemoveFn(spell_mage_hot_streak::HandleRemove, EFFECT_0, SPELL_AURA_DUMMY,
            AURA_EFFECT_HANDLE_REAL);
    }
};

// 11366 - Pyroblast
// Fire Mage rework sec 5 (3,2) Hot Streak - "This Pyroblast always critically strikes and deals
// increased damage equal to 33/66/100% of your Mastery." The always-crit is a live read of
// HasAura(SPELL_MAGE_HOT_STREAK_PROC) at launch (Mage::ApplySpellCritChanceMods). The Mastery
// damage is bound to this cast here (mage-mastery-fix, 2026-11-10): snapshotted OnCast, which runs
// before HandleLaunchPhase and before the CAST-phase proc that drops Hot Streak's charge (spell_proc
// 48108), then applied OnHit to the direct hit (pre-crit, so the crit and the Ignite it banks
// inherit it) and to the Pyroblast DoT this hit applied - "the Pyroblast's damage" is both parts.
// The DoT lands after the buff is gone, so a live HasAura read could not see it, and a newer Hot
// Streak gained while this Pyroblast is in flight must not count for it. ConsumeHotStreak is a
// fallback removal after the cast.
class spell_mage_pyroblast : public SpellScript
{
    PrepareSpellScript(spell_mage_pyroblast);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_MAGE_HOT_STREAK_PROC, SPELL_MAGE_HOT_STREAK_R1 });
    }

    // Custom: gear-scaling GS5 M1.
    // Hot Streak capstone (GS5 M1, 2026-11-28): only rank 3 carries the Mastery share, its EFFECT_0
    // DUMMY (250 since GS5 S5b, shown as $44448s1 in every rank's Capstone Bonus clause; apps/dbc-tools
    // mage_trigger_spells.py). Ranks 1-2 (and no talent, a respec with the buff up) mean crit only.
    void SnapshotHotStreakMastery()
    {
        _masteryBonusPct = 0.0f;
        Player* player = GetCaster() ? GetCaster()->ToPlayer() : nullptr;
        if (!player || !player->HasAura(SPELL_MAGE_HOT_STREAK_PROC))
            return;

        if (AuraEffect const* talent = player->GetAuraEffect(SPELL_MAGE_HOT_STREAK_R3, EFFECT_0))
            _masteryBonusPct = CalculatePct(player->GetMasteryPercentage(), talent->GetAmount());
        _masteryBonusPct *= MysticEnchants::HotHands::MasteryFactor(player); // Custom: classless enchants W1, Hot Hands
    }

    void ApplyHotStreakMastery()
    {
        if (_masteryBonusPct <= 0.0f)
            return;

        int32 damage = GetHitDamage();
        if (damage > 0)
            SetHitDamage(AddPct(damage, _masteryBonusPct));

        // A refreshed DoT has just had its amount recalculated from scratch (Aura::SetStackAmount),
        // so this never compounds on an earlier Hot Streak Pyroblast's bonus.
        if (Aura* aura = GetHitAura())
            for (uint8 i = 0; i < MAX_SPELL_EFFECTS; ++i)
                if (AuraEffect* dot = aura->GetEffect(i))
                    if (dot->GetAuraType() == SPELL_AURA_PERIODIC_DAMAGE)
                    {
                        int32 amount = dot->GetAmount();
                        dot->ChangeAmount(AddPct(amount, _masteryBonusPct));
                    }
    }

    void ConsumeHotStreak()
    {
        Unit* caster = GetCaster();
        if (caster && caster->HasAura(SPELL_MAGE_HOT_STREAK_PROC))
            caster->RemoveAurasDueToSpell(SPELL_MAGE_HOT_STREAK_PROC);
    }

    void Register() override
    {
        OnCast += SpellCastFn(spell_mage_pyroblast::SnapshotHotStreakMastery);
        OnHit += SpellHitFn(spell_mage_pyroblast::ApplyHotStreakMastery);
        AfterCast += SpellCastFn(spell_mage_pyroblast::ConsumeHotStreak);
    }

private:
    float _masteryBonusPct = 0.0f;
};

// -11185 - Improved Blizzard
class spell_mage_imp_blizzard : public AuraScript
{
    PrepareAuraScript(spell_mage_imp_blizzard);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo(
            {
                SPELL_MAGE_CHILLED_R1,
                SPELL_MAGE_CHILLED_R2,
                SPELL_MAGE_CHILLED_R3
            });
    }

    void HandleProc(AuraEffect const* aurEff, ProcEventInfo& eventInfo)
    {
        PreventDefaultAction();

        uint32 spellId;
        switch (GetSpellInfo()->GetRank())
        {
            case 1: spellId = SPELL_MAGE_CHILLED_R1; break;
            case 2: spellId = SPELL_MAGE_CHILLED_R2; break;
            case 3: spellId = SPELL_MAGE_CHILLED_R3; break;
            default: return;
        }

        Unit* caster = GetTarget();
        if (Unit* target = eventInfo.GetProcTarget())
            caster->CastSpell(target, spellId, true, nullptr, aurEff);

        // Custom: S22 (user ruling 7) - the per-target Fingers of Frost roll on each chill is gone; Blizzard rolls
        // once per tick at half the talent's chance (spell_mage_blizzard_icicles).
    }

    void Register() override
    {
        OnEffectProc += AuraEffectProcFn(spell_mage_imp_blizzard::HandleProc, EFFECT_0, SPELL_AURA_OVERRIDE_CLASS_SCRIPTS);
    }
};

// 61062, 37447 - Improved Mana Gems
class spell_mage_imp_mana_gems : public AuraScript
{
    PrepareAuraScript(spell_mage_imp_mana_gems);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_MAGE_MANA_SURGE });
    }

    void HandleProc(AuraEffect const* aurEff, ProcEventInfo& /*eventInfo*/)
    {
        PreventDefaultAction();
        GetTarget()->CastSpell(GetTarget(), SPELL_MAGE_MANA_SURGE, true, nullptr, aurEff);
    }

    void Register() override
    {
        OnEffectProc += AuraEffectProcFn(spell_mage_imp_mana_gems::HandleProc, EFFECT_1, SPELL_AURA_OVERRIDE_CLASS_SCRIPTS);
    }
};

namespace
{
    // Arcane Mage rework (docs/arcane-mage-rework-design.md), Phase 3 Batch C - shared by
    // spell_mage_clearcasting and spell_mage_missile_barrage_proc below (System Rulings: "Mastery
    // for Arcane scales Missile Barrage's empowered Arcane Missiles and Clearcasting-buffed spells"
    // - one shared hook, Mage::IsArcaneMasteryEmpowered in MageMechanics.cpp; full weight and
    // capstone-only since GS5 M1, 2026-11-28; ARCANE_MASTERY_FACTOR 150% since GS5 S5a, 175% since S14).
    // The marker (200085, "Arcane Mastery") flags an empowered Arcane Missiles *channel*: both
    // buffs are consumed at channel start (Clearcasting in the CAST phase, Missile Barrage in the
    // FINISH phase), before any missile's damage calc runs, so the empowerment has to outlive the
    // proc. It lasts as long as the channel aura: synced here and in the spell_mage_arcane_missiles
    // AuraScript on apply and on refresh, removed with the aura, and dropped by
    // spell_mage_arcane_missiles_spell at the start of every new cast. It only counts for that
    // channel's own missiles. Mastery is read live at each missile's damage calc, so the marker's
    // amount is unused. A Clearcasting-buffed non-channeled spell needs no marker: MageMechanics
    // reads it live at that spell's launch (mage-mastery-fix, 2026-11-10).
    void SyncArcaneMasteryMarker(Unit* caster)
    {
        Aura* marker = caster->GetAura(SPELL_MAGE_ARCANE_MASTERY);
        Aura const* channel = MysticEnchants::Arugal::GetMissilesChannel(caster); // Custom: Shadow Missiles too
        if (!marker || !channel || channel->GetDuration() <= 0)
            return;

        // A second of slack so the marker can never time out ahead of the channel's last missile;
        // the aura's own removal takes it away on time (spell_mage_arcane_missiles). The aura,
        // not the channel Spell (since the 2026-11-27 channel haste ruling both are hasted alike;
        // reading the aura still covers a pushback, which shortens the aura with the channel).
        int32 duration = channel->GetDuration() + 1000;
        marker->SetMaxDuration(duration);
        marker->SetDuration(duration);
    }

    // Custom: gear-scaling GS5 M1 (2026-11-28): the Mastery clause is each talent's capstone, so the marker is granted
    // only when the consuming proc's talent is at its final rank (`capstoneRank`).
    void GrantArcaneMasteryMarker(Unit* caster, uint32 capstoneRank)
    {
        if (!caster->IsPlayer() || !caster->HasAura(capstoneRank))
            return;

        caster->CastSpell(caster, SPELL_MAGE_ARCANE_MASTERY, true);
        SyncArcaneMasteryMarker(caster);
    }
}

// -44404 - Missile Barrage
class spell_mage_missile_barrage : public AuraScript
{
    PrepareAuraScript(spell_mage_missile_barrage);

    // Arcane Mage rework (docs/arcane-mage-rework-design.md, Row 5) - "Arcane Blast, Starfire and
    // Starsurge have a 12/23/35% chance to empower your next Arcane Missiles... Arcane Barrage,
    // Fireball, Frostbolt, Slow and Moonfire have a 6/12/18% chance." Starsurge doesn't exist in
    // this WotLK 3.3.5a ruleset (Cata-era spell) - omitted, same treatment as Arcane Flows' Arcane
    // Orb/Alter Time. Real classmask bits verified live via the DB overlay (see design doc's
    // Progress notes): Arcane Blast dword1 0x20000000, Arcane Barrage dword2 0x8000, Fireball
    // dword1 0x1, Frostbolt dword1 0x20, Slow dword1 0x80000000, Starfire (Druid) dword1 0x4,
    // Moonfire (Druid) dword1 0x2. Replaces the previous "Arcane Blast full chance, any other cast
    // 50%" placeholder (no classmask on the row at all) with the design's actual named list.
    bool CheckProc(ProcEventInfo& eventInfo)
    {
        SpellInfo const* spellInfo = eventInfo.GetSpellInfo();
        if (!spellInfo)
            return false;

        // Guard against Arcane Blast's internal Arcane Blast Stacks self-cast (36032, triggered
        // by spell_mage_arcane_blast::HandleAfterCast) double-satisfying this same classmask
        // check - see the identical guard/comment on spell_mage_netherwind_presence::CheckProc.
        Spell const* procSpell = eventInfo.GetProcSpell();
        if (procSpell && procSpell->IsTriggered())
            return false;

        if (spellInfo->SpellFamilyName == SPELLFAMILY_MAGE)
        {
            // Arcane Blast - full proc chance (100%)
            if (spellInfo->SpellFamilyFlags[0] & 0x20000000)
                return true;

            // Arcane Barrage, Fireball, Frostbolt, Slow - half proc chance
            if ((spellInfo->SpellFamilyFlags[0] & (0x1 | 0x20 | 0x80000000)) || (spellInfo->SpellFamilyFlags[1] & 0x8000))
                return roll_chance_i(50);

            return false;
        }

        if (spellInfo->SpellFamilyName == SPELLFAMILY_DRUID)
        {
            // Starfire - full proc chance (100%)
            if (spellInfo->SpellFamilyFlags[0] & 0x4)
                return true;

            // Moonfire - half proc chance
            if (spellInfo->SpellFamilyFlags[0] & 0x2)
                return roll_chance_i(50);

            return false;
        }

        return false;
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_mage_missile_barrage::CheckProc);
    }
};

// -29441 - Magic Absorption
class spell_mage_magic_absorption : public AuraScript
{
    PrepareAuraScript(spell_mage_magic_absorption);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_MAGE_MAGIC_ABSORPTION_MANA });
    }

    bool CheckProc(ProcEventInfo& /*eventInfo*/)
    {
        return GetTarget()->HasActivePowerType(POWER_MANA);
    }

    void HandleProc(AuraEffect const* aurEff, ProcEventInfo& /*eventInfo*/)
    {
        PreventDefaultAction();
        Unit* target = GetTarget();
        int32 bp = CalculatePct(int32(target->GetMaxPower(POWER_MANA)), aurEff->GetAmount());
        target->CastCustomSpell(SPELL_MAGE_MAGIC_ABSORPTION_MANA, SPELLVALUE_BASE_POINT0, bp, target, true, nullptr, aurEff);
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_mage_magic_absorption::CheckProc);
        OnEffectProc += AuraEffectProcFn(spell_mage_magic_absorption::HandleProc, EFFECT_0, SPELL_AURA_DUMMY);
    }
};

// Fire Mage rework sec 5 (7,0) Blazing Speed - the old proc-trigger escape (stock spell 31643,
// bound to SPELL_AURA_PROC_TRIGGER_SPELL) is gone from every rank's data as of Phase 2 (now plain
// passive haste + leech, with the capstone a separate rank-3-only script - see
// spell_mage_blazing_speed_capstone above). spell_mage_blazing_speed removed outright rather than
// left dead; its spell_script_names row (base client data, "-31641") is retracted by hand in the
// same pending migration.

// -5143 - Arcane Missiles
// Mastery fix review S1: Arcane Missiles 5143 hastes its channel (ATTR5 haste-affects-periodic) but
// used to leave its aura's duration unhasted, so with haste the aura lingered after the channel bar
// ended (no longer: channels: stock hasted duration, fixed ticks, 2026-11-27; kept as a guard for a
// recast that refreshes a still-present aura). A recast in that window refreshes the aura
// (ModStackAmount: REAPPLY mode only, no REAL apply/remove). This SpellScript drops any leftover marker
// before this cast's own Clearcasting (CAST phase) or Missile Barrage (FINISH phase) grant; the AuraScript
// re-syncs the marker on apply and on refresh.
class spell_mage_arcane_missiles_spell : public SpellScript
{
    PrepareSpellScript(spell_mage_arcane_missiles_spell);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_MAGE_ARCANE_MASTERY });
    }

    void DropStaleMasteryMarker()
    {
        GetCaster()->RemoveAurasDueToSpell(SPELL_MAGE_ARCANE_MASTERY);
    }

    void Register() override
    {
        BeforeCast += SpellCastFn(spell_mage_arcane_missiles_spell::DropStaleMasteryMarker);
    }
};

class spell_mage_arcane_missiles : public AuraScript
{
    PrepareAuraScript(spell_mage_arcane_missiles);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_MAGE_T10_2P_BONUS, SPELL_MAGE_T10_2P_BONUS_EFFECT,
            SPELL_MAGE_ARCANE_POTENCY_RANK_1, SPELL_MAGE_ARCANE_POTENCY_RANK_2 });
    }

    // Arcane Mastery marker (see GrantArcaneMasteryMarker): Clearcasting grants it in the CAST
    // phase, just before this channel aura is applied or refreshed - stretch it over the whole
    // channel here (REAL for a fresh aura, REAPPLY for a refreshed lingering one).
    void OnApply(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        Unit* target = GetTarget();
        SyncArcaneMasteryMarker(target);

        // Custom: gear-scaling GS5 P4.
        // GS5 P4 (MISSILES-MASK-AUDIT finding 2, design System Rulings: "Arcane Potency ... is consumed by the
        // empowered Missiles"): the buff's spell_proc mask reaches neither the channel nor the missile, so it
        // survived the channel and also crit-buffed the next Blast. A Potency up when the channel starts now
        // ends with it; one gained mid-channel is left for the next spell.
        if (target->HasAura(SPELL_MAGE_ARCANE_POTENCY_RANK_1) || target->HasAura(SPELL_MAGE_ARCANE_POTENCY_RANK_2))
            _consumesPotency = true;
    }

    void OnRemove(AuraEffect const* aurEff, AuraEffectHandleModes /*mode*/)
    {
        Unit* target = GetTarget();
        // The empowerment belongs to this channel only; every missile's damage was computed at its
        // own launch, before the channel aura goes away.
        target->RemoveAurasDueToSpell(SPELL_MAGE_ARCANE_MASTERY);

        // Custom: gear-scaling GS5 P4 - Arcane Potency: every missile of this channel kept the crit; the spell after it
        // does not.
        if (_consumesPotency)
        {
            target->RemoveAurasDueToSpell(SPELL_MAGE_ARCANE_POTENCY_RANK_1);
            target->RemoveAurasDueToSpell(SPELL_MAGE_ARCANE_POTENCY_RANK_2);
        }

        if (target->HasAura(SPELL_MAGE_T10_2P_BONUS) && _canProcT10)
            target->CastSpell(target, SPELL_MAGE_T10_2P_BONUS_EFFECT, true, nullptr, aurEff);
    }

    void Register() override
    {
        AfterEffectApply += AuraEffectApplyFn(spell_mage_arcane_missiles::OnApply, EFFECT_1,
            SPELL_AURA_PERIODIC_TRIGGER_SPELL, AURA_EFFECT_HANDLE_REAL_OR_REAPPLY_MASK);
        AfterEffectRemove += AuraEffectRemoveFn(spell_mage_arcane_missiles::OnRemove, EFFECT_1, SPELL_AURA_PERIODIC_TRIGGER_SPELL, AURA_EFFECT_HANDLE_REAL);
    }

public:
    void AllowT10Proc() { _canProcT10 = true; }

private:
    bool _canProcT10 = false;
    bool _consumesPotency = false;
};

// -31661 - Dragon's Breath
class spell_mage_dragon_breath : public AuraScript
{
    PrepareAuraScript(spell_mage_dragon_breath);

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        // Don't proc with Living Bomb explosion
        SpellInfo const* spellInfo = eventInfo.GetSpellInfo();
        if (spellInfo && spellInfo->SpellIconID == MAGE_ICON_LIVING_BOMB && spellInfo->SpellFamilyName == SPELLFAMILY_MAGE)
            return false;

        return true;
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_mage_dragon_breath::CheckProc);
    }
};

// -44614 - Frostfire Bolt
class spell_mage_frostfire_bolt : public AuraScript
{
    PrepareAuraScript(spell_mage_frostfire_bolt);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_MAGE_PERMAFROST_AURA });
    }

    void ApplyPermafrost(AuraEffect const* aurEff, AuraEffectHandleModes /*mode*/)
    {
        if (Unit* caster = GetCaster())
            caster->CastSpell(GetTarget(), SPELL_MAGE_PERMAFROST_AURA, true, nullptr, aurEff);
    }

    void RemovePermafrost(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        GetTarget()->RemoveAurasDueToSpell(SPELL_MAGE_PERMAFROST_AURA);
    }

    void Register() override
    {
        AfterEffectApply += AuraEffectApplyFn(spell_mage_frostfire_bolt::ApplyPermafrost, EFFECT_0, SPELL_AURA_MOD_DECREASE_SPEED, AURA_EFFECT_HANDLE_REAL_OR_REAPPLY_MASK);
        AfterEffectRemove += AuraEffectRemoveFn(spell_mage_frostfire_bolt::RemovePermafrost, EFFECT_0, SPELL_AURA_MOD_DECREASE_SPEED, AURA_EFFECT_HANDLE_REAL);
    }
};

// 45438 - Ice Block
class spell_mage_ice_block : public SpellScript
{
    PrepareSpellScript(spell_mage_ice_block);

    bool Validate(SpellInfo const* spellInfo) override
    {
        return spellInfo->ExcludeCasterAuraSpell && ValidateSpellInfo({ static_cast<uint32>(spellInfo->ExcludeCasterAuraSpell) });
    }

    void TriggerHypothermia()
    {
        GetCaster()->CastSpell(GetCaster(), GetSpellInfo()->ExcludeCasterAuraSpell, true);
    }

    void Register() override
    {
        AfterHit += SpellHitFn(spell_mage_ice_block::TriggerHypothermia);
    }
};

// 12536 - Clearcasting
class spell_mage_clearcasting : public AuraScript
{
    PrepareAuraScript(spell_mage_clearcasting);

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        SpellInfo const* spellInfo = eventInfo.GetSpellInfo();
        if (!spellInfo)
            return true;

        // Missile Barrage has priority over Clearcasting for Arcane Missiles
        if (spellInfo->SpellFamilyName == SPELLFAMILY_MAGE && (spellInfo->SpellFamilyFlags[0] & 0x800))
            if (GetTarget()->HasAura(SPELL_MAGE_MISSILE_BARRAGE_PROC))
                return false;

        // Arcane Concentration (docs/arcane-mage-rework-design.md, Row 2) - "increases its damage
        // by your Mastery." Only a channeled Arcane Missiles needs the shared marker (same one as
        // Missile Barrage's own Mastery clause below); any other spell this charge buffs already
        // got the bonus at its launch, read live in MageMechanics (this proc runs after launch).
        if (spellInfo->SpellFamilyName == SPELLFAMILY_MAGE && (spellInfo->SpellFamilyFlags[0] & 0x800))
            GrantArcaneMasteryMarker(GetTarget(), SPELL_MAGE_ARCANE_CONCENTRATION_R3);

        return true;
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_mage_clearcasting::CheckProc);
    }
};

// 11247, 12606, 200076 - Arcane Concentration (S22, user ruling 2): one roll per damaging cast.
// The spell_proc rows roll at the CAST phase on hostile spells. A triggered cast (each Arcane Missile bolt, Arcane
// Blast's stack self-cast) rolls nothing, and neither does a hostile spell that deals no damage (Slow, Polymorph,
// Counterspell). Arcane Overload counts: its cast is a DUMMY whose damage is scripted.
class spell_mage_arcane_concentration : public AuraScript
{
    PrepareAuraScript(spell_mage_arcane_concentration);

    static bool IsDamagingCast(SpellInfo const* spellInfo)
    {
        if (spellInfo->Id == SPELL_MAGE_ARCANE_OVERLOAD)
            return true;

        if (spellInfo->IsPositive())
            return false;

        for (SpellEffectInfo const& effect : spellInfo->Effects)
        {
            switch (effect.Effect)
            {
                case SPELL_EFFECT_SCHOOL_DAMAGE:
                case SPELL_EFFECT_HEALTH_LEECH:
                case SPELL_EFFECT_WEAPON_DAMAGE:
                case SPELL_EFFECT_WEAPON_DAMAGE_NOSCHOOL:
                case SPELL_EFFECT_NORMALIZED_WEAPON_DMG:
                case SPELL_EFFECT_WEAPON_PERCENT_DAMAGE:
                    return true;
                default:
                    break;
            }

            // A DoT, or a channel / ground effect whose ticks cast the damage (Arcane Missiles, Blizzard)
            switch (effect.ApplyAuraName)
            {
                case SPELL_AURA_PERIODIC_DAMAGE:
                case SPELL_AURA_PERIODIC_DAMAGE_PERCENT:
                case SPELL_AURA_PERIODIC_LEECH:
                case SPELL_AURA_PERIODIC_TRIGGER_SPELL:
                case SPELL_AURA_PERIODIC_TRIGGER_SPELL_WITH_VALUE:
                    return true;
                default:
                    break;
            }
        }

        return false;
    }

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        Spell const* procSpell = eventInfo.GetProcSpell();
        SpellInfo const* spellInfo = eventInfo.GetSpellInfo();
        return procSpell && spellInfo && !procSpell->IsTriggered() && IsDamagingCast(spellInfo);
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_mage_arcane_concentration::CheckProc);
    }
};

// 44401 - Missile Barrage (proc buff)
class spell_mage_missile_barrage_proc : public AuraScript
{
    PrepareAuraScript(spell_mage_missile_barrage_proc);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_MAGE_T10_2P_BONUS, SPELL_MAGE_T8_4P_BONUS, SPELL_MAGE_ARCANE_MISSILES_R1 });
    }

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        Unit* caster = eventInfo.GetActor();

        // Prevent double proc for Arcane Missiles
        if (caster == eventInfo.GetActionTarget())
            return false;

        // Missile Barrage (docs/arcane-mage-rework-design.md, Row 5) - "increasing its damage by
        // your Mastery." Granted here (this cast is genuinely being empowered) regardless of
        // whether the T8 4P roll below preserves the charge - that roll only decides whether the
        // buff is *consumed*, not whether this cast is empowered.
        GrantArcaneMasteryMarker(caster, SPELL_MAGE_MISSILE_BARRAGE_R3);
        MysticEnchants::OnMissileBarrageMissiles(caster); // Custom: classless-ui H4 Evoker clause 3

        // T8 4P bonus: chance to not consume the proc
        if (AuraEffect const* aurEff = caster->GetAuraEffect(SPELL_MAGE_T8_4P_BONUS, EFFECT_0))
            if (roll_chance_i(aurEff->GetAmount()))
                return false;

        return true;
    }

    void OnRemove(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        Unit* caster = GetTarget();
        // T10 2P bonus: signal Arcane Missiles to proc the bonus when it ends
        if (caster->HasAura(SPELL_MAGE_T10_2P_BONUS))
        {
            if (Aura* aura = MysticEnchants::Arugal::GetMissilesChannel(caster)) // Custom: Shadow Missiles too
            {
                if (spell_mage_arcane_missiles* script = dynamic_cast<spell_mage_arcane_missiles*>(aura->GetScriptByName("spell_mage_arcane_missiles")))
                    script->AllowT10Proc();
            }
        }
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_mage_missile_barrage_proc::CheckProc);
        // EFFECT_0 is the channel-duration SpellMod - switched from a flat ms reduction to a -50%
        // PCT modifier (docs/bugs-and-fixes.md, "A flat-duration SpellMod copied from real Blizzard
        // data..."), so this hook's aura-type gate has to match ADD_PCT_MODIFIER now or it silently
        // never fires.
        AfterEffectRemove += AuraEffectRemoveFn(spell_mage_missile_barrage_proc::OnRemove, EFFECT_0, SPELL_AURA_ADD_PCT_MODIFIER, AURA_EFFECT_HANDLE_REAL);
    }
};

/*
 * Arcane Mage rework (docs/arcane-mage-rework-design.md) - the new baseline spells' scripts.
 * The talent tree itself (Phase 2/3 of .claude/skills/class-rework/SKILL.md) is not part of this
 * slice.
 */

// 200067 - Brilliance Aura
class spell_mage_brilliance_aura : public AuraScript
{
    PrepareAuraScript(spell_mage_brilliance_aura);

    // "Restores 2% of missing mana every 1 second" - not stock aura math (SPELL_AURA_PERIODIC_
    // ENERGIZE only ever pays a flat amount), so the tick reads live missing mana here instead of
    // a DBC-expressible constant, same idiom as spell_mage_refreshment's OnEffectCalcAmount
    // (Frost Mage rework) reading GetMaxHealth()/GetMaxPower() live. Applied per target (each
    // raid member gets their own aura instance via the native TARGET_UNIT_CASTER_AREA_RAID
    // targeting on effect1), so this naturally computes each target's own missing mana rather
    // than the caster's.
    static constexpr float MISSING_MANA_PCT = 0.02f;

    void OnPeriodic(AuraEffect const* /*aurEff*/)
    {
        Unit* target = GetTarget();
        if (!target || target->getPowerType() != POWER_MANA)
            return;

        int32 missing = int32(target->GetMaxPower(POWER_MANA)) - int32(target->GetPower(POWER_MANA));
        if (missing > 0)
            target->EnergizeBySpell(target, GetId(), int32(missing * MISSING_MANA_PCT), POWER_MANA);
    }

    void Register() override
    {
        OnEffectPeriodic += AuraEffectPeriodicFn(spell_mage_brilliance_aura::OnPeriodic, EFFECT_0, SPELL_AURA_PERIODIC_DUMMY);
    }
};

// 200069 - Mass Invisibility
class spell_mage_mass_invisibility : public SpellScript
{
    PrepareSpellScript(spell_mage_mass_invisibility);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_MAGE_INVISIBILITY });
    }

    // "Does not affect allies in combat." Filtered here (target select) rather than inside the
    // per-target hit handler, same shape as spell_sha_bloodlust's RemoveInvalidTargets.
    void RemoveInCombatTargets(std::list<WorldObject*>& targets)
    {
        targets.remove_if([](WorldObject* obj)
        {
            Unit* unit = obj->ToUnit();
            return !unit || unit->IsInCombat();
        });
    }

    // Casts the real Invisibility (66) on each surviving target instead of expressing invisibility
    // as this spell's own aura - reuses 66's existing fade-on-any-action behavior rather than
    // reimplementing it.
    void CastInvisibility(SpellEffIndex /*effIndex*/)
    {
        if (Unit* target = GetHitUnit())
            target->CastSpell(target, SPELL_MAGE_INVISIBILITY, true);
    }

    void Register() override
    {
        OnObjectAreaTargetSelect += SpellObjectAreaTargetSelectFn(spell_mage_mass_invisibility::RemoveInCombatTargets, EFFECT_0, TARGET_UNIT_CASTER_AREA_RAID);
        OnEffectHitTarget += SpellEffectFn(spell_mage_mass_invisibility::CastInvisibility, EFFECT_0, SPELL_EFFECT_DUMMY);
    }
};

// 200070 - Time Warp
class spell_mage_time_warp : public SpellScript
{
    PrepareSpellScript(spell_mage_time_warp);

    // "[Same as Bloodlust]" - shares Bloodlust/Heroism's own lockout debuffs (57724 Sated / 57723
    // Exhaustion, spell_shaman.cpp) instead of minting Time Warp its own pair, so all three
    // abilities lock each other out with zero changes to spell_shaman.cpp. Mirrors
    // spell_sha_bloodlust exactly (RemoveInvalidTargets checks both, ApplyDebuff applies one).
    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_MAGE_TIME_WARP_SATED, SPELL_MAGE_TIME_WARP_EXHAUSTION });
    }

    void RemoveInvalidTargets(std::list<WorldObject*>& targets)
    {
        targets.remove_if(Acore::UnitAuraCheck(true, SPELL_MAGE_TIME_WARP_SATED));
        targets.remove_if(Acore::UnitAuraCheck(true, SPELL_MAGE_TIME_WARP_EXHAUSTION));
    }

    void ApplyDebuff()
    {
        if (Unit* target = GetHitUnit())
            target->CastSpell(target, SPELL_MAGE_TIME_WARP_SATED, true);
    }

    void Register() override
    {
        OnObjectAreaTargetSelect += SpellObjectAreaTargetSelectFn(spell_mage_time_warp::RemoveInvalidTargets, EFFECT_ALL, TARGET_UNIT_CASTER_AREA_RAID);
        AfterHit += SpellHitFn(spell_mage_time_warp::ApplyDebuff);
    }
};

/*
 * Arcane Mage rework (docs/arcane-mage-rework-design.md), Phase 3 Batch B - Spell Power's,
 * Improved Blink's, and Improved Counterspell's capstones, plus Arcane Shielding's absorb proc. See
 * the "Deferred to Phase 3" list and ~/.claude/plans/twinkling-strolling-lagoon.md.
 */

// 200077 - Spell Power (rank 3, capstone marker on EFFECT_1)
class spell_mage_spell_power_capstone : public AuraScript
{
    PrepareAuraScript(spell_mage_spell_power_capstone);

    // 30 second internal cooldown - "can only occur once every 30 seconds" (System Rulings: this
    // must be a one-shot trigger, not a live condition check, or it would fall off the moment the
    // player uses a mana stone). Same member-variable ICD idiom as spell_druid.cpp's Eclipse procs.
    uint32 _icdEnd = 0;

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_MAGE_SPELL_POWER_SURGE });
    }

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        if (!(eventInfo.GetHitMask() & PROC_HIT_CRITICAL))
            return false;

        Unit* caster = GetTarget();
        if (!caster->IsPlayer())
            return false;

        // "while your mana is below 50%"
        uint32 maxMana = caster->GetMaxPower(POWER_MANA);
        if (!maxMana || caster->GetPower(POWER_MANA) * 2 >= maxMana)
            return false;

        uint32 now = GameTime::GetGameTimeMS().count();
        if (_icdEnd > now)
            return false;

        return true;
    }

    void HandleProc(AuraEffect const* aurEff, ProcEventInfo& /*eventInfo*/)
    {
        Unit* caster = GetTarget();
        _icdEnd = GameTime::GetGameTimeMS().count() + 30000;

        // "restoring 1% of your total mana each second" - snapshotted from current max mana at
        // proc time (not a live per-tick read) and injected via SPELLVALUE_BASE_POINT0, same
        // CastCustomSpell idiom as spell_mage_magic_absorption. 200080's effect1 has die_sides=0,
        // so this value is used exactly as passed.
        int32 manaPerTick = CalculatePct(int32(caster->GetMaxPower(POWER_MANA)), 1);
        caster->CastCustomSpell(SPELL_MAGE_SPELL_POWER_SURGE, SPELLVALUE_BASE_POINT0, manaPerTick, caster, true, nullptr, aurEff);
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_mage_spell_power_capstone::CheckProc);
        OnEffectProc += AuraEffectProcFn(spell_mage_spell_power_capstone::HandleProc, EFFECT_1, SPELL_AURA_DUMMY);
    }
};

// 1953 - Blink
class spell_mage_blink : public SpellScript
{
    PrepareSpellScript(spell_mage_blink);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_MAGE_IMPROVED_BLINK_BUFF });
    }

    // Improved Blink capstone (rank 2 only) - "After casting Blink all damage taken is reduced by
    // 20% for 3 sec." No native "grant a temp buff after this specific cast" aura type, so this is
    // a plain AfterCast hook gated on the rank 2 marker.
    void HandleAfterCast()
    {
        Unit* caster = GetCaster();
        if (caster->GetAuraEffect(SPELL_AURA_DUMMY, SPELLFAMILY_MAGE, MAGE_ICON_IMPROVED_BLINK, EFFECT_2))
            caster->CastSpell(caster, SPELL_MAGE_IMPROVED_BLINK_BUFF, true);
    }

    void Register() override
    {
        AfterCast += SpellCastFn(spell_mage_blink::HandleAfterCast);
    }
};

// 2139 - Counterspell
class spell_mage_counterspell : public SpellScript
{
    PrepareSpellScript(spell_mage_counterspell);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_MAGE_IMPROVED_COUNTERSPELL_SILENCE });
    }

    // Improved Counterspell capstone (rank 2 only) - "Your Counterspell ability now silences the
    // target for 2 sec." Adds a wholly new debuff rather than editing Counterspell's own DBC row,
    // so players without the talent aren't silenced.
    void HandleAfterHit()
    {
        Unit* caster = GetCaster();
        Unit* target = GetHitUnit();
        if (!target)
            return;

        if (caster->GetAuraEffect(SPELL_AURA_DUMMY, SPELLFAMILY_MAGE, MAGE_ICON_IMPROVED_COUNTERSPELL, EFFECT_1))
            caster->CastSpell(target, SPELL_MAGE_IMPROVED_COUNTERSPELL_SILENCE, true);
    }

    void Register() override
    {
        AfterHit += SpellHitFn(spell_mage_counterspell::HandleAfterHit);
    }
};

// Arcane Shielding (3,0) - "Increases the amount absorbed by your Fire Ward, Frost Ward and Arcane
// Ward by 15/30%. Each time one of these effects absorbs damage, your damage dealt is increased by
// 5/10% for 10 sec." Shares the AfterEffectAbsorb hook Incanter's Absorption's own base script
// (spell_mage_incanters_absorbtion_base_AuraScript) already registers Fire/Frost Ward against, but
// as an independent script rather than extending that base class - Arcane Shielding's scope is
// narrower (just the 3 Wards, not Ice Barrier/Mana Shield too) and Arcane Ward (200068, Phase 1)
// has no script bound to it at all yet, so this is one new class bound to all 3 Wards via separate
// spell_script_names rows rather than growing the existing Incanter's Absorption chain.
//
// Bugfix (2026-09-09, docs/bugs-and-fixes.md "Missile Barrage's -50% still computed to -65%..."):
// the "+15/30% absorbed" clause originally lived as a classmask-scoped SPELLMOD_EFFECT1 on Arcane
// Shielding's own talent row (11252/12605), matching the one classmask dword Fire/Frost/Arcane Ward
// all three genuinely share. That bit, real Blizzard data, happens to also be part of Missile
// Barrage's (44401) own unrelated real family flags, so the modifier collided with it - not a
// wrong-slot mistake, an unavoidable consequence of matching "all three Wards" via a single 96-bit
// classmask when some other real spell in the family reuses one of the same bits. Reimplemented
// here instead: EFFECT_0 on 11252/12605 is now a plain SPELL_AURA_DUMMY marker (same idiom as
// EFFECT_1's own rank marker below), read directly by CalculateAmount - no classmask involved at
// all, so no collision is possible.
class spell_mage_arcane_shielding_proc : public AuraScript
{
    PrepareAuraScript(spell_mage_arcane_shielding_proc);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_MAGE_ARCANE_SHIELDING_BUFF_R1, SPELL_MAGE_ARCANE_SHIELDING_BUFF_R2 });
    }

    void CalculateAmount(AuraEffect const* /*aurEff*/, int32& amount, bool& /*canBeRecalculated*/)
    {
        // GetTarget() is null in DoEffectCalcAmount (not an apply-state hook); the owner is the target.
        if (AuraEffect* talentAurEff = GetUnitOwner()->GetAuraEffect(SPELL_AURA_DUMMY, SPELLFAMILY_MAGE, MAGE_ICON_ARCANE_SHIELDING, EFFECT_0))
            AddPct(amount, talentAurEff->GetAmount());
    }

    void Trigger(AuraEffect* aurEff, DamageInfo& /*dmgInfo*/, uint32& /*absorbAmount*/)
    {
        Unit* caster = GetTarget();
        if (AuraEffect* talentAurEff = caster->GetAuraEffect(SPELL_AURA_DUMMY, SPELLFAMILY_MAGE, MAGE_ICON_ARCANE_SHIELDING, EFFECT_1))
        {
            uint32 buffSpell = talentAurEff->GetSpellInfo()->GetRank() == 1 ? SPELL_MAGE_ARCANE_SHIELDING_BUFF_R1 : SPELL_MAGE_ARCANE_SHIELDING_BUFF_R2;
            caster->CastSpell(caster, buffSpell, true, nullptr, aurEff);
        }
    }

    void Register() override
    {
        DoEffectCalcAmount += AuraEffectCalcAmountFn(spell_mage_arcane_shielding_proc::CalculateAmount, EFFECT_0, SPELL_AURA_SCHOOL_ABSORB);
        AfterEffectAbsorb += AuraEffectAbsorbFn(spell_mage_arcane_shielding_proc::Trigger, EFFECT_0);
    }
};

/*
 * Arcane Mage rework (docs/arcane-mage-rework-design.md), Phase 3 Batch C - Arcane Barrage's
 * per-stack target/refund, Incanter's Absorption's shield proc and capstone, and Spellblade's
 * mana restore. See the "Deferred to Phase 3" list and
 * ~/.claude/plans/twinkling-strolling-lagoon.md.
 */

// 44425 - Arcane Barrage
class spell_mage_arcane_barrage : public SpellScript
{
    PrepareSpellScript(spell_mage_arcane_barrage);

    // "Each stack of Arcane Blast causes Arcane Barrage to hit an additional target." DBC
    // chain_targets is a static max (5 = 1 primary + 4 possible stacks, apps/dbc-tools
    // source/spells/mage_talents.csv) - trims the natively chain-selected bounce-target list (the
    // primary target is added separately by the engine, not included here) down to the live stack
    // count at cast time.
    void TrimChainTargets(std::list<WorldObject*>& targets)
    {
        Unit* caster = GetCaster();
        uint8 stacks = 0;
        if (Aura const* aura = caster->GetAura(SPELL_MAGE_ARCANE_BLAST_STACKS))
            stacks = aura->GetStackAmount();

        size_t maxExtra = std::min<size_t>(stacks, 4);
        if (targets.size() > maxExtra)
        {
            targets.sort(Acore::ObjectDistanceOrderPred(caster));
            targets.resize(maxExtra);
        }
    }

    // "After casting Arcane Barrage, all stacks of Arcane Blast are lost and you restore 2.5% of
    // your maximum mana per stack consumed." Deferred to AfterCast (not OnCast/target-select) so
    // this cast's own damage calc - and Arcane Resonance's live 4-stack check
    // (MageMechanics.cpp) - still see the stacks that were present at cast time.
    void HandleAfterCast()
    {
        Unit* caster = GetCaster();
        Aura* aura = caster->GetAura(SPELL_MAGE_ARCANE_BLAST_STACKS);
        if (!aura)
            return;

        uint8 stacks = aura->GetStackAmount();
        caster->RemoveOwnedAura(aura);

        int32 manaRefund = CalculatePct(int32(caster->GetMaxPower(POWER_MANA)), 2.5f * stacks);
        if (manaRefund > 0)
            caster->EnergizeBySpell(caster, GetSpellInfo()->Id, manaRefund, POWER_MANA);
    }

    void Register() override
    {
        OnObjectAreaTargetSelect += SpellObjectAreaTargetSelectFn(spell_mage_arcane_barrage::TrimChainTargets, EFFECT_0, TARGET_UNIT_TARGET_ENEMY);
        AfterCast += SpellCastFn(spell_mage_arcane_barrage::HandleAfterCast);
    }
};

// 44394/44395/44396 - Incanter's Absorption
class spell_mage_incanters_absorption_shield : public AuraScript
{
    PrepareAuraScript(spell_mage_incanters_absorption_shield);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_MAGE_INCANTERS_ABSORPTION_SHIELD });
    }

    // "Using a direct damaging Arcane spell with a cast time or Arcane Missiles while Missile
    // Barrage is active has a 100% chance to grant you a shield" - "cast-time-bearing" reads as
    // non-channeled with a nonzero cast time (excludes instant Arcane Barrage, which doesn't need
    // the help); Arcane Missiles (channeled, no traditional cast time) is named separately because
    // it wouldn't otherwise qualify.
    bool CheckProc(ProcEventInfo& eventInfo)
    {
        SpellInfo const* spellInfo = eventInfo.GetSpellInfo();
        if (!spellInfo || !(spellInfo->GetSchoolMask() & SPELL_SCHOOL_MASK_ARCANE))
            return false;

        bool isArcaneMissiles = spellInfo->SpellFamilyName == SPELLFAMILY_MAGE && (spellInfo->SpellFamilyFlags[0] & 0x800);
        if (isArcaneMissiles)
            return GetTarget()->HasAura(SPELL_MAGE_MISSILE_BARRAGE_PROC);

        return !spellInfo->IsChanneled() && spellInfo->CalcCastTime() > 0;
    }

    void HandleProc(AuraEffect const* aurEff, ProcEventInfo& /*eventInfo*/)
    {
        Unit* caster = GetTarget();
        // "a small amount of damage" - placeholder coefficient off spell power, same shape as
        // spell_mage_fire_frost_ward::CalculateAmount but scaled down; flagged for Phase 4 playtest
        // tuning like Arcane Overload's own coefficient. 0.2895 = 0.15 x the potency rebase's spell power b (1.93,
        // S7b), like a generated spell power coefficient (level60-stat-curve HANDOFF 1.9, LS5b ruling 7, 2026-11-20).
        int32 absorbAmount = int32(caster->SpellBaseDamageBonusDone(SPELL_SCHOOL_MASK_ARCANE) * 0.2895f);
        if (absorbAmount > 0)
            caster->CastCustomSpell(SPELL_MAGE_INCANTERS_ABSORPTION_SHIELD, SPELLVALUE_BASE_POINT0, absorbAmount, caster, true, nullptr, aurEff);
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_mage_incanters_absorption_shield::CheckProc);
        OnEffectProc += AuraEffectProcFn(spell_mage_incanters_absorption_shield::HandleProc, EFFECT_0, SPELL_AURA_DUMMY);
    }
};

// 30449 - Spellsteal
class spell_mage_spellsteal : public SpellScript
{
    PrepareSpellScript(spell_mage_spellsteal);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_MAGE_SPELLSTEAL });
    }

    // Incanter's Absorption capstone (rank 3 only) - "Your Spellsteal steals an additional spell
    // from the target." SPELL_EFFECT_STEAL_BENEFICIAL_BUFF's steal count is a hardcoded native
    // EffectMiscValue, not scaled by any classmask SpellMod - re-casts Spellsteal once more instead,
    // reusing 100% native steal logic rather than reimplementing it. GetSpell()->IsTriggered()
    // guards the triggered re-cast against recursing into itself.
    void HandleAfterCast()
    {
        if (GetSpell()->IsTriggered())
            return;

        Unit* caster = GetCaster();
        Unit* target = GetExplTargetUnit();
        if (!target)
            return;

        if (caster->GetAuraEffect(SPELL_AURA_DUMMY, SPELLFAMILY_MAGE, MAGE_ICON_INCANTERS_ABSORPTION, EFFECT_2))
            caster->CastSpell(target, SPELL_MAGE_SPELLSTEAL, true);
    }

    void Register() override
    {
        AfterCast += SpellCastFn(spell_mage_spellsteal::HandleAfterCast);
    }
};

// 200072/200073/200074 - Spellblade
class spell_mage_spellblade : public AuraScript
{
    PrepareAuraScript(spell_mage_spellblade);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_MAGE_SPELLBLADE_MANA, SPELL_MAGE_REPLENISHMENT });
    }

    // "Your melee attacks have a 4/8/12% chance to restore 20% of your base mana and grant
    // Replenishment." Melee-only and the rank-scaled chance are both native (ProcTypeMask 4 /
    // ProcChance, apps/dbc-tools source/spells/mage_talents.csv) - no rank branching needed here,
    // all 3 ranks grant the same mana amount/Replenishment.
    void HandleProc(AuraEffect const* aurEff, ProcEventInfo& /*eventInfo*/)
    {
        Unit* caster = GetTarget();
        // "20% of your base mana" - GetCreateMana() (UNIT_FIELD_BASE_MANA), the class/level base
        // pool before Intellect scaling, distinct from max/missing mana used elsewhere in this
        // rework.
        int32 manaRestore = CalculatePct(int32(caster->GetCreateMana()), 20);
        caster->CastCustomSpell(SPELL_MAGE_SPELLBLADE_MANA, SPELLVALUE_BASE_POINT0, manaRestore, caster, true, nullptr, aurEff);
        caster->CastSpell(caster, SPELL_MAGE_REPLENISHMENT, true, nullptr, aurEff);
    }

    void Register() override
    {
        OnEffectProc += AuraEffectProcFn(spell_mage_spellblade::HandleProc, EFFECT_0, SPELL_AURA_DUMMY);
    }
};

/*
 * Arcane Mage rework (docs/arcane-mage-rework-design.md), Phase 3 Batch D - the last batch.
 * Netherwind Presence's trigger list/stacking buff/capstone, Temporal Convergence, and Arcane
 * Overload. See the "Deferred to Phase 3" list and
 * ~/.claude/plans/twinkling-strolling-lagoon.md.
 */

// 44400/44402/44403 - Netherwind Presence
class spell_mage_netherwind_presence : public AuraScript
{
    PrepareAuraScript(spell_mage_netherwind_presence);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_MAGE_NETHERWIND_PRESENCE_R1, SPELL_MAGE_NETHERWIND_PRESENCE_R2, SPELL_MAGE_NETHERWIND_PRESENCE_R3 });
    }

    // "Your Arcane Missiles, Arcane Barrage, Arcane Blast, Arcane Orb, Moonfire, Starfire and
    // Starsurge spells increase your haste..." Arcane Orb/Starsurge omitted - don't exist in this
    // WotLK 3.3.5a ruleset, same treatment as Missile Barrage's own trigger-list rewrite (Batch C).
    bool CheckProc(ProcEventInfo& eventInfo)
    {
        SpellInfo const* spellInfo = eventInfo.GetSpellInfo();
        if (!spellInfo)
            return false;

        // Arcane Blast's own AfterCast (spell_mage_arcane_blast) self-casts the Arcane Blast
        // Stacks debuff (36032) as a triggered spell. That debuff shares Arcane Blast's classmask
        // and its "mana cost increased" effect makes the engine classify the self-cast as a
        // negative magic-class hit, so without this guard it satisfies this same classmask check
        // a second time - one real Arcane Blast cast granting 2 stacks instead of 1 (playtest
        // report, 2026-09-09). Triggered spells aren't real player casts, so exclude them.
        Spell const* procSpell = eventInfo.GetProcSpell();
        if (procSpell && procSpell->IsTriggered())
            return false;

        if (spellInfo->SpellFamilyName == SPELLFAMILY_MAGE)
            return (spellInfo->SpellFamilyFlags[0] & 0x20000000)  // Arcane Blast
                || (spellInfo->SpellFamilyFlags[0] & 0x800)       // Arcane Missiles
                || (spellInfo->SpellFamilyFlags[1] & 0x8000);     // Arcane Barrage

        if (spellInfo->SpellFamilyName == SPELLFAMILY_DRUID)
            return (spellInfo->SpellFamilyFlags[0] & 0x4)   // Starfire
                || (spellInfo->SpellFamilyFlags[0] & 0x2);  // Moonfire

        return false;
    }

    // Grants/refreshes the rank-specific stacking buff - native stacking (AuraEffect::
    // CalculateAmount multiplies by current stack count) handles "up to 3 times" on its own.
    void HandleProc(AuraEffect const* aurEff, ProcEventInfo& /*eventInfo*/)
    {
        uint32 buffSpell = SPELL_MAGE_NETHERWIND_PRESENCE_R1;
        switch (GetSpellInfo()->GetRank())
        {
            case 2: buffSpell = SPELL_MAGE_NETHERWIND_PRESENCE_R2; break;
            case 3: buffSpell = SPELL_MAGE_NETHERWIND_PRESENCE_R3; break;
            default: break;
        }
        GetTarget()->CastSpell(GetTarget(), buffSpell, true, nullptr, aurEff);
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_mage_netherwind_presence::CheckProc);
        OnEffectProc += AuraEffectProcFn(spell_mage_netherwind_presence::HandleProc, EFFECT_0, SPELL_AURA_DUMMY);
    }
};

// 31589 - Slow
class spell_mage_slow : public SpellScript
{
    PrepareSpellScript(spell_mage_slow);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_MAGE_NETHERWIND_PRESENCE_R3, SPELL_MAGE_NETHERWIND_PRESENCE_ICD, SPELL_MAGE_NETHERWIND_PRESENCE_CAPSTONE });
    }

    // Netherwind Presence capstone (rank 3 only) - "Casting Slow while Netherwind Presence is
    // fully stacked increases your movement speed by 50% for 5 sec. This effect cannot occur more
    // than once every 30 sec." The ICD is a hidden self-buff (200091, checked via HasAura) rather
    // than a member-variable timer - this SpellScript instance is recreated fresh on every cast of
    // Slow, unlike an AuraScript hosted on a permanently-known passive (e.g. Spell Power's
    // capstone), so a member variable wouldn't persist between casts.
    void HandleAfterCast()
    {
        Unit* caster = GetCaster();
        if (!caster->GetAuraEffect(SPELL_AURA_DUMMY, SPELLFAMILY_MAGE, MAGE_ICON_NETHERWIND_PRESENCE, EFFECT_1))
            return;

        Aura const* stacks = caster->GetAura(SPELL_MAGE_NETHERWIND_PRESENCE_R3);
        if (!stacks || stacks->GetStackAmount() < stacks->GetSpellInfo()->StackAmount)
            return;

        if (caster->HasAura(SPELL_MAGE_NETHERWIND_PRESENCE_ICD))
            return;

        caster->CastSpell(caster, SPELL_MAGE_NETHERWIND_PRESENCE_ICD, true);
        caster->CastSpell(caster, SPELL_MAGE_NETHERWIND_PRESENCE_CAPSTONE, true);
    }

    void Register() override
    {
        AfterCast += SpellCastFn(spell_mage_slow::HandleAfterCast);
    }
};

// 200078 - Temporal Convergence
class spell_mage_temporal_convergence : public SpellScript
{
    PrepareSpellScript(spell_mage_temporal_convergence);

    void ReduceCooldown(Player* player, uint32 spellId, uint32 reductionMs)
    {
        uint32 remaining = player->GetSpellHistory()->GetRemainingCooldown(spellId);
        if (!remaining)
            return;

        uint32 newRemaining = remaining > reductionMs ? remaining - reductionMs : 0;
        // SMSG_MODIFY_COOLDOWN's delta approach has no client-side effect on this client
        // (confirmed - see Player::ApplyCooldownHasteCorrection's own comment, Player.cpp) - reuse
        // that method's proven clear-then-reset fix instead of reimplementing it by hand.
        player->ApplyCooldownHasteCorrection(spellId, 0, newRemaining);
    }

    // "Consumes all stacks of Arcane Blast. Reduces the remaining cooldown of Evocation and Arcane
    // Power by 5 seconds per stack consumed."
    void HandleAfterCast()
    {
        Unit* caster = GetCaster();
        Player* player = caster->ToPlayer();
        if (!player)
            return;

        Aura* aura = caster->GetAura(SPELL_MAGE_ARCANE_BLAST_STACKS);
        if (!aura)
            return;

        uint8 stacks = aura->GetStackAmount();
        caster->RemoveOwnedAura(aura);

        uint32 reductionMs = 5000 * stacks;
        ReduceCooldown(player, SPELL_MAGE_EVOCATION, reductionMs);
        ReduceCooldown(player, SPELL_MAGE_ARCANE_POWER, reductionMs);
    }

    void Register() override
    {
        AfterCast += SpellCastFn(spell_mage_temporal_convergence::HandleAfterCast);
    }
};

// 200079 - Arcane Overload
class spell_mage_arcane_overload : public SpellScript
{
    PrepareSpellScript(spell_mage_arcane_overload);

    int32 _manaSpent = 0;
    uint32 _targetIndex = 0;

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_MAGE_ARCANE_OVERLOAD_DAMAGE, SPELL_MAGE_ARCANE_OVERLOAD_BUFF });
    }

    // "Expend up to 30% of your maximum mana" - spent once up front, shared by every target hit.
    void HandleCast()
    {
        Unit* caster = GetCaster();
        _manaSpent = CalculatePct(int32(caster->GetMaxPower(POWER_MANA)), 30);
        if (_manaSpent > 0)
            caster->ModifyPower(POWER_MANA, -_manaSpent);
    }

    // "...and nearby enemies" - 10 yd around the target (apps/dbc-tools' 200079 effect2,
    // TARGET_DEST_TARGET_ANY + TARGET_UNIT_DEST_AREA_ENEMY). The primary target is excluded here
    // so EFFECT_0 and EFFECT_1 don't both hit it.
    void RemovePrimaryTarget(std::list<WorldObject*>& targets)
    {
        if (Unit* primary = GetExplTargetUnit())
            targets.remove(primary);
    }

    // "...for damage equal to the mana spent plus a spell power coefficient. Deals reduced damage
    // beyond 5 targets." Placeholder coefficient (0.5, now data: see below) and falloff shape (-10%/target past the
    // 5th, floor 50%) - same "ship reasonable value, flag for playtest" precedent as Arcane
    // Barrage's base damage and Incanter's Absorption's shield size. Damage is dealt through a
    // dedicated sub-spell via CastCustomSpell so it still rolls crit and picks up Versatility like
    // any other spell damage ("Can critically strike. Affected by Versatility"), rather than
    // hand-rolling the damage pipeline.
    void HandleHit(SpellEffIndex /*effIndex*/)
    {
        Unit* caster = GetCaster();
        Unit* target = GetHitUnit();
        if (!target)
            return;

        // The two shares come from the damage spell's own data (user ruling 2026-10-31, DPS balance pass 1031):
        // 200092 effect 2 (EFFECT_1) = percent of the mana spent, effect 3 (EFFECT_2) = spell power coefficient in
        // percent. A missing SpellInfo, or a row without those two DUMMY effects (old data), keeps the pre-balance
        // 100% / 50%.
        SpellInfo const* overloadInfo = sSpellMgr->GetSpellInfo(SPELL_MAGE_ARCANE_OVERLOAD_DAMAGE);
        bool const hasShares = overloadInfo && overloadInfo->Effects[EFFECT_1].Effect == SPELL_EFFECT_DUMMY &&
            overloadInfo->Effects[EFFECT_2].Effect == SPELL_EFFECT_DUMMY;
        float const manaPct = hasShares ? float(overloadInfo->Effects[EFFECT_1].CalcValue()) : 100.0f;
        float const spellPowerPct = hasShares ? float(overloadInfo->Effects[EFFECT_2].CalcValue()) : 50.0f;

        int32 spellPower = caster->SpellBaseDamageBonusDone(SPELL_SCHOOL_MASK_ARCANE);
        int32 damage = int32(float(_manaSpent) * manaPct / 100.0f) + int32(float(spellPower) * spellPowerPct / 100.0f);

        // Custom: gear-scaling GS5 S12.
        // GS5 S12: Arcane Concentration rank 3's Capstone Bonus - +ARCANE_OVERLOAD_MASTERY_PCT % of Mastery. Applied
        // to the injected base, so the damage spell's own done/taken mods (Arcane Power, Versatility, crit) stack on
        // top as before. Overload costs no mana, so the Clearcasting half of the clause never reaches it (no double).
        if (Player const* player = caster->ToPlayer())
            if (player->HasAura(SPELL_MAGE_ARCANE_CONCENTRATION_R3))
                damage = int32(float(damage) * (1.0f + std::max(0.0f, player->GetMasteryPercentage()) *
                    ARCANE_OVERLOAD_MASTERY_PCT / 10000.0f));

        if (_targetIndex >= 5)
            damage = int32(damage * std::max(0.5f, 1.0f - 0.1f * float(_targetIndex - 4)));
        ++_targetIndex;

        if (damage > 0)
            caster->CastCustomSpell(SPELL_MAGE_ARCANE_OVERLOAD_DAMAGE, SPELLVALUE_BASE_POINT0, damage, target, true);
    }

    // "For the next 15 sec, you restore 3% of your maximum mana every 1 sec and your spell damage
    // is increased by 10%." Mana-per-tick snapshotted at grant time via CastCustomSpell, same
    // idiom as Spell Power's own buff (200080).
    void HandleAfterCast()
    {
        Unit* caster = GetCaster();
        int32 manaPerTick = CalculatePct(int32(caster->GetMaxPower(POWER_MANA)), 3);
        caster->CastCustomSpell(SPELL_MAGE_ARCANE_OVERLOAD_BUFF, SPELLVALUE_BASE_POINT0, manaPerTick, caster, true);
    }

    void Register() override
    {
        BeforeCast += SpellCastFn(spell_mage_arcane_overload::HandleCast);
        OnObjectAreaTargetSelect += SpellObjectAreaTargetSelectFn(spell_mage_arcane_overload::RemovePrimaryTarget, EFFECT_1, TARGET_UNIT_DEST_AREA_ENEMY);
        OnEffectHitTarget += SpellEffectFn(spell_mage_arcane_overload::HandleHit, EFFECT_0, SPELL_EFFECT_DUMMY);
        OnEffectHitTarget += SpellEffectFn(spell_mage_arcane_overload::HandleHit, EFFECT_1, SPELL_EFFECT_DUMMY);
        AfterCast += SpellCastFn(spell_mage_arcane_overload::HandleAfterCast);
    }
};

void AddSC_mage_spell_scripts()
{
    // Fire Mage rework (docs/reworks/fire-mage-rework.md) Phase 1.
    RegisterSpellScript(spell_mage_ignite_dot);
    RegisterSpellScript(spell_mage_meteor);
    RegisterCreatureAI(npc_mage_meteor_missile);

    // Fire Mage rework Phase 3.
    RegisterSpellScript(spell_mage_meteor_impact);
    RegisterSpellScript(spell_mage_flame_throwing_capstone);
    RegisterSpellScript(spell_mage_fireball);
    RegisterSpellScript(spell_mage_flame_throwing_lockout);
    RegisterSpellScript(spell_mage_playing_with_fire);
    RegisterSpellScript(spell_mage_burnout_capstone);
    RegisterSpellScript(spell_mage_blazing_speed_capstone);
    RegisterSpellScript(spell_mage_scorch);
    RegisterSpellScript(spell_mage_flamestrike);
    RegisterSpellScript(spell_mage_flamestrike_vulnerability);
    RegisterSpellScript(spell_mage_stoking_the_fire);
    RegisterSpellScript(spell_mage_flashpoint);
    RegisterSpellScript(spell_mage_pyroblast);

    RegisterSpellScript(spell_mage_arcane_blast);
    RegisterSpellScript(spell_mage_arcane_explosion);
    // Custom: Mastery fix S1 - the SpellScript half rides on the stock "spell_mage_arcane_missiles" binding.
    RegisterSpellAndAuraScriptPairWithArgs(spell_mage_arcane_missiles_spell, spell_mage_arcane_missiles,
        "spell_mage_arcane_missiles");
    RegisterSpellScript(spell_mage_arcane_potency);
    RegisterSpellScript(spell_mage_burning_determination);
    RegisterSpellScript(spell_mage_molten_armor);
    RegisterSpellScript(spell_mage_mirror_image);
    RegisterSpellScript(spell_mage_burnout);
    RegisterSpellScript(spell_mage_burnout_trigger);
    RegisterSpellScript(spell_mage_pet_scaling);
    RegisterSpellScript(spell_mage_water_elemental_mirror); // Custom: gear-scaling GS5 S7
    RegisterSpellScript(spell_mage_brain_freeze);
    RegisterSpellScript(spell_mage_glyph_of_eternal_water);
    RegisterSpellScript(spell_mage_dragon_breath);
    RegisterSpellScript(spell_mage_empowered_fire);
    RegisterSpellScript(spell_mage_gen_extra_effects);
    RegisterSpellScript(spell_mage_frostfire_bolt);
    RegisterSpellScript(spell_mage_glyph_of_ice_block);
    RegisterSpellScript(spell_mage_glyph_of_icy_veins);
    RegisterSpellScript(spell_mage_glyph_of_polymorph);
    RegisterSpellScript(spell_mage_hot_streak);
    RegisterSpellScript(spell_mage_ice_barrier);
    RegisterSpellScript(spell_mage_ice_barrier_aura);
    RegisterSpellScript(spell_mage_ice_block);
    RegisterSpellScript(spell_mage_imp_blizzard);
    RegisterSpellScript(spell_mage_imp_mana_gems);
    RegisterSpellScript(spell_mage_clearcasting);
    RegisterSpellScript(spell_mage_arcane_concentration);
    RegisterSpellScript(spell_mage_missile_barrage);
    RegisterSpellScript(spell_mage_missile_barrage_proc);
    RegisterSpellScript(spell_mage_blast_wave);
    RegisterSpellScript(spell_mage_cold_snap);
    RegisterSpellScript(spell_mage_fire_frost_ward);
    RegisterSpellScript(spell_mage_focus_magic);
    RegisterSpellScript(spell_mage_ignite);
    RegisterSpellScript(spell_mage_living_bomb);
    RegisterSpellScript(spell_mage_mana_shield);
    RegisterSpellScript(spell_mage_master_of_elements);
    RegisterSpellScript(spell_mage_polymorph_cast_visual);
    RegisterSpellScript(spell_mage_summon_water_elemental);
    RegisterSpellScript(spell_mage_water_elemental_freeze);
    RegisterSpellScript(spell_mage_fingers_of_frost);
    RegisterSpellScript(spell_mage_magic_absorption);

    // Frost Mage rework (docs/frost-mage-redesign.md) - see the block above spell_mage_arcane_blast.
    RegisterSpellScript(spell_mage_frostbolt_icicles);
    RegisterSpellScript(spell_mage_frostfire_bolt_icicles);
    RegisterSpellScript(spell_mage_blizzard_icicles);
    RegisterSpellScript(spell_mage_glacial_spike);
    RegisterSpellScript(spell_mage_glacial_spike_impact);
    RegisterSpellScript(spell_mage_flurry);
    RegisterSpellScript(spell_mage_biting_cold);
    RegisterSpellScript(spell_mage_frostbite);
    RegisterSpellScript(spell_mage_refreshment);
    RegisterSpellScript(spell_mage_frozen_orb);
    RegisterSpellScript(spell_mage_frozen_orb_pulse);
    RegisterSpellScript(spell_mage_chilled_to_the_bone);
    RegisterSpellScript(spell_mage_permafrost);
    RegisterSpellScript(spell_mage_ice_lance);
    RegisterSpellScript(spell_mage_chilled);
    RegisterSpellScript(spell_mage_frozen_core);
    RegisterCreatureAI(npc_mage_frozen_orb);
    new FrostMageIcicleCombatReset();

    // Arcane Mage rework (docs/arcane-mage-rework-design.md) - see the block above
    // spell_mage_brilliance_aura.
    RegisterSpellScript(spell_mage_brilliance_aura);
    RegisterSpellScript(spell_mage_mass_invisibility);
    RegisterSpellScript(spell_mage_time_warp);

    // Arcane Mage rework, Phase 3 Batch B - see the block above spell_mage_spell_power_capstone.
    RegisterSpellScript(spell_mage_spell_power_capstone);
    RegisterSpellScript(spell_mage_blink);
    RegisterSpellScript(spell_mage_counterspell);
    RegisterSpellScript(spell_mage_arcane_shielding_proc);

    // Arcane Mage rework, Phase 3 Batch C - see the block above spell_mage_arcane_barrage.
    RegisterSpellScript(spell_mage_arcane_barrage);
    RegisterSpellScript(spell_mage_incanters_absorption_shield);
    RegisterSpellScript(spell_mage_spellsteal);
    RegisterSpellScript(spell_mage_spellblade);

    // Arcane Mage rework, Phase 3 Batch D - see the block above spell_mage_netherwind_presence.
    RegisterSpellScript(spell_mage_netherwind_presence);
    RegisterSpellScript(spell_mage_slow);
    RegisterSpellScript(spell_mage_temporal_convergence);
    RegisterSpellScript(spell_mage_arcane_overload);
}
