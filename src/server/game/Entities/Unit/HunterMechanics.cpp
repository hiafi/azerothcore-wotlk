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

#include "HunterMechanics.h"
#include "CellImpl.h"
#include "CharmInfo.h"
#include "Config.h"
#include "Containers.h"
#include "CooldownMechanics.h"
#include "Creature.h"
#include "DBCStores.h"
#include "EngagementMechanics.h"
#include "GameTime.h"
#include "GridNotifiers.h"
#include "GridNotifiersImpl.h"
#include "HeroMechanics.h"
#include "Log.h"
#include "ObjectAccessor.h"
#include "Pet.h"
#include "Player.h"
#include "ProcChanceCooldown.h"
#include "Random.h"
#include "Spell.h"
#include "SpellAuraEffects.h"
#include "SpellAuras.h"
#include "SpellHistory.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "TemporarySummon.h"
#include "Unit.h"
#include "UnitAI.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <list>
#include <mutex>
#include <set>
#include <unordered_map>
#include <vector>

/*
 * Hunter rework - shared mechanics (hunter-rework.SHARED.md §A5, §C4). Stage T2 holds the T2 block only.
 */
namespace Hunter
{
    bool StingsStack(SpellInfo const* a, SpellInfo const* b)
    {
        return a && b && a->GetSpellSpecific() == SPELL_SPECIFIC_STING && b->GetSpellSpecific() == SPELL_SPECIFIC_STING;
    }

    Player* GetOwningPlayer(Unit* unit)
    {
        return unit ? unit->GetCharmerOrOwnerPlayerOrPlayerItself() : nullptr;
    }

    Player const* GetOwningPlayer(Unit const* unit)
    {
        return unit ? unit->GetCharmerOrOwnerPlayerOrPlayerItself() : nullptr;
    }

    float GetProcChanceMultiplier(Unit const* unit)
    {
        Player const* owner = GetOwningPlayer(unit);
        return owner ? 1.0f + owner->GetProcChancePercentage() / 100.0f : 1.0f;
    }

    bool RollProcChance(Unit const* unit, float baseChancePct)
    {
        return roll_chance_f(baseChancePct * GetProcChanceMultiplier(unit));
    }

    void ReduceSpellCooldown(Player* player, uint32 spellId, uint32 ms)
    {
        if (!player || !ms)
            return;

        player->GetSpellHistory()->ModifyCooldown(spellId, -int32(ms));
    }

    bool IsClasslessRealm()
    {
        static bool const value = sConfigMgr->GetOption<bool>("Custom.Realm.Classless", false);
        return value;
    }

    void EnsureNoAmmoAura(Player* player)
    {
        if (!player || player->HasAura(SPELL_REQUIRES_NO_AMMO))
            return;

        // 46699 is passive and hidden, so addSpell applies the aura and nothing shows in the spellbook.
        if (!player->HasSpell(SPELL_REQUIRES_NO_AMMO))
            player->addSpell(SPELL_REQUIRES_NO_AMMO, SPEC_MASK_ALL, true);
        else
            player->CastSpell(player, SPELL_REQUIRES_NO_AMMO, true);
    }

    bool IsHunterActor(Unit const* unit)
    {
        return unit && unit->IsPlayer() && (unit->getClass() == CLASS_HUNTER || Hero::IsHero(unit));
    }

    void ClearState(Player* player)
    {
        // Later sections add their Clear*State calls here; removal paths use find-only map access.
        ClearMarksmanshipState(player);

        if (!player)
            return;

        // S3 (A18): the Explosive Shot carry and the Burning Tar bank this hunter owns as caster.
        ClearExplosiveShotCarryForCaster(player->GetGUID());
        ClearBurningTarForCaster(player->GetGUID());
        ClearLockAndLoadPulse(player->GetGUID());
    }

    bool IsAspectRollSource(SpellInfo const* spellInfo)
    {
        // d1 b28: every pet-cast family-9 spell carries it (SHARED §A3).
        constexpr uint32 FAMILY_FLAG1_PET_ABILITY = 0x10000000;

        if (!spellInfo || spellInfo->SpellFamilyName != SPELLFAMILY_HUNTER ||
            spellInfo->DmgClass != SPELL_DAMAGE_CLASS_RANGED)
            return false;

        // SUPPRESS_CASTER_PROCS spells (Silencing Shot, proc damage) never roll (SHARED §B6.2); the CAST-phase proc
        // call does not honour the attribute, so it is checked here.
        if (spellInfo->HasAttribute(SPELL_ATTR3_SUPPRESS_CASTER_PROCS))
            return false;

        if (spellInfo->IsPassive() || (spellInfo->SpellFamilyFlags[1] & FAMILY_FLAG1_PET_ABILITY))
            return false;

        // Kill Command and its cosmetic pet strike (201705, PET 6.3) never roll aspect procs.
        if (spellInfo->Id == SPELL_KILL_COMMAND || spellInfo->Id == SPELL_KILL_COMMAND_STRIKE)
            return false;

        for (SpellEffectInfo const& effect : spellInfo->Effects)
        {
            switch (effect.Effect)
            {
                case SPELL_EFFECT_SCHOOL_DAMAGE:
                case SPELL_EFFECT_WEAPON_DAMAGE:
                case SPELL_EFFECT_WEAPON_DAMAGE_NOSCHOOL:
                case SPELL_EFFECT_NORMALIZED_WEAPON_DMG:
                case SPELL_EFFECT_WEAPON_PERCENT_DAMAGE:
                    return true;
                case SPELL_EFFECT_APPLY_AURA:
                    if (effect.ApplyAuraName == SPELL_AURA_PERIODIC_DAMAGE)
                        return true;
                    break;
                default:
                    break;
            }
        }

        return false;
    }

    Unit* GetProcTarget(ProcEventInfo& eventInfo)
    {
        if (Unit* target = eventInfo.GetActionTarget())
            return target;

        // CAST phase: no action target yet, fall back to the proc spell's explicit unit target.
        if (Spell const* spell = eventInfo.GetProcSpell())
            return spell->m_targets.GetUnitTarget();

        return nullptr;
    }

    void OnDirectFireHit(Unit* attacker, Unit* target, SpellInfo const* spellInfo)
    {
        // S3b body (contract in HunterMechanics.h, SURVIVAL §0.23, S3b-HANDOFF B1).
        // Never twice for one hit: a source either raises Tarred's proc itself (no SUPPRESS_CASTER_PROCS) or calls
        // this from its AfterHit (it carries the attribute), never both (S3b 0-verify 4a checked every source).
        //  - Raise Tarred 202048's proc themselves (its OnEffectProc calls this): the 53301 hit, the 202045 impact,
        //    the 202051 first blast, the 13812 blast.
        //  - Call this from their AfterHit (suppressed, GetHitDamage() > 0 only): 201601 (H0's Dragonhawk
        //    explosion), 202052 (Cluster Bombs follow-up), 202053 (Shrapnel), 202054 (Explosive Shot hit splash).
        //  - Exclusion list (the body returns for them): 53352 (Explosive Shot blasts), 202055 (blast splash),
        //    202057 (Explosive Trap ground fire), 202050 (Burning Tar itself).
        // No class check (contract verbatim): the bank is erased by 202050's own AfterEffectRemove for any caster.
        Player* hunter = GetOwningPlayer(attacker);
        if (!hunter || !target || !spellInfo || !target->IsAlive())
            return;

        switch (spellInfo->Id)
        {
            case SPELL_EXPLOSIVE_SHOT_BLAST:
            case SPELL_EXPLOSIVE_SHOT_BLAST_SPLASH:
            case SPELL_EXPLOSIVE_TRAP_FIRE:
            case SPELL_BURNING_TAR:
                return;
            default:
                break;
        }

        if (!(spellInfo->GetSchoolMask() & SPELL_SCHOOL_MASK_FIRE))
            return;

        // At least one non-periodic damage effect (a periodic-only spell never counts).
        bool directDamage = false;
        for (SpellEffectInfo const& effect : spellInfo->Effects)
        {
            switch (effect.Effect)
            {
                case SPELL_EFFECT_SCHOOL_DAMAGE:
                case SPELL_EFFECT_WEAPON_DAMAGE:
                case SPELL_EFFECT_WEAPON_DAMAGE_NOSCHOOL:
                case SPELL_EFFECT_NORMALIZED_WEAPON_DMG:
                case SPELL_EFFECT_WEAPON_PERCENT_DAMAGE:
                    directDamage = true;
                    break;
                default:
                    break;
            }
        }

        if (!directDamage || !target->GetAura(SPELL_TARRED, hunter->GetGUID()))
            return;

        AddBurningTar(hunter, target);
    }

    float GetShotManaPct(Unit const* caster, SpellInfo const* shot)
    {
        if (!shot)
            return 0.0f;

        // User ruling 6 (S3a brief resolution 5): Raptor Strike 2973 has no EFFECT_1 and is never read there. It
        // restores the percent of base mana in Deadly Focus rank 2's marker (202081 eff2 DUMMY, live 25, already a
        // whole percent) while the hunter knows that rank, and nothing otherwise.
        if (shot->GetFirstRankSpell()->Id == SPELL_RAPTOR_STRIKE)
        {
            Player const* player = caster ? caster->ToPlayer() : nullptr;
            // A passive talent rank is never in the spell map (Player::_addTalentAurasAndSpells), so check its aura
            if (!player || !player->HasAura(SPELL_DEADLY_FOCUS_R2))
                return 0.0f;

            SpellInfo const* deadlyFocus = sSpellMgr->GetSpellInfo(SPELL_DEADLY_FOCUS_R2);
            return deadlyFocus ? float(deadlyFocus->Effects[EFFECT_2].CalcValue(player)) : 0.0f;
        }

        // Tenths of a percent of base mana (Arcane Shot 3044: bp 199 -> 20.0%).
        return shot->Effects[EFFECT_1].CalcValue(caster) / 10.0f;
    }

    void RestoreShotMana(Player* player, SpellInfo const* shot, float multiplier)
    {
        if (!player || !shot)
            return;

        // S1b PT-6 (user ruling 2026-10-15): the percent is of BASE mana (UNIT_FIELD_BASE_MANA, the class/level base),
        // not of maximum mana, for every caller.
        float const pct = GetShotManaPct(player, shot);
        uint32 const amount = uint32(std::max(0.0f, player->GetCreateMana() * pct / 100.0f * multiplier));
        if (!amount)
            return;

        player->EnergizeBySpell(player, shot->Id, amount, POWER_MANA);
    }

    // ---- H0-P: pet section (PET.md 4.2, 4.5, 4.7, 5, 6; HunterMechanics.h has the contract) ----
    namespace
    {
        // Stock Leggings of Beast Mastery (spell_hunter.cpp:71): +70 pet attack power, mirrored by the beast copy.
        constexpr uint32 SPELL_PET_LEGGINGS_OF_BEAST_MASTERY = 38297;
        constexpr int32 LEGGINGS_PET_AP_BONUS = 70;

        // CreatureFamily.dbc petTalentType values.
        constexpr int32 PET_TALENT_TYPE_FEROCITY = 0;
        constexpr int32 PET_TALENT_TYPE_TENACITY = 1;
        constexpr int32 PET_TALENT_TYPE_CUNNING = 2;

        // Commanded spells (PET 4.9), declared by the BM DSL rows.
        constexpr uint32 SPELL_LUNGE_COMMAND = HunterData::SPELL_LUNGE_COMMAND;
        constexpr uint32 SPELL_RIP_THROAT_COMMAND = HunterData::SPELL_RIP_THROAT_COMMAND;
        constexpr uint32 SPELL_RAKE_COMMAND = HunterData::SPELL_RAKE_COMMAND;
        constexpr uint32 SPELL_POUNCE_COMMAND = HunterData::SPELL_POUNCE_COMMAND;
        constexpr uint32 SPELL_SAVAGE_REND_COMMAND = HunterData::SPELL_SAVAGE_REND_COMMAND;
        constexpr uint32 SPELL_LEAPING_TEAR_COMMAND = HunterData::SPELL_LEAPING_TEAR_COMMAND;
        constexpr uint32 SPELL_SWIPE_COMMAND = HunterData::SPELL_SWIPE_COMMAND;
        constexpr uint32 SPELL_MAUL_COMMAND = HunterData::SPELL_MAUL_COMMAND;
        constexpr uint32 SPELL_VENOM_BITE_COMMAND = HunterData::SPELL_VENOM_BITE_COMMAND;
        constexpr uint32 SPELL_VENOMOUS_CLOUD_COMMAND = HunterData::SPELL_VENOMOUS_CLOUD_COMMAND;
        constexpr uint32 SPELL_SAVAGE_STRIKES_COMMAND = HunterData::SPELL_SAVAGE_STRIKES_COMMAND;
        constexpr uint32 SPELL_SAVAGE_POUNCE_COMMAND = HunterData::SPELL_SAVAGE_POUNCE_COMMAND;
        constexpr uint32 SPELL_THRASH_COMMAND = HunterData::SPELL_THRASH_COMMAND;
        constexpr uint32 SPELL_CRUSHING_BLOW_COMMAND = HunterData::SPELL_CRUSHING_BLOW_COMMAND;
        constexpr uint32 SPELL_FEINT_STRIKE_COMMAND = HunterData::SPELL_FEINT_STRIKE_COMMAND;
        constexpr uint32 SPELL_AMBUSH_COMMAND = HunterData::SPELL_AMBUSH_COMMAND;

        // hunter-pet-families F0 (PLAN §3, §5.1): the slot 2 / slot 3 utilities of the five finished kits.
        constexpr uint32 SPELL_STICKY_WEBBING = HunterData::SPELL_STICKY_WEBBING;
        constexpr uint32 SPELL_LICK_YOUR_WOUNDS_201983 = HunterData::SPELL_LICK_YOUR_WOUNDS_201983;
        constexpr uint32 SPELL_PROWL_201984 = HunterData::SPELL_PROWL_201984;
        constexpr uint32 SPELL_TAIL_SWEEP = HunterData::SPELL_TAIL_SWEEP;
        constexpr uint32 SPELL_FRENZIED_REGENERATION = HunterData::SPELL_FRENZIED_REGENERATION;

        // hunter-pet-families F1 (PLAN §3.1): the 8 Ferocity kits (Command I, Command II, slot 2, slot 3).
        // Carrion Bird
        constexpr uint32 SPELL_REND_FLESH_COMMAND = HunterData::SPELL_REND_FLESH_COMMAND;
        constexpr uint32 SPELL_CARRION_FEAST_COMMAND = HunterData::SPELL_CARRION_FEAST_COMMAND;
        constexpr uint32 SPELL_DEMORALIZING_SCREECH_201754 = HunterData::SPELL_DEMORALIZING_SCREECH_201754;
        constexpr uint32 SPELL_SCAVENGE = HunterData::SPELL_SCAVENGE;
        // Hyena
        constexpr uint32 SPELL_TENDON_RIP_COMMAND = HunterData::SPELL_TENDON_RIP_COMMAND;
        constexpr uint32 SPELL_CACKLING_FRENZY_COMMAND = HunterData::SPELL_CACKLING_FRENZY_COMMAND;
        constexpr uint32 SPELL_CACKLING_HOWL = HunterData::SPELL_CACKLING_HOWL;
        constexpr uint32 SPELL_INFECTED_BITE = HunterData::SPELL_INFECTED_BITE;
        // Tallstrider
        constexpr uint32 SPELL_LEAPING_KICK_COMMAND = HunterData::SPELL_LEAPING_KICK_COMMAND;
        constexpr uint32 SPELL_STAMPEDING_KICK_COMMAND = HunterData::SPELL_STAMPEDING_KICK_COMMAND;
        constexpr uint32 SPELL_DUST_CLOUD = HunterData::SPELL_DUST_CLOUD;
        constexpr uint32 SPELL_LONG_STRIDE = HunterData::SPELL_LONG_STRIDE;
        // Moth
        constexpr uint32 SPELL_SERENITY_DUST_COMMAND = HunterData::SPELL_SERENITY_DUST_COMMAND;
        constexpr uint32 SPELL_DAZZLING_WINGS_COMMAND = HunterData::SPELL_DAZZLING_WINGS_COMMAND;
        constexpr uint32 SPELL_MOONGLOW_DUST = HunterData::SPELL_MOONGLOW_DUST;
        constexpr uint32 SPELL_HEALING_DUST = HunterData::SPELL_HEALING_DUST;
        // Wasp
        constexpr uint32 SPELL_STING_COMMAND = HunterData::SPELL_STING_COMMAND;
        constexpr uint32 SPELL_SWARM_COMMAND = HunterData::SPELL_SWARM_COMMAND;
        constexpr uint32 SPELL_VENOMOUS_STING = HunterData::SPELL_VENOMOUS_STING;
        constexpr uint32 SPELL_PARALYTIC_STING = HunterData::SPELL_PARALYTIC_STING;
        // Devilsaur
        constexpr uint32 SPELL_MONSTROUS_BITE_COMMAND = HunterData::SPELL_MONSTROUS_BITE_COMMAND;
        constexpr uint32 SPELL_PRIMAL_RAMPAGE_COMMAND = HunterData::SPELL_PRIMAL_RAMPAGE_COMMAND;
        constexpr uint32 SPELL_PRIMAL_ROAR = HunterData::SPELL_PRIMAL_ROAR;
        constexpr uint32 SPELL_EARTHSHAKING_STOMP = HunterData::SPELL_EARTHSHAKING_STOMP;
        // Core Hound
        constexpr uint32 SPELL_LAVA_BREATH_COMMAND = HunterData::SPELL_LAVA_BREATH_COMMAND;
        constexpr uint32 SPELL_TWIN_BITE_COMMAND = HunterData::SPELL_TWIN_BITE_COMMAND;
        constexpr uint32 SPELL_ANCIENT_HYSTERIA = HunterData::SPELL_ANCIENT_HYSTERIA;
        constexpr uint32 SPELL_MOLTEN_HIDE = HunterData::SPELL_MOLTEN_HIDE;
        // Spirit Beast
        constexpr uint32 SPELL_SPIRIT_STRIKE_COMMAND = HunterData::SPELL_SPIRIT_STRIKE_COMMAND;
        constexpr uint32 SPELL_SPIRIT_POUNCE_COMMAND = HunterData::SPELL_SPIRIT_POUNCE_COMMAND;
        constexpr uint32 SPELL_ETERNAL_GUARDIAN = HunterData::SPELL_ETERNAL_GUARDIAN;
        constexpr uint32 SPELL_SPIRIT_MEND = HunterData::SPELL_SPIRIT_MEND;

        // hunter-pet-families F2 (PLAN §3.2): the 9 Tenacity kits (Command I, Command II, slot 2, slot 3).
        // Boar
        constexpr uint32 SPELL_GORE_COMMAND = HunterData::SPELL_GORE_COMMAND;
        constexpr uint32 SPELL_TUSK_SWEEP_COMMAND = HunterData::SPELL_TUSK_SWEEP_COMMAND;
        constexpr uint32 SPELL_WAR_GRUNT = HunterData::SPELL_WAR_GRUNT;
        constexpr uint32 SPELL_BOAR_CHARGE = HunterData::SPELL_BOAR_CHARGE;
        // Crocolisk
        constexpr uint32 SPELL_SNAP_COMMAND = HunterData::SPELL_SNAP_COMMAND;
        constexpr uint32 SPELL_DEATH_ROLL_COMMAND = HunterData::SPELL_DEATH_ROLL_COMMAND;
        constexpr uint32 SPELL_ANKLE_CRACK = HunterData::SPELL_ANKLE_CRACK;
        constexpr uint32 SPELL_BAD_ATTITUDE_201996 = HunterData::SPELL_BAD_ATTITUDE_201996;
        // Turtle
        constexpr uint32 SPELL_SNAPPING_BITE_COMMAND = HunterData::SPELL_SNAPPING_BITE_COMMAND;
        constexpr uint32 SPELL_SHELL_SPIN_COMMAND = HunterData::SPELL_SHELL_SPIN_COMMAND;
        constexpr uint32 SPELL_HARDENED_SHELL = HunterData::SPELL_HARDENED_SHELL;
        constexpr uint32 SPELL_SHELL_SHIELD = HunterData::SPELL_SHELL_SHIELD;
        // Crab
        constexpr uint32 SPELL_PINCER_CRUSH_COMMAND = HunterData::SPELL_PINCER_CRUSH_COMMAND;
        constexpr uint32 SPELL_BUBBLE_BURST_COMMAND = HunterData::SPELL_BUBBLE_BURST_COMMAND;
        constexpr uint32 SPELL_CRIPPLING_PINCH = HunterData::SPELL_CRIPPLING_PINCH;
        constexpr uint32 SPELL_BUBBLE_SHIELD = HunterData::SPELL_BUBBLE_SHIELD;
        // Scorpid
        constexpr uint32 SPELL_STINGER_COMMAND = HunterData::SPELL_STINGER_COMMAND;
        constexpr uint32 SPELL_DEADLY_STING_COMMAND = HunterData::SPELL_DEADLY_STING_COMMAND;
        constexpr uint32 SPELL_SCORPID_POISON_201766 = HunterData::SPELL_SCORPID_POISON_201766;
        constexpr uint32 SPELL_DISARMING_PINCER = HunterData::SPELL_DISARMING_PINCER;
        // Gorilla
        constexpr uint32 SPELL_THUNDERSTOMP_COMMAND = HunterData::SPELL_THUNDERSTOMP_COMMAND;
        constexpr uint32 SPELL_POUND_COMMAND = HunterData::SPELL_POUND_COMMAND;
        constexpr uint32 SPELL_PRIMAL_MIGHT = HunterData::SPELL_PRIMAL_MIGHT;
        constexpr uint32 SPELL_PUMMEL = HunterData::SPELL_PUMMEL;
        // Warp Stalker
        constexpr uint32 SPELL_WARP_STRIKE_COMMAND = HunterData::SPELL_WARP_STRIKE_COMMAND;
        constexpr uint32 SPELL_PHASE_REND_COMMAND = HunterData::SPELL_PHASE_REND_COMMAND;
        constexpr uint32 SPELL_TIME_WARP = HunterData::SPELL_TIME_WARP;
        constexpr uint32 SPELL_WARP = HunterData::SPELL_WARP;
        // Worm
        constexpr uint32 SPELL_BURROW_ATTACK_COMMAND = HunterData::SPELL_BURROW_ATTACK_COMMAND;
        constexpr uint32 SPELL_DEVOUR_COMMAND = HunterData::SPELL_DEVOUR_COMMAND;
        constexpr uint32 SPELL_EARTHEN_BULWARK = HunterData::SPELL_EARTHEN_BULWARK;
        constexpr uint32 SPELL_BURROW = HunterData::SPELL_BURROW;
        // Rhino
        constexpr uint32 SPELL_HORN_CHARGE_COMMAND = HunterData::SPELL_HORN_CHARGE_COMMAND;
        constexpr uint32 SPELL_STAMPEDE_COMMAND = HunterData::SPELL_STAMPEDE_COMMAND;
        constexpr uint32 SPELL_HORN_OF_THE_HERD = HunterData::SPELL_HORN_OF_THE_HERD;
        constexpr uint32 SPELL_LEAD_THE_HERD = HunterData::SPELL_LEAD_THE_HERD;

        // hunter-pet-families F3 (PLAN §3.3): the 10 Cunning kits (Command I, Command II, slot 2, slot 3).
        // Bat
        constexpr uint32 SPELL_SONIC_BITE_COMMAND = HunterData::SPELL_SONIC_BITE_COMMAND;
        constexpr uint32 SPELL_SHRIEK_COMMAND = HunterData::SPELL_SHRIEK_COMMAND;
        constexpr uint32 SPELL_SCREECH = HunterData::SPELL_SCREECH;
        constexpr uint32 SPELL_SONIC_BLAST_202004 = HunterData::SPELL_SONIC_BLAST_202004;
        // Bird of Prey
        constexpr uint32 SPELL_TALON_RAKE_COMMAND = HunterData::SPELL_TALON_RAKE_COMMAND;
        constexpr uint32 SPELL_SWOOP_COMMAND = HunterData::SPELL_SWOOP_COMMAND;
        constexpr uint32 SPELL_KEEN_SIGHT = HunterData::SPELL_KEEN_SIGHT;
        constexpr uint32 SPELL_SNATCH_202005 = HunterData::SPELL_SNATCH_202005;
        // Wind Serpent
        constexpr uint32 SPELL_LIGHTNING_BREATH_COMMAND = HunterData::SPELL_LIGHTNING_BREATH_COMMAND;
        constexpr uint32 SPELL_CHAIN_LIGHTNING_COMMAND = HunterData::SPELL_CHAIN_LIGHTNING_COMMAND;
        constexpr uint32 SPELL_STORM_BREATH = HunterData::SPELL_STORM_BREATH;
        constexpr uint32 SPELL_GALE_BARRIER = HunterData::SPELL_GALE_BARRIER;
        // Dragonhawk
        constexpr uint32 SPELL_FIRE_BREATH_COMMAND = HunterData::SPELL_FIRE_BREATH_COMMAND;
        constexpr uint32 SPELL_FLAME_NOVA_COMMAND = HunterData::SPELL_FLAME_NOVA_COMMAND;
        constexpr uint32 SPELL_SCORCHING_BREATH = HunterData::SPELL_SCORCHING_BREATH;
        constexpr uint32 SPELL_BLINDING_FLASH = HunterData::SPELL_BLINDING_FLASH;
        // Ravager
        constexpr uint32 SPELL_RAVAGE_COMMAND = HunterData::SPELL_RAVAGE_COMMAND;
        constexpr uint32 SPELL_GUT_RIP_COMMAND = HunterData::SPELL_GUT_RIP_COMMAND;
        constexpr uint32 SPELL_RENDING_CLAWS = HunterData::SPELL_RENDING_CLAWS;
        constexpr uint32 SPELL_CHITINOUS_SHELL = HunterData::SPELL_CHITINOUS_SHELL;
        // Serpent
        constexpr uint32 SPELL_POISON_SPIT_COMMAND = HunterData::SPELL_POISON_SPIT_COMMAND;
        constexpr uint32 SPELL_CONSTRICT_COMMAND = HunterData::SPELL_CONSTRICT_COMMAND;
        constexpr uint32 SPELL_PARALYZING_VENOM = HunterData::SPELL_PARALYZING_VENOM;
        constexpr uint32 SPELL_SHED_SKIN = HunterData::SPELL_SHED_SKIN;
        // Sporebat
        constexpr uint32 SPELL_SPORE_BURST_COMMAND = HunterData::SPELL_SPORE_BURST_COMMAND;
        constexpr uint32 SPELL_FUNGAL_BLOOM_COMMAND = HunterData::SPELL_FUNGAL_BLOOM_COMMAND;
        constexpr uint32 SPELL_ENERGIZING_SPORES = HunterData::SPELL_ENERGIZING_SPORES;
        constexpr uint32 SPELL_RESTORATIVE_SPORES = HunterData::SPELL_RESTORATIVE_SPORES;
        // Nether Ray
        constexpr uint32 SPELL_NETHER_SHOCK_COMMAND = HunterData::SPELL_NETHER_SHOCK_COMMAND;
        constexpr uint32 SPELL_NETHER_LASH_COMMAND = HunterData::SPELL_NETHER_LASH_COMMAND;
        constexpr uint32 SPELL_NETHER_CURRENTS = HunterData::SPELL_NETHER_CURRENTS;
        constexpr uint32 SPELL_NETHER_PULSE = HunterData::SPELL_NETHER_PULSE;
        // Chimaera
        constexpr uint32 SPELL_TWIN_BITE_COMMAND_201656 = HunterData::SPELL_TWIN_BITE_COMMAND_201656;
        constexpr uint32 SPELL_FROSTSTORM_BREATH_COMMAND = HunterData::SPELL_FROSTSTORM_BREATH_COMMAND;
        constexpr uint32 SPELL_ARCANE_RESONANCE = HunterData::SPELL_ARCANE_RESONANCE;
        constexpr uint32 SPELL_FROST_NOVA = HunterData::SPELL_FROST_NOVA;
        // Silithid
        constexpr uint32 SPELL_VENOM_WEB_SPRAY_COMMAND = HunterData::SPELL_VENOM_WEB_SPRAY_COMMAND;
        constexpr uint32 SPELL_SWARM_SPIT_COMMAND = HunterData::SPELL_SWARM_SPIT_COMMAND;
        constexpr uint32 SPELL_QIRAJI_FORTITUDE = HunterData::SPELL_QIRAJI_FORTITUDE;
        constexpr uint32 SPELL_SWARM_SHIELD = HunterData::SPELL_SWARM_SHIELD;

        // The type defaults: the fallback of a family id with no row below (only a non-hunter family reaches it). They
        // seat the basic and Growl only (CORE-AUDIT §1.3). Since F3 every hunter family has its own commands; the
        // type-default commands 201730-201735 stay for that fallback and in the display table.
        constexpr PetKit KIT_FEROCITY_DEFAULT =
            { SPELL_BITE, 0, 0, SPELL_SAVAGE_STRIKES_COMMAND, SPELL_SAVAGE_POUNCE_COMMAND, 0 };
        constexpr PetKit KIT_TENACITY_DEFAULT =
            { SPELL_BITE, 0, 0, SPELL_THRASH_COMMAND, SPELL_CRUSHING_BLOW_COMMAND, 0 };
        constexpr PetKit KIT_CUNNING_DEFAULT =
            { SPELL_CUNNING_SPIT, 0, 0, SPELL_FEINT_STRIKE_COMMAND, SPELL_AMBUSH_COMMAND, 0 };
        constexpr PetKit KIT_NONE = { 0, 0, 0, 0, 0, 0 };

        PetKit const& GetTypeDefaultKit(PetType type)
        {
            switch (type)
            {
                case PetType::Ferocity:
                    return KIT_FEROCITY_DEFAULT;
                case PetType::Tenacity:
                    return KIT_TENACITY_DEFAULT;
                case PetType::Cunning:
                    return KIT_CUNNING_DEFAULT;
                default:
                    return KIT_NONE;
            }
        }

        PetType GetFamilyPetType(uint32 creatureFamily)
        {
            CreatureFamilyEntry const* family = sCreatureFamilyStore.LookupEntry(creatureFamily);
            if (!family)
                return PetType::None;

            switch (family->petTalentType)
            {
                case PET_TALENT_TYPE_FEROCITY:
                    return PetType::Ferocity;
                case PET_TALENT_TYPE_TENACITY:
                    return PetType::Tenacity;
                case PET_TALENT_TYPE_CUNNING:
                    return PetType::Cunning;
                default:
                    return PetType::None;
            }
        }

        // hunter-pet-families F0 (PLAN §3, §5.1): one explicit row per hunter family (32), the family id first:
        // { basic, slot 2 (group), slot 3 (utility), Command I, Command II, flags }. Since F3 every family carries its
        // own kit (PLAN §3): slot 2 and slot 3 (GROUP_AUTOCAST unless slot 2 is a manual raid cooldown: Ancient
        // Hysteria, Eternal Guardian, Earthen Bulwark) and its own commands. The placeholders Dash, Last Stand and
        // Bullheaded left every kit in F3 (no family learns them any more).
        // apps/dbc-tools/lib/test_hunter_bm_data.py parses these rows: keep one { family, { six fields } } per row and
        // the HunterData:: names (or 0).
        struct FamilyKit
        {
            uint32 family;
            PetKit kit;
        };

        constexpr std::array<FamilyKit, 32> FAMILY_KITS =
        {{
            // Ferocity
            // Wolf
            { 1, { SPELL_BITE, SPELL_FURIOUS_HOWL, SPELL_LICK_YOUR_WOUNDS_201983, SPELL_LUNGE_COMMAND,
                SPELL_RIP_THROAT_COMMAND, PET_KIT_GROUP_AUTOCAST } },
            // Cat
            { 2, { SPELL_CLAW, SPELL_ROAR_OF_COURAGE, SPELL_PROWL_201984, SPELL_RAKE_COMMAND, SPELL_POUNCE_COMMAND,
                PET_KIT_GROUP_AUTOCAST } },
            // Raptor
            { 11, { SPELL_CLAW, SPELL_TEAR_ARMOR, SPELL_TAIL_SWEEP, SPELL_SAVAGE_REND_COMMAND,
                SPELL_LEAPING_TEAR_COMMAND, PET_KIT_GROUP_AUTOCAST } },
            // Carrion Bird
            { 7, { SPELL_BITE, SPELL_DEMORALIZING_SCREECH_201754, SPELL_SCAVENGE, SPELL_REND_FLESH_COMMAND,
                SPELL_CARRION_FEAST_COMMAND, PET_KIT_GROUP_AUTOCAST } },
            // Hyena
            { 25, { SPELL_BITE, SPELL_CACKLING_HOWL, SPELL_INFECTED_BITE, SPELL_TENDON_RIP_COMMAND,
                SPELL_CACKLING_FRENZY_COMMAND, PET_KIT_GROUP_AUTOCAST } },
            // Devilsaur
            { 39, { SPELL_BITE, SPELL_PRIMAL_ROAR, SPELL_EARTHSHAKING_STOMP, SPELL_MONSTROUS_BITE_COMMAND,
                SPELL_PRIMAL_RAMPAGE_COMMAND, PET_KIT_GROUP_AUTOCAST } },
            // Core Hound
            { 45, { SPELL_BITE, SPELL_ANCIENT_HYSTERIA, SPELL_MOLTEN_HIDE, SPELL_LAVA_BREATH_COMMAND,
                SPELL_TWIN_BITE_COMMAND, 0 } },
            // Tallstrider
            { 12, { SPELL_CLAW, SPELL_DUST_CLOUD, SPELL_LONG_STRIDE, SPELL_LEAPING_KICK_COMMAND,
                SPELL_STAMPEDING_KICK_COMMAND, PET_KIT_GROUP_AUTOCAST } },
            // Spirit Beast
            { 46, { SPELL_CLAW, SPELL_ETERNAL_GUARDIAN, SPELL_SPIRIT_MEND, SPELL_SPIRIT_STRIKE_COMMAND,
                SPELL_SPIRIT_POUNCE_COMMAND, 0 } },
            // Moth
            { 37, { SPELL_SMACK, SPELL_MOONGLOW_DUST, SPELL_HEALING_DUST, SPELL_SERENITY_DUST_COMMAND,
                SPELL_DAZZLING_WINGS_COMMAND, PET_KIT_GROUP_AUTOCAST } },
            // Wasp
            { 44, { SPELL_SMACK, SPELL_VENOMOUS_STING, SPELL_PARALYTIC_STING, SPELL_STING_COMMAND, SPELL_SWARM_COMMAND,
                PET_KIT_GROUP_AUTOCAST } },
            // Tenacity
            // Bear
            { 4, { SPELL_CLAW, SPELL_MENACING_ROAR, SPELL_FRENZIED_REGENERATION, SPELL_SWIPE_COMMAND,
                SPELL_MAUL_COMMAND, PET_KIT_GROUP_AUTOCAST } },
            // Boar
            { 5, { SPELL_BITE, SPELL_WAR_GRUNT, SPELL_BOAR_CHARGE, SPELL_GORE_COMMAND, SPELL_TUSK_SWEEP_COMMAND,
                PET_KIT_GROUP_AUTOCAST } },
            // Crocolisk
            { 6, { SPELL_BITE, SPELL_ANKLE_CRACK, SPELL_BAD_ATTITUDE_201996, SPELL_SNAP_COMMAND,
                SPELL_DEATH_ROLL_COMMAND, PET_KIT_GROUP_AUTOCAST } },
            // Turtle
            { 21, { SPELL_BITE, SPELL_HARDENED_SHELL, SPELL_SHELL_SHIELD, SPELL_SNAPPING_BITE_COMMAND,
                SPELL_SHELL_SPIN_COMMAND, PET_KIT_GROUP_AUTOCAST } },
            // Warp Stalker
            { 32, { SPELL_BITE, SPELL_TIME_WARP, SPELL_WARP, SPELL_WARP_STRIKE_COMMAND, SPELL_PHASE_REND_COMMAND,
                PET_KIT_GROUP_AUTOCAST } },
            // Worm (Earthen Bulwark is a manual raid cooldown, ruling 20)
            { 42, { SPELL_BITE, SPELL_EARTHEN_BULWARK, SPELL_BURROW, SPELL_BURROW_ATTACK_COMMAND, SPELL_DEVOUR_COMMAND,
                0 } },
            // Crab
            { 8, { SPELL_CLAW, SPELL_CRIPPLING_PINCH, SPELL_BUBBLE_SHIELD, SPELL_PINCER_CRUSH_COMMAND,
                SPELL_BUBBLE_BURST_COMMAND, PET_KIT_GROUP_AUTOCAST } },
            // Scorpid
            { 20, { SPELL_CLAW, SPELL_SCORPID_POISON_201766, SPELL_DISARMING_PINCER, SPELL_STINGER_COMMAND,
                SPELL_DEADLY_STING_COMMAND, PET_KIT_GROUP_AUTOCAST } },
            // Gorilla
            { 9, { SPELL_SMACK, SPELL_PRIMAL_MIGHT, SPELL_PUMMEL, SPELL_THUNDERSTOMP_COMMAND, SPELL_POUND_COMMAND,
                PET_KIT_GROUP_AUTOCAST } },
            // Rhino
            { 43, { SPELL_SMACK, SPELL_HORN_OF_THE_HERD, SPELL_LEAD_THE_HERD, SPELL_HORN_CHARGE_COMMAND,
                SPELL_STAMPEDE_COMMAND, PET_KIT_GROUP_AUTOCAST } },
            // Cunning
            // Spider (Web Pull moved from slot 2 to slot 3, F0)
            { 3, { SPELL_VENOM_SPIT, SPELL_STICKY_WEBBING, SPELL_WEB_PULL, SPELL_VENOM_BITE_COMMAND,
                SPELL_VENOMOUS_CLOUD_COMMAND, PET_KIT_GROUP_AUTOCAST } },
            // Bat
            { 24, { SPELL_CUNNING_SPIT, SPELL_SCREECH, SPELL_SONIC_BLAST_202004, SPELL_SONIC_BITE_COMMAND,
                SPELL_SHRIEK_COMMAND, PET_KIT_GROUP_AUTOCAST } },
            // Bird of Prey
            { 26, { SPELL_CUNNING_SPIT, SPELL_KEEN_SIGHT, SPELL_SNATCH_202005, SPELL_TALON_RAKE_COMMAND,
                SPELL_SWOOP_COMMAND, PET_KIT_GROUP_AUTOCAST } },
            // Wind Serpent
            { 27, { SPELL_CUNNING_SPIT, SPELL_STORM_BREATH, SPELL_GALE_BARRIER, SPELL_LIGHTNING_BREATH_COMMAND,
                SPELL_CHAIN_LIGHTNING_COMMAND, PET_KIT_GROUP_AUTOCAST } },
            // Dragonhawk
            { 30, { SPELL_CUNNING_SPIT, SPELL_SCORCHING_BREATH, SPELL_BLINDING_FLASH, SPELL_FIRE_BREATH_COMMAND,
                SPELL_FLAME_NOVA_COMMAND, PET_KIT_GROUP_AUTOCAST } },
            // Ravager
            { 31, { SPELL_CUNNING_SPIT, SPELL_RENDING_CLAWS, SPELL_CHITINOUS_SHELL, SPELL_RAVAGE_COMMAND,
                SPELL_GUT_RIP_COMMAND, PET_KIT_GROUP_AUTOCAST } },
            // Sporebat
            { 33, { SPELL_CUNNING_SPIT, SPELL_ENERGIZING_SPORES, SPELL_RESTORATIVE_SPORES, SPELL_SPORE_BURST_COMMAND,
                SPELL_FUNGAL_BLOOM_COMMAND, PET_KIT_GROUP_AUTOCAST } },
            // Nether Ray
            { 34, { SPELL_CUNNING_SPIT, SPELL_NETHER_CURRENTS, SPELL_NETHER_PULSE, SPELL_NETHER_SHOCK_COMMAND,
                SPELL_NETHER_LASH_COMMAND, PET_KIT_GROUP_AUTOCAST } },
            // Serpent
            { 35, { SPELL_CUNNING_SPIT, SPELL_PARALYZING_VENOM, SPELL_SHED_SKIN, SPELL_POISON_SPIT_COMMAND,
                SPELL_CONSTRICT_COMMAND, PET_KIT_GROUP_AUTOCAST } },
            // Chimaera
            { 38, { SPELL_CUNNING_SPIT, SPELL_ARCANE_RESONANCE, SPELL_FROST_NOVA, SPELL_TWIN_BITE_COMMAND_201656,
                SPELL_FROSTSTORM_BREATH_COMMAND, PET_KIT_GROUP_AUTOCAST } },
            // Silithid
            { 41, { SPELL_CUNNING_SPIT, SPELL_QIRAJI_FORTITUDE, SPELL_SWARM_SHIELD, SPELL_VENOM_WEB_SPRAY_COMMAND,
                SPELL_SWARM_SPIT_COMMAND, PET_KIT_GROUP_AUTOCAST } },
        }};

        // S1b PT-5 + hunter-pet-families F0: the command -> display table (replaces the +138 offset, which only fits
        // 201720-201735). Every slotted command has one passive "Command I/II: <ability>" display;
        // SyncCommandDisplaySpells walks this table, so a display of a command the pet's kit no longer names is
        // removed (the type defaults 201730-201735 stay listed for that). Command helpers (Venomous Cloud's splash
        // 201736) are in no slot and have none. The family stages append their pairs (displays 202109-202178).
        struct CommandDisplay
        {
            uint32 command;
            uint32 display;
        };

        constexpr std::array<CommandDisplay, 70> COMMAND_DISPLAYS =
        {{
            { SPELL_LUNGE_COMMAND, HunterData::SPELL_LUNGE_DISPLAY },
            { SPELL_RIP_THROAT_COMMAND, HunterData::SPELL_RIP_THROAT_DISPLAY },
            { SPELL_RAKE_COMMAND, HunterData::SPELL_RAKE_DISPLAY },
            { SPELL_POUNCE_COMMAND, HunterData::SPELL_POUNCE_DISPLAY },
            { SPELL_SAVAGE_REND_COMMAND, HunterData::SPELL_SAVAGE_REND_DISPLAY },
            { SPELL_LEAPING_TEAR_COMMAND, HunterData::SPELL_LEAPING_TEAR_DISPLAY },
            { SPELL_SWIPE_COMMAND, HunterData::SPELL_SWIPE_DISPLAY },
            { SPELL_MAUL_COMMAND, HunterData::SPELL_MAUL_DISPLAY },
            { SPELL_VENOM_BITE_COMMAND, HunterData::SPELL_VENOM_BITE_DISPLAY },
            { SPELL_VENOMOUS_CLOUD_COMMAND, HunterData::SPELL_VENOMOUS_CLOUD_DISPLAY },
            { SPELL_SAVAGE_STRIKES_COMMAND, HunterData::SPELL_SAVAGE_STRIKES_DISPLAY },
            { SPELL_SAVAGE_POUNCE_COMMAND, HunterData::SPELL_SAVAGE_POUNCE_DISPLAY },
            { SPELL_THRASH_COMMAND, HunterData::SPELL_THRASH_DISPLAY },
            { SPELL_CRUSHING_BLOW_COMMAND, HunterData::SPELL_CRUSHING_BLOW_DISPLAY },
            { SPELL_FEINT_STRIKE_COMMAND, HunterData::SPELL_FEINT_STRIKE_DISPLAY },
            { SPELL_AMBUSH_COMMAND, HunterData::SPELL_AMBUSH_DISPLAY },
            // hunter-pet-families F1: Ferocity (displays 202109-202124)
            { SPELL_REND_FLESH_COMMAND, HunterData::SPELL_REND_FLESH_DISPLAY },
            { SPELL_CARRION_FEAST_COMMAND, HunterData::SPELL_CARRION_FEAST_DISPLAY },
            { SPELL_TENDON_RIP_COMMAND, HunterData::SPELL_TENDON_RIP_DISPLAY },
            { SPELL_CACKLING_FRENZY_COMMAND, HunterData::SPELL_CACKLING_FRENZY_DISPLAY },
            { SPELL_LEAPING_KICK_COMMAND, HunterData::SPELL_LEAPING_KICK_DISPLAY },
            { SPELL_STAMPEDING_KICK_COMMAND, HunterData::SPELL_STAMPEDING_KICK_DISPLAY },
            { SPELL_SERENITY_DUST_COMMAND, HunterData::SPELL_SERENITY_DUST_DISPLAY },
            { SPELL_DAZZLING_WINGS_COMMAND, HunterData::SPELL_DAZZLING_WINGS_DISPLAY },
            { SPELL_STING_COMMAND, HunterData::SPELL_STING_DISPLAY },
            { SPELL_SWARM_COMMAND, HunterData::SPELL_SWARM_DISPLAY },
            { SPELL_MONSTROUS_BITE_COMMAND, HunterData::SPELL_MONSTROUS_BITE_DISPLAY },
            { SPELL_PRIMAL_RAMPAGE_COMMAND, HunterData::SPELL_PRIMAL_RAMPAGE_DISPLAY },
            { SPELL_LAVA_BREATH_COMMAND, HunterData::SPELL_LAVA_BREATH_DISPLAY },
            { SPELL_TWIN_BITE_COMMAND, HunterData::SPELL_TWIN_BITE_DISPLAY },
            { SPELL_SPIRIT_STRIKE_COMMAND, HunterData::SPELL_SPIRIT_STRIKE_DISPLAY },
            { SPELL_SPIRIT_POUNCE_COMMAND, HunterData::SPELL_SPIRIT_POUNCE_DISPLAY },
            // hunter-pet-families F2: Tenacity (displays 202125-202142)
            { SPELL_GORE_COMMAND, HunterData::SPELL_GORE_DISPLAY },
            { SPELL_TUSK_SWEEP_COMMAND, HunterData::SPELL_TUSK_SWEEP_DISPLAY },
            { SPELL_SNAP_COMMAND, HunterData::SPELL_SNAP_DISPLAY },
            { SPELL_DEATH_ROLL_COMMAND, HunterData::SPELL_DEATH_ROLL_DISPLAY },
            { SPELL_SNAPPING_BITE_COMMAND, HunterData::SPELL_SNAPPING_BITE_DISPLAY },
            { SPELL_SHELL_SPIN_COMMAND, HunterData::SPELL_SHELL_SPIN_DISPLAY },
            { SPELL_PINCER_CRUSH_COMMAND, HunterData::SPELL_PINCER_CRUSH_DISPLAY },
            { SPELL_BUBBLE_BURST_COMMAND, HunterData::SPELL_BUBBLE_BURST_DISPLAY },
            { SPELL_STINGER_COMMAND, HunterData::SPELL_STINGER_DISPLAY },
            { SPELL_DEADLY_STING_COMMAND, HunterData::SPELL_DEADLY_STING_DISPLAY },
            { SPELL_THUNDERSTOMP_COMMAND, HunterData::SPELL_THUNDERSTOMP_DISPLAY },
            { SPELL_POUND_COMMAND, HunterData::SPELL_POUND_DISPLAY },
            { SPELL_WARP_STRIKE_COMMAND, HunterData::SPELL_WARP_STRIKE_DISPLAY },
            { SPELL_PHASE_REND_COMMAND, HunterData::SPELL_PHASE_REND_DISPLAY },
            { SPELL_BURROW_ATTACK_COMMAND, HunterData::SPELL_BURROW_ATTACK_DISPLAY },
            { SPELL_DEVOUR_COMMAND, HunterData::SPELL_DEVOUR_DISPLAY },
            { SPELL_HORN_CHARGE_COMMAND, HunterData::SPELL_HORN_CHARGE_DISPLAY },
            { SPELL_STAMPEDE_COMMAND, HunterData::SPELL_STAMPEDE_DISPLAY },
            // hunter-pet-families F3: Cunning (displays 202143-202162)
            { SPELL_SONIC_BITE_COMMAND, HunterData::SPELL_SONIC_BITE_DISPLAY },
            { SPELL_SHRIEK_COMMAND, HunterData::SPELL_SHRIEK_DISPLAY },
            { SPELL_TALON_RAKE_COMMAND, HunterData::SPELL_TALON_RAKE_DISPLAY },
            { SPELL_SWOOP_COMMAND, HunterData::SPELL_SWOOP_DISPLAY },
            { SPELL_LIGHTNING_BREATH_COMMAND, HunterData::SPELL_LIGHTNING_BREATH_DISPLAY },
            { SPELL_CHAIN_LIGHTNING_COMMAND, HunterData::SPELL_CHAIN_LIGHTNING_DISPLAY },
            { SPELL_FIRE_BREATH_COMMAND, HunterData::SPELL_FIRE_BREATH_DISPLAY },
            { SPELL_FLAME_NOVA_COMMAND, HunterData::SPELL_FLAME_NOVA_DISPLAY },
            { SPELL_RAVAGE_COMMAND, HunterData::SPELL_RAVAGE_DISPLAY },
            { SPELL_GUT_RIP_COMMAND, HunterData::SPELL_GUT_RIP_DISPLAY },
            { SPELL_POISON_SPIT_COMMAND, HunterData::SPELL_POISON_SPIT_DISPLAY },
            { SPELL_CONSTRICT_COMMAND, HunterData::SPELL_CONSTRICT_DISPLAY },
            { SPELL_SPORE_BURST_COMMAND, HunterData::SPELL_SPORE_BURST_DISPLAY },
            { SPELL_FUNGAL_BLOOM_COMMAND, HunterData::SPELL_FUNGAL_BLOOM_DISPLAY },
            { SPELL_NETHER_SHOCK_COMMAND, HunterData::SPELL_NETHER_SHOCK_DISPLAY },
            { SPELL_NETHER_LASH_COMMAND, HunterData::SPELL_NETHER_LASH_DISPLAY },
            { SPELL_TWIN_BITE_COMMAND_201656, HunterData::SPELL_TWIN_BITE_DISPLAY_202159 },
            { SPELL_FROSTSTORM_BREATH_COMMAND, HunterData::SPELL_FROSTSTORM_BREATH_DISPLAY },
            { SPELL_VENOM_WEB_SPRAY_COMMAND, HunterData::SPELL_VENOM_WEB_SPRAY_DISPLAY },
            { SPELL_SWARM_SPIT_COMMAND, HunterData::SPELL_SWARM_SPIT_DISPLAY },
        }};

        constexpr bool HasCommandDisplay(uint32 command)
        {
            for (CommandDisplay const& row : COMMAND_DISPLAYS)
                if (row.command == command)
                    return command != 0 && row.display != 0;

            return false;
        }

        constexpr bool IsCompleteKit(PetKit const& kit)
        {
            return kit.basic && HasCommandDisplay(kit.commandI) && HasCommandDisplay(kit.commandII) &&
                kit.commandI != kit.commandII && (!kit.utility || kit.utility != kit.group);
        }

        // Every family has one complete row, and every command it names has a display (a missing pair would leave the
        // pet spellbook without its Command line and the old display behind).
        constexpr bool FamilyKitsAreComplete()
        {
            for (size_t i = 0; i < FAMILY_KITS.size(); ++i)
            {
                if (!FAMILY_KITS[i].family || !IsCompleteKit(FAMILY_KITS[i].kit))
                    return false;

                for (size_t j = i + 1; j < FAMILY_KITS.size(); ++j)
                    if (FAMILY_KITS[i].family == FAMILY_KITS[j].family)
                        return false;
            }

            return IsCompleteKit(KIT_FEROCITY_DEFAULT) && IsCompleteKit(KIT_TENACITY_DEFAULT) &&
                IsCompleteKit(KIT_CUNNING_DEFAULT);
        }
        static_assert(FamilyKitsAreComplete(),
            "FAMILY_KITS: one complete row per family, and a COMMAND_DISPLAYS pair for every command");

        // S1: The Beast Within 3/3 Mastery (live GetMasteryPercentage()), PET 9.1, BM A7. Kinds Pet and
        // StampedeBeast both get it; the caller has already resolved the kind.
        float S1Term(Player* owner, Unit* /*unit*/)
        {
            return GetBeastMasteryPetMasteryPct(owner);
        }

        // Recalculates every effect of an already-applied aura (RecalculateAmount() routes back through
        // ComputePetPassthroughAmount). Add-if-missing alone goes stale (warlock fix of 2026-09-28,
        // WarlockMechanics.cpp RecalculateAllEffects).
        void RecalculateAllEffects(Aura* aura)
        {
            if (!aura)
                return;

            for (uint8 i = 0; i < MAX_SPELL_EFFECTS; ++i)
                if (AuraEffect* effect = aura->GetEffect(i))
                    effect->RecalculateAmount();
        }

        // The pet's own spell for a wanted id: the id itself, else the rank of the same chain it learned.
        uint32 FindKnownPetSpell(Pet const* pet, uint32 spellId)
        {
            if (pet->HasSpell(spellId))
                return spellId;

            uint32 const first = sSpellMgr->GetFirstSpellInChain(spellId);
            uint32 best = 0;
            uint8 bestRank = 0;
            for (auto const& [knownId, petSpell] : pet->m_spells)
            {
                if (petSpell.state == PETSPELL_REMOVED || sSpellMgr->GetFirstSpellInChain(knownId) != first)
                    continue;

                uint8 const rank = sSpellMgr->GetSpellRank(knownId);
                if (!best || rank > bestRank)
                {
                    best = knownId;
                    bestRank = rank;
                }
            }

            return best;
        }

        // Crit effects (aura 52 / 290) of `unit` whose spell the owner carries as well: raid buffs such as Furious
        // Howl, Leader of the Pack or Rampage land on both, and the owner's ranged crit already contains them.
        float GetSharedCritBonus(Player const* owner, Unit const* unit)
        {
            // Group-aware like the engine's own crit total (Unit::GetTotalAuraModifier): Furious Howl and Leader of the
            // Pack share an exclusive same-effect group, so both on one unit count once, not twice.
            auto const shared = [owner](AuraEffect const* auraEffect)
            {
                return auraEffect->GetId() != SPELL_HUNTER_PET_CRIT_HASTE && owner->HasAura(auraEffect->GetId());
            };

            return float(unit->GetTotalAuraModifier(SPELL_AURA_MOD_WEAPON_CRIT_PERCENT, shared) +
                unit->GetTotalAuraModifier(SPELL_AURA_MOD_CRIT_PCT, shared));
        }

        // Owner attack power the pet inherits: 100% RAP + 100% SP (PET 5.3, same formula as the 34902 eff1 rebind).
        int32 ComputeOwnerAttackPowerShare(Player* owner)
        {
            float const rangedAp = std::max(0.0f, owner->GetTotalAttackPowerValue(RANGED_ATTACK));
            float const spellPower = std::max(0, owner->SpellBaseDamageBonusDone(SPELL_SCHOOL_MASK_MAGIC));
            int32 amount = int32(rangedAp * HunterData::PET_AP_FROM_RAP_PCT / 100.0f +
                spellPower * HunterData::PET_AP_FROM_SP_PCT / 100.0f);
            if (owner->HasAura(SPELL_PET_LEGGINGS_OF_BEAST_MASTERY))
                amount += LEGGINGS_PET_AP_BONUS;

            return amount;
        }

        // Learns the kit's two display spells and removes every other display of the table; true when the spellbook
        // changed. Idempotent. addSpell, not learnSpell: the caller sends the single PetSpellInitialize. The display
        // spells are passive (attributes 0x150), so addSpell casts their DUMMY self-aura and never puts them on the bar
        // (Pet.cpp addSpell), and they can't be cast; nothing here ever casts the real commanded spell.
        bool SyncCommandDisplaySpells(Pet* pet, PetKit const& kit)
        {
            bool changed = false;
            for (CommandDisplay const& row : COMMAND_DISPLAYS)
            {
                bool const wanted = row.command == kit.commandI || row.command == kit.commandII;
                if (wanted)
                {
                    // The SpellInfo check keeps addSpell's "Non-existed in SpellStore" error off the 2 s tick when the
                    // data is not deployed.
                    if (!pet->HasSpell(row.display) && sSpellMgr->GetSpellInfo(row.display) &&
                        pet->addSpell(row.display, ACT_PASSIVE))
                        changed = true;
                }
                else if (pet->HasSpell(row.display) && pet->removeSpell(row.display, false))
                    changed = true;
            }

            return changed;
        }

        // _masks.py COMMANDED_PET_SPELL: d2 b22, every commanded spell and command helper (with d1 b28)
        constexpr uint32 FAMILY_FLAG2_COMMANDED_PET_SPELL = 0x400000;

        // hunter-pet-families F0: (pet number, spell) pairs the newly-learned rule of SeatDefaultPetBar has seated
        // this server run, so it seats each one once and never fights the player. A few entries per pet level-up;
        // map threads run the 34902 tick, hence the lock.
        std::mutex NewlyLearnedSeatedLock;
        std::set<std::pair<uint32, uint32>> NewlyLearnedSeated;

        bool WasNewlyLearnedSeated(uint32 petNumber, uint32 spellId)
        {
            std::lock_guard<std::mutex> guard(NewlyLearnedSeatedLock);
            return NewlyLearnedSeated.count({ petNumber, spellId }) != 0;
        }

        void NoteNewlyLearnedSeated(uint32 petNumber, uint32 spellId)
        {
            std::lock_guard<std::mutex> guard(NewlyLearnedSeatedLock);
            NewlyLearnedSeated.emplace(petNumber, spellId);
        }

        // An area target (any radius) or a chain of more than one target on any effect (the bot's HasAreaEffect).
        bool HasAreaEffect(SpellInfo const* spellInfo)
        {
            for (SpellEffectInfo const& effect : spellInfo->GetEffects())
                if (effect.IsEffect() && (effect.HasRadius() || effect.ChainTarget > 1))
                    return true;

            return false;
        }

        // S1b B6: the Stampede guardians (creature_template, hunter_bm_spells.py) must sit inside PET's
        // STAMPEDE_ENTRY_MIN/MAX, which GetPassthroughKind reads.
        constexpr bool IsStampedeEntry(uint32 entry)
        {
            return entry >= uint32(HunterData::STAMPEDE_ENTRY_MIN) && entry <= uint32(HunterData::STAMPEDE_ENTRY_MAX);
        }
        static_assert(IsStampedeEntry(HunterData::NPC_STAMPEDING_WOLF) &&
            IsStampedeEntry(HunterData::NPC_STAMPEDING_CAT) && IsStampedeEntry(HunterData::NPC_STAMPEDING_RAPTOR) &&
            IsStampedeEntry(HunterData::NPC_STAMPEDING_BEAR) &&
            IsStampedeEntry(HunterData::NPC_STAMPEDING_SPIDER) &&
            IsStampedeEntry(HunterData::NPC_STAMPEDING_BEAST_FEROCITY) &&
            IsStampedeEntry(HunterData::NPC_STAMPEDING_BEAST_TENACITY) &&
            IsStampedeEntry(HunterData::NPC_STAMPEDING_BEAST_CUNNING),
            "Stampede guardians must sit inside STAMPEDE_ENTRY_MIN/MAX (GetPassthroughKind)");

        // S1b B5: Phoenix's Plume. 54114 is the stock Heart of the Phoenix revive (no HunterData:: name).
        constexpr uint32 SPELL_HEART_OF_THE_PHOENIX_REVIVE = 54114;
        constexpr uint32 SPELL_PHOENIX_S_PLUME_RANK3 = HunterData::SPELL_PHOENIX_S_PLUME;           // 201826
        constexpr uint32 SPELL_PHOENIX_S_PLUME_LOCKOUT = HunterData::SPELL_PHOENIX_S_PLUME_LOCKOUT; // 201810
    }

    PetType GetPetType(Unit const* petOrGuardian)
    {
        Creature const* creature = petOrGuardian ? petOrGuardian->ToCreature() : nullptr;
        CreatureTemplate const* creatureTemplate = creature ? creature->GetCreatureTemplate() : nullptr;
        return creatureTemplate ? GetFamilyPetType(creatureTemplate->family) : PetType::None;
    }

    PetKit const& GetPetKit(uint32 creatureFamily)
    {
        for (FamilyKit const& row : FAMILY_KITS)
            if (row.family == creatureFamily)
                return row.kit;

        // Unknown family: its type's default (None gives an all-zero kit).
        return GetTypeDefaultKit(GetFamilyPetType(creatureFamily));
    }

    uint32 GetPetBasicAttackCooldown(Creature const* creature, SpellInfo const* spellInfo, uint32 cooldown)
    {
        if (!cooldown || !creature || !spellInfo || !creature->IsPet())
            return cooldown;

        Pet const* pet = static_cast<Pet const*>(creature);
        if (pet->getPetType() != HUNTER_PET)
            return cooldown;

        Player const* owner = pet->GetOwner();
        CreatureTemplate const* creatureTemplate = pet->GetCreatureTemplate();
        if (!owner || !creatureTemplate)
            return cooldown;

        uint32 const basic = GetPetKit(creatureTemplate->family).basic;
        if (!basic || sSpellMgr->GetFirstSpellInChain(spellInfo->Id) != sSpellMgr->GetFirstSpellInChain(basic))
            return cooldown;

        // Spell haste, the one haste (Systems.md section 3; Paladin::GetCooldownSpellHasteDivisor's shape): lower
        // UNIT_MOD_CAST_SPEED = faster; a net slow never lengthens the cooldown.
        float const castSpeed = owner->GetFloatValue(UNIT_MOD_CAST_SPEED);
        float const divisor = castSpeed > 0.0f ? std::max(1.0f, 1.0f / castSpeed) : 1.0f;
        return uint32(float(cooldown) / divisor);
    }

    uint32 GetCommandDisplaySpell(uint32 commandedSpellId)
    {
        for (CommandDisplay const& row : COMMAND_DISPLAYS)
            if (row.command == commandedSpellId)
                return row.display;

        return 0;
    }

    bool IsSlottedCommand(uint32 spellId)
    {
        return spellId && GetCommandDisplaySpell(spellId) != 0;
    }

    TriggerCastFlags GetCommandCastFlags(SpellInfo const* commandedSpell)
    {
        // FEASIBILITY note 6 / 10a: a triggered channel still channels, but TRIGGERED_IGNORE_SET_FACING stops
        // Spell::prepare from focusing the target, so the pet would face away for the whole channel. An instant
        // command keeps the full mask (the dispatcher turns the pet first).
        if (commandedSpell && commandedSpell->IsChanneled())
            return TriggerCastFlags(TRIGGERED_FULL_MASK & ~TRIGGERED_IGNORE_SET_FACING);

        return TRIGGERED_FULL_MASK;
    }

    bool IsPetControlImmune(Unit const* target)
    {
        // Web Pull's and Death Grip's boss rule (FEASIBILITY 8b, 8f): creature immunities alone miss 62 of 219
        // encounter bosses.
        Creature const* creature = target ? target->ToCreature() : nullptr;
        return creature && (creature->isWorldBoss() || creature->IsDungeonBoss());
    }

    void OnScavengeKill(Unit* victim, Unit* killer)
    {
        // Every death in the world reaches this: an NPC (not a critter) killed by a player, a player's pet or
        // guardian, first.
        if (!victim || !killer || !victim->IsCreature() || victim->IsControlledByPlayer() ||
            victim->GetCreatureType() == CREATURE_TYPE_CRITTER || !killer->GetCharmerOrOwnerPlayerOrPlayerItself())
            return;

        SpellInfo const* freshKill = sSpellMgr->GetSpellInfo(HunterData::SPELL_FRESH_KILL);
        if (!freshKill)
            return;

        // Hunter pets that know Scavenge, alive, within the radius. The dead creature stays in the grid until its
        // corpse is removed, so it is a valid search centre here.
        struct ScavengerCheck
        {
            Unit const* center;
            float range;

            bool operator()(Creature* creature) const
            {
                Pet const* pet = creature->ToPet();
                return pet && pet->getPetType() == HUNTER_PET && pet->IsAlive() &&
                    pet->HasSpell(HunterData::SPELL_SCAVENGE) && center->IsWithinDistInMap(pet, range);
            }
        };

        float const radius = HunterData::SCAVENGE_RADIUS_YD;
        std::list<Creature*> pets;
        ScavengerCheck check{ victim, radius };
        Acore::CreatureListSearcher<ScavengerCheck> searcher(victim, pets, check);
        Cell::VisitObjects(victim, searcher, radius);

        for (Creature* creature : pets)
        {
            Pet* pet = creature->ToPet();
            Player* owner = pet->GetOwner();
            // An enemy of the hunter: not a friendly NPC (a guard a duel partner killed, an escort).
            if (!owner || !Hunter::IsHunterActor(owner) || victim->IsFriendlyTo(owner))
                continue;

            // Refreshes the 10 s window when the buff is already up.
            pet->AddAura(freshKill->Id, pet);
        }
    }

    float GetPetFamilyTakenMultiplier(Unit const* target, Unit const* attacker, SpellSchoolMask schoolMask)
    {
        // Every damage event in the world reaches this: the school and the debuff first.
        if (!target || !attacker || !(schoolMask & SPELL_SCHOOL_MASK_NORMAL) ||
            !target->HasAura(HunterData::SPELL_GORE_DEBUFF))
            return 1.0f;

        Player const* owner = GetOwningPlayer(attacker);
        if (!owner || !Hunter::IsHunterActor(owner))
            return 1.0f;

        // The pet casts Gore (the command's TRIGGER_SPELL), so the debuff carries the pet's GUID: the hunter's current
        // pet. A dismissed or swapped pet's Gore stops counting for its hunter (30 s at most).
        ObjectGuid const petGuid = owner->GetPetGUID();
        if (petGuid.IsEmpty())
            return 1.0f;

        // Ruling 9, literally (F2 review NIT 5): the hunter and that pet only, not Stampede beasts, Snake Trap snakes
        // or a charmed creature, which GetOwningPlayer also resolves to the hunter.
        if (attacker != owner && attacker->GetGUID() != petGuid)
            return 1.0f;

        AuraEffect const* gore = target->GetAuraEffect(HunterData::SPELL_GORE_DEBUFF, EFFECT_0, petGuid);
        return gore ? 1.0f + gore->GetAmount() / 100.0f : 1.0f;
    }

    uint32 GetCommandSpell(Unit const* pet, uint8 slot)
    {
        Creature const* creature = pet ? pet->ToCreature() : nullptr;
        CreatureTemplate const* creatureTemplate = creature ? creature->GetCreatureTemplate() : nullptr;
        if (!creatureTemplate)
            return 0;

        PetKit const& kit = GetPetKit(creatureTemplate->family);
        return slot == 0 ? kit.commandI : slot == 1 ? kit.commandII : 0;
    }

    bool HasActivePet(Player const* owner)
    {
        Pet const* pet = owner ? owner->GetPet() : nullptr;
        return pet && pet->IsAlive() && pet->IsInWorld();
    }

    SpellCastResult CheckPetCanAct(Player* owner, Unit* target, SpellInfo const* petSpell)
    {
        Pet* pet = owner ? owner->GetPet() : nullptr;
        // Only a real hunter pet obeys (a warlock demon or a charmed beast does not).
        if (!pet || !pet->IsAlive() || pet->getPetType() != HUNTER_PET)
            return SPELL_FAILED_NO_PET;

        // Mini Spell::CheckCasterAuras on the pet, as spell_hun_masters_call does (spell_hunter.cpp:625-637). Roots do
        // not block: Kill Command and the commands teleport or cast from where the pet stands.
        uint32 const unitFlags = pet->GetUnitFlags();
        if (pet->GetCharmerGUID())
            return SPELL_FAILED_CHARMED;
        if (unitFlags & UNIT_FLAG_STUNNED)
            return SPELL_FAILED_STUNNED;
        if (unitFlags & UNIT_FLAG_FLEEING)
            return SPELL_FAILED_FLEEING;
        if (unitFlags & UNIT_FLAG_CONFUSED)
            return SPELL_FAILED_CONFUSED;

        // Kill Command: no pet reach (the pet teleports to the target).
        if (!petSpell)
            return SPELL_CAST_OK;

        if (!target)
            return SPELL_FAILED_BAD_TARGETS;

        float const range = petSpell->GetMaxRange(false, pet);
        if (petSpell->RangeEntry && (petSpell->RangeEntry->Flags & SPELL_RANGE_MELEE))
        {
            // S1a-5: the pet casts the command triggered, and Spell::CheckRange (strict) measures a melee-range spell
            // centre to centre with IsWithinMeleeRange, less 2 x MIN_MELEE_REACH (one with leeway). The plain
            // IsWithinDist below adds both object sizes, so it let through presses the pet's cast then refused, and
            // the Command's cooldown was spent on nothing. Same arithmetic here.
            float const margin = pet->GetLeewayBonusRange(target) > 0.0f ? MIN_MELEE_REACH : 2 * MIN_MELEE_REACH;
            if (!pet->IsWithinMeleeRange(target, std::max(range - margin, 0.0f)))
                return SPELL_FAILED_OUT_OF_RANGE;
        }
        else if (range > 0.0f && !pet->IsWithinDist(target, range))
            return SPELL_FAILED_OUT_OF_RANGE;

        if (!pet->IsWithinLOSInMap(target))
            return SPELL_FAILED_LINE_OF_SIGHT;

        return SPELL_CAST_OK;
    }

    void ApplyPetKit(Player* owner, Pet* pet)
    {
        if (!owner || !pet)
            return;

        uint32 wanted = 0;
        switch (GetPetType(pet))
        {
            case PetType::Ferocity:
                wanted = SPELL_FEROCITY_KIT;
                break;
            case PetType::Tenacity:
                wanted = SPELL_TENACITY_KIT;
                break;
            case PetType::Cunning:
                wanted = SPELL_CUNNING_KIT;
                break;
            default:
                break;
        }

        // Idempotent: the kits are passive owner auras, so a kit already on the owner is left alone.
        for (uint32 kit : { SPELL_FEROCITY_KIT, SPELL_TENACITY_KIT, SPELL_CUNNING_KIT })
            if (kit != wanted && owner->HasAura(kit))
                owner->RemoveAurasDueToSpell(kit);

        if (wanted && !owner->HasAura(wanted))
            owner->AddAura(wanted, owner);
    }

    void ApplyPetTypeStats(Guardian* guardian)
    {
        if (!guardian)
            return;

        uint32 swing = 0;
        switch (GetPetType(guardian))
        {
            case PetType::Ferocity:
                swing = HunterData::PET_SWING_MS_FEROCITY;
                break;
            case PetType::Tenacity:
                swing = HunterData::PET_SWING_MS_TENACITY;
                break;
            case PetType::Cunning:
                swing = HunterData::PET_SWING_MS_CUNNING;
                break;
            default:
                return;
        }

        // Stock forces a 2 s swing and level -/+ level/4 at that speed (Pet.cpp:1103, :1178); keep the DPS the same
        // for every type by scaling the base damage with the swing. UpdateAllStats() runs right after this hook
        // (Pet.cpp:1434-1436), so no stat update here.
        uint8 const level = guardian->GetLevel();
        guardian->SetAttackTime(BASE_ATTACK, swing);
        guardian->SetBaseWeaponDamage(BASE_ATTACK, MINDAMAGE, float(level - level / 4) * swing / 2000.0f);
        guardian->SetBaseWeaponDamage(BASE_ATTACK, MAXDAMAGE, float(level + level / 4) * swing / 2000.0f);
        guardian->SetStatPctModifier(UNIT_MOD_DAMAGE_MAINHAND, BASE_PCT, HunterData::PET_WHITE_SCALE_PCT / 100.0f);

        // A pet level-up: the pet is already in the world and the mirrors carry the old amounts. The load and summon
        // paths are covered by OnPetAddToWorld, Stampede beasts by S1's summon script.
        if (guardian->IsInWorld())
        {
            Unit* ownerUnit = guardian->GetOwner();
            if (Player* owner = ownerUnit ? ownerUnit->ToPlayer() : nullptr)
                RefreshPetPassthrough(owner, guardian);
        }
    }

    PassthroughKind GetPassthroughKind(Player const* owner, Unit const* unit)
    {
        if (!owner || !unit || !unit->HasUnitTypeMask(UNIT_MASK_MINION))
            return PassthroughKind::None;

        // Minion::GetOwner reads the GUID stored at construction. GetOwnerGUID is set only in SetMinion, which runs
        // after InitStatsForLevel and, on the taming paths, after AddToMap.
        Unit const* minionOwner = static_cast<Minion const*>(unit)->GetOwner();
        if (minionOwner != owner)
            return PassthroughKind::None;

        if (unit->IsPet())
        {
            bool const hunterPet = static_cast<Pet const*>(unit)->getPetType() == HUNTER_PET;
            return hunterPet ? PassthroughKind::Pet : PassthroughKind::None;
        }

        uint32 const entry = unit->GetEntry();
        if (entry >= uint32(HunterData::STAMPEDE_ENTRY_MIN) && entry <= uint32(HunterData::STAMPEDE_ENTRY_MAX))
            return PassthroughKind::StampedeBeast;

        return PassthroughKind::None;
    }

    void RefreshPetPassthrough(Player* owner, Unit* unit)
    {
        if (!owner || !unit)
            return;

        PassthroughKind const kind = GetPassthroughKind(owner, unit);
        if (kind == PassthroughKind::None)
            return;

        for (uint32 spellId :
            { SPELL_HUNTER_PET_VERSATILITY, SPELL_HUNTER_PET_CRIT_HASTE, SPELL_HUNTER_PET_DAMAGE_HOOK })
        {
            // The owner applies the aura (never the pet: a pet-cast copy would be saved to pet_aura), and every
            // effect is recalculated: an aura that is already present keeps whatever amount it had.
            Aura* aura = unit->GetAura(spellId, owner->GetGUID());
            if (!aura)
                aura = owner->AddAura(spellId, unit);

            RecalculateAllEffects(aura);
        }

        // S1b B4: the BM pet proc carrier, on the hunter pet only (Stampede beasts get none, BEAST-MASTERY §8.3).
        if (kind == PassthroughKind::Pet)
            ApplyBmPetAuras(owner, unit->ToPet());
    }

    void RefreshAllPassthrough(Player* owner)
    {
        if (!owner)
            return;

        // Copy first: the refresh applies auras, which can run stat updates that touch the control set.
        std::vector<Unit*> const controlled(owner->m_Controlled.begin(), owner->m_Controlled.end());
        for (Unit* unit : controlled)
            if (unit)
                RefreshPetPassthrough(owner, unit);
    }

    int32 ComputePetPassthroughAmount(Player* owner, Unit* target, uint32 spellId, uint8 effIndex)
    {
        if (!owner || !target)
            return 0;

        PassthroughKind const kind = GetPassthroughKind(owner, target);
        if (kind == PassthroughKind::None)
            return 0;

        switch (spellId)
        {
            case SPELL_HUNTER_PET_VERSATILITY:
            {
                float const versatility =
                    owner->GetVersatilityPercentage() * HunterData::PET_VERSATILITY_SHARE_PCT / 100.0f;
                switch (effIndex)
                {
                    case EFFECT_0:
                        return int32(std::lround(versatility));
                    case EFFECT_1:
                        return -int32(std::lround(versatility / 2.0f));
                    case EFFECT_2:
                        return int32(std::lround(versatility));
                    default:
                        return 0;
                }
            }
            case SPELL_HUNTER_PET_CRIT_HASTE:
            {
                if (effIndex == EFFECT_0)
                {
                    // A creature's crit is 5 + aura 52 + aura 290 (Unit.cpp:3743): the pet's total equals the owner's.
                    float const ownerCrit = owner->GetFloatValue(PLAYER_RANGED_CRIT_PERCENTAGE);
                    // Minus the crit auras both carry (raid buffs): the target has them itself.
                    float const shared =
                        (ownerCrit - 5.0f - GetSharedCritBonus(owner, target)) *
                        HunterData::PET_CRIT_SHARE_PCT / 100.0f;
                    int32 crit = std::max<int32>(0, int32(std::lround(shared)));
                    if (kind == PassthroughKind::StampedeBeast)
                        crit += int32(std::lround(GetPetCritBonusPct(owner->GetPet())));
                    return crit;
                }

                if (effIndex == EFFECT_1)
                {
                    float haste = 1.0f + owner->GetRatingBonusValue(CR_HASTE_RANGED) / 100.0f;
                    // Skip the auras the target carries itself (Bloodlust, Heroism): they already speed it up once.
                    auto const notOnTarget = [target](AuraEffect const* auraEffect)
                    {
                        return !target->HasAura(auraEffect->GetId());
                    };

                    // 192 has no stack-group check in its handler, so a plain product is right. 193 honours
                    // same-effect groups (HandleModCombatSpeedPct), and so does the group-aware multiplier: the
                    // owner's group-aware total over the pet's shared group-aware total (the crit mirror's shape),
                    // so a shared member never drops out before its group's maximum is taken.
                    for (AuraEffect const* auraEffect : owner->GetAuraEffectsByType(SPELL_AURA_MOD_MELEE_RANGED_HASTE))
                        if (notOnTarget(auraEffect))
                            haste *= 1.0f + auraEffect->GetAmount() / 100.0f;

                    float const petShared = target->GetTotalAuraMultiplier(SPELL_AURA_MELEE_SLOW,
                        [owner](AuraEffect const* auraEffect)
                        {
                            uint32 const spellId = auraEffect->GetId();
                            return spellId != SPELL_HUNTER_PET_CRIT_HASTE && owner->HasAura(spellId);
                        });
                    if (petShared > 0.0f)
                        haste *= owner->GetTotalAuraMultiplier(SPELL_AURA_MELEE_SLOW) / petShared;

                    return int32(std::lround((haste - 1.0f) * 100.0f * HunterData::PET_HASTE_SHARE_PCT / 100.0f));
                }

                return 0;
            }
            case SPELL_HUNTER_PET_DAMAGE_HOOK:
            {
                if (effIndex == EFFECT_0)
                {
                    float const s1Term = S1Term(owner, target);
                    if (kind == PassthroughKind::Pet)
                        return int32(std::lround(s1Term));

                    float const petPct = GetPetDamageDonePct(owner->GetPet());
                    return int32(std::lround(((1.0f + petPct / 100.0f) * (1.0f + s1Term / 100.0f) - 1.0f) * 100.0f));
                }

                if (effIndex == EFFECT_1 && kind == PassthroughKind::StampedeBeast)
                {
                    // Animal Handler and the other pet attack power percents ([R2-11 RESOLVED]); 1 without a pet.
                    Pet const* pet = owner->GetPet();
                    float const multiplier = pet ? pet->GetTotalAuraMultiplier(SPELL_AURA_MOD_ATTACK_POWER_PCT) : 1.0f;
                    return int32(std::lround(ComputeOwnerAttackPowerShare(owner) * multiplier));
                }

                return 0;
            }
            default:
                return 0;
        }
    }

    float GetPetDamageDonePct(Pet const* pet)
    {
        if (!pet)
            return 0.0f;

        float const multiplier = pet->GetTotalAuraMultiplier(SPELL_AURA_MOD_DAMAGE_PERCENT_DONE,
            [](AuraEffect const* auraEffect)
            {
                uint32 const spellId = auraEffect->GetId();
                return (auraEffect->GetMiscValue() & SPELL_SCHOOL_MASK_NORMAL) != 0 &&
                    spellId != SPELL_BESTIAL_WRATH && spellId != SPELL_HUNTER_PET_VERSATILITY &&
                    spellId != SPELL_HUNTER_PET_DAMAGE_HOOK;
            });
        return (multiplier - 1.0f) * 100.0f;
    }

    float GetPetCritBonusPct(Pet const* pet)
    {
        if (!pet)
            return 0.0f;

        // Leaves out 201701 itself and every crit aura the owner carries too (raid buffs): the owner's crit, which a
        // beast copies, already contains those.
        Player const* owner = pet->GetOwner();
        auto const own = [owner](AuraEffect const* auraEffect)
        {
            uint32 const spellId = auraEffect->GetId();
            return spellId != SPELL_HUNTER_PET_CRIT_HASTE && !(owner && owner->HasAura(spellId));
        };

        int32 const bonus = pet->GetTotalAuraModifier(SPELL_AURA_MOD_WEAPON_CRIT_PERCENT, own) +
            pet->GetTotalAuraModifier(SPELL_AURA_MOD_CRIT_PCT, own);
        return float(bonus);
    }

    void PinPetPowers(Pet* pet)
    {
        if (!pet || pet->getPetType() != HUNTER_PET)
            return;

        // Happy pets deal x1.25 white damage (StatSystem.cpp:1379), folded into PET_WHITE_SCALE_PCT; drain and the
        // death penalty are undone here (PET 4.7).
        HappinessState const before = pet->GetHappinessState();
        pet->SetPower(POWER_HAPPINESS, pet->GetMaxPower(POWER_HAPPINESS));
        pet->SetPower(POWER_FOCUS, pet->GetMaxPower(POWER_FOCUS));
        if (pet->GetHappinessState() != before)
            pet->UpdateDamagePhysical(BASE_ATTACK);
    }

    void SeatDefaultPetBar(Pet* pet)
    {
        // The load path adds the pet to the world before its spells load (Pet.cpp:410 vs the async callback), so the
        // 34902 tick does the real work there; this returns at once while the pet has no spells. learnSpell/addSpell
        // must never run on a pet that is still loading.
        if (!pet || pet->getPetType() != HUNTER_PET || !pet->IsInWorld() || !pet->IsAlive() ||
            pet->isBeingLoaded())
            return;

        Player* owner = pet->GetOwner();
        CharmInfo* charmInfo = pet->GetCharmInfo();
        CreatureTemplate const* creatureTemplate = pet->GetCreatureTemplate();
        if (!owner || !Hunter::IsHunterActor(owner) || !charmInfo || !creatureTemplate)
            return;

        PetKit const& kit = GetPetKit(creatureTemplate->family);

        // S1b PT-5: the kit's Command I/II display spells, before the basic check (they don't depend on it). This is
        // the 34902 tick's path, so a tame or a family change is picked up within 2 s.
        bool changed = SyncCommandDisplaySpells(pet, kit);

        uint32 const basic = kit.basic ? FindKnownPetSpell(pet, kit.basic) : 0;
        if (!basic)
        {
            if (changed && owner->GetPet() == pet)
                owner->PetSpellInitialize();
            return;
        }

        // The kit's slot spells as the pet knows them (a rank of the same chain counts), 0 while not learned yet.
        uint32 const group = kit.group ? FindKnownPetSpell(pet, kit.group) : 0;
        uint32 const utility = kit.utility ? FindKnownPetSpell(pet, kit.utility) : 0;
        uint32 const growl = FindKnownPetSpell(pet, SPELL_GROWL);

        auto const isOnBar = [charmInfo](uint32 spellId)
        {
            uint32 const first = sSpellMgr->GetFirstSpellInChain(spellId);
            for (uint8 slot = ACTION_BAR_INDEX_START; slot < ACTION_BAR_INDEX_END; ++slot)
            {
                UnitActionBarEntry const* entry = charmInfo->GetActionBarEntry(slot);
                if (entry && entry->IsActionBarForSpell() && entry->GetAction() &&
                    sSpellMgr->GetFirstSpellInChain(entry->GetAction()) == first)
                    return true;
            }

            return false;
        };

        // The bar type of a spell: autocastable spells keep the pet's own autocast state, others are passive slots.
        auto const barState = [pet](uint32 spellId)
        {
            SpellInfo const* spellInfo = sSpellMgr->GetSpellInfo(spellId);
            if (!spellInfo || !spellInfo->IsAutocastable())
                return ACT_PASSIVE;

            auto const petSpell = pet->m_spells.find(spellId);
            return petSpell != pet->m_spells.end() && petSpell->second.active == ACT_ENABLED ? ACT_ENABLED :
                ACT_DISABLED;
        };

        // hunter-pet-families F0 (CORE-AUDIT 3.2): one re-seat per pet, gated by the kit v2 marker 202014. Every pet
        // that predates F0 lacks it (whatever 201703 says), so it re-seats once on its next summon; a new tame does on
        // its first tick. From then on the player's own arrangement stands. Wanted bar: basic, slot 2, slot 3, Growl.
        // A spell the pet does not know yet is skipped and the gap closed; it lands on the bar when learned (the engine
        // fills an empty slot, else the newly-learned rule below). Only while the marker's data is deployed, so a
        // missing row never re-seats on every tick.
        if (!pet->HasSpell(SPELL_HUNTER_PET_KIT_V2_MARKER) && sSpellMgr->GetSpellInfo(SPELL_HUNTER_PET_KIT_V2_MARKER))
        {
            std::vector<uint32> wanted = { basic };
            for (uint32 spellId : { group, utility, growl })
                if (spellId && std::find(wanted.begin(), wanted.end(), spellId) == wanted.end())
                    wanted.push_back(spellId);

            // Only slots that already hold a spell (or nothing) are written; command and reaction slots are never
            // touched. The spell slots 3-6 come first, then any other spell-type slot, so the basic is always seated
            // first and as many as fit are seated.
            std::vector<uint8> slots;
            for (uint8 slot = ACTION_BAR_INDEX_PET_SPELL_START; slot < ACTION_BAR_INDEX_PET_SPELL_END; ++slot)
                slots.push_back(slot);
            for (uint8 slot = ACTION_BAR_INDEX_START; slot < ACTION_BAR_INDEX_END; ++slot)
                if (slot < ACTION_BAR_INDEX_PET_SPELL_START || slot >= ACTION_BAR_INDEX_PET_SPELL_END)
                    slots.push_back(slot);

            size_t seated = 0;
            for (uint8 slot : slots)
            {
                UnitActionBarEntry const* entry = charmInfo->GetActionBarEntry(slot);
                bool const inSpellRange =
                    slot >= ACTION_BAR_INDEX_PET_SPELL_START && slot < ACTION_BAR_INDEX_PET_SPELL_END;
                if (!entry || !entry->IsActionBarForSpell())
                    continue;

                if (seated >= wanted.size())
                {
                    // Spell slots 3-6 beyond the wanted bar are emptied (a retired spell). A spell parked
                    // elsewhere is left alone unless it is one of the wanted spells (it would otherwise show twice).
                    bool const duplicate = entry->GetAction() &&
                        std::find(wanted.begin(), wanted.end(), entry->GetAction()) != wanted.end();
                    if (inSpellRange || duplicate)
                        charmInfo->SetActionBar(slot, 0, ACT_PASSIVE);
                    continue;
                }

                uint32 const spellId = wanted[seated++];
                charmInfo->SetActionBar(slot, spellId, barState(spellId));
            }

            // A spell displaced from the bar keeps its autocast state on purpose: an autocast spell that is no longer
            // on the bar keeps casting until the player turns it off from the spellbook.
            pet->addSpell(SPELL_HUNTER_PET_KIT_V2_MARKER, ACT_PASSIVE);
            changed = true;
        }

        // Newly learned (hunter-pet-families F0): a slot 2 / slot 3 spell learned since the last save (PETSPELL_NEW, a
        // level-up, or a family stage's new utility on an existing pet) takes an empty spell slot, else a slot holding
        // a spell outside the kit. Without it a utility learned after the re-seat would stay in the spellbook: the
        // engine fills a free slot only while it learns the spell, and on load that runs before Pet::CleanupActionBar
        // empties the slot of a spell the pet no longer knows (F3: Dash, Last Stand, Bullheaded). Once per pet and
        // spell (WasNewlyLearnedSeated): PETSPELL_NEW lasts until the pet saves, and a player who drags the spell off
        // in that window keeps it off.
        for (uint32 spellId : { group, utility })
        {
            auto const petSpell = spellId ? pet->m_spells.find(spellId) : pet->m_spells.end();
            if (petSpell == pet->m_spells.end() || petSpell->second.state != PETSPELL_NEW || isOnBar(spellId) ||
                WasNewlyLearnedSeated(charmInfo->GetPetNumber(), spellId))
                continue;

            int16 freeSlot = -1;
            int16 nonKitSlot = -1;
            for (uint8 slot = ACTION_BAR_INDEX_PET_SPELL_START; slot < ACTION_BAR_INDEX_PET_SPELL_END; ++slot)
            {
                UnitActionBarEntry const* entry = charmInfo->GetActionBarEntry(slot);
                if (!entry || !entry->IsActionBarForSpell())
                    continue;

                uint32 const action = entry->GetAction();
                if (!action)
                {
                    if (freeSlot < 0)
                        freeSlot = slot;
                    continue;
                }

                uint32 const first = sSpellMgr->GetFirstSpellInChain(action);
                bool inKit = false;
                for (uint32 kitSpell : { basic, group, utility, growl })
                    if (kitSpell && sSpellMgr->GetFirstSpellInChain(kitSpell) == first)
                        inKit = true;

                if (!inKit && nonKitSlot < 0)
                    nonKitSlot = slot;
            }

            int16 const target = freeSlot >= 0 ? freeSlot : nonKitSlot;
            if (target < 0)
                continue;

            charmInfo->SetActionBar(uint8(target), spellId, barState(spellId));
            NoteNewlyLearnedSeated(charmInfo->GetPetNumber(), spellId);
            changed = true;
        }

        // Autocast once per spell group, tracked by two persistent hidden passives (pet_spell), so tames, existing pets
        // and rank-ups are all covered and a player who later turns autocast off is respected:
        //  - 201703 marks the basic. A pet that lacks it and knows the basic gets autocast on the basic, then the
        //    marker.
        //  - 201752 marks slot 2 when the kit sets PET_KIT_GROUP_AUTOCAST (Furious Howl, Roar of Courage, Tear Armor,
        //    Menacing Roar, Sticky Webbing). Slot 2 is learned later than the basic (pet level 10, 14, 26), so it has
        //    its own marker, added only in the pass that handled it. A Spider that predates F0 never got it (Web Pull
        //    was its manual slot 2), so Sticky Webbing is turned on once when learned. A placeholder pet (before F1-F3)
        //    never got it either, so a family stage's new slot 2 is turned on once too.
        // Slot 3 and Growl stay manual.
        // addSpell, not learnSpell: a marker is hidden, so no "learned" packet and no extra PetSpellInitialize (the
        // single resend below covers it). Passive, so addSpell casts it on the pet; type NORMAL, so _SaveSpells writes
        // it.
        auto const enableAutocastOnce = [&](uint32 spellId, uint32 marker)
        {
            if (!spellId || pet->HasSpell(marker) || !sSpellMgr->GetSpellInfo(marker))
                return;

            auto const petSpell = pet->m_spells.find(spellId);
            SpellInfo const* spellInfo = sSpellMgr->GetSpellInfo(spellId);
            if (petSpell == pet->m_spells.end() || !spellInfo || !spellInfo->IsAutocastable())
                return;

            if (petSpell->second.active != ACT_ENABLED)
            {
                pet->ToggleAutocast(spellInfo, true);
                charmInfo->SetSpellAutocast(spellInfo, true);
            }

            if (pet->addSpell(marker, ACT_PASSIVE))
                changed = true;
        };

        enableAutocastOnce(basic, SPELL_HUNTER_PET_AUTOCAST_MARKER);
        if (kit.flags & PET_KIT_GROUP_AUTOCAST)
            enableAutocastOnce(group, SPELL_HUNTER_PET_UTILITY_MARKER);

        if (changed && owner->GetPet() == pet)
            owner->PetSpellInitialize();
    }

    void ReapplyPetMonkeyAura(Player* owner, Pet* pet)
    {
        if (!owner || !pet || !owner->HasAura(SPELL_ASPECT_OF_THE_MONKEY) ||
            pet->HasAura(SPELL_ASPECT_OF_THE_MONKEY_PET))
            return;

        // 201605's implicit target 5 resolves through the owner's guardian-pet slot, which Pet::LoadFromDB and
        // Player::SummonPet fill (SetMinion) before AddToMap. The taming paths (Spell::EffectTameCreature,
        // EffectCreateTamedPet, Player::CreatePet) call AddToMap before SetMinion, so there the slot
        // is still empty and the aura goes on the pet directly. The owner is the caster either way: a
        // pet-cast copy would be saved to pet_aura and Pet::_LoadAuras (async, after AddToMap) would add a
        // second aura next to the owner-cast one on the next summon.
        if (owner->GetGuardianPet() == pet)
            owner->CastSpell(pet, SPELL_ASPECT_OF_THE_MONKEY_PET, true);
        else
            owner->AddAura(SPELL_ASPECT_OF_THE_MONKEY_PET, pet);
    }

    // ---- S1a: Beast Mastery (BEAST-MASTERY.md §8.4; S1a-HANDOFF A7, A8, A13) ----
    // GS5 M3 (user ruling 2026-11-28, BM mastery x1.5): Mastery x the factor in 201812 eff1 (150 = 150%), the value
    // The Beast Within's capstone clause quotes as $201812s2. Feeds the pet term and Kill Command
    // (spell_hun_tbw_mastery).
    float GetBeastMasteryPetMasteryPct(Player const* owner)
    {
        if (!owner || !owner->HasAura(HunterData::SPELL_THE_BEAST_WITHIN_201857))
            return 0.0f;

        SpellInfo const* passive = sSpellMgr->GetSpellInfo(HunterData::SPELL_BEAST_WITHIN_MASTERY);
        if (!passive)
            return 0.0f;

        float const factorPct = float(passive->Effects[EFFECT_1].CalcValue(owner));
        return std::max(0.0f, owner->GetMasteryPercentage()) * factorPct / 100.0f;
    }

    bool IsBeastCleaveExcluded(SpellInfo const* spellInfo)
    {
        if (!spellInfo)
            return false;

        // The copies Kill Command and Beast Cleave make are never copied again.
        if (spellInfo->Id == HunterData::SPELL_SPIKED_COLLAR_STRIKE ||
            spellInfo->Id == HunterData::SPELL_BEAST_CLEAVE_STRIKE)
            return true;

        // hunter-pet-families F0: by rule, not by id (the bot's IsAreaSpell, HunterReworkUtils.cpp). An area or chain
        // hit (Swipe, Leaping Tear, Stomp, every AoE command a family stage adds) already hits the pack.
        if (HasAreaEffect(spellInfo))
            return true;

        // A spell whose TRIGGER_SPELL lands an area (Venomous Cloud -> its splash); one level is enough.
        for (SpellEffectInfo const& effect : spellInfo->GetEffects())
            if (effect.Effect == SPELL_EFFECT_TRIGGER_SPELL && effect.TriggerSpell)
                if (SpellInfo const* triggered = sSpellMgr->GetSpellInfo(effect.TriggerSpell);
                    triggered && HasAreaEffect(triggered))
                    return true;

        // A command helper: a commanded-spell carrier (d2 b22) that no kit slots (a splash, a second hit, a multi-hit
        // strike). Only the command itself may feed Beast Cleave.
        return spellInfo->SpellFamilyName == SPELLFAMILY_HUNTER &&
            (spellInfo->SpellFamilyFlags[2] & FAMILY_FLAG2_COMMANDED_PET_SPELL) && !IsSlottedCommand(spellInfo->Id);
    }

    void RefreshSteadyShotTransforms(Player* player)
    {
        // An evicted transform aura never comes back by itself (C6); removal is automatic through the type-2 link.
        if (!player || !player->HasAura(SPELL_COBRA_SHOT_RANK3) || player->HasAura(SPELL_COBRA_SHOT_TRANSFORM))
            return;

        player->AddAura(SPELL_COBRA_SHOT_TRANSFORM, player);
    }

    void RecalculatePetTalentChannels(Player* player)
    {
        // The pet may not exist (hooks fire for every hunter, summon and load paths): nothing to do then.
        Pet* pet = player ? player->GetPet() : nullptr;
        if (!pet)
            return;

        for (uint32 spellId : { SPELL_TAMED_PET_PASSIVE_8875, SPELL_TAMED_PET_PASSIVE_19581,
            SPELL_TAMED_PET_PASSIVE_19591, SPELL_TAMED_PET_PASSIVE_34667 })
            if (Aura* aura = pet->GetAura(spellId))
                aura->RecalculateAmountOfEffects();
    }

    void OnBeastMasteryTalentsChanged(Player* player)
    {
        if (!player)
            return;

        // Channels before the passthrough: the beasts' copy reads the pet's damage auras.
        RefreshSteadyShotTransforms(player);
        RecalculatePetTalentChannels(player);
        RefreshAllPassthrough(player);
    }

    void CommandPetAttack(Pet* pet, Unit* target)
    {
        if (!pet || !target || pet->GetVictim() == target)
            return;

        // as the pet-action "attack" handler (PetHandler.cpp COMMAND_ATTACK); same sequence as
        // spell_hun_kill_command_rework
        CharmInfo* charmInfo = pet->GetCharmInfo();
        if (!charmInfo || !pet->IsAIEnabled || !pet->AI())
            return;

        pet->ClearUnitState(UNIT_STATE_FOLLOW);
        pet->AttackStop();
        charmInfo->SetIsCommandAttack(true);
        charmInfo->SetIsAtStay(false);
        charmInfo->SetIsFollowing(false);
        charmInfo->SetIsCommandFollow(false);
        charmInfo->SetIsReturning(false);
        pet->AI()->AttackStart(target);
    }

    void CollectBmSplashTargets(Player* hunter, Unit* source, Unit* center, float radius, uint32 maxTargets,
        std::vector<Unit*>& out)
    {
        if (!hunter || !source || !center)
            return;

        std::list<Unit*> nearby;
        Acore::AnyUnfriendlyUnitInObjectRangeCheck check(center, source, radius);
        Acore::UnitListSearcher<Acore::AnyUnfriendlyUnitInObjectRangeCheck> searcher(center, nearby, check);
        Cell::VisitObjects(center, searcher, radius);

        Pet* pet = hunter->GetPet();
        std::vector<Unit*> candidates;
        for (Unit* unit : nearby)
        {
            if (unit == center || !unit->IsAlive() || !source->IsValidAttackTarget(unit))
                continue;

            // The hunter's own hits may open a fight; the pet's only reach enemies the hunter, the group or the pet
            // are already fighting (BM §0.4).
            if (source == hunter ? !Engagement::IsSplashTarget(unit, hunter, center) :
                !Engagement::IsEngagedWithOwnerOrGroup(unit, hunter) && !(pet && unit->IsInCombatWith(pet)))
                continue;

            candidates.push_back(unit);
        }

        std::sort(candidates.begin(), candidates.end(), [center](Unit const* a, Unit const* b)
        {
            return center->GetExactDistSq(a) < center->GetExactDistSq(b);
        });

        if (maxTargets && candidates.size() > maxTargets)
            candidates.resize(maxTargets);

        out.insert(out.end(), candidates.begin(), candidates.end());
    }

    // ---- S1b: Beast Mastery (S1b-HANDOFF B4-B7) ----
    uint32 GetStampedeEntry(uint32 creatureFamily)
    {
        switch (creatureFamily)
        {
            case CREATURE_FAMILY_WOLF:
                return HunterData::NPC_STAMPEDING_WOLF;
            case CREATURE_FAMILY_CAT:
                return HunterData::NPC_STAMPEDING_CAT;
            case CREATURE_FAMILY_RAPTOR:
                return HunterData::NPC_STAMPEDING_RAPTOR;
            case CREATURE_FAMILY_BEAR:
                return HunterData::NPC_STAMPEDING_BEAR;
            case CREATURE_FAMILY_SPIDER:
                return HunterData::NPC_STAMPEDING_SPIDER;
            default:
                break;
        }

        // Any other family: its type's beast (CreatureFamilyEntry::petTalentType 0 / 1 / 2); unknown -> Ferocity's.
        switch (GetFamilyPetType(creatureFamily))
        {
            case PetType::Tenacity:
                return HunterData::NPC_STAMPEDING_BEAST_TENACITY;
            case PetType::Cunning:
                return HunterData::NPC_STAMPEDING_BEAST_CUNNING;
            default:
                return HunterData::NPC_STAMPEDING_BEAST_FEROCITY;
        }
    }

    void ApplyBmPetAuras(Player* owner, Pet* pet)
    {
        // 201809 carries Culling the Herd and the Improved Aspect of the Viper capstone; its script checks the talents
        // at proc time, so every hunter pet carries it. The owner is the caster (L5): a pet-cast copy would be saved
        // to pet_aura and doubled on reload. Passive, so it is never saved and the 34902 tick re-adds it.
        if (!owner || !pet || pet->HasAura(HunterData::SPELL_BM_PET_PROCS))
            return;

        owner->AddAura(HunterData::SPELL_BM_PET_PROCS, pet);
    }

    void OnPhoenixPlumePetDeath(Unit* unit)
    {
        // Runs for every death in the world (HunterUnitScript): cheapest guard first, nothing allocated before the
        // owner qualifies.
        if (!unit || !unit->IsPet())
            return;

        Pet* pet = unit->ToPet();
        if (pet->getPetType() != HUNTER_PET)
            return;

        // Pet::GetOwner reads the stored Player*.
        Player* owner = pet->GetOwner();
        if (!owner || !Hunter::IsHunterActor(owner))
            return;

        // A UnitScript has no Validate(): the three spells are checked once, on the first hunter-pet death, before
        // the aura checks (a missing 201826 would otherwise just never match). LOG_ERROR so it reaches the log (L17).
        static bool const spellsValid = []()
        {
            bool valid = true;
            for (uint32 spellId :
                { SPELL_HEART_OF_THE_PHOENIX_REVIVE, SPELL_PHOENIX_S_PLUME_LOCKOUT, SPELL_PHOENIX_S_PLUME_RANK3 })
            {
                if (!sSpellMgr->GetSpellInfo(spellId))
                {
                    LOG_ERROR("scripts.hunter",
                        "Hunter::OnPhoenixPlumePetDeath: spell {} does not exist, Phoenix's Plume revive disabled.",
                        spellId);
                    valid = false;
                }
            }

            return valid;
        }();
        if (!spellsValid)
            return;

        // Rank 3 (the capstone), in combat, and the 10-minute lockout aura is not up. The lockout is an aura, not a
        // cooldown: no Cooldown Haste, and Readiness can't reset it.
        if (!owner->HasAura(SPELL_PHOENIX_S_PLUME_RANK3) || !owner->IsInCombat() ||
            owner->HasAura(SPELL_PHOENIX_S_PLUME_LOCKOUT))
            return;

        // The event lives on the owner's own event list, so capturing the owner is safe (the list dies with it); the
        // pet is re-resolved by GUID inside, so a pet dismissed, stabled or replaced in that second is skipped.
        ObjectGuid const petGuid = pet->GetGUID();
        owner->m_Events.AddEventAtOffset([owner, petGuid]()
        {
            // A hunter who died or left the world in that second gets no revive (R-cpp m1).
            if (!owner->IsAlive() || !owner->IsInWorld())
                return;

            Pet* deadPet = owner->GetPet();
            if (!deadPet || deadPet->GetGUID() != petGuid || deadPet->IsAlive() ||
                owner->HasAura(SPELL_PHOENIX_S_PLUME_LOCKOUT))
                return;

            // The owner casts the stock revive on the dead pet, as spell_hun_pet_heart_of_the_phoenix does
            // (spell_hunter.cpp); EffectResurrectPet brings it back at the owner's side. The lockout starts only when
            // the revive cast went through, so a failed cast leaves the next death free to try again.
            if (owner->CastCustomSpell(SPELL_HEART_OF_THE_PHOENIX_REVIVE, SPELLVALUE_BASE_POINT0,
                HunterData::PHOENIX_PLUME_REVIVE_PCT, deadPet, TRIGGERED_FULL_MASK) == SPELL_CAST_OK)
                owner->CastSpell(owner, SPELL_PHOENIX_S_PLUME_LOCKOUT, true);
        }, Milliseconds(HunterData::PHOENIX_PLUME_REVIVE_DELAY_MS));
    }

    // ---- S2: Marksmanship (MARKSMANSHIP.md §4.2-§4.8, §5.10, §7; S2a-HANDOFF A2-A5, A11, A16, A20) ----
    /*
     * Mark state is per player, keyed by the player GUID (S2a A2). Map structure changes (find / emplace / erase) of
     * the outer map go through `markStateLock` because maps update on several threads (PaladinMechanics.cpp
     * precedent); a player's entry, and its per-target map, is only touched from that player's own map update, and
     * unordered_map entries keep their address across other keys' insertions. Removal paths (OnMarkRemoved,
     * RefreshFalconHaste, every read) are find-only (R5). The counter is the authority; the visible aura stack is
     * max(1, n) and is never read back (SetStackAmount returns early without a client update when the aura's
     * caster is null, SpellAuras.cpp:1033). Reads return 0 once the aura (by caster GUID) is gone, even if an entry
     * lingers (an aura removed while its caster was off the map never reaches OnMarkRemoved).
     */
    namespace
    {
        constexpr uint32 SPELL_SNIPERS_MARK = HunterData::SPELL_SNIPERS_MARK;           // 201920
        constexpr uint32 SPELL_VIPERS_MARK = HunterData::SPELL_VIPERS_MARK;             // 201921
        constexpr uint32 SPELL_FALCONS_MARK = HunterData::SPELL_FALCONS_MARK;           // 201922
        constexpr uint32 SPELL_FALCONS_HASTE = HunterData::SPELL_FALCONS_HASTE;         // 201942

        // Talent chains the mechanics read, highest rank first (each rank is a passive aura on the hunter).
        constexpr std::array<uint32, 3> KEEN_EYE_RANKS =
            { HunterData::SPELL_KEEN_EYE_201974, HunterData::SPELL_KEEN_EYE_201973, HunterData::SPELL_KEEN_EYE };
        constexpr std::array<uint32, 3> TRIANGULATION_RANKS = { HunterData::SPELL_TRIANGULATION_201978,
            HunterData::SPELL_TRIANGULATION_201977, HunterData::SPELL_TRIANGULATION };
        constexpr std::array<uint32, 3> MARKED_FOR_DEATH_RANKS = { HunterData::SPELL_MARKED_FOR_DEATH_53244,
            HunterData::SPELL_MARKED_FOR_DEATH_53243, HunterData::SPELL_MARKED_FOR_DEATH };
        constexpr std::array<uint32, 3> RAPID_KILLING_RANKS = { HunterData::SPELL_RAPID_KILLING_201981,
            HunterData::SPELL_RAPID_KILLING_34949, HunterData::SPELL_RAPID_KILLING };
        constexpr std::array<uint32, 2> LONE_SURVIVOR_RANKS =
            { HunterData::SPELL_LONE_SURVIVOR_19412, HunterData::SPELL_LONE_SURVIVOR };
        constexpr uint32 SPELL_LONE_SURVIVOR_BUFF = HunterData::SPELL_LONE_SURVIVOR_BUFF;   // 201950

        constexpr std::array<Mark, 3> ALL_MARKS = { Mark::Sniper, Mark::Viper, Mark::Falcon };

        struct MarkState
        {
            std::unordered_map<ObjectGuid, std::array<uint8, 3>> stacks;   // target GUID -> counter per Mark
            uint32 lastTripleConsumeMs = 0;                                 // GameTime ms of the last triple consume
            ObjectGuid convergenceCentre;                                   // S2b: Convergence's centre, per cast
            bool inStackWrite = false;                                      // M13 re-entrancy guard
        };

        std::mutex markStateLock;
        std::unordered_map<ObjectGuid, MarkState> markStates;

        MarkState* FindMarkState(ObjectGuid const& playerGuid)
        {
            std::lock_guard<std::mutex> lock(markStateLock);
            auto const itr = markStates.find(playerGuid);
            return itr != markStates.end() ? &itr->second : nullptr;
        }

        MarkState& GetOrCreateMarkState(ObjectGuid const& playerGuid)
        {
            std::lock_guard<std::mutex> lock(markStateLock);
            return markStates[playerGuid];
        }

        bool IsValidMark(Mark mark)
        {
            return mark < Mark::Max;
        }

        uint8 MarkIndex(Mark mark)
        {
            return static_cast<uint8>(mark);
        }

        // The player's own mark aura on the target (one per caster), nullptr when absent.
        Aura* GetMarkAura(Player const* player, Unit const* target, Mark mark)
        {
            uint32 const spellId = GetMarkSpellId(mark);
            return spellId ? target->GetAura(spellId, player->GetGUID()) : nullptr;
        }

        // The highest rank of a talent chain the player carries, nullptr without one.
        template <std::size_t N>
        SpellInfo const* GetKnownRank(Player const* player, std::array<uint32, N> const& ranksHighestFirst)
        {
            for (uint32 spellId : ranksHighestFirst)
                if (player->HasAura(spellId))
                    return sSpellMgr->GetSpellInfo(spellId);

            return nullptr;
        }

        // §4.1 favored actions (MARK_FAVORED_GAIN in total): Sniper's - Arcane Shot, Chimera Shot, Kill Shot;
        // Viper's - Serpent Sting; Falcon's - none. Keyed by the chain's first rank.
        bool IsFavoredAction(uint32 firstRankId, Mark mark)
        {
            switch (mark)
            {
                case Mark::Sniper:
                    return firstRankId == HunterData::SPELL_ARCANE_SHOT ||
                        firstRankId == HunterData::SPELL_CHIMERA_SHOT || firstRankId == HunterData::SPELL_KILL_SHOT;
                case Mark::Viper:
                    return firstRankId == HunterData::SPELL_SERPENT_STING;
                default:
                    return false;
            }
        }

        // The one stack writer (S2a A2, M13): counter first, then the visible stack inside the guard. The mark hooks
        // are AURA_EFFECT_HANDLE_REAL only, so SetStackAmount (REAPPLY | CHANGE_AMOUNT) never re-enters them; the
        // ASSERT turns a hook re-registered with REAPPLY into a crash on the first mark instead of a recursion.
        void WriteMarkStacks(Player* player, Unit* target, Mark mark, uint32 wanted)
        {
            if (!player || !target || !IsValidMark(mark))
                return;

            // No stacks without the aura (R5): a writer never creates state for a mark that is not up.
            Aura* aura = GetMarkAura(player, target, mark);
            if (!aura)
                return;

            uint8 const stacks = uint8(std::min<uint32>(wanted, MARK_MAX_STACKS));
            MarkState& state = GetOrCreateMarkState(player->GetGUID());
            ASSERT(!state.inStackWrite, "Hunter::WriteMarkStacks re-entered (mark hook registered with REAPPLY?)");
            state.stacks[target->GetGUID()][MarkIndex(mark)] = stacks;

            // The 3.3.5 client draws no number at 1, so 0 and 1 look the same (accepted, §9). Never ModStackAmount:
            // it refreshes the duration.
            uint8 const display = std::max<uint8>(1, stacks);
            if (aura->GetStackAmount() != display)
            {
                state.inStackWrite = true;
                aura->SetStackAmount(display);
                state.inStackWrite = false;
            }

            RefreshFalconHaste(player);
        }

        // Effect amount write that re-registers the spell mod only when the value moved (ChangeAmount marks the
        // amount as set by script, so a later recalculation does not reset it to the DBC 0).
        void SetEffectAmount(Aura* aura, uint8 effIndex, int32 amount)
        {
            if (AuraEffect* effect = aura->GetEffect(effIndex))
                if (effect->GetAmount() != amount)
                    effect->ChangeAmount(amount);
        }

        // §2.4 HUNTER_SHOTS (_masks.py, one HunterData const per dword): the hunter's shots, pet abilities excluded.
        // A stack-built flag96 and three ANDs: no allocation (B8 runs for every direct spell hit).
        bool IsHunterShot(SpellInfo const* spellInfo)
        {
            flag96 const shots(HunterData::HUNTER_SHOTS_MASK_0, HunterData::HUNTER_SHOTS_MASK_1,
                HunterData::HUNTER_SHOTS_MASK_2);
            return spellInfo->SpellFamilyName == SPELLFAMILY_HUNTER && (spellInfo->SpellFamilyFlags & shots);
        }
    }

    uint32 GetMarkSpellId(Mark mark)
    {
        switch (mark)
        {
            case Mark::Sniper:
                return SPELL_SNIPERS_MARK;
            case Mark::Viper:
                return SPELL_VIPERS_MARK;
            case Mark::Falcon:
                return SPELL_FALCONS_MARK;
            default:
                return 0;
        }
    }

    bool GetMarkForSpell(uint32 spellId, Mark& out)
    {
        switch (spellId)
        {
            case SPELL_SNIPERS_MARK:
                out = Mark::Sniper;
                return true;
            case SPELL_VIPERS_MARK:
                out = Mark::Viper;
                return true;
            case SPELL_FALCONS_MARK:
                out = Mark::Falcon;
                return true;
            default:
                return false;
        }
    }

    bool HasMark(Player const* player, Unit const* target, Mark mark)
    {
        return player && target && IsValidMark(mark) && GetMarkAura(player, target, mark);
    }

    uint8 GetMarkStacks(Player const* player, Unit const* target, Mark mark)
    {
        if (!HasMark(player, target, mark))
            return 0;

        MarkState const* state = FindMarkState(player->GetGUID());
        if (!state)
            return 0;

        auto const itr = state->stacks.find(target->GetGUID());
        return itr != state->stacks.end() ? itr->second[MarkIndex(mark)] : 0;
    }

    void AddMarkStacks(Player* player, Unit* target, Mark mark, uint8 amount)
    {
        if (!amount)
            return;

        WriteMarkStacks(player, target, mark, uint32(GetMarkStacks(player, target, mark)) + amount);
    }

    void SetMarkStacks(Player* player, Unit* target, Mark mark, uint8 stacks)
    {
        WriteMarkStacks(player, target, mark, stacks);
    }

    void OnMarkApplied(Player* player, Unit* target, Mark mark)
    {
        if (!player || !target || !IsValidMark(mark))
            return;

        // A fresh aura (a press, a Trick Shots copy) starts at counter 0; its visible stack is already 1, so the
        // stack is not written here (§4.2).
        MarkState& state = GetOrCreateMarkState(player->GetGUID());
        ASSERT(!state.inStackWrite, "Hunter::OnMarkApplied ran inside a stack write (hook registered with REAPPLY?)");
        state.stacks[target->GetGUID()][MarkIndex(mark)] = 0;

        RefreshFalconHaste(player);
    }

    void OnMarkRemoved(Player* player, Unit* target, Mark mark)
    {
        if (!player || !target || !IsValidMark(mark))
            return;

        // Find-only (paladin CR5): logout erased the state before the auras go.
        if (MarkState* state = FindMarkState(player->GetGUID()))
        {
            ASSERT(!state->inStackWrite, "Hunter::OnMarkRemoved ran inside a stack write (REAPPLY hook?)");

            auto const itr = state->stacks.find(target->GetGUID());
            if (itr != state->stacks.end())
            {
                itr->second[MarkIndex(mark)] = 0;

                // The removed aura has already left the target's applied list (Unit::_UnapplyAura erases it before
                // the effect handlers run), so this sees only the player's other marks.
                bool otherMarkUp = false;
                for (Mark other : ALL_MARKS)
                    if (other != mark && GetMarkAura(player, target, other))
                        otherMarkUp = true;

                if (!otherMarkUp)
                    state->stacks.erase(itr);
            }
        }

        RefreshFalconHaste(player);
    }

    void SetConvergenceCentre(Player* player, ObjectGuid centre)
    {
        if (!player)
            return;

        if (centre)
            GetOrCreateMarkState(player->GetGUID()).convergenceCentre = centre;
        else if (MarkState* state = FindMarkState(player->GetGUID()))
            state->convergenceCentre.Clear();
    }

    ObjectGuid GetConvergenceCentre(Player const* player)
    {
        MarkState const* state = player ? FindMarkState(player->GetGUID()) : nullptr;
        return state ? state->convergenceCentre : ObjectGuid::Empty;
    }

    uint8 MarkSnapshot::Count() const
    {
        return uint8(std::count(present.begin(), present.end(), true));
    }

    bool MarkSnapshot::Has(Mark mark) const
    {
        return IsValidMark(mark) && present[MarkIndex(mark)];
    }

    uint8 MarkSnapshot::Stacks(Mark mark) const
    {
        return Has(mark) ? stacks[MarkIndex(mark)] : 0;
    }

    MarkSnapshot ReadMarks(Player const* player, Unit const* target)
    {
        MarkSnapshot snapshot;
        if (!player || !target)
            return snapshot;

        for (Mark mark : ALL_MARKS)
        {
            uint8 const index = MarkIndex(mark);
            snapshot.present[index] = HasMark(player, target, mark);
            snapshot.stacks[index] = snapshot.present[index] ? GetMarkStacks(player, target, mark) : 0;
        }

        return snapshot;
    }

    void ConsumeMarks(Player* player, Unit* target, MarkSnapshot const& snapshot)
    {
        if (!player || !target)
            return;

        // AURA_REMOVE_BY_DEFAULT; each removal reaches OnMarkRemoved through spell_hun_mark's REAL remove hook.
        for (Mark mark : ALL_MARKS)
            if (snapshot.Has(mark))
                target->RemoveAurasDueToSpell(GetMarkSpellId(mark), player->GetGUID());
    }

    void OnHunterSpellCast(Player* player, Spell* spell)
    {
        // §4.3 / S2a A3, in this order: hunter or Hero, not triggered, not auto-repeat, hunter family, not a mark press
        // (C9), not Aimed Shot (Q18), then the primary unit target only.
        if (!player || !spell || !IsHunterActor(player))
            return;

        if (spell->IsTriggered())
            return;

        if (spell->IsAutoRepeat())
            return;

        SpellInfo const* spellInfo = spell->GetSpellInfo();
        if (!spellInfo || spellInfo->SpellFamilyName != SPELLFAMILY_HUNTER)
            return;

        Mark pressed = Mark::Max;
        if (GetMarkForSpell(spellInfo->Id, pressed))
            return;

        if (spellInfo->Id == HunterData::SPELL_AIMED_SHOT)
            return;

        // Fires at Spell.cpp:3956, before the completion CheckCast (R7, accepted). Ground-targeted casts have none.
        Unit* target = spell->m_targets.GetUnitTarget();
        if (!target || target == player || !player->IsValidAttackTarget(target))
            return;

        uint32 const firstRankId = spellInfo->GetFirstRankSpell()->Id;
        for (Mark mark : ALL_MARKS)
            if (HasMark(player, target, mark))
                AddMarkStacks(player, target, mark, IsFavoredAction(firstRankId, mark) ? MARK_FAVORED_GAIN : MARK_GAIN);
    }

    void RollKeenEye(Player* player, Unit* target)
    {
        if (!player || !target)
            return;

        // §5.10: the known rank's eff0 (10/20/30) is the chance; once per cast, no ICD.
        SpellInfo const* rank = GetKnownRank(player, KEEN_EYE_RANKS);
        if (!rank)
            return;

        MarkSnapshot const marks = ReadMarks(player, target);
        if (!marks.Count())
            return;

        if (!RollProcChance(player, float(rank->Effects[EFFECT_0].CalcValue(player))))
            return;

        for (Mark mark : ALL_MARKS)
            if (marks.Has(mark))
                AddMarkStacks(player, target, mark, KEEN_EYE_GAIN);
    }

    void RefreshFalconHaste(Player* player)
    {
        if (!player)
            return;

        // §4.5: the highest Falcon's stack among the player's live Falcon's Marks. Find-only.
        bool falconMarkUp = false;
        uint8 highest = 0;
        if (MarkState const* state = FindMarkState(player->GetGUID()))
        {
            for (auto const& [targetGuid, counters] : state->stacks)
            {
                Unit* target = ObjectAccessor::GetUnit(*player, targetGuid);
                if (!target || !GetMarkAura(player, target, Mark::Falcon))
                    continue;

                falconMarkUp = true;
                highest = std::max(highest, counters[MarkIndex(Mark::Falcon)]);
            }
        }

        if (!falconMarkUp)
        {
            player->RemoveAurasDueToSpell(SPELL_FALCONS_HASTE);
            return;
        }

        Aura* haste = player->GetAura(SPELL_FALCONS_HASTE, player->GetGUID());
        if (!haste)
        {
            // A player leaving the world gets no new aura.
            if (!player->IsInWorld())
                return;

            haste = player->AddAura(SPELL_FALCONS_HASTE, player);
            if (!haste)
                return;
        }

        // A 0-stack mark gives 0% (the buff stays up while a Falcon's Mark is).
        SetEffectAmount(haste, EFFECT_0, MARK_FALCON_HASTE_PER_STACK * highest);
    }

    void SetSniperCritHelper(Player* player, uint32 helperId, int32 critChance, int32 critDamagePct)
    {
        if (!player || !helperId)
            return;

        // §4.6 / S2a A5: hidden helper on the hunter (201948 Aimed Shot, 201949 Chimera Shot). A missing helper
        // already means 0 / 0, so a reset never adds it.
        Aura* helper = player->GetAura(helperId, player->GetGUID());
        if (!helper)
        {
            if (!critChance && !critDamagePct)
                return;

            helper = player->AddAura(helperId, player);
            if (!helper)
                return;
        }

        // eff0 ADD_FLAT_MODIFIER SPELLMOD_CRITICAL_CHANCE, eff1 ADD_PCT_MODIFIER SPELLMOD_CRIT_DAMAGE_BONUS.
        SetEffectAmount(helper, EFFECT_0, critChance);
        SetEffectAmount(helper, EFFECT_1, critDamagePct);
    }

    float GetSniperPayoffMultiplier(Player const* player)
    {
        if (!player)
            return 1.0f;

        // §4.7 / S2a A16: (1 + MfD eff0 / 100) x (1 + Mastery / 100, rank 3 only), two separate factors (L10: the
        // percent comes from the rank's SpellInfo).
        SpellInfo const* rank = GetKnownRank(player, MARKED_FOR_DEATH_RANKS);
        if (!rank)
            return 1.0f;

        float multiplier = 1.0f + rank->Effects[EFFECT_0].CalcValue(player) / 100.0f;
        if (rank->Id == HunterData::SPELL_MARKED_FOR_DEATH_53244)
            multiplier *= 1.0f + GetMarksmanshipMasteryPct(player) / 100.0f;

        return multiplier;
    }

    // GS5 M1 (strength group x3): the capstone's Mastery term is Mastery x the factor in 201951 eff2 (300 = 300%),
    // the same value Marked for Death's capstone clause quotes as $201951s3. Rank 3 (53244) only.
    float GetMarksmanshipMasteryPct(Player const* player)
    {
        if (!player || !player->HasAura(HunterData::SPELL_MARKED_FOR_DEATH_53244))
            return 0.0f;

        SpellInfo const* passive = sSpellMgr->GetSpellInfo(HunterData::SPELL_MARKSMANSHIP_MASTERY);
        if (!passive)
            return 0.0f;

        float const factorPct = float(passive->Effects[EFFECT_2].CalcValue(player));
        return std::max(0.0f, player->GetMasteryPercentage()) * factorPct / 100.0f;
    }

    float GetTriangulationMultiplier(Player const* player, uint8 marksConsumed)
    {
        if (!player || !marksConsumed)
            return 1.0f;

        // +3/6/9% (the rank's eff0) per mark consumed, a separate multiplier (§4.7).
        SpellInfo const* rank = GetKnownRank(player, TRIANGULATION_RANKS);
        if (!rank)
            return 1.0f;

        return 1.0f + rank->Effects[EFFECT_0].CalcValue(player) * marksConsumed / 100.0f;
    }

    float GetRapidKillingExecutePct(Player const* player)
    {
        // §6 row (2,3): the known rank's eff0 DUMMY (4/8/12). S2b's UnitScript is the only reader.
        SpellInfo const* rank = player ? GetKnownRank(player, RAPID_KILLING_RANKS) : nullptr;
        return rank ? float(rank->Effects[EFFECT_0].CalcValue(player)) : 0.0f;
    }

    void ApplyMarksmanshipTakenMods(Unit* target, Unit* attacker, int32& damage, SpellInfo const* spellInfo)
    {
        // §10.4 / S2b B8, Rapid Killing's execute clause. Unit::CalculateSpellDamageTaken calls this for every direct
        // spell hit in the world, before armor and crit, so the cheapest checks come first and nothing allocates.
        // Shots only: a pet's hit has the pet as attacker (not a Player) and periodic ticks never reach the hook.
        if (damage <= 0 || !target || !attacker || !IsHunterActor(attacker))
            return;

        if (!spellInfo || !IsHunterShot(spellInfo))
            return;

        // The hook honours IGNORE_CASTER_MODIFIERS itself (druid_hooks.cpp precedent).
        if (spellInfo->HasAttribute(SPELL_ATTR3_IGNORE_CASTER_MODIFIERS))
            return;

        // RAPID_KILLING_HEALTH_PCT is a float: GetHealthPct, not HealthBelowPct(int32) (S2b 0-verify finding 7).
        if (target->GetHealthPct() >= RAPID_KILLING_HEALTH_PCT)
            return;

        // The known rank's eff0 (4/8/12), live through its SpellInfo; 0 without a rank.
        float const pct = GetRapidKillingExecutePct(attacker->ToPlayer());
        if (pct > 0.0f)
            AddPct(damage, pct);
    }

    void RefreshLoneSurvivor(Player* player)
    {
        // §10.3 / §10.4 / S2b B7. Callers: spell_hun_lone_survivor's 500 ms tick (19407 / 19412 eff2),
        // HunterPetScript::OnPetAddToWorld and HunterUnitScript::OnUnitDeath (hunter pet death).
        if (!player)
            return;

        SpellInfo const* rank = GetKnownRank(player, LONE_SURVIVOR_RANKS);
        if (!rank)
        {
            player->RemoveAurasDueToSpell(SPELL_LONE_SURVIVOR_BUFF);
            return;
        }

        // Only a live hunter pet counts (user ruling 3): HasActivePet checks alive and in world but not the type, so
        // a Classless player's warlock demon or a charmed pet leaves the buff up.
        Pet const* pet = player->GetPet();
        if (HasActivePet(player) && pet && pet->getPetType() == HUNTER_PET)
        {
            player->RemoveAurasDueToSpell(SPELL_LONE_SURVIVOR_BUFF);
            return;
        }

        // M12: the Classless value (eff1, 1/2%) on a Classless realm, else the Classic value (eff0, 5/10%).
        int32 const amount = rank->Effects[IsClasslessRealm() ? EFFECT_1 : EFFECT_0].CalcValue(player);

        Aura* buff = player->GetAura(SPELL_LONE_SURVIVOR_BUFF, player->GetGUID());
        if (!buff)
        {
            // A player leaving the world gets no new aura; AddAura refuses a dead player (non-passive buff).
            if (!player->IsInWorld())
                return;

            buff = player->AddAura(SPELL_LONE_SURVIVOR_BUFF, player);
            if (!buff)
                return;
        }

        // eff0 MOD_DAMAGE_PERCENT_DONE; rewritten only when the value moved (rank or realm change, a loaded aura).
        SetEffectAmount(buff, EFFECT_0, amount);
    }

    void NoteTripleConsume(Player* player)
    {
        if (player)
            GetOrCreateMarkState(player->GetGUID()).lastTripleConsumeMs = uint32(GameTime::GetGameTimeMS().count());
    }

    uint32 GetLastTripleConsumeMs(Player const* player)
    {
        MarkState const* state = player ? FindMarkState(player->GetGUID()) : nullptr;
        return state ? state->lastTripleConsumeMs : 0;
    }

    void ClearMarksmanshipState(Player* player)
    {
        if (!player)
            return;

        std::lock_guard<std::mutex> lock(markStateLock);
        markStates.erase(player->GetGUID());
    }

    // ---- S3: Survival (SURVIVAL.md §0.19, §5.6, §5.7, §7.2, §10; S3a-HANDOFF A6, A7, A11, A12, A17, A18) ----
    /*
     * Explosive Shot recast carry (V3, N15): caster GUID -> target GUID -> the done-final amount each remaining blast
     * adds. Every access holds `explosiveCarryLock` for its whole duration (maps update on several threads, the
     * markStates precedent), no pointer into the map leaves the lock, and removal paths are find-only. No Unit* is
     * stored; the owning aura's AfterEffectRemove and ClearState (logout) remove the entries.
     */
    namespace
    {
        // Talent chains the S3 mechanics read, highest rank first (each rank is a passive aura on the hunter).
        constexpr std::array<uint32, 2> SHRAPNEL_RANKS = { SPELL_SHRAPNEL_R2, SPELL_SHRAPNEL_R1 };
        constexpr std::array<uint32, 3> POINT_OF_NO_ESCAPE_RANKS =
            { SPELL_POINT_OF_NO_ESCAPE_R3, SPELL_POINT_OF_NO_ESCAPE_R2, SPELL_POINT_OF_NO_ESCAPE_R1 };

        std::mutex explosiveCarryLock;
        std::unordered_map<ObjectGuid, std::unordered_map<ObjectGuid, uint32>> explosiveCarries;

        // Find-only erase of one (caster, target) entry; drops the caster's map once empty. Caller holds the lock.
        void EraseExplosiveShotCarryLocked(ObjectGuid const& casterGuid, ObjectGuid const& targetGuid)
        {
            auto const itr = explosiveCarries.find(casterGuid);
            if (itr == explosiveCarries.end())
                return;

            itr->second.erase(targetGuid);
            if (itr->second.empty())
                explosiveCarries.erase(itr);
        }

        // Stock Frost Trap Aura (the dynobj aura, eff0 MOD_DECREASE_SPEED): no HunterData:: name (S3b brief 10).
        constexpr uint32 SPELL_FROST_TRAP_AURA = 13810;

        /*
         * Burning Tar bank (C18, S3b B2; the Mage::AddIgniteDamage shape with a lock, stale line 10, N15): caster
         * GUID -> target GUID -> { damage still to pay, stacks shown }. Same rules as the carry above: every access
         * holds `burningTarLock` for its whole duration, no pointer into the map leaves the lock, removal is
         * find-only, no Unit* is stored. 202050's AfterEffectRemove and ClearState (logout) remove the entries.
         */
        struct BurningTarBank
        {
            uint32 remaining = 0;
            uint32 stacks = 0;
        };

        std::mutex burningTarLock;
        std::unordered_map<ObjectGuid, std::unordered_map<ObjectGuid, BurningTarBank>> burningTarBanks;

        // Find-only erase of one (caster, target) bank; drops the caster's map once empty. Caller holds the lock.
        void EraseBurningTarLocked(ObjectGuid const& casterGuid, ObjectGuid const& targetGuid)
        {
            auto const itr = burningTarBanks.find(casterGuid);
            if (itr == burningTarBanks.end())
                return;

            itr->second.erase(targetGuid);
            if (itr->second.empty())
                burningTarBanks.erase(itr);
        }

        // Find-only lookup; nullptr when there is no bank. Caller holds the lock and drops the pointer with it.
        BurningTarBank* FindBurningTarLocked(ObjectGuid const& casterGuid, ObjectGuid const& targetGuid)
        {
            auto const casterItr = burningTarBanks.find(casterGuid);
            if (casterItr == burningTarBanks.end())
                return nullptr;

            auto const targetItr = casterItr->second.find(targetGuid);
            return targetItr != casterItr->second.end() ? &targetItr->second : nullptr;
        }
    }

    void AddBurningTar(Player* hunter, Unit* target)
    {
        // §5.10 / S3b B2. Caller: OnDirectFireHit (target alive, Tarred by this hunter, a counted direct Fire hit).
        if (!hunter || !target || !hunter->IsInWorld() || !target->IsInWorld() || !target->IsAlive())
            return;

        SpellInfo const* burningTar = sSpellMgr->GetSpellInfo(SPELL_BURNING_TAR);
        if (!burningTar)
            return;

        // (1) The chunk: 202050's own eff0 (potency) through the done path as a DOT (RAP coefficient, Dark Hunting,
        // T.N.T., Mastery's SPELLMOD_DOT on d1 b27, Fire %, Versatility, Favored Prey), then Point of No Escape by
        // hand while this hunter's marker is up (§0.3: 202058's aura 271 mask skips d1 b27).
        int32 const base = burningTar->Effects[EFFECT_0].CalcValue(hunter);
        uint32 chunk = hunter->SpellDamageBonusDone(target, burningTar, uint32(std::max(base, 0)), DOT, EFFECT_0);
        if (target->GetAura(SPELL_POINT_OF_NO_ESCAPE_MARKER, hunter->GetGUID()))
            chunk = uint32(float(chunk) * (1.0f + GetPointOfNoEscapePct(hunter) / 100.0f));

        ObjectGuid const hunterGuid = hunter->GetGUID();
        ObjectGuid const targetGuid = target->GetGUID();

        // (2) Apply or refresh. The lock is never held across CastSpell / RefreshTimers / SetStackAmount (they can
        // run aura hooks, and 202050's remove hook takes the lock).
        Aura* aura = target->GetAura(SPELL_BURNING_TAR, hunterGuid);
        if (!aura)
        {
            // A new Burning Tar starts from an empty bank (a stale entry would otherwise be paid out again).
            {
                std::lock_guard<std::mutex> lock(burningTarLock);
                EraseBurningTarLocked(hunterGuid, targetGuid);
            }

            // 202050 has AttributesEx2 0x4 (stale line 12): the counted hit may come from a trap or splash the
            // hunter can't see.
            hunter->CastSpell(target, SPELL_BURNING_TAR, TRIGGERED_FULL_MASK);
            aura = target->GetAura(SPELL_BURNING_TAR, hunterGuid);
            if (!aura)
            {
                // Immune (or the target died in the cast): nothing banks.
                std::lock_guard<std::mutex> lock(burningTarLock);
                EraseBurningTarLocked(hunterGuid, targetGuid);
                return;
            }
        }
        else
        {
            // S3b 0-verify 4c: max duration (with mods) and duration back to 6 s, amplitude from current haste, tick
            // number 0, periodic timer kept (PERIODIC_DAMAGE), crit chance re-snapshotted; amount and stacks untouched.
            aura->RefreshTimers(false);
        }

        // (3) Bank the chunk. No damage cap; the sum saturates at uint32 max instead of wrapping.
        uint32 stacks = 0;
        uint32 remaining = 0;
        {
            std::lock_guard<std::mutex> lock(burningTarLock);
            BurningTarBank& bank = burningTarBanks[hunterGuid][targetGuid];
            bank.remaining = uint32(std::min<uint64>(uint64(bank.remaining) + chunk,
                uint64(std::numeric_limits<uint32>::max())));
            ++bank.stacks;
            stacks = bank.stacks;
            remaining = bank.remaining;
        }

        // Display only (0-verify 4e): SetStackAmount recalculates the amount (CalcValue x done x stacks), and the
        // next tick's SetAmount overwrites it with the bank's payout, so the stack never feeds the damage dealt.
        // Stale line 21: the engine's taken path still multiplies FLAT damage-taken auras by stack² (accepted).
        uint8 const display = uint8(std::min<uint32>(stacks, 255));
        if (aura->GetStackAmount() != display)
            aura->SetStackAmount(display);

        LOG_DEBUG("scripts.hunter", "Burning Tar: {} -> {} banked {} (stack {}), bank now {}",
            hunterGuid.ToString(), targetGuid.ToString(), chunk, stacks, remaining);
    }

    uint32 TakeBurningTarTick(Unit* caster, Unit* target, AuraEffect const* eff)
    {
        // §5.10 / S3b B2: called from 202050's OnEffectPeriodic, before the default tick reads GetAmount()
        // (SpellAuraEffects.cpp PeriodicTick runs the scripts first). The return becomes the tick's amount; the
        // engine then applies GetFinalTickBonusMultiplier() (1 + f on tick N, 1 otherwise) and the taken path.
        if (!caster || !target || !eff || !eff->GetBase())
            return 0;

        int32 const amplitude = eff->GetAmplitude();
        int32 const totalTicks = eff->GetTotalTicks();
        int32 const tickNumber = int32(eff->GetTickNumber());   // already incremented (0-verify 4d): 1..N

        // f exactly as GetFinalTickBonusMultiplier (SpellAuraEffects.cpp:7136-7144): the same integer
        // GetMaxDuration() - N * amplitude and the same float division. It is copied, not called, because the
        // function returns 1.0 on every tick but the last and the non-final payouts need f too.
        float f = 0.0f;
        if (totalTicks > 0 && amplitude > 0)
        {
            int32 const leftover = eff->GetBase()->GetMaxDuration() - totalTicks * amplitude;
            f = leftover > 0 ? float(leftover) / float(amplitude) : 0.0f;
        }

        ObjectGuid const casterGuid = caster->GetGUID();
        ObjectGuid const targetGuid = target->GetGUID();

        uint32 payout = 0;
        uint32 left = 0;
        bool finalTick = false;
        {
            std::lock_guard<std::mutex> lock(burningTarLock);
            BurningTarBank* bank = FindBurningTarLocked(casterGuid, targetGuid);
            if (!bank || !bank->remaining)
                return 0;

            // Tick N (or a tick past a shrunk N, or broken periodic data): the engine multiplies this by 1 + f, so
            // pay remaining / (1 + f) and empty the bank.
            finalTick = totalTicks <= 0 || amplitude <= 0 || tickNumber >= totalTicks;

            // Stranding guard (Gate+ race "haste change between refreshes"): RefreshTimers keeps the periodic timer
            // while it shortens the amplitude, so after a refresh with more haste the timer can exceed the new
            // amplitude and tick N can fall after expiry. When the next tick is not due before the aura runs out,
            // this tick (n < N, engine multiplier 1.0) pays the whole bank.
            bool const lastToFire = !finalTick && eff->GetPeriodicTimer() > eff->GetBase()->GetDuration();

            if (finalTick)
                payout = uint32(double(bank->remaining) / (1.0 + double(f)));
            else if (lastToFire)
                payout = bank->remaining;
            else
                payout = uint32(double(bank->remaining) / (double(totalTicks - tickNumber + 1) + double(f)));

            // SetAmount takes an int32.
            payout = std::min<uint32>(payout, uint32(std::numeric_limits<int32>::max()));

            if (finalTick || lastToFire)
                bank->remaining = 0;
            else
                bank->remaining -= std::min(payout, bank->remaining);

            left = bank->remaining;
        }

        // Bank side of the playtest's bank-vs-dealt check: `paid` is the amount before the engine's final-tick
        // multiplier, the taken path, crit and absorb (the combat log shows what was dealt).
        LOG_DEBUG("scripts.hunter", "Burning Tar: {} -> {} tick {}/{} (amp {}, f {:.3f}) paid {}{}, bank left {}",
            casterGuid.ToString(), targetGuid.ToString(), tickNumber, totalTicks, amplitude, f, payout,
            finalTick ? " (final, x(1+f) by the engine)" : "", left);

        return payout;
    }

    uint32 GetBurningTarRemaining(Unit const* caster, Unit const* target)
    {
        if (!caster || !target)
            return 0;

        std::lock_guard<std::mutex> lock(burningTarLock);
        BurningTarBank const* bank = FindBurningTarLocked(caster->GetGUID(), target->GetGUID());
        return bank ? bank->remaining : 0;
    }

    uint32 GetBurningTarStacks(Unit const* caster, Unit const* target)
    {
        if (!caster || !target)
            return 0;

        std::lock_guard<std::mutex> lock(burningTarLock);
        BurningTarBank const* bank = FindBurningTarLocked(caster->GetGUID(), target->GetGUID());
        return bank ? bank->stacks : 0;
    }

    void ClearBurningTar(ObjectGuid casterGuid, ObjectGuid targetGuid)
    {
        // 202050's AfterEffectRemove (REAL: expiry, death, dispel, despawn). Whatever is left is dropped.
        std::lock_guard<std::mutex> lock(burningTarLock);
        if (BurningTarBank const* bank = FindBurningTarLocked(casterGuid, targetGuid))
            if (bank->remaining)
                LOG_DEBUG("scripts.hunter", "Burning Tar: {} -> {} removed with {} unpaid",
                    casterGuid.ToString(), targetGuid.ToString(), bank->remaining);

        EraseBurningTarLocked(casterGuid, targetGuid);
    }

    void ClearBurningTarForCaster(ObjectGuid casterGuid)
    {
        // ClearState (logout). The caster's auras left behind tick for 0 and their remove hook finds nothing.
        std::lock_guard<std::mutex> lock(burningTarLock);
        auto const itr = burningTarBanks.find(casterGuid);
        if (itr != burningTarBanks.end())
            burningTarBanks.erase(itr);
    }

    namespace
    {
        // S22: the last fire pulse each hunter rolled Lock and Load on. Aura ticks and the hits of one tick spell
        // that land in the same world update share its game time, so (time, source spell) names one pulse. Maps
        // update on several threads, so every access holds the lock.
        struct LockAndLoadPulse
        {
            uint32 timeMs = 0;
            uint32 spellId = 0;
        };

        std::mutex lockAndLoadPulseLock;
        std::unordered_map<ObjectGuid, LockAndLoadPulse> lockAndLoadPulses;
    }

    bool ClaimLockAndLoadPulse(Player* hunter, uint32 sourceSpellId)
    {
        if (!hunter)
            return false;

        uint32 const now = GameTime::GetGameTimeMS().count();
        std::lock_guard<std::mutex> lock(lockAndLoadPulseLock);
        LockAndLoadPulse& last = lockAndLoadPulses[hunter->GetGUID()];
        if (last.timeMs == now && last.spellId == sourceSpellId)
            return false;

        last.timeMs = now;
        last.spellId = sourceSpellId;
        return true;
    }

    void ClearLockAndLoadPulse(ObjectGuid hunterGuid)
    {
        std::lock_guard<std::mutex> lock(lockAndLoadPulseLock);
        auto const itr = lockAndLoadPulses.find(hunterGuid);
        if (itr != lockAndLoadPulses.end())
            lockAndLoadPulses.erase(itr);
    }

    bool TryLockAndLoad(Player* hunter, float baseChancePct, uint32 sourceSpellId)
    {
        // C49 / S3b B4: the periodic path's one roll (the ground-fire tick; the talent script rolls its own row).
        // 67544 is the shared 3 s ICD (S22: was 5 s); one roll per pulse, not per target hit.
        if (!hunter || hunter->HasAura(SPELL_LOCK_AND_LOAD_MARKER))
            return false;

        if (!ClaimLockAndLoadPulse(hunter, sourceSpellId))
            return false;

        if (!RollProcChance(hunter, baseChancePct))
            return false;

        TriggerLockAndLoad(hunter, baseChancePct);
        return true;
    }

    void TriggerLockAndLoad(Player* hunter, float listedChancePct)
    {
        // C49 / S3b B4: one charge (56453, consumed by its own CAST row), the ICD marker, and Arcane Shot +
        // Explosive Shot (category 1173) off cooldown; Chain Reaction (rank 3) cuts Cluster Bombs by its eff2.
        if (!hunter || !hunter->IsInWorld())
            return;

        hunter->CastSpell(hunter, SPELL_LOCK_AND_LOAD_BUFF, TRIGGERED_FULL_MASK);
        hunter->CastSpell(hunter, SPELL_LOCK_AND_LOAD_MARKER, TRIGGERED_FULL_MASK);
        // gear-scaling GS2 (Systems.md section 5): the 3 s ICD marker lasts 3 s / (1 + Proc Chance) when the roll that
        // granted it was under 100% (the fire pulse's 5/10/15%; rank 3's 100% Frost Trap clause keeps 3 s).
        ProcChanceCooldown::ScaleMarkerAura(hunter->GetAura(SPELL_LOCK_AND_LOAD_MARKER), listedChancePct);
        CooldownMechanics::ResetCategoryCooldown(hunter, CATEGORY_ARCANE_EXPLOSIVE);

        // "Known" = the rank's passive aura (GetKnownRank's rule). eff2 DUMMY bp 1999, live 2000 ms (V-m15).
        if (hunter->HasAura(SPELL_LOCK_AND_LOAD_R3))
            if (SpellInfo const* rank = sSpellMgr->GetSpellInfo(SPELL_LOCK_AND_LOAD_R3))
                ReduceSpellCooldown(hunter, SPELL_CLUSTER_BOMBS,
                    uint32(std::max(rank->Effects[EFFECT_2].CalcValue(hunter), 0)));
    }

    void TryShrapnel(Player* hunter, Unit* primary)
    {
        // §5.7 / A7. Called from the AfterHit of the 53301 hit and of each 53352 blast, after the splash.
        if (!hunter || !primary || !hunter->IsInWorld() || !primary->IsInWorld())
            return;

        // The known rank's eff0 (25 / 50%), live through its SpellInfo, scaled by Proc Chance.
        SpellInfo const* rank = GetKnownRank(hunter, SHRAPNEL_RANKS);
        if (!rank || !RollProcChance(hunter, float(rank->Effects[EFFECT_0].CalcValue(hunter))))
            return;

        // Candidates: alive enemies within SHRAPNEL_RADIUS_YD of the primary (its corpse on a killing blow, the same
        // tick) that are splash targets (Engagement) and in the primary's line of sight (202053 ignores LoS itself,
        // AttributesEx2 0x4, so the filter is from the primary, stale line 12), plus the primary while it lives
        // (brief resolution 2). Uniform pick; no candidate, no shrapnel.
        std::list<Unit*> nearby;
        Acore::AnyUnfriendlyUnitInObjectRangeCheck check(primary, hunter, SHRAPNEL_RADIUS_YD);
        Acore::UnitListSearcher<Acore::AnyUnfriendlyUnitInObjectRangeCheck> searcher(primary, nearby, check);
        Cell::VisitObjects(primary, searcher, SHRAPNEL_RADIUS_YD);

        std::vector<Unit*> candidates;
        if (primary->IsAlive() && hunter->IsValidAttackTarget(primary))
            candidates.push_back(primary);

        for (Unit* unit : nearby)
        {
            if (unit == primary || !unit->IsAlive() || !hunter->IsValidAttackTarget(unit))
                continue;

            if (!Engagement::IsSplashTarget(unit, hunter, primary) || !primary->IsWithinLOSInMap(unit))
                continue;

            candidates.push_back(unit);
        }

        if (candidates.empty())
            return;

        Unit* victim = Acore::Containers::SelectRandomContainerElement(candidates);
        hunter->CastSpell(victim, SPELL_SHRAPNEL_HIT, TRIGGERED_FULL_MASK);
    }

    void SetExplosiveShotCarry(Unit* caster, Unit* target, uint32 perBlast)
    {
        // A6: the 53301 AfterHit stores the per-blast carry of a recast (replaces any previous value); 0 stores
        // nothing and drops a stale entry.
        if (!caster || !target)
            return;

        std::lock_guard<std::mutex> lock(explosiveCarryLock);
        if (!perBlast)
        {
            EraseExplosiveShotCarryLocked(caster->GetGUID(), target->GetGUID());
            return;
        }

        explosiveCarries[caster->GetGUID()][target->GetGUID()] = perBlast;
    }

    uint32 GetExplosiveShotCarry(Unit const* caster, Unit const* target)
    {
        if (!caster || !target)
            return 0;

        std::lock_guard<std::mutex> lock(explosiveCarryLock);
        auto const casterItr = explosiveCarries.find(caster->GetGUID());
        if (casterItr == explosiveCarries.end())
            return 0;

        auto const targetItr = casterItr->second.find(target->GetGUID());
        return targetItr != casterItr->second.end() ? targetItr->second : 0;
    }

    void ClearExplosiveShotCarry(Unit const* caster, Unit const* target)
    {
        // The 53301 aura's AfterEffectRemove (REAL). A caster already gone was cleared by ClearState.
        if (!caster || !target)
            return;

        std::lock_guard<std::mutex> lock(explosiveCarryLock);
        EraseExplosiveShotCarryLocked(caster->GetGUID(), target->GetGUID());
    }

    void ClearExplosiveShotCarryForCaster(ObjectGuid casterGuid)
    {
        std::lock_guard<std::mutex> lock(explosiveCarryLock);
        auto const itr = explosiveCarries.find(casterGuid);
        if (itr != explosiveCarries.end())
            explosiveCarries.erase(itr);
    }

    float GetCreatureTypeDoneFactor(Unit const* caster, Unit const* target, SpellInfo const* spellInfo)
    {
        // §5.9 / S3b B5 (V-m4): the SPELL_AURA_MOD_DAMAGE_DONE_VERSUS term of Unit::SpellPctDamageModsDone
        // (Unit.cpp ~8313-8317), read the same way: the product of (100 + amount) / 100 over the caster's aura-168
        // effects whose misc mask has the target's creature-type bit, filtered by the spell's Attributes6 rule. The
        // signature carries no damage type, so the rule is evaluated as non-DOT; it only matters for a spell with
        // SPELL_ATTR6_IGNORE_CASTER_DAMAGE_MODIFIERS, which neither 13812 nor 202057 has.
        if (!caster || !target)
            return 1.0f;

        uint32 const creatureTypeMask = target->GetCreatureTypeMask();
        if (!creatureTypeMask)
            return 1.0f;

        return caster->GetTotalAuraMultiplier(SPELL_AURA_MOD_DAMAGE_DONE_VERSUS,
            [creatureTypeMask, spellInfo, caster](AuraEffect const* aurEff)
            {
                return (creatureTypeMask & aurEff->GetMiscValue()) &&
                    (!spellInfo || spellInfo->ValidateAttribute6SpellDamageMods(caster, aurEff, false));
            });
    }

    float GetPointOfNoEscapePct(Player const* hunter)
    {
        // The known rank's eff0 DUMMY (53298 / 53299 / 202106: 2 / 4 / 6), live through its SpellInfo; 0 without the
        // talent. S3a's only reader is Shrapnel's OnHit, behind the 202058 marker, which never exists before S3b.
        SpellInfo const* rank = hunter ? GetKnownRank(hunter, POINT_OF_NO_ESCAPE_RANKS) : nullptr;
        return rank ? float(rank->Effects[EFFECT_0].CalcValue(hunter)) : 0.0f;
    }

    void UpdatePointOfNoEscape(Unit* caster, Unit* target)
    {
        // §0.3 / §9.2 #18 / S3b B3. Callers: Tarred 202048's apply (REAL | REAPPLY: a Tar Bomb refresh is REAPPLY,
        // brief 4) and remove hooks, Frost Trap Aura 13810's apply and remove hooks. A removal hook runs after the
        // aura left the target's applied list (Unit.cpp _UnapplyAura), so the other source is read correctly.
        Player* hunter = GetOwningPlayer(caster);
        if (!hunter || !target)
            return;

        ObjectGuid const hunterGuid = hunter->GetGUID();

        if (!GetKnownRank(hunter, POINT_OF_NO_ESCAPE_RANKS))
        {
            target->RemoveAurasDueToSpell(SPELL_POINT_OF_NO_ESCAPE_MARKER, hunterGuid);
            return;
        }

        // The longer remaining time of this hunter's Tarred and Frost Trap Aura on the target (a permanent -1 never
        // occurs for either and counts as 0).
        int32 longest = 0;
        if (Aura const* tarred = target->GetAura(SPELL_TARRED, hunterGuid))
            longest = std::max(longest, tarred->GetDuration());

        if (Aura const* frostTrap = target->GetAura(SPELL_FROST_TRAP_AURA, hunterGuid))
            longest = std::max(longest, frostTrap->GetDuration());

        Aura* marker = target->GetAura(SPELL_POINT_OF_NO_ESCAPE_MARKER, hunterGuid);
        if (longest <= 0)
        {
            if (marker)
                target->RemoveAurasDueToSpell(SPELL_POINT_OF_NO_ESCAPE_MARKER, hunterGuid);
            return;
        }

        if (!marker)
        {
            // AddAura: no CheckCast, no LoS, no DR (stale line 12); it refuses a dead or immune target itself.
            if (!hunter->IsInWorld() || !target->IsInWorld() || !target->IsAlive())
                return;

            marker = hunter->AddAura(SPELL_POINT_OF_NO_ESCAPE_MARKER, target);
            if (!marker)
                return;
        }

        marker->SetMaxDuration(longest);
        marker->SetDuration(longest);
    }

    bool IsOncePerRangedCast(ProcEventInfo& eventInfo)
    {
        // §7.2 / A11, the aspect rule of SHARED §B6.2: Auto Shot is triggered, so it has no CAST phase and counts at
        // HIT; every other HIT event (one per Multi-Shot target) is rejected. The CAST phase never runs for a
        // triggered cast, so IsAspectRollSource decides there.
        SpellInfo const* spellInfo = eventInfo.GetSpellInfo();
        if (!spellInfo)
            return false;

        if (eventInfo.GetSpellPhaseMask() & PROC_SPELL_PHASE_HIT)
            return (eventInfo.GetTypeMask() & PROC_FLAG_DONE_RANGED_AUTO_ATTACK) && spellInfo->Id == SPELL_AUTO_SHOT;

        if (eventInfo.GetSpellPhaseMask() & PROC_SPELL_PHASE_CAST)
            return IsAspectRollSource(spellInfo);

        return false;
    }

    uint32 GetFavoredPreyBuff(uint32 creatureType)
    {
        // A11: CREATURE_TYPE 1-10 -> 202063-202072 (one spell_group 1242, exclusive); totem, non-combat pet and gas
        // cloud get none.
        switch (creatureType)
        {
            case CREATURE_TYPE_BEAST:
                return SPELL_FAVORED_PREY_BEAST;
            case CREATURE_TYPE_DRAGONKIN:
                return SPELL_FAVORED_PREY_DRAGONKIN;
            case CREATURE_TYPE_DEMON:
                return SPELL_FAVORED_PREY_DEMON;
            case CREATURE_TYPE_ELEMENTAL:
                return SPELL_FAVORED_PREY_ELEMENTAL;
            case CREATURE_TYPE_GIANT:
                return SPELL_FAVORED_PREY_GIANT;
            case CREATURE_TYPE_UNDEAD:
                return SPELL_FAVORED_PREY_UNDEAD;
            case CREATURE_TYPE_HUMANOID:
                return SPELL_FAVORED_PREY_HUMANOID;
            case CREATURE_TYPE_CRITTER:
                return SPELL_FAVORED_PREY_CRITTER;
            case CREATURE_TYPE_MECHANICAL:
                return SPELL_FAVORED_PREY_MECHANICAL;
            case CREATURE_TYPE_NOT_SPECIFIED:
                return SPELL_FAVORED_PREY_NOT_SPECIFIED;
            default:
                return 0;
        }
    }

    void ReduceCategoryCooldown(Player* player, uint32 category, uint32 ms)
    {
        // §0.19 / A12. Only spells the player knows (brief resolution 6: item and other stray entries share the map)
        // whose category matches. ReduceSpellCooldown re-sends the entry (SpellHistory::ModifyCooldown may erase it),
        // so the ids are collected first and the map is never changed while it is iterated. SpellHistory stores a
        // category cooldown on the spell that started it, and ModifyCooldown moves that entry's category end too.
        if (!player || !category || !ms)
            return;

        std::vector<uint32> spellIds;
        for (auto const& entry : player->GetSpellHistory()->GetSpellCooldowns())
        {
            if (!player->HasSpell(entry.first))
                continue;

            SpellInfo const* spellInfo = sSpellMgr->GetSpellInfo(entry.first);
            if (spellInfo && spellInfo->GetCategory() == category)
                spellIds.push_back(entry.first);
        }

        for (uint32 spellId : spellIds)
            ReduceSpellCooldown(player, spellId, ms);
    }

    namespace
    {
        // WeaponScaling.RangedApPerDps; written once at startup (OnAfterConfigLoad), before any map update.
        float WeaponRangedApPerDps = 0.0f;
    }

    void SetWeaponRangedApPerDps(float perDps)
    {
        // `perDps > 0.0f` is false for NaN too
        WeaponRangedApPerDps = perDps > 0.0f ? perDps : 0.0f;
    }

    float GetWeaponRangedApPerDps()
    {
        return WeaponRangedApPerDps;
    }
}
