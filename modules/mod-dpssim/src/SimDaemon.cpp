/*
 * This file is part of the AzerothCore Project. See AUTHORS file for Copyright information
 *
 * This program is free software; you can redistribute it and/or modify it
 * under the terms of the GNU General Public License as published by the
 * Free Software Foundation; either version 2 of the License, or (at your
 * option) any later version.
 *
 * This program is distributed in the hope that it will be useful, but WITHOUT
 * ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or
 * FITNESS FOR A PARTICULAR PURPOSE. See the GNU General Public License for
 * more details.
 *
 * You should have received a copy of the GNU General Public License along
 * with this program. If not, see <http://www.gnu.org/licenses/>.
 */

#include "SimDaemon.h"
#include "AiFactory.h"
#include "CastRecorder.h"
#include "CellImpl.h"
#include "Config.h"
#include "DamageTakenRecorder.h"
#include "EventRecorder.h"
#include "HealRecorder.h"
#include "GameTime.h"
#include "GridNotifiers.h"
#include "GridNotifiersImpl.h"
#include "HealRecorder.h"
#include "HeroMechanics.h"
#include "Log.h"
#include "Map.h"
#include "Pet.h"
#include "Player.h"
#include "Playerbots.h"
#include "SimActor.h"
#include "SimBot.h"
#include "SimClock.h"
#include "SimDummyAI.h"
#include "SimBossMechanics.h"
#include "SimHealScenario.h"
#include "SimKillRecorder.h"
#include "SimMechanicsScenario.h"
#include "SimReport.h"
#include "SimTank.h"
#include "SimTankDummyAI.h"
#include "SimTarget.h"
#include "SimWorldBoss.h"
#include "Spell.h"
#include "SpellAuraEffects.h"
#include "SpellAuras.h"
#include "SpellHistory.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "StringFormat.h"
#include "TemporarySummon.h"
#include "Timer.h"
#include "WarriorMechanics.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <iterator>
#include <list>
#include <map>
#include <set>
#include <string>
#include <thread>

namespace
{
    // See SimDaemon.h's RunResult::ManaSamples doc comment for why this is a periodic sample
    // rather than a per-tick or per-event capture.
    constexpr uint32 MANA_SAMPLE_INTERVAL_MS = 500;
    // The same cadence for the power / rune samples (RunResult::PowerSamples, the tank run's TANK_SAMPLE_INTERVAL_MS)
    constexpr uint32 POWER_SAMPLE_INTERVAL_MS = 500;

    // Sim time skipped before each playerbot iteration (see RunPlayerbotIteration()): long enough for
    // everything time-based the iteration reset doesn't clear to age out - the GCD, queued action baskets
    // (5 s), value check intervals, the 5-second mana rule, diminishing returns,
    // and UseTrinketAction's own cooldown maps for combat trinkets (5 min or less) - so every iteration,
    // the first included, starts the same way. AllowActivity()'s cache is not left to the gap: the pre-pull buff
    // phase refills it out of combat, so SimBot::ReestablishCombatState() re-checks it at the pull. A few utility
    // trinkets (20 min to 3 h) are not covered; a
    // longer gap would cut the uint32 clock's headroom (~5,500 iterations of 180 s at this gap).
    constexpr uint32 ITERATION_GAP_MS = 10 * MINUTE * IN_MILLISECONDS;

    // Appends a sample if at least MANA_SAMPLE_INTERVAL_MS has passed since the last one (or this
    // is the very first tick) - called once per sim-loop iteration from both RunOnce() and
    // RunPlayerbotOnce() rather than duplicated inline.
    void MaybeSampleMana(Player* actor, uint32 nowMs, uint32& lastSampleMs, bool& sampledOnce,
        std::vector<SimDaemon::RunResult::ManaSample>& samples)
    {
        if (sampledOnce && nowMs - lastSampleMs < MANA_SAMPLE_INTERVAL_MS)
            return;

        samples.push_back({nowMs, actor->GetPowerPct(POWER_MANA)});
        lastSampleMs = nowMs;
        sampledOnce = true;
    }

    // Appends a power sample (and, for a Death Knight, the ready runes by type) if at least POWER_SAMPLE_INTERVAL_MS
    // has passed since the last one (or this is the first tick). Called next to MaybeSampleMana() by the two runs that
    // feed a DPS-shaped report: the playerbot DPS run and the tank run
    void MaybeSamplePower(Player* actor, uint32 nowMs, uint32& lastSampleMs, bool& sampledOnce,
        std::vector<SimDaemon::RunResult::PowerSample>& samples)
    {
        if (sampledOnce && nowMs - lastSampleMs < POWER_SAMPLE_INTERVAL_MS)
            return;

        SimDaemon::RunResult::PowerSample sample;
        sample.TimestampMs = nowMs;
        // The profile class's main power for a Hero bot (its own is always mana); getPowerType() for everyone else
        Powers const type = PlayerbotAI::BotPowerType(actor);
        sample.PowerType = uint8(type);
        sample.Power = actor->GetPower(type);
        sample.MaxPower = actor->GetMaxPower(type);
        // Anyone with runes: a Death Knight or a Hero (every Hero has runes, whatever its profile class)
        if (!Hero::IsRunelessPlayer(actor))
        {
            sample.HasRunes = true;
            for (uint8 slot = 0; slot < MAX_RUNES; ++slot)
            {
                if (actor->GetRuneCooldown(slot) != 0)
                    continue;

                switch (actor->GetCurrentRune(slot))
                {
                    case RUNE_BLOOD:
                        ++sample.RunesBlood;
                        break;
                    case RUNE_FROST:
                        ++sample.RunesFrost;
                        break;
                    case RUNE_UNHOLY:
                        ++sample.RunesUnholy;
                        break;
                    case RUNE_DEATH:
                        ++sample.RunesDeath;
                        break;
                    default:
                        break;
                }
            }
        }

        samples.push_back(sample);
        lastSampleMs = nowMs;
        sampledOnce = true;
    }

    // Appends a sample of the actor's controlled units (alive, per creature entry) on the same cadence as the power
    // samples, next to MaybeSamplePower(). Reads the controlled set (pet, guardians, totems: every minion is in it) and
    // the summon slots, each unit once, like the playerbot module's "controlled units by entry" value
    void MaybeSampleMinions(Player* actor, uint32 nowMs, uint32& lastSampleMs, bool& sampledOnce,
        std::vector<SimDaemon::RunResult::MinionSample>& samples)
    {
        if (sampledOnce && nowMs - lastSampleMs < POWER_SAMPLE_INTERVAL_MS)
            return;

        std::set<ObjectGuid> counted;
        std::map<uint32, uint32> byEntry;
        for (Unit* unit : actor->m_Controlled)
            if (unit && unit->IsAlive() && counted.insert(unit->GetGUID()).second)
                ++byEntry[unit->GetEntry()];

        if (Map* map = actor->GetMap())
        {
            for (ObjectGuid const guid : actor->m_SummonSlot)
            {
                if (!guid || counted.contains(guid))
                    continue;

                Creature* summon = map->GetCreature(guid);
                if (summon && summon->IsAlive() && counted.insert(guid).second)
                    ++byEntry[summon->GetEntry()];
            }
        }

        SimDaemon::RunResult::MinionSample sample;
        sample.TimestampMs = nowMs;
        sample.Counts.assign(byEntry.begin(), byEntry.end());
        samples.push_back(std::move(sample));
        lastSampleMs = nowMs;
        sampledOnce = true;
    }

    // Appends the profile's AuraSampleIds samples for this step (RunResult::AuraSamples): for each id the aura on the
    // actor (any caster) and the actor's own aura on the primary dummy, each only when it exists. Called once per sim
    // step (not on the 500 ms cadence of the power samples) after the bot has acted, so a stack the bot's action just
    // spent or added reads as the step's end state. A no-op for an empty list, which keeps a profile without the key
    // byte-identical.
    void MaybeSampleAuras(Player* actor, Unit* primary, uint32 nowMs, std::vector<uint32> const& spellIds,
        std::vector<SimDaemon::RunResult::AuraSample>& samples)
    {
        for (uint32 const spellId : spellIds)
        {
            for (bool const onTarget : {false, true})
            {
                Aura* aura = nullptr;
                if (!onTarget)
                    aura = actor->GetAura(spellId);
                else if (primary)
                    aura = primary->GetAura(spellId, actor->GetGUID());
                if (!aura)
                    continue;

                samples.push_back({nowMs, spellId, onTarget, uint32(aura->GetStackAmount()),
                    aura->IsPermanent() ? -1 : aura->GetDuration()});
            }
        }
    }

    // Hardcoded rotation: cast Frostbolt whenever the actor isn't already casting/channeling and
    // both the GCD and Frostbolt's own cooldown (it doesn't have one, but check anyway - Phase 2's
    // rotation engine will need a real cooldown check and this is the pattern it'll follow) are
    // clear. No trigger/relevance engine - that's Phase 2 (see the plan doc's Phase 1 scope note).
    bool RotationTick(Player* actor, Unit* target, SpellInfo const* frostbolt)
    {
        if (actor->IsNonMeleeSpellCast(false))
            return false;

        if (actor->GetSpellHistory()->HasGlobalCooldown(frostbolt))
            return false;

        if (actor->GetSpellHistory()->HasCooldown(frostbolt->Id))
            return false;

        SpellCastResult result = actor->CastSpell(target, frostbolt->Id, false);
        if (result != SPELL_CAST_OK)
        {
            LOG_ERROR("server.dpssim", "mod-dpssim: Frostbolt cast attempt failed: SpellCastResult {}.", uint32(result));
            return false;
        }

        return true;
    }

    // Copies EventRecorder's own AuraEvent vector into RunResult's decoupled equivalent - see
    // SimDaemon.h's doc comment on RunResult::AuraEvent for why the two types aren't shared.
    std::vector<SimDaemon::RunResult::AuraEvent> ToRunResultAuraEvents(std::vector<EventRecorder::AuraEvent> const& events)
    {
        std::vector<SimDaemon::RunResult::AuraEvent> result;
        result.reserve(events.size());
        for (EventRecorder::AuraEvent const& e : events)
            result.push_back({e.TimestampMs, e.UnitGuid, e.IsActor, e.SpellId, e.StackAmount, e.Positive, e.Applied,
                e.TargetIndex, e.IsPet, e.UnitEntry});
        return result;
    }

    // Same decoupling reasoning as ToRunResultAuraEvents() above, for CastRecorder::CastEvent.
    std::vector<SimDaemon::RunResult::CastEvent> ToRunResultCastEvents(std::vector<CastRecorder::CastEvent> const& events)
    {
        std::vector<SimDaemon::RunResult::CastEvent> result;
        result.reserve(events.size());
        for (CastRecorder::CastEvent const& e : events)
            result.push_back({e.TimestampMs, e.SpellId, e.IsTriggered, e.TargetIndex, e.PowerCost});
        return result;
    }

    // Every dummy of a run spawns with the same settings
    SimTarget::Config MakeTargetConfig(SimDaemon::RunConfig const& config)
    {
        SimTarget::Config targetConfig;
        targetConfig.Level = uint8(config.TargetLevel);
        targetConfig.TargetRank = config.TargetRank;
        targetConfig.Armor = config.TargetArmor;
        targetConfig.HealthDrain = config.DummyHealthDrain;
        // A tank dummy without health drain takes real damage (so the damage threat counts) and is refilled every step:
        // it keeps the default huge pool whatever DummyMaxHealth says, so its health % never visibly moves and no
        // execute or health-threshold effect fires on it
        bool const tankRefilled = config.RunMode == SimDaemon::Mode::Tank && !config.DummyHealthDrain;
        if (config.DummyMaxHealth > 0 && !tankRefilled)
            targetConfig.MaxHealth = config.DummyMaxHealth;
        if (!tankRefilled)
            targetConfig.StartHealthPct = config.DummyStartHealthPct;
        return targetConfig;
    }

    void RefillResources(Player* player, std::vector<Creature*> const& dummies);

    // Once per process, at the first pull: warns about units near the pack that would close the bots' AoE safety
    // gate ("unsafe aoe units" counts any attackable unit out of combat), e.g. a Wild Turkey near the race start.
    // Without this an AoE row that never fires has no visible cause.
    void WarnStrayUnitsOnce(Player* player, std::vector<Creature*> const& dummies)
    {
        static bool warned = false;
        if (warned || dummies.empty() || !dummies.front())
            return;
        warned = true;

        constexpr float STRAY_SEARCH_RANGE = 40.0f;
        Creature* primary = dummies.front();
        std::list<Unit*> units;
        Acore::AnyUnfriendlyNoTotemUnitInObjectRangeCheck check(primary, player, STRAY_SEARCH_RANGE);
        Acore::UnitListSearcher<Acore::AnyUnfriendlyNoTotemUnitInObjectRangeCheck> searcher(primary, units, check);
        Cell::VisitObjects(primary, searcher, STRAY_SEARCH_RANGE);

        std::string list;
        for (Unit* unit : units)
        {
            if (std::find(dummies.begin(), dummies.end(), unit) != dummies.end() || !unit->IsAlive() ||
                !player->IsValidAttackTarget(unit) || unit->GetCreatureType() == CREATURE_TYPE_CRITTER ||
                unit->IsInCombat())
                continue;

            list += Acore::StringFormat("{}{} '{}' at {:.1f} yd", list.empty() ? "" : ", ", unit->GetEntry(),
                unit->GetName(), primary->GetExactDist(unit));
        }

        if (!list.empty())
            LOG_WARN("server.dpssim", "mod-dpssim: units within {:.0f} yd of the dummies that are attackable and out "
                "of combat: {}. AoE safety gates will stay closed; try another race start, e.g. Orc (2).",
                STRAY_SEARCH_RANGE, list);
    }

    // Kill mode (SIM-K): hostile units near the group's staging spot. The raid waits there out of the boss's aggro
    // range, but a neighbor of the boss's test spot (a Dreadlord beside Kazzak's) with an aggro radius reaching the
    // staging cluster pulls the group before the knobs are armed. Once per run, at the first pull's staging.
    void WarnHostilesNearStaging(Player* member, ObjectGuid boss)
    {
        constexpr float STAGING_SEARCH_RANGE = 45.0f;
        std::list<Unit*> units;
        Acore::AnyUnfriendlyNoTotemUnitInObjectRangeCheck check(member, member, STAGING_SEARCH_RANGE);
        Acore::UnitListSearcher<Acore::AnyUnfriendlyNoTotemUnitInObjectRangeCheck> searcher(member, units, check);
        Cell::VisitObjects(member, searcher, STAGING_SEARCH_RANGE);

        std::string list;
        for (Unit* unit : units)
        {
            if (unit->GetGUID() == boss || !unit->IsAlive() || !member->IsValidAttackTarget(unit) ||
                unit->GetCreatureType() == CREATURE_TYPE_CRITTER)
                continue;

            list += Acore::StringFormat("{}{} '{}' level {} at {:.1f} yd", list.empty() ? "" : ", ", unit->GetEntry(),
                unit->GetName(), uint32(unit->GetLevel()), member->GetExactDist(unit));
        }

        if (!list.empty())
            LOG_WARN("server.dpssim", "mod-dpssim: hostile units within {:.0f} yd of the staging spot: {}. One whose "
                "aggro radius (about 20 yd for a level 60 and up elite) reaches the group pulls it before the fight; "
                "move the fight with DpsSim.MechanicsAnchor.", STAGING_SEARCH_RANGE, list);
        else
            LOG_INFO("server.dpssim", "mod-dpssim: no hostile unit within {:.0f} yd of the staging spot.",
                STAGING_SEARCH_RANGE);
    }

    // Logs the bot's own non-passive auras by spell id, so a reviewer can confirm what is up at the pull (e.g.
    // Retribution Aura 7294). Only when the set differs from the last one logged, so a long batch logs it once.
    void LogAurasAtPull(Player* player)
    {
        static std::set<uint32> lastLogged;
        static bool loggedOnce = false;

        std::set<uint32> ids;
        for (auto const& [spellId, aurApp] : player->GetAppliedAuras())
        {
            SpellInfo const* info = aurApp->GetBase()->GetSpellInfo();
            if (info && !info->IsPassive())
                ids.insert(spellId);
        }

        std::string list;
        for (uint32 id : ids)
            list += (list.empty() ? "" : ", ") + std::to_string(id);
        if (loggedOnce && ids == lastLogged)
            return;

        loggedOnce = true;
        lastLogged = ids;
        LOG_INFO("server.dpssim", "mod-dpssim: auras on the bot at the pull: [{}]", list);
    }

    // How often a standard or full_raid run puts back a pinned raid aura that went missing (sim ms)
    constexpr uint32 RAID_AURA_REFRESH_MS = 1000;

    // standard and full_raid (SimBuffSet.h): the raid buffs on the actor and its pet, the raid debuffs on every dummy
    // (all pinned) and the pull auras (Bloodlust / Sated, or Sated / Exhaustion). Logs what landed and with what
    // amounts, and every failure, on the run's first pull only. Does nothing for self_only.
    void ApplyRaidAuras(SimDaemon::RunConfig const& config, Player* player, std::vector<Creature*> const& dummies)
    {
        if (!SimBuffSet::AddsAuras(config.BuffSet.BuffSet))
            return;

        SimBuffSet::Phase const phase =
            config.BuffSet.State.InitialLogged ? SimBuffSet::Phase::Refresh : SimBuffSet::Phase::Initial;
        SimBuffSet::BeginIteration(config.BuffSet, player, dummies);
        SimBuffSet::ApplyPinned(config.BuffSet, player, dummies, phase);
        SimBuffSet::ApplyPullBuffs(config.BuffSet, player, phase);
        config.BuffSet.State.InitialLogged = true;
    }

    // DpsSim.DummyImmuneAuras: every dummy is immune to these spell ids for the whole run (a hit that applies the
    // aura still lands, the aura does not)
    void ApplyDummyImmunity(SimDaemon::RunConfig const& config, std::vector<Creature*> const& dummies)
    {
        for (uint32 spellId : config.DummyImmuneAuras)
            for (Creature* dummy : dummies)
                dummy->ApplySpellImmune(0, IMMUNITY_ID, spellId, true);
        if (!config.DummyImmuneAuras.empty())
            LOG_INFO("server.dpssim", "mod-dpssim: DpsSim.DummyImmuneAuras - {} dummies immune to {} spell id(s).",
                dummies.size(), config.DummyImmuneAuras.size());
    }

    // Pre-pull buff phase (SimProfile.h's PrePullBuffMs): ticks the bot on its non-combat engine, buff and pet
    // strategies only (SimBot::BeginBuffPhase()), for `buffMs` of sim time ending at `endMs`, so the measured run
    // starts exactly where it always did. Unrecorded: the caller rewinds the recorders afterwards. Ends early if
    // the bot enters combat. Returns false when the phase was cut short or a spell was still being cast at its end
    // (the setup did not finish: a demon summon, a self-buff), true otherwise.
    bool RunBuffPhase(SimDaemon::RunConfig const& config, uint32 buffMs, uint32 endMs, Player* player, Map* map,
        SimBot& bot, CastRecorder* castRecorder)
    {
        bool complete = true;
        if (!bot.BeginBuffPhase())
            LOG_WARN("server.dpssim", "mod-dpssim: pre-pull buff phase - PlayerbotAI reports the bot inactive out of "
                "combat (AllowActivity() false), so only relevance >= 100 triggers will run; set "
                "Playerbots.BotActiveAlone = 100 and Playerbots.botActiveAloneSmartScale = 0 for the sim (run-sim.sh "
                "does).");

        SimClock buffClock(config.StepMs, endMs - buffMs);
        while (buffClock.GetElapsedMs() < buffMs)
        {
            buffClock.Tick(map);
            bot.UpdateAI(config.StepMs);

            if (player->IsInCombat())
            {
                std::vector<CastRecorder::CastEvent> const& casts = castRecorder->GetCastEvents();
                Unit* with = player->GetCombatManager().GetAnyTarget();
                Pet* pet = player->GetPet();
                LOG_WARN("server.dpssim", "mod-dpssim: pre-pull buff phase ended early at {} ms - the bot entered "
                    "combat with {} (entry {}), pet in combat: {}; the bot's last cast spell {}.",
                    buffClock.GetElapsedMs(), with ? with->GetName() : "nothing", with ? with->GetEntry() : 0,
                    pet && pet->IsInCombat() ? "yes" : "no", casts.empty() ? 0 : casts.back().SpellId);
                complete = false;
                break;
            }

            if (config.RealTimePaced)
                std::this_thread::sleep_for(std::chrono::milliseconds(config.StepMs));
        }

        // A cast still going at the pull (a 10 s pet summon started late) would open the measured fight, landing
        // after its cost was refilled. Cut it off: the next iteration's phase starts it again with the pet still
        // missing.
        for (CurrentSpellTypes type : {CURRENT_GENERIC_SPELL, CURRENT_CHANNELED_SPELL})
        {
            if (Spell const* spell = player->GetCurrentSpell(type))
            {
                // Cut short by combat: the line above names the cause, the phase length is not the problem
                LOG_WARN("server.dpssim", "mod-dpssim: pre-pull buff phase ended with spell {} still being cast - "
                    "interrupted; {}", spell->m_spellInfo->Id, complete ? "raise PrePullBuffMs if this repeats." :
                    "the phase was cut short (line above).");
                complete = false;
            }
        }
        player->InterruptNonMeleeSpells(false);

        bot.EndBuffPhase();
        return complete;
    }

    // The tick loop + result population shared by RunPlayerbotOnce() (one call) and
    // RunPlayerbotBatch() (one call per iteration, same actor/target/bot/recorders reused every
    // time - see that function's own doc comment). Assumes `recorder`/`castRecorder` are already
    // rewound (a fresh EventRecorder/CastRecorder for RunPlayerbotOnce(), an explicit ->Reset() call
    // for every iteration but the first in RunPlayerbotBatch()) - result population aside, the one
    // thing this function does reset itself is spell cooldowns (see below), since that has to
    // happen on every call, including RunPlayerbotBatch()'s first iteration which ResetForNextIteration()
    // never reaches.
    void RunPlayerbotIteration(SimDaemon::RunConfig const& config, Player* player,
        std::vector<Creature*> const& dummies, Map* map, SimBot& bot, EventRecorder* recorder,
        CastRecorder* castRecorder, SimDaemon::RunResult& result)
    {
        // Every iteration starts with nothing on cooldown: pre-loop casts (SimBot::Create()'s spell-teaching
        // casts, gear equip spells) and the previous iteration's cooldowns would otherwise carry over.
        player->GetSpellHistory()->ResetAllCooldowns();

        // A hunter run keeps its pet for every iteration: revived if it died, tamed again if it is gone (the
        // iteration reset resurrects a dead actor, which drops its permanent pet). Before the pre-pull buff phase,
        // which then treats it like any other pet of the actor.
        if (!bot.EnsurePet())
            LOG_ERROR("server.dpssim", "mod-dpssim: the hunter pet could not be restored for this iteration - it runs "
                "without one.");

        // The same for aura-held proc internal cooldowns (Aura::m_procCooldown): ResetForNextIteration()
        // removes every non-passive aura, but the passive talent/racial auras stay. Proc ICDs (and the script-held
        // ones, e.g. spell_mage_biting_cold's _cooldownEnd) now run on the sim clock (Acore::Time::SteadyNow()),
        // but the clock jumps ITERATION_GAP_MS between iterations anyway - script-held ones age out by that.
        for (auto const& [spellId, aura] : player->GetOwnedAuras())
            aura->ResetProcCooldown();

        // The sim clock must never run backward. Playerbot values and triggers stamp getMSTime(), and
        // CalculatedValue::Get() compares a time_t "now" against a uint32 lastCheckTime: with a stamp in the
        // future the difference goes negative and the value is never recalculated. When every iteration
        // restarted the clock at 0, each interval-cached value froze at its end-of-previous-iteration state
        // for the whole run (2026-10-05, RetPaladinSim: iterations 2-10 locked onto one seal). So the clock
        // starts ITERATION_GAP_MS past "now" - the wall clock before the first iteration, the previous
        // iteration's last tick after that - and the recorded timestamps are rebased to the iteration start
        // below. GameTime's cached value can disagree with getMSTime() during setup (DpsSim.cpp clears the
        // override without refreshing GameTime, leaving it at 5000 ms), so "now" is the later of the two.
        uint32 const nowMs = std::max(getMSTime(), uint32(GameTime::GetGameTimeMS().count()));
        uint32 const measuredStartMs = nowMs + ITERATION_GAP_MS;

        // Pre-pull buff phase, at the end of the gap (S0b). After the cooldown reset above on purpose: cooldowns it
        // starts (an aura press) carry into the fight, as in game. Its recorder output is rewound, its resource
        // spending refilled, then the pull is exactly what ResetForNextIteration()/Create() already did.
        // The measured clock still starts at measuredStartMs, so report timestamps begin at 0 and the sim clock
        // never runs backward (the last buff tick is one step before measuredStartMs).
        if (config.PrePullBuffMs > 0)
        {
            uint32 const buffMs = std::min(config.PrePullBuffMs, ITERATION_GAP_MS);
            result.PrePullComplete = RunBuffPhase(config, buffMs, measuredStartMs, player, map, bot, castRecorder);
            // standard, full_raid: the raid's buffs, debuffs and pull auras go up at the end of the phase (the pet is
            // in place by now, re-tamed or revived above), before the recorders rewind, so they count as present at
            // the pull
            ApplyRaidAuras(config, player, dummies);
            recorder->Reset();
            castRecorder->Reset();
            // Buffs from the phase are up from the first measured ms; without these the uptime table only sees
            // auras applied during the fight
            recorder->RecordAurasPresent(player);
            for (Creature* dummy : dummies)
                recorder->RecordAurasPresent(dummy);
            RefillResources(player, dummies);
            bot.ReestablishCombatState(dummies);
        }
        else
        {
            ApplyRaidAuras(config, player, dummies);
            if (SimBuffSet::AddsAuras(config.BuffSet.BuffSet))
            {
                // the raid's auras are up from the first measured ms, as after a buff phase
                recorder->RecordAurasPresent(player);
                for (Creature* dummy : dummies)
                    recorder->RecordAurasPresent(dummy);
            }
        }
        // combat_time() counts from the moment the combat engine started, on getMSTime(). Here that clock still
        // reads the last buff tick, which is earlier than the pull when the buff phase ended early, or the
        // ResetForNextIteration() time without a buff phase: iteration 2+ then opened with combat_time() already
        // past 10 s and every combat_time() hold fired at the pull. Start it at the first measured ms instead.
        Acore::Time::SetSimClockOverride(Milliseconds(measuredStartMs));
        // The cached game clock too (GameTime::GetGameTimeMS), which only UpdateGameTimers refreshes: nothing before
        // the first tick may read the last buff tick's time
        GameTime::UpdateGameTimers();
        bot.RestartCombatClock();
        LogAurasAtPull(player);
        // RunPlayerbotBatch() compares it across iterations (a pet class that lost its pet before this pull)
        result.PetAtPull = player->GetPet() != nullptr;
        // The primary dummy's armor at the pull: a recalculation restoring the template armor would show here.
        LOG_INFO("server.dpssim", "mod-dpssim: iteration pull - dummy armor {}, maxHealth {}.",
            dummies.front()->GetArmor(), dummies.front()->GetMaxHealth());
        WarnStrayUnitsOnce(player, dummies);

        SimClock clock(config.StepMs, measuredStartMs);
        uint32 lastManaSampleMs = 0;
        bool sampledManaOnce = false;
        std::vector<SimDaemon::RunResult::ManaSample> manaSamples;
        uint32 lastPowerSampleMs = 0;
        bool sampledPowerOnce = false;
        std::vector<SimDaemon::RunResult::PowerSample> powerSamples;
        uint32 lastMinionSampleMs = 0;
        bool sampledMinionsOnce = false;
        std::vector<SimDaemon::RunResult::MinionSample> minionSamples;
        std::vector<SimDaemon::RunResult::AuraSample> auraSamples;
        // The bot's own current target, seeded with the primary at the pull (D5: measured, not inferred from casts)
        ObjectGuid lastTarget = bot.GetCurrentTarget();
        uint32 targetSwitches = 0;
        // standard, full_raid: once a sim second, every pinned raid aura that went missing (a dispel, a stronger aura
        // of its group that has since expired, the pet's own cast of the same spell replacing it) is put back
        uint32 nextRaidRefreshMs = RAID_AURA_REFRESH_MS;
        SimBuffSet::RefreshLog raidRefresh;
        // The "SimActor in-combat sheet" line: the actor's power stats over the measured fight (SimActor.h)
        SimActor::InCombatSheet inCombatSheet;
        while (clock.GetElapsedMs() < config.DurationMs)
        {
            clock.Tick(map);

            if (SimBuffSet::AddsAuras(config.BuffSet.BuffSet) && clock.GetElapsedMs() >= nextRaidRefreshMs)
            {
                // Once per run, before the first pass: what the pass would otherwise add directly and so hide
                if (!config.BuffSet.State.CoverageLogged)
                {
                    config.BuffSet.State.CoverageLogged = true;
                    SimBuffSet::LogCoverage(config.BuffSet, player, dummies);
                }

                SimBuffSet::ApplyPinned(config.BuffSet, player, dummies, SimBuffSet::Phase::Refresh, &raidRefresh);
                nextRaidRefreshMs += RAID_AURA_REFRESH_MS;
            }

            // A dead actor ends the iteration before auto release can run. The sim bot is registered with
            // PlayerbotsMgr, so PlayerbotsPlayerScript::OnPlayerAfterUpdate also ticks its AI inside
            // clock.Tick -> Map::Update -> Player::Update. A death from a periodic tick lands inside
            // Player::Update, before that hook; the first dead tick only switches the bot to the DEAD engine and
            // auto release (ReleaseSpiritAction -> repop at graveyard -> teleport nobody acknowledges) needs a
            // second tick, so checking after every Tick stops the iteration in time. Ending here leaves the corpse
            // in place for ResetForNextIteration() to resurrect, which also has ReestablishCombatState() switch the
            // bot back to the combat engine.
            if (!player->IsAlive())
            {
                result.ActorDied = true;
                result.ActorDiedAtMs = clock.GetElapsedMs();
                LOG_WARN("server.dpssim", "mod-dpssim: the actor DIED {} ms into the iteration - iteration ended, "
                    "its DPS counts the full {} ms.", result.ActorDiedAtMs, config.DurationMs);
                break;
            }

            // One AI tick per step, as live (GS5 S6, user 2026-12-01): mod-playerbots' OnPlayerAfterUpdate() already
            // ticks the bot inside Map::Update(); a second UpdateAI() here made DPS bots think at twice the live rate
            // (their combat react delay ran out on a 300 ms grid). Only the near-teleport ack is left, as in the
            // mechanics mode.
            bot.AckNearTeleport();
            MaybeSampleMana(player, clock.GetElapsedMs(), lastManaSampleMs, sampledManaOnce, manaSamples);
            MaybeSamplePower(player, clock.GetElapsedMs(), lastPowerSampleMs, sampledPowerOnce, powerSamples);
            MaybeSampleMinions(player, clock.GetElapsedMs(), lastMinionSampleMs, sampledMinionsOnce, minionSamples);
            MaybeSampleAuras(player, dummies.front(), clock.GetElapsedMs(), config.AuraSampleIds, auraSamples);
            inCombatSheet.Sample(player, config.StepMs);

            ObjectGuid const currentTarget = bot.GetCurrentTarget();
            if (!currentTarget.IsEmpty())
            {
                if (!lastTarget.IsEmpty() && currentTarget != lastTarget)
                    ++targetSwitches;
                lastTarget = currentTarget;
            }

            // Only for the accelerated-clock test - see RunConfig::RealTimePaced's doc comment.
            if (config.RealTimePaced)
                std::this_thread::sleep_for(std::chrono::milliseconds(config.StepMs));
        }

        // A death in the final step: the loop condition ends the loop before the check above sees it
        if (!result.ActorDied && !player->IsAlive())
        {
            result.ActorDied = true;
            result.ActorDiedAtMs = config.DurationMs;
        }

        SimBuffSet::LogRefresh(config.BuffSet.BuffSet, raidRefresh);
        inCombatSheet.LogAndReset(player->GetName());

        result.Success = true;
        // Deliberate: an actor that died is charged the full configured duration, not the time it survived, so
        // dying costs DPS (a self-killing rotation must read as low DPS, not as a short burst of high DPS)
        result.ElapsedMs = result.ActorDied ? config.DurationMs : clock.GetElapsedMs();
        // No separate "cast attempts" counter here, unlike RunOnce()'s hardcoded rotation: the real
        // Engine decides what to cast and when internally, with no equivalent hook exposed for
        // "attempted but didn't land" bookkeeping. CastCount (landed hits) is the meaningful number.
        result.CastAttempts = recorder->GetCastCount();
        result.TotalDamage = recorder->GetTotalDamage();
        result.CastCount = recorder->GetCastCount();
        result.CritCount = recorder->GetCritCount();
        result.HitDamages = recorder->GetHitDamages();
        result.HitCrits = recorder->GetHitCrits();
        result.HitSpellIds = recorder->GetHitSpellIds();
        result.HitTimestamps = recorder->GetHitTimestamps();
        result.HitIsPet = recorder->GetHitIsPet();
        result.HitTargetIndex = recorder->GetHitTargetIndex();
        result.HitSourceEntries = recorder->GetHitSourceEntries();
        result.TargetSwitches = targetSwitches;
        result.AuraEvents = ToRunResultAuraEvents(recorder->GetAuraEvents());
        result.ManaSamples = std::move(manaSamples);
        result.PowerSamples = std::move(powerSamples);
        result.MinionSamples = std::move(minionSamples);
        result.AuraSamples = std::move(auraSamples);
        result.CastEvents = ToRunResultCastEvents(castRecorder->GetCastEvents());

        // Recorders stamp raw getMSTime(); reports count from the iteration start. An event recorded before
        // the first tick (setup, e.g. SimBot::Create()'s spell-teaching casts and talent passive auras)
        // clamps to 0.
        uint32 const startMs = clock.GetStartMs();
        auto const rebase = [startMs](uint32& timestampMs)
        {
            timestampMs = timestampMs >= startMs ? timestampMs - startMs : 0;
        };
        for (uint32& timestampMs : result.HitTimestamps)
            rebase(timestampMs);
        for (SimDaemon::RunResult::AuraEvent& e : result.AuraEvents)
            rebase(e.TimestampMs);
        for (SimDaemon::RunResult::CastEvent& e : result.CastEvents)
            rebase(e.TimestampMs);
    }

    // Health and every power type back to the class's starting value, for the bot, its pet and (with health drain
    // on or a DummyStartHealthPct set) every dummy. Run by ResetForNextIteration() and again after the pre-pull buff
    // phase, so the buff casts' mana/rage/energy costs never reach the fight.
    void RefillResources(Player* player, std::vector<Creature*> const& dummies)
    {
        player->SetFullHealth();
        player->SetPower(POWER_MANA, player->GetMaxPower(POWER_MANA));

        // The other power types back to the class's starting value: full for energy and focus, empty for rage and
        // runic power (a class lacking a type has max 0 there, so setting it is a no-op), runes ready, combo
        // points cleared. Without this a rage/runic-power spec started every iteration after the first with
        // whatever the last fight left behind.
        player->SetPower(POWER_ENERGY, player->GetMaxPower(POWER_ENERGY));
        player->SetPower(POWER_FOCUS, player->GetMaxPower(POWER_FOCUS));
        player->SetPower(POWER_RAGE, 0);
        player->SetPower(POWER_RUNIC_POWER, 0);
        // A Hero has runes too (any profile class): without this its runes stay spent across iterations
        if (!Hero::IsRunelessPlayer(player))
            for (uint8 rune = 0; rune < MAX_RUNES; ++rune)
            {
                player->SetRuneCooldown(rune, 0);
                player->SetGracePeriod(rune, 0);
            }
        player->ClearComboPoints();

        // The bot's pet: health and power full (rage/runic power empty)
        if (Pet* pet = player->GetPet())
        {
            pet->SetFullHealth();
            for (uint8 power : {POWER_MANA, POWER_FOCUS, POWER_ENERGY})
                pet->SetPower(Powers(power), pet->GetMaxPower(Powers(power)));
            pet->SetPower(POWER_RAGE, 0);
            pet->SetPower(POWER_RUNIC_POWER, 0);
            pet->ClearComboPoints();
        }

        // Dummy health drain (SimProfile.h's DummyHealthDrain): the dummy takes real damage now, so it starts every
        // iteration at full health, or at DummyStartHealthPct of it when the profile sets that. Without drain the
        // dummy never loses health, but a start percentage is still put back here: the buff phase's combat stop lets
        // the dummy regenerate to full before the pull. Neither: nothing to reset.
        if (SimDummyAI::IsHealthDrainEnabled() || SimDummyAI::HasStartHealthPct())
            for (Creature* dummy : dummies)
                SimDummyAI::ResetHealth(dummy);
    }

    // DrainInFlightEvents(): the longest the reset waits for the last fight's queued events, and its step
    constexpr uint32 DRAIN_MAX_MS = 10 * IN_MILLISECONDS;
    constexpr uint32 DRAIN_STEP_MS = 100;

    // Lands what the last fight still had queued on the actor's and its pet's event queues (WorldObject::m_Events),
    // so the reset can clear its effects. A travel-time spell launched in the fight's last ~0.5 s (Shadow Bolt,
    // Incinerate, Chaos Bolt, Soul Fire, a Molten Bolt the dummy's Molten Bolts aura fired) is a SpellEvent in
    // SPELL_STATE_DELAYED: InterruptNonMeleeSpells(false) skips delayed spells, and a triggered one is no current
    // spell at all. Left queued, it ran on the event clock into the next pre-pull buff phase, landed 100-500 ms in,
    // put the bot in combat with the dummy and ended the phase with the demon summon interrupted, so the iteration
    // ran with no pet and no self-buffs (S12 report, "sim flake"; RunBuffPhase()). The class mechanics' delayed
    // lambdas (echo damage, aura floors) sit on the same queue.
    // Only the queues tick here, not the map: the AI, auras, autorepeat and movement stand still and nothing new
    // starts. The caller interrupts the actor's casts in progress first (SpellEvent::Execute() advances a PREPARING
    // spell's cast timer); the queued next-swing spell (Heroic Strike, Maul, Cleave) is cancelled here, for the actor
    // and its pet, since it stays PREPARING until a swing that never comes and would hold the queue for the full
    // DRAIN_MAX_MS. The sim clock moves with the queues, as in SimClock::Tick(), so it never runs backward. A fight
    // that ends with nothing in flight costs at most one step (+100 ms on the clock): the last cast's finished event,
    // or the one the reset's interrupt just cancelled, is still queued until the next Update() deletes it.
    void DrainInFlightEvents(Player* player, EventRecorder* recorder)
    {
        player->InterruptSpell(CURRENT_MELEE_SPELL);
        if (Pet* pet = player->GetPet())
        {
            pet->InterruptSpell(CURRENT_MELEE_SPELL);
            pet->InterruptNonMeleeSpells(false);
        }

        auto const hasQueued = [player]()
        {
            Pet* pet = player->GetPet();
            return player->m_Events.HasEvents() || (pet && pet->m_Events.HasEvents());
        };

        uint32 const startMs = std::max(getMSTime(), uint32(GameTime::GetGameTimeMS().count()));
        size_t const hitsBefore = recorder->GetHitSpellIds().size();
        uint32 elapsedMs = 0;
        uint32 lastLandedMs = 0;
        while (elapsedMs < DRAIN_MAX_MS && hasQueued())
        {
            elapsedMs += DRAIN_STEP_MS;
            Acore::Time::SetSimClockOverride(Milliseconds(startMs + elapsedMs));
            GameTime::UpdateGameTimers();

            size_t const hitsBeforeStep = recorder->GetHitSpellIds().size();
            player->m_Events.Update(DRAIN_STEP_MS);
            // A landed missile that is still the current spell stays queued (not deletable) until the current-spell
            // pointer lets go of it, which Unit::_UpdateSpells() would do; this does it without touching one still in
            // flight (false: delayed spells are skipped). The pet's too (an Imp Firebolt).
            player->InterruptNonMeleeSpells(false);
            // Looked up again: a landing can remove the pet
            if (Pet* pet = player->GetPet())
            {
                pet->m_Events.Update(DRAIN_STEP_MS);
                pet->InterruptNonMeleeSpells(false);
            }
            if (recorder->GetHitSpellIds().size() > hitsBeforeStep)
                lastLandedMs = elapsedMs;
        }

        std::vector<uint32> const& hitSpellIds = recorder->GetHitSpellIds();
        if (hitSpellIds.size() > hitsBefore)
        {
            std::set<uint32> const landedIds(hitSpellIds.begin() + std::ptrdiff_t(hitsBefore), hitSpellIds.end());
            std::string ids;
            for (uint32 spellId : landedIds)
                ids += (ids.empty() ? "" : ", ") + std::to_string(spellId);
            LOG_INFO("server.dpssim", "mod-dpssim: iteration reset - {} hit(s) still in flight at the end of the "
                "fight landed within {} ms (spell ids [{}]); drained and cleared before the next pre-pull buff phase.",
                hitSpellIds.size() - hitsBefore, lastLandedMs, ids);
        }

        // Something that never empties (a repeating event) only costs the DRAIN_MAX_MS of queue ticks; logged once
        static bool loggedStillQueued = false;
        if (!loggedStillQueued && hasQueued())
        {
            loggedStillQueued = true;
            LOG_INFO("server.dpssim", "mod-dpssim: iteration reset - the actor's (or its pet's) event queue still "
                "holds events {} ms after the fight; they run into the next pre-pull buff phase (logged once).",
                elapsedMs);
        }
    }

    // DespawnOwnSummons(): the creatures summoned by one of `summoners`, other than a Pet
    struct OwnSummonCheck
    {
        explicit OwnSummonCheck(std::set<ObjectGuid> const& summoners) : _summoners(summoners) { }

        bool operator()(Creature* creature) const
        {
            if (!creature || !creature->IsSummon() || creature->IsPet())
                return false;
            TempSummon const* summon = creature->ToTempSummon();
            return summon && _summoners.count(summon->GetSummonerGUID()) > 0;
        }

    private:
        std::set<ObjectGuid> const& _summoners;
    };

    // Despawns every creature the actor or its pet summoned that the reset's own summon cleanup does not reach: a
    // plain TempSummon from Map/WorldObject::SummonCreature() has no summon slot and is not in m_Controlled, so
    // neither UnsummonAllTotems() nor the guardian loop sees it. Frost Mage's Frozen Orb (NPC 300001,
    // TEMPSUMMON_TIMED_DESPAWN 10 s, spell_mage.cpp SummonOrb) cast in a fight's last 10 s survived the reset, and its
    // own AI pulse (200008, cast by the mage) put the bot in combat in the next pre-pull buff phase. Matched by
    // summoner GUID, so the dummies, the heal-mode boss (Map::SummonCreature(), no summoner) and the headless allies
    // are never touched, and a Pet is skipped (the permanent pet is the reset's business). Totems and guardians
    // match too, harmlessly (the reset removes them anyway). Searched within the map's visibility range of the actor.
    void DespawnOwnSummons(Player* player)
    {
        std::set<ObjectGuid> summoners = {player->GetGUID()};
        if (Pet* pet = player->GetPet())
            summoners.insert(pet->GetGUID());

        std::list<Creature*> found;
        OwnSummonCheck check(summoners);
        Acore::CreatureListSearcher<OwnSummonCheck> searcher(player, found, check);
        Cell::VisitObjects(player, searcher, player->GetMap()->GetVisibilityRange());

        std::string entries;
        uint32 count = 0;
        for (Creature* creature : found)
        {
            TempSummon* summon = creature->ToTempSummon();
            if (!summon || !summon->IsInWorld())
                continue;
            entries += (entries.empty() ? "" : ", ") + std::to_string(creature->GetEntry());
            ++count;
            summon->UnSummon();
        }
        if (count > 0)
            LOG_INFO("server.dpssim", "mod-dpssim: iteration reset - despawned {} summon(s) of the actor left from the "
                "last fight (entries [{}]).", count, entries);
    }

    // ReturnToSpawn(): how far a dummy may have moved before the reset logs it
    constexpr float DUMMY_DRIFT_LOG_YARDS = 1.0f;

    // Puts the actor (and its pet, if the reset left one) back on the iteration's start spot and every dummy back on
    // its spawn spot (its home position, which Map::SummonCreature() sets), facing as at the spawn, with any movement
    // stopped. Without it a pack dummy that Dragon's Breath disoriented wandered off and stayed there for every later
    // iteration (the S16 Fire AoE decay), and melee started iteration 1 with a run-in from the spawn but every later
    // one already in melee. Now every pull starts from the same layout. Run after the aura removal, so a confuse or
    // fear aura's movement is already gone.
    void ReturnToSpawn(Player* player, std::vector<Creature*> const& dummies, SimBot& bot,
        Position const& startPosition)
    {
        if (player->IsAlive() && !player->IsBeingTeleported())
        {
            player->GetMotionMaster()->Clear();
            player->StopMoving();
            if (player->GetExactDist(startPosition) > 0.5f)
            {
                player->NearTeleportTo(startPosition.GetPositionX(), startPosition.GetPositionY(),
                    startPosition.GetPositionZ(), startPosition.GetOrientation());
                bot.HandleTeleportAck();
            }
            else
                player->SetFacingTo(startPosition.GetOrientation());
        }

        // The permanent pet is normally gone by now (UnsummonAllTotems() dismisses it); one still here starts at the
        // actor's side, following, as a pet the pre-pull buff phase summons does
        if (Pet* pet = player->GetPet())
        {
            if (pet->IsAlive())
            {
                pet->AttackStop();
                pet->GetMotionMaster()->Clear();
                pet->StopMoving();
                pet->NearTeleportTo(startPosition.GetPositionX(), startPosition.GetPositionY(),
                    startPosition.GetPositionZ(), startPosition.GetOrientation());
                pet->GetMotionMaster()->MoveFollow(player, PET_FOLLOW_DIST, pet->GetFollowAngle());
            }
        }

        std::string moved;
        for (size_t i = 0; i < dummies.size(); ++i)
        {
            Creature* dummy = dummies[i];
            if (!dummy || !dummy->IsInWorld())
                continue;

            Position const& spawn = dummy->GetHomePosition();
            float const drift = dummy->GetExactDist(spawn);
            dummy->GetMotionMaster()->Clear();
            dummy->StopMoving();
            if (drift > 0.1f)
                dummy->NearTeleportTo(spawn.GetPositionX(), spawn.GetPositionY(), spawn.GetPositionZ(),
                    spawn.GetOrientation());
            else
                dummy->SetFacingTo(spawn.GetOrientation());

            if (drift > DUMMY_DRIFT_LOG_YARDS)
                moved += Acore::StringFormat("{}#{} {:.1f} yd", moved.empty() ? "" : ", ", i, drift);
        }
        if (!moved.empty())
            LOG_INFO("server.dpssim", "mod-dpssim: iteration reset - dummies moved back to their spawn spot ({}).",
                moved);
    }

    // Between-iteration reset for RunPlayerbotBatch() - see that function's doc comment (SimDaemon.h)
    // for the full reasoning, especially the passive-aura carve-out and SimBot::ReestablishCombatState()'s
    // own doc comment for the real failure this also guards against (a batch's first iteration
    // landing real hits, then every iteration after it landing zero, forever). The target dummies' health is only
    // reset with health drain on or a start percentage set (otherwise its AI zeroes all damage taken, so it never
    // drops); the global
    // cooldown is left alone (RunPlayerbotIteration() starts each iteration ITERATION_GAP_MS later, by which time
    // it has long expired). `rewindRecorders` false (the mechanics sim's kill mode, between pulls of one attempt)
    // keeps what the recorders hold: the attempt's damage counts every pull.
    void ResetForNextIteration(Player* player, std::vector<Creature*> const& dummies, SimBot& bot,
        EventRecorder* recorder, CastRecorder* castRecorder, Position const& startPosition,
        bool rewindRecorders = true)
    {
        // First, land what the last fight still had in flight (see DrainInFlightEvents()), so its hits and procs are
        // cleared below with everything else. Before the death check: a landing that kills the actor is resurrected.
        player->InterruptNonMeleeSpells(false);
        DrainInFlightEvents(player, recorder);
        // Then the actor's free-standing summons (a Frozen Orb), which keep acting on their own AI; after the drain,
        // since a drained effect can summon too
        DespawnOwnSummons(player);

        // The actor can die (a rotation that hurts itself, e.g. Shadow Word: Death backlash).
        // RunPlayerbotIteration() ends the iteration the moment it does, before the AI's auto release can repop it,
        // so it is normally still a corpse in place here. The safety net: if a release teleport did start, the sim
        // bot (in no PlayerbotHolder) would never acknowledge it, IsBeingTeleported() would stay true and
        // PlayerbotAI::UpdateAI() would return early for the rest of the batch - so acknowledge it and drop the
        // corpse before resurrecting. RefillResources() below brings health and mana back to full.
        // A dead player also loses its permanent pet (warlock/hunter...); only the pre-pull buff phase brings it
        // back, so a pet class that died runs the next iteration petless unless that phase summons it.
        bool const releaseTeleportStarted = player->IsBeingTeleported();
        if (releaseTeleportStarted)
        {
            LOG_WARN("server.dpssim", "mod-dpssim: the actor was mid-teleport at the iteration reset - the death "
                "check in RunPlayerbotIteration() failed to stop the auto release in time; acknowledging it.");
            bot.HandleTeleportAck();
        }
        if (!player->IsAlive())
        {
            // false: no ghost/aura rows - the actor has no characters row (SimActor.cpp, zero SQL)
            if (player->GetCorpse())
                player->SpawnCorpseBones(false);
            player->ResurrectPlayer(1.0f);
        }
        if (releaseTeleportStarted)
        {
            // Back from the graveyard to where the iteration started
            player->NearTeleportTo(startPosition.GetPositionX(), startPosition.GetPositionY(),
                startPosition.GetPositionZ(), startPosition.GetOrientation());
            bot.HandleTeleportAck();
        }

        // Nothing the last fight left running reaches the next one: a cast in progress, totems, ground effects
        // (DynamicObjects; a Lightwell is a totem) and temporary guardians (Wild Imps, Treants...). The permanent
        // pet is reset below if it is still there - but UnsummonAllTotems() walks every summon slot from
        // SUMMON_SLOT_PET (0) on (Unit.cpp), and a Pet is a TempSummon, so it dismisses the warlock demon and the
        // hunter pet too: every iteration's pre-pull buff phase summons the demon again, and EnsurePet() tames the
        // hunter pet again ("the hunter pet is gone at the start of the iteration").
        player->InterruptNonMeleeSpells(false);
        player->UnsummonAllTotems();
        player->RemoveAllDynObjects();
        std::vector<TempSummon*> guardians;
        for (Unit* unit : player->m_Controlled)
            if (unit && unit->IsGuardian() && !unit->IsPet())
                guardians.push_back(unit->ToTempSummon());
        for (TempSummon* guardian : guardians)
            if (guardian)
                guardian->UnSummon();

        // Every aura the fight put on, and nothing the character is: non-passive auras, plus passive-flagged ones with
        // a duration. A timed passive is a spell's delay holder, never a talent or an item's equip aura (those are
        // permanent), and it would fire into the next iteration: Thunderstruck's echo holder (200066,
        // SPELL_ATTR0_PASSIVE, 3 s PERIODIC_TRIGGER_SPELL of Thunder Clap Echo 200065) applied in the last 3 s of a
        // fight survived the reset, ticked during the next pre-pull buff phase and put the bot in combat there ("ended
        // early ... last cast spell 200065"). Removing an aura does not run its periodic trigger, so nothing it holds
        // goes off.
        auto removeNonPassive = [](AuraApplication const* aurApp)
        {
            Aura const* aura = aurApp->GetBase();
            SpellInfo const* info = aura->GetSpellInfo();
            return !info || !info->IsPassive() || !aura->IsPermanent();
        };
        player->RemoveAppliedAuras(removeNonPassive);
        for (Creature* dummy : dummies)
            dummy->RemoveAppliedAuras(removeNonPassive);
        // A state aura the character keeps while it holds its gear, which only the equip / login / talent hooks put
        // back: Titan's Grip's visible penalty 204651 (a non-passive permanent aura) would otherwise be gone from the
        // second iteration on. No-op for every other actor.
        Warrior::UpdateTitansGripPenalty(player);

        // Not resetting cooldowns here - RunPlayerbotIteration() itself now does that
        // unconditionally at the start of every call, including this one.

        // The bot's pet (warlock/hunter/DK/mage elemental...): same fresh start as the bot - cooldowns and spell
        // school lockouts gone, non-passive auras off (health and power are refilled by RefillResources() below).
        if (Pet* pet = player->GetPet())
        {
            pet->GetSpellHistory()->ResetAllCooldowns();
            pet->GetSpellHistory()->ResetSchoolLockouts();
            pet->RemoveAppliedAuras(removeNonPassive);
        }

        // After the aura removal above, so a disorient/fear's movement is gone before anyone is moved
        ReturnToSpawn(player, dummies, bot, startPosition);

        RefillResources(player, dummies);

        bot.ReestablishCombatState(dummies);

        if (rewindRecorders)
        {
            recorder->Reset();
            castRecorder->Reset();
        }
    }

    // ---- Heal mode (the heal branch of RunPlayerbotBatch(); plan .agents/plans/healing-sim/healing-sim.PLAN.md) ----

    // One heal-mode iteration, the counterpart of RunPlayerbotIteration(): the same pre-pull buff phase and sim clock
    // rules, then the pull (SimHealScenario::Pull()) and a tick loop in which the scenario's drivers damage the group
    // and the healer's bot heals it. Assumes the recorders are rewound (ResetForNextIteration() does that between
    // iterations; the first iteration has nothing recorded yet) and the allies reset (SimHealScenario::ResetAllies()).
    void RunHealIteration(SimDaemon::RunConfig const& config, Player* player, Map* map, SimBot& bot,
        SimHealScenario& scenario, EventRecorder* recorder, CastRecorder* castRecorder, HealRecorder* healRecorder,
        SimDaemon::RunResult& result)
    {
        auto const wallStart = std::chrono::steady_clock::now();
        Creature* boss = scenario.GetBoss();
        std::vector<Creature*> const bossList = {boss};

        // Same start-of-iteration housekeeping as RunPlayerbotIteration()
        player->GetSpellHistory()->ResetAllCooldowns();
        if (!bot.EnsurePet())
            LOG_ERROR("server.dpssim", "mod-dpssim: the hunter pet could not be restored for this iteration - it runs "
                "without one.");
        for (auto const& [spellId, aura] : player->GetOwnedAuras())
            aura->ResetProcCooldown();

        uint32 const nowMs = std::max(getMSTime(), uint32(GameTime::GetGameTimeMS().count()));
        uint32 const measuredStartMs = nowMs + ITERATION_GAP_MS;

        // The buff phase needs the whole group out of combat: a buff on an ally that is in combat pulls the healer into
        // combat (Spell::DoSpellHitOnUnit's assist rule) and ends the phase early. Afterwards the healer buffed the
        // group as it would in game; the recorders are rewound, its spending refilled and the pull engages everyone.
        if (config.PrePullBuffMs > 0)
        {
            scenario.EndCombat();
            uint32 const buffMs = std::min(config.PrePullBuffMs, ITERATION_GAP_MS);
            RunBuffPhase(config, buffMs, measuredStartMs, player, map, bot, castRecorder);
            recorder->Reset();
            castRecorder->Reset();
            healRecorder->Reset();
            recorder->RecordAurasPresent(player);
            recorder->RecordAurasPresent(boss);
            RefillResources(player, bossList);
            bot.ReestablishCombatState(bossList);
        }
        else
            healRecorder->Reset();

        // The auras on the group at the pull, with or without a buff phase, so uptime counts from the pull
        for (Player* member : scenario.GetMembers())
            healRecorder->RecordAurasPresent(member);

        scenario.Pull();
        LogAurasAtPull(player);

        // A scripted healer (tests): its AI must not act in the first Tick(), before the hook has run once
        if (config.HealStepHook)
            bot.SilenceAI();

        // Once per process: whether the bot's heal-target value can see the whole group (plan section 7, R2)
        static bool loggedVisibility = false;
        if (!loggedVisibility)
        {
            loggedVisibility = true;
            bot.LogHealTargetVisibility(scenario.GetMembers());
        }

        SimClock clock(config.StepMs, measuredStartMs);
        uint32 lastManaSampleMs = 0;
        bool sampledManaOnce = false;
        std::vector<SimDaemon::RunResult::ManaSample> manaSamples;
        auto const noteActorDeath = [&](uint32 atMs)
        {
            result.ActorDied = true;
            result.ActorDiedAtMs = atMs;
            // Whatever found the death, the healer's slot is in Deaths
            scenario.RecordDeath(scenario.GetSelfIndex());
            LOG_WARN("server.dpssim", "mod-dpssim: the healer DIED {} ms into the iteration - iteration ended, its "
                "healing counts the full {} ms.", atMs, config.DurationMs);
        };
        // The "SimActor in-combat sheet" line: the healer's power stats over the measured fight (SimActor.h)
        SimActor::InCombatSheet inCombatSheet;

        while (clock.GetElapsedMs() < config.DurationMs)
        {
            clock.Tick(map);

            // The existing actor-death rule (RunPlayerbotIteration()): check after every Tick, before the AI's auto
            // release can run, and once more after the drivers, which can kill the healer when it is a drain target
            if (!player->IsAlive())
            {
                noteActorDeath(clock.GetElapsedMs());
                break;
            }

            scenario.Step(clock.GetElapsedMs());
            if (!player->IsAlive())
            {
                noteActorDeath(clock.GetElapsedMs());
                break;
            }

            // InfiniteMana: the healer starts every step with a full pool, so a cast is never refused for mana and
            // the mana samples stay near 100% (a pure-throughput run, plan D8)
            if (config.InfiniteMana)
                player->SetPower(POWER_MANA, player->GetMaxPower(POWER_MANA));

            if (config.HealStepHook)
            {
                bot.SilenceAI();
                config.HealStepHook(clock.GetElapsedMs(), player, scenario.GetMembers());
            }
            else
                bot.UpdateAI(config.StepMs);
            MaybeSampleMana(player, clock.GetElapsedMs(), lastManaSampleMs, sampledManaOnce, manaSamples);
            inCombatSheet.Sample(player, config.StepMs);

            if (config.RealTimePaced)
                std::this_thread::sleep_for(std::chrono::milliseconds(config.StepMs));
        }

        if (!result.ActorDied && !player->IsAlive())
            noteActorDeath(config.DurationMs);
        inCombatSheet.LogAndReset(player->GetName());

        result.Success = true;
        result.HealMode = true;
        result.ElapsedMs = result.ActorDied ? config.DurationMs : clock.GetElapsedMs();

        // The healer's damage to the boss (secondary), by the same recorder the DPS sim uses
        result.CastAttempts = recorder->GetCastCount();
        result.TotalDamage = recorder->GetTotalDamage();
        result.CastCount = recorder->GetCastCount();
        result.CritCount = recorder->GetCritCount();
        result.HitDamages = recorder->GetHitDamages();
        result.HitCrits = recorder->GetHitCrits();
        result.HitSpellIds = recorder->GetHitSpellIds();
        result.HitTimestamps = recorder->GetHitTimestamps();
        result.HitIsPet = recorder->GetHitIsPet();
        result.HitTargetIndex = recorder->GetHitTargetIndex();
        result.HitSourceEntries = recorder->GetHitSourceEntries();
        result.AuraEvents = ToRunResultAuraEvents(recorder->GetAuraEvents());
        result.ManaSamples = std::move(manaSamples);
        result.CastEvents = ToRunResultCastEvents(castRecorder->GetCastEvents());

        result.HealTargetInfo = scenario.GetTargetInfo();
        result.HealEvents = healRecorder->GetHealEvents();
        result.AbsorbEvents = healRecorder->GetAbsorbEvents();
        result.DamageTakenEvents = healRecorder->GetDamageEvents();
        result.GroupAuraEvents = healRecorder->GetAuraEvents();
        result.HealthSamples = scenario.GetHealthSamples();
        result.Deaths = scenario.GetDeaths();
        result.Resurrections = scenario.GetResurrections();
        result.PinHits = scenario.GetPinHits();
        result.PinRaises = scenario.GetPinRaises();
        result.DrainHits = scenario.GetDrainHits();
        result.DriverCastFailures = scenario.GetCastFailures();
        result.TargetPinHits = scenario.GetTargetPinHits();
        result.TargetPinRaises = scenario.GetTargetPinRaises();

        // Recorders stamp raw getMSTime(); reports count from the iteration start, and events before it clamp to 0
        uint32 const startMs = clock.GetStartMs();
        auto const rebase = [startMs](uint32& timestampMs)
        {
            timestampMs = timestampMs >= startMs ? timestampMs - startMs : 0;
        };
        for (uint32& timestampMs : result.HitTimestamps)
            rebase(timestampMs);
        for (SimDaemon::RunResult::AuraEvent& e : result.AuraEvents)
            rebase(e.TimestampMs);
        for (SimDaemon::RunResult::CastEvent& e : result.CastEvents)
            rebase(e.TimestampMs);
        for (SimHeal::HealEvent& e : result.HealEvents)
            rebase(e.TimestampMs);
        for (SimHeal::AbsorbEvent& e : result.AbsorbEvents)
            rebase(e.TimestampMs);
        for (SimHeal::DamageEvent& e : result.DamageTakenEvents)
            rebase(e.TimestampMs);
        for (SimHeal::GroupAuraEvent& e : result.GroupAuraEvents)
            rebase(e.TimestampMs);
        for (SimHeal::HealthSample& e : result.HealthSamples)
            rebase(e.TimestampMs);
        for (SimHeal::LifeEvent& e : result.Deaths)
            rebase(e.TimestampMs);
        for (SimHeal::LifeEvent& e : result.Resurrections)
            rebase(e.TimestampMs);

        result.WallClockMs = uint32(std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now() - wallStart).count());
    }

    // One summary line per iteration plus a per-spell and a per-target line: HPS (effective healing plus absorbs, over
    // the full duration), effective, overheal, absorbs, deaths, the top 5 spells and the healing each target received.
    // HS1 is validated from these lines; HS2 writes the JSON report.
    void LogHealSummary(SimDaemon::RunResult const& result, uint32 iteration, uint32 iterations)
    {
        struct SpellTotals
        {
            uint64 Effective = 0;
            uint64 Overheal = 0;
            uint64 Absorbed = 0;
            uint32 Events = 0;
        };
        std::map<uint32, SpellTotals> spells;
        std::vector<uint64> received(result.HealTargetInfo.size(), 0);
        uint64 effective = 0, overheal = 0, absorbs = 0, raw = 0;
        for (SimHeal::HealEvent const& e : result.HealEvents)
        {
            effective += e.Effective;
            overheal += e.Overheal;
            raw += e.Raw;
            SpellTotals& totals = spells[e.SpellId];
            totals.Effective += e.Effective;
            totals.Overheal += e.Overheal;
            ++totals.Events;
            if (e.TargetIndex < received.size())
                received[e.TargetIndex] += e.Effective;
        }
        for (SimHeal::AbsorbEvent const& e : result.AbsorbEvents)
        {
            absorbs += e.Amount;
            SpellTotals& totals = spells[e.SpellId];
            totals.Absorbed += e.Amount;
            ++totals.Events;
            if (e.TargetIndex < received.size())
                received[e.TargetIndex] += e.Amount;
        }

        double const seconds = double(result.ElapsedMs) / 1000.0;
        double const hps = seconds > 0.0 ? double(effective + absorbs) / seconds : 0.0;
        double const overhealPct = raw > 0 ? 100.0 * double(overheal) / double(raw) : 0.0;

        uint32 oomAtMs = 0;
        for (SimDaemon::RunResult::ManaSample const& sample : result.ManaSamples)
            if (sample.ManaPct < 5.0f)
            {
                oomAtMs = std::max(sample.TimestampMs, 1u);
                break;
            }
        float const endMana = result.ManaSamples.empty() ? 0.0f : result.ManaSamples.back().ManaPct;

        std::string deaths;
        for (SimHeal::LifeEvent const& e : result.Deaths)
            deaths += Acore::StringFormat("{}#{}@{}ms", deaths.empty() ? "" : ", ", uint32(e.TargetIndex),
                e.TimestampMs);

        LOG_INFO("server.dpssim", "mod-dpssim:   heal iteration {}/{} - {} ms ({} wall ms): HPS {:.1f}, effective {}, "
            "overheal {} ({:.1f}%), absorbs {}, {} heal event(s), {} deaths [{}], {} resurrection(s), healer "
            "died: {}, OOM at {} ms, end mana {:.0f}%, {} damage to the boss.", iteration, iterations, result.ElapsedMs,
            result.WallClockMs, hps, effective, overheal, overhealPct, absorbs, result.HealEvents.size(),
            result.Deaths.size(), deaths, result.Resurrections.size(), result.ActorDied ? "yes" : "no", oomAtMs,
            endMana, result.TotalDamage);

        std::vector<std::pair<uint32, SpellTotals>> sorted(spells.begin(), spells.end());
        std::stable_sort(sorted.begin(), sorted.end(), [](auto const& a, auto const& b)
        {
            return a.second.Effective + a.second.Absorbed > b.second.Effective + b.second.Absorbed;
        });
        std::string top;
        for (size_t i = 0; i < sorted.size() && i < 5; ++i)
        {
            SpellInfo const* info = sSpellMgr->GetSpellInfo(sorted[i].first);
            top += Acore::StringFormat("{}{} ({}): {} eff + {} abs, {} over", top.empty() ? "" : "; ",
                info ? info->SpellName[0] : "melee", sorted[i].first, sorted[i].second.Effective,
                sorted[i].second.Absorbed, sorted[i].second.Overheal);
        }
        LOG_INFO("server.dpssim", "mod-dpssim:     top spells: {}", top.empty() ? std::string("none") : top);

        // Every spell with its event count (hits and ticks), and the auras the healer put on the group: the evidence
        // that a Prayer of Mending jumps, a Renew ticks or a shield was applied and consumed
        std::string all;
        for (auto const& [spellId, totals] : sorted)
        {
            SpellInfo const* info = sSpellMgr->GetSpellInfo(spellId);
            all += Acore::StringFormat("{}{} ({}) x{}", all.empty() ? "" : "; ", info ? info->SpellName[0] : "melee",
                spellId, totals.Events);
        }
        LOG_INFO("server.dpssim", "mod-dpssim:     all healing spells (events): {}",
            all.empty() ? std::string("none") : all);

        std::map<uint32, uint32> applied;
        for (SimHeal::GroupAuraEvent const& e : result.GroupAuraEvents)
            if (e.Applied && e.ByHealer)
                ++applied[e.SpellId];
        std::string auras;
        for (auto const& [spellId, count] : applied)
        {
            SpellInfo const* info = sSpellMgr->GetSpellInfo(spellId);
            auras += Acore::StringFormat("{}{} ({}) x{}", auras.empty() ? "" : "; ", info ? info->SpellName[0] : "?",
                spellId, count);
        }
        LOG_INFO("server.dpssim", "mod-dpssim:     auras the healer applied to the group: {}",
            auras.empty() ? std::string("none") : auras);

        // The first two shields of every shield spell: when the aura went on and when it first took damage (the evidence
        // that a shield is used up by the next hit, whatever else is healed)
        std::string shields;
        std::map<uint32, uint32> shieldsPerSpell;
        for (SimHeal::AbsorbEvent const& absorb : result.AbsorbEvents)
        {
            if (shieldsPerSpell[absorb.SpellId] >= 2)
                continue;

            SimHeal::GroupAuraEvent const* applied = nullptr;
            for (SimHeal::GroupAuraEvent const& e : result.GroupAuraEvents)
                if (e.Applied && e.TargetIndex == absorb.TargetIndex && e.SpellId == absorb.SpellId &&
                    e.TimestampMs <= absorb.TimestampMs)
                    applied = &e;
            if (!applied)
                continue;

            ++shieldsPerSpell[absorb.SpellId];
            shields += Acore::StringFormat("{}spell {} on #{}: applied {} ms, absorbed {} at {} ms", shields.empty() ?
                "" : "; ", absorb.SpellId, uint32(absorb.TargetIndex), applied->TimestampMs, absorb.Amount,
                absorb.TimestampMs);
        }
        if (!shields.empty())
            LOG_INFO("server.dpssim", "mod-dpssim:     first shields: {}", shields);

        std::string perTarget;
        for (size_t i = 0; i < received.size(); ++i)
            perTarget += Acore::StringFormat("{}#{} {} {}: {}", i == 0 ? "" : "; ", i,
                SimHeal::RoleName(result.HealTargetInfo[i].Spec.TargetRole),
                SimHeal::ModeText(result.HealTargetInfo[i].Spec), received[i]);
        LOG_INFO("server.dpssim", "mod-dpssim:     healing received per target: {}", perTarget);

        // The boss's damage and each target's health range: the evidence for the known-value and pin-hold checks
        struct TargetDamage
        {
            uint32 Hits = 0;
            uint32 PinHits = 0;
            uint64 Requested = 0;
            uint64 Raw = 0;
            uint64 Absorbed = 0;
            uint32 MinHit = 0;
            uint32 MaxHit = 0;
            uint32 MinHealth = 0xFFFFFFFF;
            uint32 MaxHealth = 0;
        };
        std::vector<TargetDamage> damage(result.HealTargetInfo.size());
        for (SimHeal::DamageEvent const& e : result.DamageTakenEvents)
        {
            if (e.TargetIndex >= damage.size())
                continue;
            TargetDamage& d = damage[e.TargetIndex];
            d.MinHit = d.Hits == 0 ? e.Raw : std::min(d.MinHit, e.Raw);
            d.MaxHit = std::max(d.MaxHit, e.Raw);
            ++d.Hits;
            d.PinHits += e.Pin ? 1 : 0;
            d.Requested += e.Requested;
            d.Raw += e.Raw;
            d.Absorbed += e.Absorbed;
        }
        for (SimHeal::HealthSample const& e : result.HealthSamples)
            if (e.TargetIndex < damage.size())
            {
                damage[e.TargetIndex].MinHealth = std::min(damage[e.TargetIndex].MinHealth, e.Health);
                damage[e.TargetIndex].MaxHealth = std::max(damage[e.TargetIndex].MaxHealth, e.Health);
            }
        std::string damageText;
        for (size_t i = 0; i < damage.size(); ++i)
            damageText += Acore::StringFormat("{}#{} max {}: {} hit(s) ({} pin) requested {} raw {} (each {}-{}) "
                "absorbed {}, health {}-{}", i == 0 ? "" : "; ", i, result.HealTargetInfo[i].MaxHealth, damage[i].Hits,
                damage[i].PinHits, damage[i].Requested, damage[i].Raw, damage[i].MinHit, damage[i].MaxHit,
                damage[i].Absorbed, damage[i].MinHealth == 0xFFFFFFFF ? 0 : damage[i].MinHealth, damage[i].MaxHealth);
        LOG_INFO("server.dpssim", "mod-dpssim:     damage taken per target: {}", damageText);

        LOG_INFO("server.dpssim", "mod-dpssim:     drivers - {} pin hit(s), {} pin raise(s) by SetHealth, {} drain "
            "hit(s), {} failed cast(s); {} damage event(s).", result.PinHits, result.PinRaises, result.DrainHits,
            result.DriverCastFailures, result.DamageTakenEvents.size());
    }

    // RunPlayerbotBatch()'s heal branch: one healer bot, one group and boss for every iteration (the group persists),
    // the per-iteration reset of the healer (ResetForNextIteration(), exactly as in a DPS batch) and of the allies
    bool RunHealBatch(SimDaemon::RunConfig const& config, uint32 iterations,
        std::vector<SimDaemon::RunResult>& results)
    {
        // A dead ally releases its spirit after 6 minutes (SimHeal::MAX_HEAL_DURATION_MS)
        if (config.DurationMs > SimHeal::MAX_HEAL_DURATION_MS)
        {
            LOG_ERROR("server.dpssim", "mod-dpssim: SimDaemon::RunHealBatch() - a heal run of {} ms is over the {} ms "
                "limit (a dead ally would release its spirit and leave its slot) - aborting.", config.DurationMs,
                SimHeal::MAX_HEAL_DURATION_MS);
            return false;
        }

        SimActor actor;
        SimActor::Config actorConfig;
        actorConfig.Name = "SimBot";
        actorConfig.Race = config.ActorRace;
        actorConfig.Class = config.ActorClass;
        actorConfig.HeroProfileClass = config.HeroProfile ? config.ActorClass : 0;
        actorConfig.Gender = GENDER_MALE;
        actorConfig.Level = uint8(config.ActorLevel);
        actorConfig.SpellPower = config.SpellPower;
        actorConfig.GearItemIds = config.GearItemIds;
        actorConfig.CombatRatings = config.CombatRatings;
        actorConfig.Stats = config.Stats;
        actorConfig.AttackPower = config.AttackPower;
        if (!actor.Create(actorConfig))
        {
            LOG_ERROR("server.dpssim", "mod-dpssim: SimDaemon::RunHealBatch() - SimActor::Create() failed - aborting.");
            return false;
        }

        Player* player = actor.GetPlayer();
        Map* map = player->GetMap();

        // The group exists before the bot does, as it does for a live healer: strategy resolution sees a grouped bot
        SimHealScenario scenario;
        SimHealScenario::Setup setup;
        setup.GroupSize = config.HealGroupSize;
        setup.Targets = config.HealTargets;
        setup.AllyMaxHealthTank = config.AllyMaxHealthTank;
        setup.AllyMaxHealthDps = config.AllyMaxHealthDps;
        setup.PinMaxHealth = config.PinMaxHealth;
        setup.AllyTankTalents = config.AllyTankTalents;
        setup.SpreadYards = config.AllySpreadYards;
        setup.DrainPulseMs = config.DrainPulseMs;
        setup.DrainNoise = config.DrainNoise;
        if (!scenario.Create(player, setup))
        {
            LOG_ERROR("server.dpssim", "mod-dpssim: SimDaemon::RunHealBatch() - building the group failed - aborting.");
            return false;
        }

        Creature* boss = scenario.GetBoss();
        std::vector<Creature*> const bossList = {boss};

        // The healer's damage goes through the existing recorder, pointed at the boss. The cast log's target index is
        // the group member the cast was aimed at.
        EventRecorder* recorder = new EventRecorder(player->GetGUID(), {boss->GetGUID()});
        CastRecorder* castRecorder = new CastRecorder(player->GetGUID(), scenario.GetMemberGuids());
        HealRecorder* healRecorder = new HealRecorder(player->GetGUID(), scenario.GetMemberGuids());
        scenario.SetRecorder(healRecorder);

        SimBot bot;
        bot.SetEnchants(config.Enchants);
        if (!bot.Create(player, bossList, config.PlayerbotTalents, config.PlayerbotGlyphs, config.PetCreatureEntry))
        {
            LOG_ERROR("server.dpssim", "mod-dpssim: SimDaemon::RunHealBatch() - SimBot::Create() failed - aborting.");
            return false;
        }

        bot.ResolveGroupMaster();
        // After the bot spent its talents (stamina talents move max health): the healer's own pinned slot
        scenario.PinHealerMaxHealth();

        // The role table, now that the healer's talents are spent: its own row reads its real spec tab
        scenario.LogRoles();

        Position const startPosition = player->GetPosition();

        for (uint32 i = 0; i < iterations; ++i)
        {
            if (i > 0)
            {
                ResetForNextIteration(player, bossList, bot, recorder, castRecorder, startPosition);
                scenario.ResetAllies();
                healRecorder->Reset();
            }

            SimDaemon::RunResult result;
            RunHealIteration(config, player, map, bot, scenario, recorder, castRecorder, healRecorder, result);
            LogHealSummary(result, i + 1, iterations);

            results.push_back(std::move(result));
        }

        return true;
    }

    // ---- Tank mode (the tank branch of RunPlayerbotBatch(); plan .agents/plans/tank-sim/tank-sim.PLAN.md) ----

    // What the dummies are told at the pull: the boss range for a 1-target run, the pack range for each dummy of 2+
    SimTankDummy::Settings MakeTankSettings(SimDaemon::RunConfig const& config)
    {
        SimTankDummy::Settings settings;
        settings.Hit = config.TargetCount > 1 ? config.TankPackHit : config.TankHit;
        settings.SwingMs = config.TankSwingMs;
        settings.Crit = config.TankDummyCrit;
        return settings;
    }

    // One health / class power sample of the actor
    SimTank::Sample SampleTankActor(Player* actor, uint32 nowMs)
    {
        SimTank::Sample sample;
        sample.TimestampMs = nowMs;
        sample.Health = actor->GetHealth();
        sample.MaxHealth = actor->GetMaxHealth();
        // A Hero tank samples its profile class's power (rage for a warrior profile), as MaybeSamplePower() does
        Powers const type = PlayerbotAI::BotPowerType(actor);
        sample.PowerType = uint8(type);
        sample.Power = actor->GetPower(type);
        sample.MaxPower = actor->GetMaxPower(type);
        if (Aura const* bulwark = actor->GetAura(SimTank::SPELL_BULWARK))
            sample.BulwarkStacks = bulwark->GetStackAmount();
        for (AuraEffect const* absorb : actor->GetAuraEffectsByType(SPELL_AURA_SCHOOL_ABSORB))
            sample.AbsorbRemaining += uint32(std::max(absorb->GetAmount(), 0));
        return sample;
    }

    // The actor's character sheet, from the core's own getters (taken at the pull and again after the first second)
    SimTank::ActorInfo DescribeTankActor(Player* actor, Creature* primary, float primaryExpectedCrit)
    {
        SimTank::ActorInfo info;
        info.Level = actor->GetLevel();
        info.Health = actor->GetMaxHealth();
        info.Armor = actor->GetArmor();
        info.DefenseSkill = actor->GetDefenseSkillValue(primary);
        info.MaxSkillForLevel = actor->GetMaxSkillValueForLevel();
        info.Dodge = actor->GetUnitDodgeChance();
        info.Parry = actor->GetUnitParryChance();
        info.Block = actor->GetUnitBlockChance();
        info.BlockValue = actor->GetShieldBlockValue();
        info.CritImmune = primaryExpectedCrit <= 0.0f;
        return info;
    }

    // One tank-mode iteration, the counterpart of RunPlayerbotIteration(): the same housekeeping, pre-pull buff phase
    // and sim clock rules, then the pull (the dummies attack the actor) and a tick loop in which the dummies swing, the
    // bot tanks, and in the dps scenario the actor's health is refilled after every step. Assumes the recorders are
    // rewound (ResetForNextIteration() does that between iterations; the first iteration has nothing recorded yet).
    void RunTankIteration(SimDaemon::RunConfig const& config, Player* player, std::vector<Creature*> const& dummies,
        Map* map, SimBot& bot, EventRecorder* recorder, CastRecorder* castRecorder, HealRecorder* healRecorder,
        DamageTakenRecorder* damageRecorder, SimDaemon::RunResult& result)
    {
        auto const wallStart = std::chrono::steady_clock::now();

        // Same start-of-iteration housekeeping as RunPlayerbotIteration()
        player->GetSpellHistory()->ResetAllCooldowns();
        if (!bot.EnsurePet())
            LOG_ERROR("server.dpssim", "mod-dpssim: the hunter pet could not be restored for this iteration - it runs "
                "without one.");
        for (auto const& [spellId, aura] : player->GetOwnedAuras())
            aura->ResetProcCooldown();

        // The dummies hit the armor, so gear wears down: free repairs, so a long batch never runs on broken gear
        player->DurabilityRepairAll(false, 0.0f, false);

        // The dummies stay idle until the pull (plan R5): the pre-pull buff phase runs its full length untouched
        SimTankDummy::EndFight(dummies);

        uint32 const nowMs = std::max(getMSTime(), uint32(GameTime::GetGameTimeMS().count()));
        uint32 const measuredStartMs = nowMs + ITERATION_GAP_MS;

        if (config.PrePullBuffMs > 0)
        {
            uint32 const buffMs = std::min(config.PrePullBuffMs, ITERATION_GAP_MS);
            RunBuffPhase(config, buffMs, measuredStartMs, player, map, bot, castRecorder);
            recorder->Reset();
            castRecorder->Reset();
            healRecorder->Reset();
            damageRecorder->Reset();
            recorder->RecordAurasPresent(player);
            for (Creature* dummy : dummies)
                recorder->RecordAurasPresent(dummy);
            RefillResources(player, dummies);
            bot.ReestablishCombatState(dummies);
        }
        else
        {
            healRecorder->Reset();
            damageRecorder->Reset();
        }

        // The tank dummies take real damage (SimTankDummyAI::DamageTaken). Without health drain they start the pull and
        // every step at full health; with it they drain over the iteration as a DPS run's dummy does (RefillResources()
        // fills them between iterations).
        bool const refillDummies = !SimDummyAI::IsHealthDrainEnabled();
        auto const refillDummyHealth = [&]()
        {
            if (refillDummies)
                for (Creature* dummy : dummies)
                    dummy->SetFullHealth();
        };
        refillDummyHealth();

        // The pull: the dummies attack the actor and start their swing timers; the damage is solved first (plan R2)
        SimTankDummy::Settings const settings = MakeTankSettings(config);
        result.TankDummies = SimTankDummy::BeginFight(dummies, player, settings);
        result.TankActorAtPull = DescribeTankActor(player, dummies.front(), result.TankDummies.front().ExpectedCritPct);
        // Replaced after the first second (stance and buffs up); the pull's stays in TankActorAtPull
        result.TankActor = result.TankActorAtPull;
        result.TankMode = true;
        result.TankScenario = config.TankScenario;

        // Known-value runs: debuffs on every dummy from the pull (the solver above ran undebuffed)
        for (uint32 spellId : config.TankPullAuras)
            for (Creature* dummy : dummies)
                player->CastSpell(dummy, spellId, true);
        if (!config.TankPullAuras.empty())
        {
            Creature* first = dummies.front();
            // The attack time with the haste aura in it (what the swing timer resets to), not the unhasted base
            LOG_INFO("server.dpssim", "mod-dpssim:   pull auras cast on the dummies; dummy #0 now: attack time {} ms, "
                "attack power {:.0f}, damage fields {:.1f}-{:.1f}.",
                uint32(std::lround(first->GetAttackTime(BASE_ATTACK) * first->m_modAttackSpeedPct[BASE_ATTACK])),
                first->GetTotalAttackPowerValue(BASE_ATTACK), first->GetFloatValue(UNIT_FIELD_MINDAMAGE),
                first->GetFloatValue(UNIT_FIELD_MAXDAMAGE));
        }

        LogAurasAtPull(player);
        LOG_INFO("server.dpssim", "mod-dpssim: iteration pull - dummy armor {}, maxHealth {}.",
            dummies.front()->GetArmor(), dummies.front()->GetMaxHealth());
        WarnStrayUnitsOnce(player, dummies);

        {
            // The actor's damage-taken multiplier on a physical melee hit (Defensive Stance, talents), the reason a
            // recorded pre-armor value sits below the solved range; measured on a large hit through the core's function
            LOG_INFO("server.dpssim", "mod-dpssim:   actor's damage-taken multiplier on a physical melee hit at the "
                "pull: {:.4f}.", float(player->MeleeDamageBonusTaken(dummies.front(), 1000000, BASE_ATTACK, nullptr,
                SPELL_SCHOOL_MASK_NORMAL)) / 1000000.0f);
            SimTank::ActorInfo const& a = result.TankActorAtPull;
            std::string layout;
            for (size_t i = 0; i < dummies.size(); ++i)
                layout += Acore::StringFormat("{}#{} {:.1f} yd{}{}", i == 0 ? "" : ", ", i,
                    player->GetExactDist(dummies[i]),
                    player->IsWithinMeleeRange(dummies[i]) ? "" : " OUT OF MELEE RANGE",
                    player->HasInArc(M_PI, dummies[i]) ? "" : " OUTSIDE THE FRONT ARC");
            LOG_INFO("server.dpssim", "mod-dpssim:   tank pull - scenario {}, {} dummy(ies): {}; attackers on the "
                "actor: {} (bot's \"my attacker count\": {}).", SimTank::ScenarioName(config.TankScenario),
                dummies.size(), layout, player->getAttackers().size(), bot.GetMyAttackerCount());
            LOG_INFO("server.dpssim", "mod-dpssim:   actor level {}, {} health, armor {}, defense {} (max for level vs "
                "the primary {}; AlwaysMaxSkillForLevel {}), dodge {:.2f}% parry {:.2f}% block {:.2f}% (value {}), "
                "primary expected crit chance {:.2f}%{}.", a.Level, a.Health, a.Armor, a.DefenseSkill,
                a.MaxSkillForLevel, sConfigMgr->GetOption<bool>("AlwaysMaxSkillForLevel", false) ? "on" : "off",
                a.Dodge, a.Parry, a.Block, a.BlockValue, result.TankDummies.front().ExpectedCritPct,
                a.CritImmune ? " (CRIT IMMUNE)" : "");
            SimTank::DummyInfo const& d = result.TankDummies.front();
            LOG_INFO("server.dpssim", "mod-dpssim:   dummy damage solver - asked {}, swing {} ms, weapon damage "
                "{:.2f}-{:.2f}, attack power {:.0f}, DamageModifier {:.2f}, base pct {:.4f} -> damage fields "
                "{:.1f}-{:.1f} (dummy level {}, fights the actor as level {}).", SimTank::HitRangeText(d.Hit),
                d.SwingMs, d.WeaponMin, d.WeaponMax, d.AttackPower, d.DamageModifier, d.BasePct, d.FieldMin,
                d.FieldMax, d.Level, d.LevelForTarget);
        }

        // A silenced bot (tests): its AI must not act in the first Tick(), before the loop silences it every step
        if (config.TankSilenceBot)
            bot.SilenceAI();

        SimClock clock(config.StepMs, measuredStartMs);
        uint32 lastManaSampleMs = 0;
        bool sampledManaOnce = false;
        std::vector<SimDaemon::RunResult::ManaSample> manaSamples;
        uint32 lastPowerSampleMs = 0;
        bool sampledPowerOnce = false;
        std::vector<SimDaemon::RunResult::PowerSample> powerSamples;
        uint32 lastMinionSampleMs = 0;
        bool sampledMinionsOnce = false;
        std::vector<SimDaemon::RunResult::MinionSample> minionSamples;
        std::vector<SimDaemon::RunResult::AuraSample> auraSamples;
        ObjectGuid lastTarget = bot.GetCurrentTarget();
        uint32 targetSwitches = 0;
        uint32 lastTankSampleMs = 0;
        bool sampledTankOnce = false;
        uint32 lastThreatSampleMs = 0;
        bool sampledThreatOnce = false;
        float minHealthPct = 100.0f;
        bool critRefreshed = false;
        uint32 minAttackers = 0xFFFFFFFF;
        bool const refill = config.TankScenario == SimTank::Scenario::Dps;

        auto const sampleThreat = [&](uint32 atMs)
        {
            for (size_t i = 0; i < dummies.size(); ++i)
                result.ThreatSamples.push_back({atMs, uint8(i), dummies[i]->GetThreatMgr().GetThreat(player)});
        };
        // The "SimActor in-combat sheet" line: the tank's power stats over the measured fight (SimActor.h)
        SimActor::InCombatSheet inCombatSheet;

        while (clock.GetElapsedMs() < config.DurationMs)
        {
            clock.Tick(map);

            // The existing actor-death rule (RunPlayerbotIteration()): check after every Tick, before the AI's auto
            // release can run. In the survive scenario the time of death is the headline (ActorDiedAtMs).
            if (!player->IsAlive())
            {
                result.ActorDied = true;
                result.ActorDiedAtMs = clock.GetElapsedMs();
                // The killing tick is not sampled below: the lowest health is the death's
                minHealthPct = 0.0f;
                LOG_WARN("server.dpssim", "mod-dpssim: the actor DIED {} ms into the tank iteration - iteration ended, "
                    "its DPS counts the full {} ms.", result.ActorDiedAtMs, config.DurationMs);
                break;
            }

            // After the swings of this tick, before the AI heals and before the refill: the actor's lowest health
            if (player->GetMaxHealth() > 0)
                minHealthPct = std::min(minHealthPct,
                    100.0f * float(player->GetHealth()) / float(player->GetMaxHealth()));

            if (!sampledTankOnce || clock.GetElapsedMs() - lastTankSampleMs >= SimTank::TANK_SAMPLE_INTERVAL_MS)
            {
                result.TankSamples.push_back(SampleTankActor(player, clock.GetElapsedMs()));
                lastTankSampleMs = clock.GetElapsedMs();
                sampledTankOnce = true;
            }
            if (!sampledThreatOnce || clock.GetElapsedMs() - lastThreatSampleMs >= SimTank::THREAT_SAMPLE_INTERVAL_MS)
            {
                sampleThreat(clock.GetElapsedMs());
                lastThreatSampleMs = clock.GetElapsedMs();
                sampledThreatOnce = true;
            }

            // Tests (SimTests.cpp): the scripted part of the step, then the bot's AI unless the test silenced it
            if (config.TankStepHook)
                config.TankStepHook(clock.GetElapsedMs(), player, dummies);
            if (config.TankSilenceBot)
                bot.SilenceAI();
            else
                bot.UpdateAI(config.StepMs);
            MaybeSampleMana(player, clock.GetElapsedMs(), lastManaSampleMs, sampledManaOnce, manaSamples);
            MaybeSamplePower(player, clock.GetElapsedMs(), lastPowerSampleMs, sampledPowerOnce, powerSamples);
            MaybeSampleMinions(player, clock.GetElapsedMs(), lastMinionSampleMs, sampledMinionsOnce, minionSamples);
            MaybeSampleAuras(player, dummies.front(), clock.GetElapsedMs(), config.AuraSampleIds, auraSamples);
            inCombatSheet.Sample(player, config.StepMs);

            // The crit chance the dummies have once the bot has acted (its stance, its first buffs): the pull value was
            // taken before any of that
            if (!critRefreshed && clock.GetElapsedMs() >= 1000)
            {
                critRefreshed = true;
                std::string chances;
                for (size_t i = 0; i < dummies.size(); ++i)
                {
                    result.TankDummies[i].ExpectedCritPct = dummies[i]->GetUnitCriticalChance(BASE_ATTACK, player);
                    chances += Acore::StringFormat("{}{:.2f}%", i == 0 ? "" : ", ",
                        result.TankDummies[i].ExpectedCritPct);
                }
                // The character sheet with the stance and the first buffs up: this is the one the report shows
                result.TankActor = DescribeTankActor(player, dummies.front(),
                    result.TankDummies.front().ExpectedCritPct);
                SimTank::ActorInfo const& a = result.TankActor;
                LOG_INFO("server.dpssim", "mod-dpssim:   dummies' expected crit chance against the actor after the "
                    "first second (stance, buffs up): {}{}.", chances, a.CritImmune ? " (CRIT IMMUNE)" : "");
                LOG_INFO("server.dpssim", "mod-dpssim:   actor after the first second - {} health, armor {}, "
                    "defense {}, dodge {:.2f}% parry {:.2f}% block {:.2f}% (value {}).", a.Health, a.Armor,
                    a.DefenseSkill, a.Dodge, a.Parry, a.Block, a.BlockValue);
            }
            minAttackers = std::min(minAttackers, uint32(bot.GetMyAttackerCount()));

            ObjectGuid const currentTarget = bot.GetCurrentTarget();
            if (!currentTarget.IsEmpty())
            {
                if (!lastTarget.IsEmpty() && currentTarget != lastTarget)
                    ++targetSwitches;
                lastTarget = currentTarget;
            }

            // dps scenario: the hits are real and recorded, but the actor never dies. After the step, so the bot's next
            // decisions see the health the hits left (a cooldown gated on low health can still fire)
            if (refill && player->IsAlive())
                player->SetFullHealth();
            refillDummyHealth();

            if (config.RealTimePaced)
                std::this_thread::sleep_for(std::chrono::milliseconds(config.StepMs));
        }

        // A death in the final step: the loop condition ends the loop before the check above sees it
        if (!result.ActorDied && !player->IsAlive())
        {
            result.ActorDied = true;
            result.ActorDiedAtMs = config.DurationMs;
            minHealthPct = 0.0f;
        }
        inCombatSheet.LogAndReset(player->GetName());

        // Plan T11: a survive run the actor lived through to the end; its TTD counts as the full duration
        result.TankSurvived = config.TankScenario == SimTank::Scenario::Survive && !result.ActorDied;

        // A dead actor holds no threat any more: the last sample taken while it lived stands
        if (!result.ActorDied)
            sampleThreat(clock.GetElapsedMs());
        LOG_INFO("server.dpssim", "mod-dpssim:   bot's \"my attacker count\" over the fight: lowest {}, at the end {}.",
            minAttackers == 0xFFFFFFFF ? 0 : minAttackers, bot.GetMyAttackerCount());

        result.Success = true;
        // Deliberate, as in a DPS run: a dead actor is charged the full duration for DPS; the time of death is
        // ActorDiedAtMs (the survive scenario's TTD)
        result.ElapsedMs = result.ActorDied ? config.DurationMs : clock.GetElapsedMs();
        result.CastAttempts = recorder->GetCastCount();
        result.TotalDamage = recorder->GetTotalDamage();
        result.CastCount = recorder->GetCastCount();
        result.CritCount = recorder->GetCritCount();
        result.HitDamages = recorder->GetHitDamages();
        result.HitCrits = recorder->GetHitCrits();
        result.HitSpellIds = recorder->GetHitSpellIds();
        result.HitTimestamps = recorder->GetHitTimestamps();
        result.HitIsPet = recorder->GetHitIsPet();
        result.HitTargetIndex = recorder->GetHitTargetIndex();
        result.HitSourceEntries = recorder->GetHitSourceEntries();
        result.TargetSwitches = targetSwitches;
        result.AuraEvents = ToRunResultAuraEvents(recorder->GetAuraEvents());
        result.ManaSamples = std::move(manaSamples);
        result.PowerSamples = std::move(powerSamples);
        result.MinionSamples = std::move(minionSamples);
        result.AuraSamples = std::move(auraSamples);
        result.CastEvents = ToRunResultCastEvents(castRecorder->GetCastEvents());

        // The actor's own healing and shields (heal-mode structs, target index 0 = the actor), and the incoming swings
        result.HealEvents = healRecorder->GetHealEvents();
        result.AbsorbEvents = healRecorder->GetAbsorbEvents();
        if (damageRecorder->GetSavedHits() > 0)
            LOG_INFO("server.dpssim", "mod-dpssim:   dps scenario: {} lethal hits refilled to full health, {} of them "
                "clamped to max health - 1.", damageRecorder->GetSavedHits(), damageRecorder->GetClampedHits());
        result.Swings = damageRecorder->GetSwings();
        result.SwingAbsorbs = damageRecorder->GetSwingAbsorbs();
        result.TankMinHealthPct = minHealthPct;

        // Recorders stamp raw getMSTime(); reports count from the iteration start. The samples already use clock time.
        uint32 const startMs = clock.GetStartMs();
        auto const rebase = [startMs](uint32& timestampMs)
        {
            timestampMs = timestampMs >= startMs ? timestampMs - startMs : 0;
        };
        for (uint32& timestampMs : result.HitTimestamps)
            rebase(timestampMs);
        for (SimDaemon::RunResult::AuraEvent& e : result.AuraEvents)
            rebase(e.TimestampMs);
        for (SimDaemon::RunResult::CastEvent& e : result.CastEvents)
            rebase(e.TimestampMs);
        for (SimHeal::HealEvent& e : result.HealEvents)
            rebase(e.TimestampMs);
        for (SimHeal::AbsorbEvent& e : result.AbsorbEvents)
            rebase(e.TimestampMs);
        for (SimTank::SwingEvent& e : result.Swings)
            rebase(e.TimestampMs);
        for (SimTank::SwingAbsorb& e : result.SwingAbsorbs)
            rebase(e.TimestampMs);

        result.WallClockMs = uint32(std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now() - wallStart).count());
    }

    // One summary line per iteration plus detail lines. TS1 is validated from these lines; TS2 writes the JSON report.
    void LogTankSummary(SimDaemon::RunConfig const& config, SimDaemon::RunResult const& result, uint32 iteration,
        uint32 iterations)
    {
        using SimTank::Outcome;
        constexpr size_t OUTCOMES = size_t(Outcome::Other) + 1;

        // The seconds the tank metrics divide by: the fight to the death in survive, the full duration otherwise. DPS
        // keeps the full duration (a dead actor is charged all of it, as everywhere).
        double const fullSeconds = double(result.ElapsedMs) / 1000.0;
        double const fightSeconds = result.ActorDied ? double(result.ActorDiedAtMs) / 1000.0 : fullSeconds;
        double const dps = fullSeconds > 0.0 ? double(result.TotalDamage) / fullSeconds : 0.0;

        // Threat: the last sample of every dummy
        std::vector<float> threat(result.TankDummies.size(), 0.0f);
        uint32 lastThreatMs = 0;
        for (SimTank::ThreatSample const& sample : result.ThreatSamples)
            if (sample.DummyIndex < threat.size())
            {
                threat[sample.DummyIndex] = sample.Threat;
                lastThreatMs = std::max(lastThreatMs, sample.TimestampMs);
            }
        double totalThreat = 0.0;
        float lowestThreat = threat.empty() ? 0.0f : threat.front();
        for (float value : threat)
        {
            totalThreat += double(value);
            lowestThreat = std::min(lowestThreat, value);
        }
        double const tps = lastThreatMs > 0 ? totalThreat / (double(lastThreatMs) / 1000.0) : 0.0;

        // The swings
        uint32 counts[OUTCOMES] = {};
        uint64 preArmorSum = 0, armorSum = 0, blockedSum = 0, absorbedSum = 0, resistedSum = 0, finalSum = 0;
        uint64 landedPreArmor = 0;
        uint32 preMin = 0xFFFFFFFF, preMax = 0, landed = 0;
        double expMiss = 0.0, expDodge = 0.0, expParry = 0.0, expBlock = 0.0, expCrit = 0.0;
        int64 rageTenths = 0;
        uint32 rageSwings = 0, avoidRageSwings = 0, behindSwings = 0;
        std::vector<uint32> swingsPerDummy(result.TankDummies.size(), 0);
        std::vector<uint32> avoidsPerDummy(result.TankDummies.size(), 0);
        std::vector<uint32> critTimes;
        double baseRollMin = 1e18, baseRollMax = 0.0;
        for (SimTank::SwingEvent const& swing : result.Swings)
        {
            ++counts[size_t(swing.Result)];
            if (swing.PreArmor > 0 && swing.TakenMult > 0.0f)
            {
                // The dummy's own roll: the recorded value with the actor's damage-taken multiplier taken back out
                double const base = double(swing.PreArmor) / double(swing.TakenMult);
                baseRollMin = std::min(baseRollMin, base);
                baseRollMax = std::max(baseRollMax, base);
            }
            preArmorSum += swing.PreArmor;
            if (swing.PreArmor > 0)
            {
                preMin = std::min(preMin, swing.PreArmor);
                preMax = std::max(preMax, swing.PreArmor);
            }
            expMiss += swing.ExpectedMiss;
            expDodge += swing.ExpectedDodge;
            expParry += swing.ExpectedParry;
            expBlock += swing.ExpectedBlock;
            expCrit += swing.ExpectedCrit;
            if (!swing.InFrontArc)
                ++behindSwings;
            // Swings that took no damage through: rage on one of them is a proc, not damage-taken rage
            bool const avoided = swing.Result == Outcome::Dodge || swing.Result == Outcome::Parry ||
                swing.Result == Outcome::FullBlock;
            if (swing.DummyIndex < swingsPerDummy.size())
            {
                ++swingsPerDummy[swing.DummyIndex];
                if (swing.Result == Outcome::Dodge || swing.Result == Outcome::Parry)
                    ++avoidsPerDummy[swing.DummyIndex];
            }
            if (swing.Result != Outcome::Miss && swing.Result != Outcome::Dodge && swing.Result != Outcome::Parry &&
                swing.Result != Outcome::Other)
            {
                ++landed;
                landedPreArmor += swing.PreArmor;
                armorSum += swing.ArmorMitigated;
            }
            blockedSum += swing.Blocked;
            absorbedSum += swing.Absorbed;
            resistedSum += swing.Resisted;
            finalSum += swing.Final;
            if (swing.RageGained >= 0)
            {
                rageTenths += swing.RageGained;
                ++rageSwings;
                if (avoided && swing.RageGained > 0)
                    ++avoidRageSwings;
            }
            if (swing.Result == Outcome::Crit)
                critTimes.push_back(swing.TimestampMs);
        }

        uint32 const swings = uint32(result.Swings.size());
        auto const pct = [swings](uint32 n) { return swings > 0 ? 100.0 * double(n) / double(swings) : 0.0; };
        auto const meanPct = [swings](double hundredths)
        {
            return swings > 0 ? hundredths / 100.0 / double(swings) : 0.0;
        };
        uint32 const avoids = counts[size_t(Outcome::Miss)] + counts[size_t(Outcome::Dodge)] +
            counts[size_t(Outcome::Parry)];

        // Self-healing and shields: the actor's own, by spell (HealRecorder with the actor as the whole group)
        uint64 healEffective = 0, healOverheal = 0, selfAbsorb = 0;
        std::map<uint32, uint64> healBySpell;
        for (SimHeal::HealEvent const& e : result.HealEvents)
        {
            healEffective += e.Effective;
            healOverheal += e.Overheal;
            healBySpell[e.SpellId] += e.Effective;
        }
        for (SimHeal::AbsorbEvent const& e : result.AbsorbEvents)
        {
            selfAbsorb += e.Amount;
            healBySpell[e.SpellId] += e.Amount;
        }
        double const damageTakenDtps = fightSeconds > 0.0 ? double(finalSum) / fightSeconds : 0.0;
        double const grossDtps = fightSeconds > 0.0 ? double(finalSum + absorbedSum) / fightSeconds : 0.0;
        double const netDtps = fightSeconds > 0.0 ? (double(finalSum) - double(healEffective)) / fightSeconds : 0.0;
        double const selfHps = fightSeconds > 0.0 ? double(healEffective) / fightSeconds : 0.0;

        // Crit-immune bug flag (plan section 5): a crit while the expected chance was zero
        bool const critImmuneAtPull = !result.TankDummies.empty() && result.TankDummies.front().ExpectedCritPct <= 0.0f;
        uint32 critWithZeroChance = 0;
        for (SimTank::SwingEvent const& swing : result.Swings)
            if (swing.Result == Outcome::Crit && swing.ExpectedCrit == 0)
                ++critWithZeroChance;

        // TTD: the time of death; a survive run that lived to the end counts the full duration and says so (plan T11);
        // the dps scenario refills health, so it has none
        std::string ttdText = "n/a";
        if (result.ActorDied)
            ttdText = Acore::StringFormat("{} ms", result.ActorDiedAtMs);
        else if (result.TankSurvived)
            ttdText = Acore::StringFormat("{} ms (survived)", result.ElapsedMs);

        LOG_INFO("server.dpssim", "mod-dpssim:   tank iteration {}/{} ({}) - {} ms ({} wall ms): DPS {:.1f}, TPS "
            "{:.1f}, {} swings, hit {:.1f}% crit {:.1f}% crush {:.1f}% block {:.1f}% (full {}) dodge {:.1f}% parry "
            "{:.1f}% miss {:.1f}% (avoided {:.1f}%), damage taken {} (+{} absorbed), DTPS {:.1f}, self-healing {} "
            "effective / {} overheal (HPS {:.1f}) + {} self-shields, net DTPS {:.1f}, TTD {}, survived {}, min HP "
            "{:.1f}%, rage from hits {:.1f} ({} swings measured), expected vs observed crit {:.2f}% / {:.2f}%.",
            iteration, iterations, SimTank::ScenarioName(config.TankScenario), result.ElapsedMs, result.WallClockMs,
            dps, tps, swings,
            pct(counts[size_t(Outcome::Hit)]), pct(counts[size_t(Outcome::Crit)]), pct(counts[size_t(Outcome::Crush)]),
            pct(counts[size_t(Outcome::Block)] + counts[size_t(Outcome::FullBlock)]),
            counts[size_t(Outcome::FullBlock)], pct(counts[size_t(Outcome::Dodge)]),
            pct(counts[size_t(Outcome::Parry)]), pct(counts[size_t(Outcome::Miss)]), pct(avoids), finalSum, absorbedSum,
            damageTakenDtps, healEffective, healOverheal, selfHps, selfAbsorb, netDtps, ttdText,
            result.TankSurvived ? "yes" : "no", result.TankMinHealthPct, double(rageTenths) / 10.0, rageSwings,
            meanPct(expCrit), pct(counts[size_t(Outcome::Crit)]));

        // Expected (what the core rolled, per swing) vs observed outcome rates, and the armor reduction
        double const armorPctObserved = landedPreArmor > 0 ? 100.0 * double(armorSum) / double(landedPreArmor) : 0.0;
        // Swing intervals per dummy, rounded to 100 ms: the swing speed and a slow (Thunder Clap)
        std::map<uint32, uint32> intervals;
        std::vector<uint32> lastSwing(result.TankDummies.size(), 0);
        std::vector<bool> haveLast(result.TankDummies.size(), false);
        for (SimTank::SwingEvent const& swing : result.Swings)
            if (swing.DummyIndex < lastSwing.size())
            {
                if (haveLast[swing.DummyIndex])
                    ++intervals[(swing.TimestampMs - lastSwing[swing.DummyIndex] + 50) / 100 * 100];
                lastSwing[swing.DummyIndex] = swing.TimestampMs;
                haveLast[swing.DummyIndex] = true;
            }
        std::string intervalText;
        for (auto const& [ms, count] : intervals)
            intervalText += Acore::StringFormat("{}{}:{}", intervalText.empty() ? "" : " ", ms, count);
        float expectedArmorPct = 0.0f;
        if (!result.TankDummies.empty())
        {
            float levelModifier = float(result.TankDummies.front().Level);
            if (levelModifier > 59)
                levelModifier += 4.5f * (levelModifier - 59);
            float reduction = 0.1f * float(result.TankActor.Armor) / (8.5f * levelModifier + 40);
            expectedArmorPct = 100.0f * std::min(reduction / (1.0f + reduction), 0.75f);
        }
        std::string firstSwings;
        for (size_t i = 0; i < result.Swings.size() && i < 6; ++i)
            firstSwings += Acore::StringFormat("{}{}", firstSwings.empty() ? "" : " ", result.Swings[i].TimestampMs);
        LOG_INFO("server.dpssim", "mod-dpssim:     first swings at (ms) {}.",
            firstSwings.empty() ? std::string("none") : firstSwings);
        LOG_INFO("server.dpssim", "mod-dpssim:     swing intervals (ms:count) {}; armor formula at the pull says "
            "{:.2f}%; dummy rolls {:.0f}-{:.0f} with the actor's damage-taken multiplier taken back out (damage "
            "fields at the pull {:.0f}-{:.0f}).", intervalText.empty() ? std::string("none") : intervalText,
            expectedArmorPct, baseRollMax > 0.0 ? baseRollMin : 0.0, baseRollMax,
            result.TankDummies.empty() ? 0.0f : result.TankDummies.front().FieldMin,
            result.TankDummies.empty() ? 0.0f : result.TankDummies.front().FieldMax);

        LOG_INFO("server.dpssim", "mod-dpssim:     outcomes observed vs expected (percent): miss {:.2f} / {:.2f}, "
            "dodge {:.2f} / {:.2f}, parry {:.2f} / {:.2f}, block {:.2f} / {:.2f}, crit {:.2f} / {:.2f}; {} swing(s) "
            "from outside the front arc; pre-armor {}-{} (mean {:.0f}); armor took {:.2f}% of the landed swings' "
            "pre-armor ({} total), blocks took {}, shields {}, resists {}.", pct(counts[size_t(Outcome::Miss)]),
            meanPct(expMiss), pct(counts[size_t(Outcome::Dodge)]), meanPct(expDodge),
            pct(counts[size_t(Outcome::Parry)]), meanPct(expParry),
            pct(counts[size_t(Outcome::Block)] + counts[size_t(Outcome::FullBlock)]), meanPct(expBlock),
            pct(counts[size_t(Outcome::Crit)]), meanPct(expCrit), behindSwings, preMin == 0xFFFFFFFF ? 0 : preMin,
            preMax, swings > 0 ? double(preArmorSum) / double(swings) : 0.0, armorPctObserved, armorSum, blockedSum,
            absorbedSum, resistedSum);

        if (critWithZeroChance > 0 || (critImmuneAtPull && counts[size_t(Outcome::Crit)] > 0))
        {
            std::string when;
            for (size_t i = 0; i < critTimes.size() && i < 10; ++i)
                when += Acore::StringFormat("{}{} ms", when.empty() ? "" : ", ", critTimes[i]);
            LOG_ERROR("server.dpssim", "mod-dpssim:     BUG: {} crit(s) taken ({} of them with an expected crit chance "
                "of 0; expected chance at the pull {:.2f}%, crit immune: {}) at {}{}.", counts[size_t(Outcome::Crit)],
                critWithZeroChance, result.TankDummies.empty() ? 0.0f : result.TankDummies.front().ExpectedCritPct,
                critImmuneAtPull ? "yes" : "no", when, critTimes.size() > 10 ? " ..." : "");
        }

        // Per dummy: swings, avoids by dodge or parry (a dummy with none is outside the front arc), threat
        std::string perDummy;
        for (size_t i = 0; i < swingsPerDummy.size(); ++i)
            perDummy += Acore::StringFormat("{}#{}: {} swings, {} dodge/parry, threat {:.0f}", i == 0 ? "" : "; ", i,
                swingsPerDummy[i], avoidsPerDummy[i], threat[i]);
        LOG_INFO("server.dpssim", "mod-dpssim:     per dummy - {}; lowest threat {:.0f}; rage swings measured {} "
            "(dodged, parried or fully blocked swings that gave rage: {}).", perDummy, lowestThreat, rageSwings,
            avoidRageSwings);

        // The actor's own heals and shields by spell, the casts by spell and the auras it gained
        auto const spellName = [](uint32 spellId) -> std::string
        {
            if (spellId == 0)
                return "melee";
            SpellInfo const* info = sSpellMgr->GetSpellInfo(spellId);
            return Acore::StringFormat("{} ({})", info ? info->SpellName[0] : "?", spellId);
        };

        std::string heals;
        for (auto const& [spellId, amount] : healBySpell)
            heals += Acore::StringFormat("{}{}: {}", heals.empty() ? "" : "; ", spellName(spellId), amount);
        LOG_INFO("server.dpssim", "mod-dpssim:     self-healing and shields by spell: {}",
            heals.empty() ? std::string("none") : heals);

        std::map<uint32, uint32> casts;
        for (SimDaemon::RunResult::CastEvent const& e : result.CastEvents)
            if (!e.Triggered)
                ++casts[e.SpellId];
        std::vector<std::pair<uint32, uint32>> sortedCasts(casts.begin(), casts.end());
        std::stable_sort(sortedCasts.begin(), sortedCasts.end(), [](auto const& a, auto const& b)
        {
            return a.second > b.second;
        });
        std::string castText;
        for (auto const& [spellId, count] : sortedCasts)
            castText += Acore::StringFormat("{}{} x{}", castText.empty() ? "" : "; ", spellName(spellId), count);
        LOG_INFO("server.dpssim", "mod-dpssim:     casts: {}", castText.empty() ? std::string("none") : castText);

        std::map<uint32, uint32> gained;
        uint32 dazes = 0;
        for (SimDaemon::RunResult::AuraEvent const& e : result.AuraEvents)
            if (e.IsActor && e.Applied)
            {
                ++gained[e.SpellId];
                if (e.SpellId == 1604)
                    ++dazes;
            }
        std::string auraText;
        for (auto const& [spellId, count] : gained)
        {
            SpellInfo const* info = sSpellMgr->GetSpellInfo(spellId);
            if (info && !info->IsPassive() && info->IsPositive())
                auraText += Acore::StringFormat("{}{} x{}", auraText.empty() ? "" : "; ", spellName(spellId), count);
        }
        LOG_INFO("server.dpssim", "mod-dpssim:     buffs the actor gained (applications): {}; Dazed (1604) applied {} "
            "time(s).", auraText.empty() ? std::string("none") : auraText, dazes);
    }

    // The whole batch in one line: outcome rates over every swing of every iteration, observed against what the core
    // rolled (the mean of the per-swing expectations), the check that the sim lands the character sheet's numbers
    void LogTankBatchSummary(std::vector<SimDaemon::RunResult> const& results)
    {
        using SimTank::Outcome;
        uint64 swings = 0, miss = 0, dodge = 0, parry = 0, block = 0, crit = 0;
        double expMiss = 0, expDodge = 0, expParry = 0, expBlock = 0, expCrit = 0;
        uint32 survived = 0, died = 0;
        for (SimDaemon::RunResult const& result : results)
        {
            survived += result.TankSurvived;
            died += result.ActorDied;
            for (SimTank::SwingEvent const& swing : result.Swings)
            {
                ++swings;
                miss += swing.Result == Outcome::Miss;
                dodge += swing.Result == Outcome::Dodge;
                parry += swing.Result == Outcome::Parry;
                block += swing.Result == Outcome::Block || swing.Result == Outcome::FullBlock;
                crit += swing.Result == Outcome::Crit;
                expMiss += swing.ExpectedMiss;
                expDodge += swing.ExpectedDodge;
                expParry += swing.ExpectedParry;
                expBlock += swing.ExpectedBlock;
                expCrit += swing.ExpectedCrit;
            }
        }
        if (swings == 0)
        {
            LOG_INFO("server.dpssim", "mod-dpssim: tank batch complete - {} iteration(s), no swings.", results.size());
            return;
        }
        double const n = double(swings);
        auto const pct = [n](uint64 count) { return 100.0 * double(count) / n; };
        auto const mean = [n](double hundredths) { return hundredths / 100.0 / n; };
        LOG_INFO("server.dpssim", "mod-dpssim: tank batch complete - {} iteration(s), {} swings; observed / expected "
            "percent: miss {:.2f} / {:.2f}, dodge {:.2f} / {:.2f}, parry {:.2f} / {:.2f}, block {:.2f} / {:.2f}, crit "
            "{:.2f} / {:.2f}; the actor survived {} and died in {} iteration(s).", results.size(), swings, pct(miss),
            mean(expMiss), pct(dodge), mean(expDodge), pct(parry), mean(expParry), pct(block), mean(expBlock),
            pct(crit), mean(expCrit), survived, died);
    }

    // RunPlayerbotBatch()'s tank branch: the DPS batch with the dummies swinging at the actor. One actor, one set of
    // dummies (installed with the tank AI) and one bot for every iteration, the per-iteration reset of
    // ResetForNextIteration() as in a DPS batch, and tank recorders next to the DPS ones.
    bool RunTankBatch(SimDaemon::RunConfig const& config, uint32 iterations,
        std::vector<SimDaemon::RunResult>& results)
    {
        SimActor actor;
        SimActor::Config actorConfig;
        actorConfig.Name = "SimBot";
        actorConfig.Race = config.ActorRace;
        actorConfig.Class = config.ActorClass;
        actorConfig.HeroProfileClass = config.HeroProfile ? config.ActorClass : 0;
        actorConfig.Gender = GENDER_MALE;
        actorConfig.Level = uint8(config.ActorLevel);
        actorConfig.SpellPower = config.SpellPower;
        actorConfig.GearItemIds = config.GearItemIds;
        actorConfig.CombatRatings = config.CombatRatings;
        actorConfig.Stats = config.Stats;
        actorConfig.AttackPower = config.AttackPower;
        if (!actor.Create(actorConfig))
        {
            LOG_ERROR("server.dpssim", "mod-dpssim: SimDaemon::RunTankBatch() - SimActor::Create() failed - aborting.");
            return false;
        }

        Player* player = actor.GetPlayer();
        Map* map = player->GetMap();

        // The tank layout: every dummy within melee reach, in front of the actor, facing it (plan R3)
        SimTargetGroup targets;
        if (!targets.Create(player, config.TargetCount, config.TargetSpreadYards, MakeTargetConfig(config),
            SimTargetGroup::Layout::Tank))
        {
            LOG_ERROR("server.dpssim", "mod-dpssim: SimDaemon::RunTankBatch() - SimTarget::Create() failed - "
                "aborting.");
            return false;
        }

        std::vector<Creature*> const dummies = targets.GetCreatures();

        // The tank AI goes on the summoned dummies now, before the bot engages them; DPS and heal runs never reach here
        if (!SimTankDummy::Install(dummies, player, MakeTankSettings(config)))
        {
            LOG_ERROR("server.dpssim", "mod-dpssim: SimDaemon::RunTankBatch() - installing the tank AI failed - "
                "aborting.");
            return false;
        }

        EventRecorder* recorder = new EventRecorder(player->GetGUID(), targets.GetGuids());
        CastRecorder* castRecorder = new CastRecorder(player->GetGUID(), targets.GetGuids());
        // The actor's own healing: the heal recorder with the actor as the whole group
        HealRecorder* healRecorder = new HealRecorder(player->GetGUID(), {player->GetGUID()});
        // The dps scenario never lets the actor die (OnDamage refills it); survive runs leave the core's kill alone
        DamageTakenRecorder* damageRecorder = new DamageTakenRecorder(player->GetGUID(), targets.GetGuids(),
            config.TankScenario == SimTank::Scenario::Dps);
        SimTankDummy::SetObserver(damageRecorder);

        SimBot bot;
        bot.SetEnchants(config.Enchants);
        if (!bot.Create(player, dummies, config.PlayerbotTalents, config.PlayerbotGlyphs, config.PetCreatureEntry))
        {
            LOG_ERROR("server.dpssim", "mod-dpssim: SimDaemon::RunTankBatch() - SimBot::Create() failed - aborting.");
            return false;
        }

        LOG_INFO("server.dpssim", "mod-dpssim: tank mode - scenario {}, boss hit {}, pack hit {}, swing {} ms, dummy "
            "crit {}.", SimTank::ScenarioName(config.TankScenario), SimTank::HitRangeText(config.TankHit),
            SimTank::HitRangeText(config.TankPackHit), config.TankSwingMs, config.TankDummyCrit ? "on" : "off");

        Position const startPosition = player->GetPosition();

        for (uint32 i = 0; i < iterations; ++i)
        {
            if (i > 0)
            {
                // The dummies stop first: a resurrected actor must not be swung at before the iteration's pull
                SimTankDummy::EndFight(dummies);
                ResetForNextIteration(player, dummies, bot, recorder, castRecorder, startPosition);
                healRecorder->Reset();
                damageRecorder->Reset();
            }

            SimDaemon::RunResult result;
            RunTankIteration(config, player, dummies, map, bot, recorder, castRecorder, healRecorder, damageRecorder,
                result);
            LogTankSummary(config, result, i + 1, iterations);
            if (player->GetPosition().GetExactDist(startPosition) > 1.0f)
                LOG_WARN("server.dpssim", "mod-dpssim: the actor ended the iteration {:.1f} yd from where it started.",
                    player->GetPosition().GetExactDist(startPosition));

            results.push_back(std::move(result));
        }

        SimTankDummy::SetObserver(nullptr);
        LogTankBatchSummary(results);
        return true;
    }

    // ---- Mechanics mode (the mechanics branch of RunPlayerbotBatch(); STAGE-M4-HANDOFF section 3.4) ----

    // RunBuffPhase() for the whole group at once: every bot on its trimmed non-combat engine, ticked once per step
    // (plus the playerbots hook inside Map::Update, as everywhere), for `buffMs` ending at `endMs`. Ends early when any
    // member enters combat. Unrecorded: the caller rewinds the recorders afterwards.
    void RunGroupBuffPhase(SimDaemon::RunConfig const& config, uint32 buffMs, uint32 endMs,
        SimMechanicsScenario& scenario)
    {
        size_t const size = scenario.Size();
        bool warnedInactive = false;
        for (size_t i = 0; i < size; ++i)
            if (!scenario.GetBot(i).BeginBuffPhase() && !warnedInactive)
            {
                warnedInactive = true;
                LOG_WARN("server.dpssim", "mod-dpssim: mechanics pre-pull buff phase - a member's PlayerbotAI reports "
                    "it inactive out of combat (AllowActivity() false); set Playerbots.BotActiveAlone = 100 and "
                    "Playerbots.botActiveAloneSmartScale = 0 for the sim (run-sim.sh does).");
            }

        Map* map = scenario.GetMap();
        SimClock buffClock(config.StepMs, endMs - buffMs);
        while (buffClock.GetElapsedMs() < buffMs)
        {
            buffClock.Tick(map);
            for (size_t i = 0; i < size; ++i)
                scenario.GetBot(i).UpdateAI(config.StepMs);

            size_t inCombat = size;
            for (size_t i = 0; i < size && inCombat == size; ++i)
                if (scenario.GetPlayer(i)->IsInCombat())
                    inCombat = i;
            if (inCombat != size)
            {
                Unit* with = scenario.GetPlayer(inCombat)->GetCombatManager().GetAnyTarget();
                LOG_WARN("server.dpssim", "mod-dpssim: mechanics pre-pull buff phase ended early at {} ms - member {} "
                    "entered combat with {} (entry {}).", buffClock.GetElapsedMs(), inCombat,
                    with ? with->GetName() : "nothing", with ? with->GetEntry() : 0);
                break;
            }

            if (config.RealTimePaced)
                std::this_thread::sleep_for(std::chrono::milliseconds(config.StepMs));
        }

        for (size_t i = 0; i < size; ++i)
        {
            scenario.GetPlayer(i)->InterruptNonMeleeSpells(false);
            scenario.GetBot(i).EndBuffPhase();
        }
    }

    // One mechanics iteration: the housekeeping and clock rules of RunPlayerbotIteration() for every member, the group
    // buff phase, then the pull: the boss swings at the tank (BossSwings), the program starts on the boss
    // (SimMech::StartProgram, scoped to the member under test, seeded MechSeed + iteration), every bot is
    // reconciled (the module's gate installs "boss mechanics" now that the scope exists), and the tick loop runs. At
    // the end: the module's counters, then the program is stopped (the encounter ends: markers, ledger, Weakened),
    // then the counters are reset (the sim seam's order). Assumes the recorders are rewound (the batch's reset does
    // that between iterations).
    void RunMechanicsIteration(SimDaemon::RunConfig const& config, SimMechanicsScenario& scenario, uint32 iteration,
        SimDaemon::RunResult& result)
    {
        auto const wallStart = std::chrono::steady_clock::now();
        Map* map = scenario.GetMap();
        Creature* boss = scenario.GetBoss();
        std::vector<Creature*> const& bossList = scenario.GetBossList();
        size_t const size = scenario.Size();
        size_t const actorIndex = scenario.GetActorIndex();
        Player* actor = scenario.GetPlayer(actorIndex);

        uint32 buffMs = 0;
        for (size_t i = 0; i < size; ++i)
        {
            Player* player = scenario.GetPlayer(i);
            player->GetSpellHistory()->ResetAllCooldowns();
            if (!scenario.GetBot(i).EnsurePet())
                LOG_ERROR("server.dpssim", "mod-dpssim: member {}'s hunter pet could not be restored for this "
                    "iteration - it runs without one.", i);
            for (auto const& [spellId, aura] : player->GetOwnedAuras())
                aura->ResetProcCooldown();
            buffMs = std::max(buffMs, scenario.GetSpec(i).PrePullBuffMs);
        }
        if (scenario.BossSwings())
        {
            scenario.GetPlayer(scenario.GetTankIndex())->DurabilityRepairAll(false, 0.0f, false);
            SimTankDummy::EndFight(bossList);
        }

        uint32 const nowMs = std::max(getMSTime(), uint32(GameTime::GetGameTimeMS().count()));
        uint32 const measuredStartMs = nowMs + ITERATION_GAP_MS;

        if (buffMs > 0)
        {
            buffMs = std::min(buffMs, ITERATION_GAP_MS);
            RunGroupBuffPhase(config, buffMs, measuredStartMs, scenario);
            for (size_t i = 0; i < size; ++i)
            {
                Player* player = scenario.GetPlayer(i);
                scenario.GetRecorder(i)->Reset();
                scenario.GetCastRecorder(i)->Reset();
                scenario.GetHealRecorder(i)->Reset();
                scenario.GetRecorder(i)->RecordAurasPresent(player);
                scenario.GetRecorder(i)->RecordAurasPresent(boss);
                RefillResources(player, bossList);
                scenario.GetBot(i).ReestablishCombatState(bossList);
            }
        }
        if (DamageTakenRecorder* tankRecorder = scenario.GetTankRecorder())
            tankRecorder->Reset();

        Acore::Time::SetSimClockOverride(Milliseconds(measuredStartMs));
        // Stratholme SWEEP-1 D3: refresh the cached game clock as well. The program schedules every entry from
        // GameTime::GetGameTimeMS(); left at the last buff tick (a buff phase that ended early: up to PrePullBuffMs
        // before the pull), every entry after the first ran that much early.
        GameTime::UpdateGameTimers();
        for (size_t i = 0; i < size; ++i)
            scenario.GetBot(i).RestartCombatClock();

        // The boss takes real damage with the tank AI (clamped to 1 health), none with the passive one; without health
        // drain it starts the pull and every step full, as a tank sim dummy
        bool const refillBoss = !SimDummyAI::IsHealthDrainEnabled();
        if (refillBoss)
            boss->SetFullHealth();
        if (scenario.BossSwings())
            SimTankDummy::BeginFight(bossList, scenario.GetPlayer(scenario.GetTankIndex()), scenario.GetBossSettings());
        WarnStrayUnitsOnce(actor, bossList);

        // The program, then the gate (the scope exists once the program started)
        for (size_t i = 0; i < size; ++i)
            SimMech::ResetStats(scenario.GetPlayer(i));
        result.MechProgram = config.MechPrograms[iteration % config.MechPrograms.size()];
        result.MechSeed = config.MechSeed + iteration;
        std::string error;
        result.MechProgramStartLagMs = static_cast<int64>(GameTime::GetGameTimeMS().count())
            - static_cast<int64>(measuredStartMs);
        if (result.MechProgramStartLagMs)
            LOG_ERROR("server.dpssim", "mod-dpssim: mechanics iteration {} - the game clock is {} ms off the pull "
                "when the program starts: its later entries run that much off.", iteration + 1,
                result.MechProgramStartLagMs);
        result.MechProgramStarted = SimMech::StartProgram(boss, actor->GetGUID(), result.MechProgram, result.MechSeed,
            config.MechDamage, error);
        if (!result.MechProgramStarted)
        {
            result.MechProgramError = error;
            LOG_ERROR("server.dpssim", "mod-dpssim: mechanics iteration {} - the program '{}' did not start: {}.",
                iteration + 1, result.MechProgram, error);
        }
        std::vector<bool> installed(size, false);
        for (size_t i = 0; i < size; ++i)
            installed[i] = SimMech::ReconcileBot(scenario.GetPlayer(i));
        scenario.BeginIteration(measuredStartMs);

        SimClock clock(config.StepMs, measuredStartMs);
        // The "SimActor in-combat sheet" lines: every member's power stats over the measured fight (SimActor.h)
        std::vector<SimActor::InCombatSheet> inCombatSheets(size);
        while (clock.GetElapsedMs() < config.DurationMs)
        {
            clock.Tick(map);

            // The existing actor-death rule (RunPlayerbotIteration()); another member's death is only noted (the tank
            // cannot die with BossSwings, and the drills' flat damage cannot kill)
            if (!actor->IsAlive())
            {
                result.ActorDied = true;
                result.ActorDiedAtMs = clock.GetElapsedMs();
                LOG_WARN("server.dpssim", "mod-dpssim: the member under test DIED {} ms into the mechanics iteration - "
                    "iteration ended, its DPS counts the full {} ms.", result.ActorDiedAtMs, config.DurationMs);
                break;
            }

            // One AI tick per step, as live (STAGE-M4-R-REPORT M-4): mod-playerbots' OnPlayerAfterUpdate() ticks every
            // bot inside Map::Update() (the sim bots are registered with PlayerbotsMgr). Only the near-teleport ack a
            // live bot's PlayerbotHolder would send is left here. The heal and tank modes still tick twice per step
            // (their calibration assumes it; the DPS mode dropped its second tick in GS5 S6), and so does the group
            // buff phase above.
            for (size_t i = 0; i < size; ++i)
                scenario.GetBot(i).AckNearTeleport();

            scenario.Step(clock.GetElapsedMs(), config.StepMs);
            if (refillBoss)
                boss->SetFullHealth();
            for (size_t i = 0; i < size; ++i)
                inCombatSheets[i].Sample(scenario.GetPlayer(i), config.StepMs);

            if (config.RealTimePaced)
                std::this_thread::sleep_for(std::chrono::milliseconds(config.StepMs));
        }
        scenario.Step(clock.GetElapsedMs(), 0);
        for (size_t i = 0; i < size; ++i)
            if (Player* member = scenario.GetPlayer(i))
                inCombatSheets[i].LogAndReset(member->GetName());

        // The sim seam's order: read the counters, stop the program, reset the counters
        std::vector<SimMech::Stats> stats(size);
        for (size_t i = 0; i < size; ++i)
            SimMech::ReadStats(scenario.GetPlayer(i), stats[i]);
        result.MechProgramEntryErrors = SimMech::TakeProgramErrors(boss, result.MechProgramEntryErrorMessages);
        if (result.MechProgramEntryErrors)
            LOG_ERROR("server.dpssim", "mod-dpssim: mechanics iteration {} - {} program entr{} failed (first: {}); "
                "the report lists them.", iteration + 1, result.MechProgramEntryErrors,
                result.MechProgramEntryErrors == 1 ? "y" : "ies", result.MechProgramEntryErrorMessages.empty()
                ? std::string("?") : result.MechProgramEntryErrorMessages.front());
        scenario.EndIteration();
        SimMech::StopProgram(boss);
        if (scenario.BossSwings())
            SimTankDummy::EndFight(bossList);
        for (size_t i = 0; i < size; ++i)
            SimMech::ResetStats(scenario.GetPlayer(i));

        result.Success = true;
        result.MechanicsMode = true;
        result.ElapsedMs = result.ActorDied ? config.DurationMs : clock.GetElapsedMs();
        double const seconds = double(config.DurationMs) / 1000.0;
        for (size_t i = 0; i < size; ++i)
        {
            Player* player = scenario.GetPlayer(i);
            SimMechanics::MemberSpec const& spec = scenario.GetSpec(i);
            SimMechanics::MemberResult member = scenario.GetTally(i);
            member.Index = uint32(i);
            member.Profile = spec.Profile;
            member.MemberRole = spec.MemberRole;
            member.UnderTest = spec.UnderTest;
            member.Race = player->getRace();
            member.Class = PlayerbotAI::BotClass(player); // a Hero member reports its profile class
            member.SpecTab = AiFactory::GetPlayerSpecTab(player);
            member.StrategyInstalled = installed[i];
            member.Strategies = scenario.GetBot(i).DescribeStrategies();
            member.Stripped = scenario.GetStripped(i);
            member.Damage = scenario.GetRecorder(i)->GetTotalDamage();
            // Every member is charged the full duration, as every DPS report does
            member.Dps = seconds > 0.0 ? double(member.Damage) / seconds : 0.0;
            for (SimHeal::HealEvent const& heal : scenario.GetHealRecorder(i)->GetHealEvents())
            {
                member.HealEffective += heal.Effective;
                member.HealOverheal += heal.Overheal;
            }
            for (SimHeal::AbsorbEvent const& absorb : scenario.GetHealRecorder(i)->GetAbsorbEvents())
                member.HealAbsorb += absorb.Amount;
            member.Hps = seconds > 0.0 ? double(member.HealEffective + member.HealAbsorb) / seconds : 0.0;
            for (CastRecorder::CastEvent const& cast : scenario.GetCastRecorder(i)->GetCastEvents())
                if (!cast.IsTriggered)
                    ++member.Casts;
            member.ModuleStats = std::move(stats[i]);
            result.MechMembers.push_back(std::move(member));
        }

        // The actor's own damage in the DPS fields too, so a log line or a tool that reads summary.dps sees the
        // member under test
        result.TotalDamage = result.MechMembers[actorIndex].Damage;
        result.MechGroupFailures = scenario.GetGroupFailures();
        result.MechFailureLog = scenario.GetFailureLog();
        result.MechFailuresDropped = scenario.GetFailuresDropped();
        result.MechStrayFailures = scenario.GetStrayFailures();
        if (DamageTakenRecorder* tankRecorder = scenario.GetTankRecorder())
        {
            for (SimTank::SwingEvent const& swing : tankRecorder->GetSwings())
            {
                ++result.MechTankSwings;
                result.MechTankDamageTaken += swing.Final;
            }
            result.MechTankSaves = tankRecorder->GetSavedHits();
        }

        result.WallClockMs = uint32(std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now() - wallStart).count());
    }

    // One summary line per iteration and one per member (the JSON report carries the same numbers)
    void LogMechanicsSummary(SimDaemon::RunResult const& result, uint32 iteration, uint32 iterations)
    {
        uint32 failures = 0;
        for (SimMechanics::MemberResult const& m : result.MechMembers)
            failures += m.FailureTotal;
        uint32 groupFailures = 0;
        for (auto const& [type, byKey] : result.MechGroupFailures)
            for (auto const& [key, count] : byKey)
                groupFailures += count;

        LOG_INFO("server.dpssim", "mod-dpssim:   mechanics iteration {}/{} - program '{}' (seed {}, started {}, {} "
            "entry error(s)), {} ms ({} wall ms): {} member failure(s), {} group failure(s), {} stray; tank took {} in "
            "{} swing(s), {} save(s).", iteration, iterations, result.MechProgram, result.MechSeed,
            result.MechProgramStarted ? "yes" : "NO", result.MechProgramEntryErrors, result.ElapsedMs,
            result.WallClockMs, failures, groupFailures, result.MechStrayFailures, result.MechTankDamageTaken,
            result.MechTankSwings, result.MechTankSaves);

        for (SimMechanics::MemberResult const& m : result.MechMembers)
        {
            uint64 solves = 0, escapeMs = 0, holdMs = 0;
            for (auto const& [name, value] : m.ModuleStats.Counters)
                if (name == "solves")
                    solves = value;
            for (auto const& [name, value] : m.ModuleStats.ModeMs)
            {
                if (name == "escape")
                    escapeMs = value;
                else if (name == "hold")
                    holdMs = value;
            }
            LOG_INFO("server.dpssim", "mod-dpssim:     member {} ({} {}{}): {:.1f} DPS, {:.1f} HPS, {} cast(s), "
                "{} failure(s) ({} hit(s)), moving {} ms ({:.1f} yd), strategy {}, {} solve(s), escape {} ms, "
                "hold {} ms, leaks {}/{}/{}"
                "{}.", m.Index, SimMechanics::RoleName(m.MemberRole), m.Profile, m.UnderTest ? ", under test" : "",
                m.Dps, m.Hps, m.Casts, m.FailureTotal, m.Hits, m.MovingMs, m.DistanceYd,
                m.StrategyInstalled ? "installed" : "MISSING", solves, escapeMs, holdMs, m.ModuleStats.LeakMoves,
                m.ModuleStats.LeakCasts, m.ModuleStats.LeakTurns, m.Died ? ", DIED" : "");
        }
    }

    // ---- Kill mode (SIM-K, T1 world bosses HANDOFF section 3.12) ----

    // The group's pre-pull buff phase on the kill attempt's own clock (RunGroupBuffPhase()'s rules: every bot on its
    // trimmed non-combat engine, ticked once per step plus the playerbots hook, ending early when anyone enters
    // combat). One clock runs the whole attempt (buffs, pulls, the wait for the evade), so the game time never runs
    // back between pulls. The strategies it removes stay off until each member's own engage (RunKillIteration).
    void RunKillBuffPhase(SimDaemon::RunConfig const& config, SimClock& clock, uint32 buffMs,
        SimMechanicsScenario& scenario)
    {
        size_t const size = scenario.Size();
        Map* map = scenario.GetMap();
        for (size_t i = 0; i < size; ++i)
            scenario.GetBot(i).BeginBuffPhase();

        uint32 const startMs = clock.GetElapsedMs();
        while (clock.GetElapsedMs() - startMs < buffMs)
        {
            clock.Tick(map);
            for (size_t i = 0; i < size; ++i)
            {
                scenario.GetBot(i).UpdateAI(config.StepMs);
                scenario.GetBot(i).AckNearTeleport();
            }

            size_t inCombat = size;
            for (size_t i = 0; i < size && inCombat == size; ++i)
                if (scenario.GetPlayer(i)->IsInCombat())
                    inCombat = i;
            if (inCombat != size)
            {
                Unit* with = scenario.GetPlayer(inCombat)->GetCombatManager().GetAnyTarget();
                LOG_WARN("server.dpssim", "mod-dpssim: kill buff phase ended early at {} ms - member {} entered combat "
                    "with {} (entry {}).", clock.GetElapsedMs() - startMs, inCombat, with ? with->GetName() : "nothing",
                    with ? with->GetEntry() : 0);
                break;
            }

            if (config.RealTimePaced)
                std::this_thread::sleep_for(std::chrono::milliseconds(config.StepMs));
        }

        // The strategies the phase removed stay off until each member's own engage (EndBuffPhase() at the pull for the
        // tanks, after the tank lead for the rest): restored here, the non-tanks would sit the lead out on the full
        // non-combat engine ("grind", "rpg", "move random") while the map ticks
        for (size_t i = 0; i < size; ++i)
            scenario.GetPlayer(i)->InterruptNonMeleeSpells(false);
    }

    // A healer's mana as a percent of its max (0 without mana)
    float ManaPct(Player const* player)
    {
        uint32 const max = player->GetMaxPower(POWER_MANA);
        return max ? 100.0f * float(player->GetPower(POWER_MANA)) / float(max) : 0.0f;
    }

    // The kill attempt (DpsSim.MechanicsBossEntry): the boss was summoned on the anchor with its knobs armed while the
    // group waited at its staging spots (SimMechanicsScenario). Per pull: the buff phase at the staging spots, every
    // member refilled, moved to its fight spot, the pull on the first tank (WorldBossKit's PullNow: Azuregos's gossip
    // path), the tanks engaged at once and everyone else after MechKillTankLeadMs, then the tick loop until the boss
    // dies, the frame ends the fight (wipe, leash, other) or the pull reaches DurationMs. After a wipe (at most
    // MechKillMaxWipes): the boss's evade runs out, every member is reset and sent back to staging, the health scale
    // is armed again (the frame clears the knobs when a fight ends) and the next pull starts. No drill program runs:
    // the boss's own mechanics post to the module's failure sink, and its log lines ("world-bosses <key> ...") go to
    // the run log, which tools/kill_report.py counts per pull between this function's "kill pull" lines.
    void RunKillIteration(SimDaemon::RunConfig const& config, SimMechanicsScenario& scenario,
        SimDaemon::RunResult& result)
    {
        auto const wallStart = std::chrono::steady_clock::now();
        Map* map = scenario.GetMap();
        size_t const size = scenario.Size();
        std::vector<Creature*> const bossList = scenario.GetBossList();

        SimMechanics::KillResult& kill = result.MechKill;
        kill.Enabled = true;
        kill.BossEntry = config.MechKillEntry;
        uint32 bossMap = 0;
        SimWorldBoss::BossOf(config.MechKillEntry, bossMap, kill.BossKey);
        kill.MapId = scenario.GetAnchorMapId();
        kill.Spot = scenario.GetBossSpot();
        kill.HealthPct = config.MechKillHealthPct;
        kill.CountFloor = config.MechKillCountFloor;
        kill.MaxWipes = config.MechKillMaxWipes;
        kill.CapMs = config.DurationMs;
        result.MechanicsMode = true;
        result.MechProgram = "kill";
        result.MechSeed = config.MechSeed;
        result.MechProgramStarted = true;

        std::vector<ObjectGuid> guids;
        for (size_t i = 0; i < size; ++i)
        {
            guids.push_back(scenario.GetPlayer(i)->GetGUID());
            if (scenario.GetSpec(i).MemberRole == SimMechanics::Role::Healer)
            {
                SimMechanics::KillHealer healer;
                healer.Member = uint32(i);
                kill.Healers.push_back(std::move(healer));
            }
        }
        SimKillRecorder& intake = SimKillRecorder::Instance();
        intake.Track(guids, scenario.GetBossGuid());
        std::vector<uint32> deathsByMember(size, 0);

        uint32 buffMs = 0;
        for (size_t i = 0; i < size; ++i)
            buffMs = std::max(buffMs, scenario.GetSpec(i).PrePullBuffMs);
        buffMs = std::min(buffMs, ITERATION_GAP_MS);

        uint32 const nowMs = std::max(getMSTime(), uint32(GameTime::GetGameTimeMS().count()));
        SimClock clock(config.StepMs, nowMs + ITERATION_GAP_MS - buffMs);
        // The clock's elapsed time at the first pull: every report time is relative to it
        uint32 attemptZero = 0;
        std::vector<SimActor::InCombatSheet> inCombatSheets(size);
        std::vector<bool> installed(size, false);
        std::vector<uint64> damageAtPull(size, 0);
        for (size_t i = 0; i < size; ++i)
            SimMech::ResetStats(scenario.GetPlayer(i));

        if (size > 0)
            WarnHostilesNearStaging(scenario.GetPlayer(0), scenario.GetBossGuid());

        for (uint32 pull = 0; true; ++pull)
        {
            Creature* boss = scenario.GetBoss();
            if (!boss || !boss->IsAlive())
            {
                kill.Outcome = "error";
                kill.Error = "the boss is gone before the pull";
                break;
            }

            // The start of every pull: cooldowns, pets and proc cooldowns as every iteration (RunMechanicsIteration),
            // the buff phase at the staging spots, everyone refilled
            for (size_t i = 0; i < size; ++i)
            {
                Player* player = scenario.GetPlayer(i);
                player->GetSpellHistory()->ResetAllCooldowns();
                if (!scenario.GetBot(i).EnsurePet())
                    LOG_ERROR("server.dpssim", "mod-dpssim: member {}'s hunter pet could not be restored for kill pull "
                        "{} - it runs without one.", i, pull + 1);
                for (auto const& [spellId, aura] : player->GetOwnedAuras())
                    aura->ResetProcCooldown();
            }
            if (buffMs > 0)
                RunKillBuffPhase(config, clock, buffMs, scenario);
            for (size_t i = 0; i < size; ++i)
            {
                Player* player = scenario.GetPlayer(i);
                if (player->IsAlive())
                    RefillResources(player, {});
            }

            // The pull
            uint32 const pullMs = clock.GetElapsedMs();
            Acore::Time::SetSimClockOverride(Milliseconds(clock.GetStartMs() + pullMs));
            GameTime::UpdateGameTimers();
            if (pull == 0)
            {
                attemptZero = pullMs;
                scenario.BeginIteration(clock.GetStartMs() + pullMs);
                // The first buff phase's casts and heals (buffs, Prayer of Mending, Earth Shield ticks) are not the
                // fight's: rewind the recorders as the stand-in iteration does, and note the auras up at the pull
                for (size_t i = 0; i < size; ++i)
                {
                    Player* player = scenario.GetPlayer(i);
                    scenario.GetRecorder(i)->Reset();
                    scenario.GetCastRecorder(i)->Reset();
                    scenario.GetHealRecorder(i)->Reset();
                    scenario.GetRecorder(i)->RecordAurasPresent(player);
                    scenario.GetRecorder(i)->RecordAurasPresent(boss);
                }
            }
            for (size_t i = 0; i < size; ++i)
            {
                scenario.GetBot(i).RestartCombatClock();
                damageAtPull[i] = scenario.GetRecorder(i)->GetTotalDamage();
            }

            SimWorldBoss::State before;
            SimWorldBoss::ReadState(boss, before);
            scenario.MoveToFightSpots();
            size_t const tankIndex = scenario.GetTankIndex() < size ? scenario.GetTankIndex() : 0;
            Player* tank = scenario.GetPlayer(tankIndex);

            // The start line goes out before the pull: the boss logs the frame's pull / count lines and its own plan
            // or clock start inside Pull(), and tools/kill_report.py files a line under the pull it follows
            SimMechanics::KillPull record;
            record.Index = pull + 1;
            record.StartMs = pullMs - attemptZero;
            record.HealthPct = before.HealthPct;
            LOG_INFO("server.dpssim", "mod-dpssim: kill pull {} start at {} ms - boss {} ({}), health scale {}%, count "
                "floor {}, tank member {}.", record.Index, record.StartMs, kill.BossEntry, kill.BossKey,
                before.HealthPct, before.CountFloor, tankIndex);

            if (!SimWorldBoss::Pull(boss, tank))
            {
                kill.Outcome = "error";
                kill.Error = Acore::StringFormat("pull {} refused (the boss is dead, evading or already fighting)",
                    pull + 1);
                LOG_ERROR("server.dpssim", "mod-dpssim: kill pull {} - {}.", pull + 1, kill.Error);
                break;
            }
            for (size_t i = 0; i < size; ++i)
            {
                if (scenario.GetSpec(i).MemberRole != SimMechanics::Role::Tank)
                    continue;
                scenario.GetBot(i).EndBuffPhase();
                if (scenario.GetPlayer(i)->IsAlive())
                    scenario.GetBot(i).ReestablishCombatState(bossList);
            }
            bool othersEngaged = false;

            std::vector<bool> alive(size);
            for (size_t i = 0; i < size; ++i)
                alive[i] = scenario.GetPlayer(i)->IsAlive();
            uint32 lastReconcile = 0;
            uint32 lastManaSample = 0;
            uint32 lastBossSample = 0;
            uint32 allDeadSince = 0;
            bool allDead = false;
            bool forcedEvade = false;
            std::string end;
            while (true)
            {
                clock.Tick(map);
                uint32 const t = clock.GetElapsedMs() - pullMs;
                uint32 const at = clock.GetElapsedMs() - attemptZero;

                for (size_t i = 0; i < size; ++i)
                    scenario.GetBot(i).AckNearTeleport();
                scenario.Step(at, config.StepMs);
                for (size_t i = 0; i < size; ++i)
                    inCombatSheets[i].Sample(scenario.GetPlayer(i), config.StepMs);

                boss = scenario.GetBoss();
                if (!boss)
                {
                    end = "error";
                    kill.Error = "the boss left the world mid-pull";
                    break;
                }

                if (!othersEngaged && t >= config.MechKillTankLeadMs)
                {
                    othersEngaged = true;
                    for (size_t i = 0; i < size; ++i)
                    {
                        if (scenario.GetSpec(i).MemberRole == SimMechanics::Role::Tank)
                            continue;
                        scenario.GetBot(i).EndBuffPhase();
                        if (boss->IsAlive() && scenario.GetPlayer(i)->IsAlive())
                            scenario.GetBot(i).ReestablishCombatState(bossList);
                    }
                }

                // Deaths (a battle resurrection or a corpse run brings a member back; its next death counts again)
                bool anyAlive = false;
                for (size_t i = 0; i < size; ++i)
                {
                    bool const now = scenario.GetPlayer(i)->IsAlive();
                    if (alive[i] && !now)
                    {
                        kill.Deaths.push_back({ uint32(i), record.Index, at });
                        ++record.Deaths;
                        ++deathsByMember[i];
                        LOG_INFO("server.dpssim", "mod-dpssim: kill pull {} - member {} ({} {}) died at {} ms.",
                            record.Index, i, SimMechanics::RoleName(scenario.GetSpec(i).MemberRole),
                            scenario.GetSpec(i).Profile, at);
                    }
                    alive[i] = now;
                    anyAlive = anyAlive || now;
                }

                bool const firstTick = t <= config.StepMs;
                if (firstTick || t - lastReconcile >= SimMechanics::KILL_RECONCILE_MS)
                {
                    lastReconcile = t;
                    for (size_t i = 0; i < size; ++i)
                        installed[i] = SimMech::ReconcileBot(scenario.GetPlayer(i)) || installed[i];
                }
                if (firstTick || t - lastManaSample >= SimMechanics::KILL_MANA_SAMPLE_MS)
                {
                    lastManaSample = t;
                    // A dead healer has no sample (a corpse reads 0 mana, which is no OOM)
                    for (SimMechanics::KillHealer& healer : kill.Healers)
                        if (scenario.GetPlayer(healer.Member)->IsAlive())
                            healer.Mana.push_back({ at, ManaPct(scenario.GetPlayer(healer.Member)) });
                }
                if (firstTick || t - lastBossSample >= SimMechanics::KILL_BOSS_SAMPLE_MS)
                {
                    lastBossSample = t;
                    kill.BossHealth.push_back({ at, boss->GetHealthPct() });
                }
                if (!record.BossMaxHealth && t >= 1000)
                    record.BossMaxHealth = boss->GetMaxHealth();

                // The end of the pull
                if (boss->isDead())
                {
                    end = "kill";
                    break;
                }
                SimWorldBoss::State state;
                SimWorldBoss::ReadState(boss, state);
                if (state.Valid && !state.InFight && state.HasEnd && state.Pulls > before.Pulls)
                {
                    end = state.LastEnd;
                    break;
                }
                if (state.Valid && !state.InFight && state.Pulls == before.Pulls && t >= 5000)
                {
                    end = "error";
                    kill.Error = Acore::StringFormat("pull {} never started a fight (no pull line in 5 s)",
                        record.Index);
                    break;
                }
                if (!anyAlive)
                {
                    if (!allDead)
                    {
                        allDead = true;
                        allDeadSince = t;
                    }
                    else if (!forcedEvade && t - allDeadSince >= SimMechanics::KILL_WIPE_GRACE_MS)
                    {
                        // Every member has been dead for the grace and the frame still holds the fight (a pet or a
                        // stray on its threat list): end it as the wipe it is
                        forcedEvade = true;
                        LOG_WARN("server.dpssim", "mod-dpssim: kill pull {} - every member dead for {} ms and the boss "
                            "is still fighting; forcing its evade.", record.Index, t - allDeadSince);
                        if (boss->IsAIEnabled)
                            boss->AI()->EnterEvadeMode();
                    }
                    else if (forcedEvade && t - allDeadSince >= 2 * SimMechanics::KILL_WIPE_GRACE_MS)
                    {
                        end = "wipe";
                        break;
                    }
                }
                else
                    allDead = false;
                if (t >= config.DurationMs)
                {
                    end = "cap";
                    break;
                }

                if (config.RealTimePaced)
                    std::this_thread::sleep_for(std::chrono::milliseconds(config.StepMs));
            }

            // A pull that ended inside the tank lead: the others never engaged, so their strategies come back now
            for (size_t i = 0; i < size; ++i)
                scenario.GetBot(i).EndBuffPhase();

            // The pull's record
            uint32 const endAt = clock.GetElapsedMs() - attemptZero;
            record.EndMs = endAt;
            record.End = end;
            if (boss)
            {
                record.BossHealthPctAtEnd = boss->isDead() ? 0.0f : boss->GetHealthPct();
                if (!record.BossMaxHealth)
                    record.BossMaxHealth = boss->GetMaxHealth();
                SimWorldBoss::State state;
                SimWorldBoss::ReadState(boss, state);
                record.HeldCount = state.HeldCount;
                record.FrameDeaths = state.FightDeaths;
            }
            for (size_t i = 0; i < size; ++i)
                record.BossDamage += scenario.GetRecorder(i)->GetTotalDamage() - damageAtPull[i];
            uint32 const pullLengthMs = record.EndMs - record.StartMs;
            record.RaidDps = pullLengthMs ? double(record.BossDamage) / (double(pullLengthMs) / 1000.0) : 0.0;
            for (SimMechanics::KillHealer& healer : kill.Healers)
            {
                uint32 oomAt = 0;
                uint32 oomMs = 0;
                float endPct = 0.0f;
                for (SimMechanics::KillSample const& sample : healer.Mana)
                {
                    if (sample.AtMs < record.StartMs || sample.AtMs > record.EndMs)
                        continue;
                    endPct = sample.Pct;
                    if (sample.Pct < SimMechanics::KILL_OOM_PCT)
                    {
                        if (!oomAt)
                            oomAt = std::max(sample.AtMs, 1u);
                        oomMs += SimMechanics::KILL_MANA_SAMPLE_MS;
                    }
                }
                healer.OomAtMs.push_back(oomAt);
                healer.OomMs.push_back(oomMs);
                healer.EndPct.push_back(endPct);
            }
            kill.Pulls.push_back(record);
            LOG_INFO("server.dpssim", "mod-dpssim: kill pull {} end={} at {} ms after {} ms - boss {:.1f}% of {} "
                "(held count {}), raid DPS {:.0f}, {} death(s) (frame {}).", record.Index, record.End, record.EndMs,
                pullLengthMs, record.BossHealthPctAtEnd, record.BossMaxHealth, record.HeldCount, record.RaidDps,
                record.Deaths, record.FrameDeaths);

            if (end == "kill")
            {
                kill.Outcome = "kill";
                kill.KillTimeMs = pullLengthMs;
                break;
            }
            if (end == "cap" || end == "error")
            {
                kill.Outcome = end;
                break;
            }

            // A wipe, a leash or another evade
            ++kill.Wipes;
            if (kill.Wipes > config.MechKillMaxWipes)
            {
                kill.Outcome = "wipe";
                break;
            }

            // The boss walks home and leaves its evade; then the group comes back
            uint32 const waitStart = clock.GetElapsedMs();
            bool home = false;
            while (clock.GetElapsedMs() - waitStart < SimMechanics::KILL_EVADE_WAIT_MS)
            {
                clock.Tick(map);
                for (size_t i = 0; i < size; ++i)
                    scenario.GetBot(i).AckNearTeleport();
                boss = scenario.GetBoss();
                SimWorldBoss::State state;
                if (boss && SimWorldBoss::ReadState(boss, state) && state.Alive && !state.InFight && !state.Evading)
                {
                    home = true;
                    break;
                }
            }
            if (!home)
                LOG_WARN("server.dpssim", "mod-dpssim: kill pull {} - the boss was still evading or fighting {} ms "
                    "after the wipe; the next pull goes ahead.", record.Index, SimMechanics::KILL_EVADE_WAIT_MS);
            boss = scenario.GetBoss();
            if (!boss)
            {
                kill.Outcome = "error";
                kill.Error = "the boss left the world after a wipe";
                break;
            }
            for (size_t i = 0; i < size; ++i)
                ResetForNextIteration(scenario.GetPlayer(i), {}, scenario.GetBot(i), scenario.GetRecorder(i),
                    scenario.GetCastRecorder(i), scenario.GetStart(i), false);
            scenario.ReturnToStart();
            // The frame cleared the knobs when the fight ended (rule 4): arm them for the next pull
            if (config.MechKillHealthPct != 100 && !SimWorldBoss::ArmHealth(boss, config.MechKillHealthPct))
                LOG_ERROR("server.dpssim", "mod-dpssim: kill pull {} - re-arming the health scale {}% failed.",
                    record.Index + 1, config.MechKillHealthPct);
            if (config.MechKillCountFloor)
                SimWorldBoss::ArmCountFloor(boss, config.MechKillCountFloor);
            LOG_INFO("server.dpssim", "mod-dpssim: kill wipe {} of {} allowed - the group is reset at its staging "
                "spots, health scale {}% armed again.", kill.Wipes, config.MechKillMaxWipes, config.MechKillHealthPct);
        }

        // A pull that never started (the boss gone, the pull refused): the buff phase's strategies come back
        for (size_t i = 0; i < size; ++i)
            scenario.GetBot(i).EndBuffPhase();

        if (kill.Outcome.empty())
            kill.Outcome = "error";
        if (kill.Outcome == "error" && kill.Error.empty())
            kill.Error = "unknown";

        for (size_t i = 0; i < size; ++i)
            if (Player* member = scenario.GetPlayer(i))
                inCombatSheets[i].LogAndReset(member->GetName());

        std::vector<SimMech::Stats> stats(size);
        for (size_t i = 0; i < size; ++i)
            SimMech::ReadStats(scenario.GetPlayer(i), stats[i]);
        scenario.EndIteration();
        for (size_t i = 0; i < size; ++i)
            SimMech::ResetStats(scenario.GetPlayer(i));

        // Fight time: every pull's length (the buff phases and the waits between pulls are not in it)
        uint32 fightMs = 0;
        for (SimMechanics::KillPull const& p : kill.Pulls)
            fightMs += p.EndMs - p.StartMs;
        for (size_t i = 0; i < size; ++i)
        {
            SimMechanics::KillIntake in;
            in.Member = uint32(i);
            in.Taken = intake.GetTaken(i);
            in.FromBoss = intake.GetFromBoss(i);
            in.Deaths = deathsByMember[i];
            kill.Intake.push_back(in);
        }

        result.Success = kill.Outcome != "error";
        result.ElapsedMs = fightMs;
        double const seconds = double(fightMs) / 1000.0;
        for (size_t i = 0; i < size; ++i)
        {
            Player* player = scenario.GetPlayer(i);
            SimMechanics::MemberSpec const& spec = scenario.GetSpec(i);
            SimMechanics::MemberResult member = scenario.GetTally(i);
            member.Index = uint32(i);
            member.Profile = spec.Profile;
            member.MemberRole = spec.MemberRole;
            member.UnderTest = spec.UnderTest;
            member.Race = player->getRace();
            member.Class = PlayerbotAI::BotClass(player); // a Hero member reports its profile class
            member.SpecTab = AiFactory::GetPlayerSpecTab(player);
            member.StrategyInstalled = installed[i];
            member.Strategies = scenario.GetBot(i).DescribeStrategies();
            member.Stripped = scenario.GetStripped(i);
            member.Damage = scenario.GetRecorder(i)->GetTotalDamage();
            member.Dps = seconds > 0.0 ? double(member.Damage) / seconds : 0.0;
            for (SimHeal::HealEvent const& heal : scenario.GetHealRecorder(i)->GetHealEvents())
            {
                member.HealEffective += heal.Effective;
                member.HealOverheal += heal.Overheal;
            }
            for (SimHeal::AbsorbEvent const& absorb : scenario.GetHealRecorder(i)->GetAbsorbEvents())
                member.HealAbsorb += absorb.Amount;
            member.Hps = seconds > 0.0 ? double(member.HealEffective + member.HealAbsorb) / seconds : 0.0;
            for (CastRecorder::CastEvent const& cast : scenario.GetCastRecorder(i)->GetCastEvents())
                if (!cast.IsTriggered)
                    ++member.Casts;
            member.ModuleStats = std::move(stats[i]);
            result.MechMembers.push_back(std::move(member));
        }
        result.TotalDamage = result.MechMembers[scenario.GetActorIndex()].Damage;
        result.MechGroupFailures = scenario.GetGroupFailures();
        result.MechFailureLog = scenario.GetFailureLog();
        result.MechFailuresDropped = scenario.GetFailuresDropped();
        result.MechStrayFailures = scenario.GetStrayFailures();
        for (SimMechanics::KillIntake const& in : kill.Intake)
            if (scenario.GetSpec(in.Member).MemberRole == SimMechanics::Role::Tank)
                result.MechTankDamageTaken += in.Taken;

        result.WallClockMs = uint32(std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now() - wallStart).count());

        std::string healers;
        for (SimMechanics::KillHealer const& healer : kill.Healers)
        {
            uint32 firstOom = 0;
            for (uint32 oom : healer.OomAtMs)
                if (oom && !firstOom)
                    firstOom = oom;
            healers += Acore::StringFormat("{}member {} OOM {}", healers.empty() ? "" : ", ", healer.Member,
                firstOom ? Acore::StringFormat("at {} ms", firstOom) : std::string("never"));
        }
        LOG_INFO("server.dpssim", "mod-dpssim: kill outcome={} - {} pull(s), {} wipe(s), kill time {} ms, {} death(s), "
            "fight {} ms ({} wall ms); healers: {}.", kill.Outcome, kill.Pulls.size(), kill.Wipes, kill.KillTimeMs,
            kill.Deaths.size(), fightMs, result.WallClockMs, healers.empty() ? std::string("none") : healers);
        if (!kill.Error.empty())
            LOG_ERROR("server.dpssim", "mod-dpssim: kill run error: {}.", kill.Error);
    }

    // RunPlayerbotBatch()'s mechanics branch: one group, one boss and one set of bots for every iteration, each member
    // reset between iterations exactly as a DPS batch resets its actor (ResetForNextIteration()), then put back on its
    // start spot
    bool RunMechanicsBatch(SimDaemon::RunConfig const& config, uint32 iterations,
        std::vector<SimDaemon::RunResult>& results)
    {
        if (!SimMech::Available())
        {
            LOG_ERROR("server.dpssim", "mod-dpssim: SimDaemon::RunMechanicsBatch() - this worldserver is built without "
                "mod-boss-mechanics - aborting.");
            return false;
        }
        if (config.MechMembers.empty() || config.MechPrograms.empty())
        {
            LOG_ERROR("server.dpssim", "mod-dpssim: SimDaemon::RunMechanicsBatch() - no group or no program - "
                "aborting.");
            return false;
        }

        // The module's bot glue registers on the first world tick, which a sim never reaches (the mod-dungeon-clear
        // crash, docs/bugs-and-fixes.md): register it now, before any bot exists
        if (!SimMech::RegisterBotGlue())
        {
            LOG_ERROR("server.dpssim", "mod-dpssim: SimDaemon::RunMechanicsBatch() - the boss-mechanics bot glue is "
                "off (BossMechanics.Bots.Enable = 0, or no playerbots) - aborting.");
            return false;
        }

        bool const kill = config.MechKillEntry != 0;
        if (kill && iterations != 1)
        {
            LOG_ERROR("server.dpssim", "mod-dpssim: SimDaemon::RunMechanicsBatch() - a kill run is one attempt: "
                "DpsSim.Iterations must be 1, got {} - aborting.", iterations);
            return false;
        }

        SimMechanicsScenario::Setup setup;
        setup.Members = config.MechMembers;
        setup.Level = uint8(config.ActorLevel);
        setup.AnchorRace = config.MechAnchorRace;
        setup.HasAnchor = config.MechAnchorSet;
        setup.AnchorMapId = config.MechAnchorMapId;
        setup.Anchor.Relocate(config.MechAnchorX, config.MechAnchorY, config.MechAnchorZ, config.MechAnchorO);
        setup.KillEntry = config.MechKillEntry;
        setup.KillHealthPct = config.MechKillHealthPct;
        setup.KillCountFloor = config.MechKillCountFloor;
        setup.BossConfig = MakeTargetConfig(config);
        setup.BossConfig.TargetRank = SimTarget::Rank::Boss;
        // With the tank AI and no drain the boss keeps the huge default pool and is refilled every step, as a tank sim
        // dummy (MakeTargetConfig() only knows tank mode)
        if (config.MechBossSwings && !config.DummyHealthDrain)
        {
            setup.BossConfig.MaxHealth = SimTarget::Config().MaxHealth;
            setup.BossConfig.StartHealthPct = 0.0f;
        }
        setup.BossSwings = config.MechBossSwings;
        setup.BossSettings.Hit = config.MechBossHit;
        setup.BossSettings.SwingMs = config.MechBossSwingMs;
        setup.BossSettings.Crit = config.MechBossCrit;

        SimMechanicsScenario scenario;
        if (!scenario.Create(setup))
        {
            LOG_ERROR("server.dpssim", "mod-dpssim: SimDaemon::RunMechanicsBatch() - building the group failed - "
                "aborting.");
            return false;
        }
        scenario.LogRoles();

        if (kill)
        {
            LOG_INFO("server.dpssim", "mod-dpssim: mechanics KILL mode - {} member(s), boss entry {}, health scale "
                "{}%, at most {} wipe(s), {} ms pull cap.", scenario.Size(), config.MechKillEntry,
                config.MechKillHealthPct, config.MechKillMaxWipes, config.DurationMs);
            SimDaemon::RunResult result;
            RunKillIteration(config, scenario, result);
            LogMechanicsSummary(result, 1, 1);
            results.push_back(std::move(result));
            return true;
        }

        std::string programs;
        for (std::string const& program : config.MechPrograms)
            programs += (programs.empty() ? "'" : ", '") + program + "'";
        LOG_INFO("server.dpssim", "mod-dpssim: mechanics mode - {} member(s), member {} under test, programs [{}] "
            "(iteration i runs entry i mod {}), seed {} + i, damage {}, boss swings {}.", scenario.Size(),
            scenario.GetActorIndex(), programs, config.MechPrograms.size(), config.MechSeed, config.MechDamage,
            scenario.BossSwings() ? "on" : "off");

        for (uint32 i = 0; i < iterations; ++i)
        {
            if (i > 0)
            {
                for (size_t m = 0; m < scenario.Size(); ++m)
                    ResetForNextIteration(scenario.GetPlayer(m), scenario.GetBossList(), scenario.GetBot(m),
                        scenario.GetRecorder(m), scenario.GetCastRecorder(m), scenario.GetStart(m));
                for (size_t m = 0; m < scenario.Size(); ++m)
                    scenario.GetHealRecorder(m)->Reset();
                scenario.ReturnToStart();
            }

            SimDaemon::RunResult result;
            RunMechanicsIteration(config, scenario, i, result);
            LogMechanicsSummary(result, i + 1, iterations);
            results.push_back(std::move(result));
        }

        return true;
    }
}

bool SimDaemon::RunOnce(RunConfig const& config, RunResult& result)
{
    result = RunResult{};

    SpellInfo const* frostbolt = sSpellMgr->GetSpellInfo(config.SpellId);
    if (!frostbolt)
    {
        LOG_ERROR("server.dpssim", "mod-dpssim: SimDaemon::RunOnce() - spell {} not found in spell_dbc - aborting.", config.SpellId);
        return false;
    }

    SimActor actor;
    SimActor::Config actorConfig;
    actorConfig.Name = "SimActor";
    actorConfig.Race = config.ActorRace;
    actorConfig.Class = CLASS_MAGE;
    actorConfig.Gender = GENDER_MALE;
    actorConfig.Level = config.ActorLevel;
    actorConfig.SpellPower = config.SpellPower;
    actorConfig.GearItemIds = config.GearItemIds;
    actorConfig.CombatRatings = config.CombatRatings;
    actorConfig.Stats = config.Stats;
    actorConfig.AttackPower = config.AttackPower;
    if (!actor.Create(actorConfig))
    {
        LOG_ERROR("server.dpssim", "mod-dpssim: SimDaemon::RunOnce() - SimActor::Create() failed - aborting.");
        return false;
    }

    Player* player = actor.GetPlayer();

    // GiveLevel() takes a character to a level, it doesn't teach trainer-taught class spells -
    // the rotation's spell has to be learned explicitly, same as a real character would need a
    // trainer visit. This is the hardcoded rotation's own spell, so it's taught here rather than by
    // SimActor (which has no opinion on what spells an actor knows). learnSpell() doesn't itself
    // check spellLevel/baseLevel gating, so this works even for an actor below the spell's normal
    // learn level (config.ActorLevel = 5 against spell 116's BaseLevel = 4 is fine either way).
    player->learnSpell(config.SpellId);

    Map* map = player->GetMap();

    // Always one dummy: the hardcoded rotation casts at a single target
    SimTargetGroup targets;
    if (!targets.Create(player, 1, config.TargetSpreadYards, MakeTargetConfig(config)))
    {
        LOG_ERROR("server.dpssim", "mod-dpssim: SimDaemon::RunOnce() - SimTarget::Create() failed - aborting.");
        return false;
    }

    Creature* dummy = targets.GetPrimary();

    // Must be heap-allocated, not a local/stack object - see EventRecorder.h's doc comment.
    // Deliberately never deleted (ScriptMgr::Unload() owns it from construction onward); calling
    // RunOnce() several times in one process (as SimTests::RunAll() does) leaks one of these per
    // call for the process's remaining lifetime - documented, known, harmless. See EventRecorder.h.
    EventRecorder* recorder = new EventRecorder(player->GetGUID(), targets.GetGuids(), config.SpellId);

    // Same heap-allocation/never-deleted rules as `recorder` above - see CastRecorder.h's doc
    // comment. Unfiltered by spell id on purpose (a cast log tracks every ability, not just the
    // rotation's one damage spell) - RunOnce()'s hardcoded RotationTick() only ever casts Frostbolt
    // anyway, so this mostly matters for RunPlayerbotOnce() below, but is added here too for symmetry.
    CastRecorder* castRecorder = new CastRecorder(player->GetGUID(), targets.GetGuids());

    SimClock clock(config.StepMs);
    uint32 castAttempts = 0;
    uint32 lastManaSampleMs = 0;
    bool sampledManaOnce = false;
    std::vector<SimDaemon::RunResult::ManaSample> manaSamples;
    while (clock.GetElapsedMs() < config.DurationMs)
    {
        clock.Tick(map);
        if (RotationTick(player, dummy, frostbolt))
            ++castAttempts;
        MaybeSampleMana(player, clock.GetElapsedMs(), lastManaSampleMs, sampledManaOnce, manaSamples);

        // Only for the accelerated-clock test (SimDaemon.h's RunConfig::RealTimePaced doc
        // comment) - paces the loop to real wall-clock time instead of running flat-out, so a
        // real-time-paced run can be compared against an accelerated one for identical results.
        if (config.RealTimePaced)
            std::this_thread::sleep_for(std::chrono::milliseconds(config.StepMs));
    }

    result.Success = true;
    result.ElapsedMs = clock.GetElapsedMs();
    result.CastAttempts = castAttempts;
    result.TotalDamage = recorder->GetTotalDamage();
    result.CastCount = recorder->GetCastCount();
    result.CritCount = recorder->GetCritCount();
    result.HitDamages = recorder->GetHitDamages();
    result.HitCrits = recorder->GetHitCrits();
    result.HitSpellIds = recorder->GetHitSpellIds();
    result.HitTimestamps = recorder->GetHitTimestamps();
    result.HitIsPet = recorder->GetHitIsPet();
    result.HitTargetIndex = recorder->GetHitTargetIndex();
    result.HitSourceEntries = recorder->GetHitSourceEntries();
    result.AuraEvents = ToRunResultAuraEvents(recorder->GetAuraEvents());
    result.ManaSamples = std::move(manaSamples);
    result.CastEvents = ToRunResultCastEvents(castRecorder->GetCastEvents());
    return true;
}

bool SimDaemon::RunPlayerbotOnce(RunConfig const& config, RunResult& result)
{
    result = RunResult{};

    if (config.RunMode != Mode::Dps)
    {
        LOG_ERROR("server.dpssim", "mod-dpssim: SimDaemon::RunPlayerbotOnce() - a heal-mode, tank-mode or "
            "mechanics-mode profile runs through RunPlayerbotBatch() only.");
        return false;
    }

    SimActor actor;
    SimActor::Config actorConfig;
    actorConfig.Name = "SimBot";
    actorConfig.Race = config.ActorRace;
    actorConfig.Class = config.ActorClass;
    actorConfig.HeroProfileClass = config.HeroProfile ? config.ActorClass : 0;
    actorConfig.Gender = GENDER_MALE;
    actorConfig.Level = uint8(config.ActorLevel);
    actorConfig.SpellPower = config.SpellPower;
    actorConfig.GearItemIds = config.GearItemIds;
    actorConfig.CombatRatings = config.CombatRatings;
    actorConfig.Stats = config.Stats;
    actorConfig.AttackPower = config.AttackPower;
    if (!actor.Create(actorConfig))
    {
        LOG_ERROR("server.dpssim", "mod-dpssim: SimDaemon::RunPlayerbotOnce() - SimActor::Create() failed - aborting.");
        return false;
    }

    Player* player = actor.GetPlayer();
    Map* map = player->GetMap();

    SimTargetGroup targets;
    if (!targets.Create(player, config.TargetCount, config.TargetSpreadYards, MakeTargetConfig(config)))
    {
        LOG_ERROR("server.dpssim", "mod-dpssim: SimDaemon::RunPlayerbotOnce() - SimTarget::Create() failed - aborting.");
        return false;
    }

    std::vector<Creature*> const dummies = targets.GetCreatures();
    ApplyDummyImmunity(config, dummies);

    // rotationSpellId defaults to 0 ("track any spell") - see EventRecorder.h's doc comment - since
    // a real Engine/Strategy casts a whole rotation, not Phase 1's one hardcoded Frostbolt.
    EventRecorder* recorder = new EventRecorder(player->GetGUID(), targets.GetGuids());

    // Same heap-allocation/never-deleted rules as `recorder` above - see CastRecorder.h's doc
    // comment. This is the recorder that actually matters: a real Engine/Strategy casts a whole
    // rotation, including non-damage abilities (Evocation, self-buffs, ...) EventRecorder has no
    // way to see at all.
    CastRecorder* castRecorder = new CastRecorder(player->GetGUID(), targets.GetGuids());

    // SimBot::Create() teaches the bot's class spells and "pulls" every dummy (each engages the bot, no
    // spell cast) to bootstrap combat state - see its own doc comment for why that's needed.
    SimBot bot;
    bot.SetDisabledSpells(config.DisableSpells);
    bot.SetEnchants(config.Enchants);
    if (!bot.Create(player, dummies, config.PlayerbotTalents, config.PlayerbotGlyphs, config.PetCreatureEntry))
    {
        LOG_ERROR("server.dpssim", "mod-dpssim: SimDaemon::RunPlayerbotOnce() - SimBot::Create() failed - aborting.");
        return false;
    }

    RunPlayerbotIteration(config, player, dummies, map, bot, recorder, castRecorder, result);
    return true;
}

bool SimDaemon::RunPlayerbotBatch(RunConfig const& config, uint32 iterations, std::vector<RunResult>& results)
{
    results.clear();
    if (iterations == 0)
        return true;
    results.reserve(iterations);

    // The healing sim shares the batch contract (one process, the actor and the recorders reused, `iterations` results)
    // but not the setup or the loop; the DPS path below is untouched
    if (config.RunMode == Mode::Heal)
        return RunHealBatch(config, iterations, results);
    if (config.RunMode == Mode::Tank)
        return RunTankBatch(config, iterations, results);
    if (config.RunMode == Mode::Mechanics)
        return RunMechanicsBatch(config, iterations, results);

    // Identical setup to RunPlayerbotOnce() above - see its own inline comments for what each step
    // does. Done once here rather than once per iteration - see this function's own doc comment
    // (SimDaemon.h) for why that's the entire point of this function existing.
    SimActor actor;
    SimActor::Config actorConfig;
    actorConfig.Name = "SimBot";
    actorConfig.Race = config.ActorRace;
    actorConfig.Class = config.ActorClass;
    actorConfig.HeroProfileClass = config.HeroProfile ? config.ActorClass : 0;
    actorConfig.Gender = GENDER_MALE;
    actorConfig.Level = uint8(config.ActorLevel);
    actorConfig.SpellPower = config.SpellPower;
    actorConfig.GearItemIds = config.GearItemIds;
    actorConfig.CombatRatings = config.CombatRatings;
    actorConfig.Stats = config.Stats;
    actorConfig.AttackPower = config.AttackPower;
    if (!actor.Create(actorConfig))
    {
        LOG_ERROR("server.dpssim", "mod-dpssim: SimDaemon::RunPlayerbotBatch() - SimActor::Create() failed - aborting.");
        return false;
    }

    Player* player = actor.GetPlayer();
    Map* map = player->GetMap();

    SimTargetGroup targets;
    if (!targets.Create(player, config.TargetCount, config.TargetSpreadYards, MakeTargetConfig(config)))
    {
        LOG_ERROR("server.dpssim", "mod-dpssim: SimDaemon::RunPlayerbotBatch() - SimTarget::Create() failed - aborting.");
        return false;
    }

    std::vector<Creature*> const dummies = targets.GetCreatures();
    ApplyDummyImmunity(config, dummies);

    EventRecorder* recorder = new EventRecorder(player->GetGUID(), targets.GetGuids());
    CastRecorder* castRecorder = new CastRecorder(player->GetGUID(), targets.GetGuids());

    SimBot bot;
    bot.SetDisabledSpells(config.DisableSpells);
    bot.SetEnchants(config.Enchants);
    if (!bot.Create(player, dummies, config.PlayerbotTalents, config.PlayerbotGlyphs, config.PetCreatureEntry))
    {
        LOG_ERROR("server.dpssim", "mod-dpssim: SimDaemon::RunPlayerbotBatch() - SimBot::Create() failed - aborting.");
        return false;
    }

    Position const startPosition = player->GetPosition();

    // Pre-pull setup that did not finish: the buff phase was cut short or ended mid-cast, or the actor pulled without
    // the pet an earlier iteration pulled with (a warlock whose demon summon was interrupted). Such an iteration runs
    // again, once; a second failure is kept, with a line a collector can drop it by. The cause S12 hit (a spell still
    // in flight at the end of the last fight) is drained by ResetForNextIteration(), so this is the safety net.
    bool sawPetAtPull = false;
    auto const describeIncomplete = [&sawPetAtPull](RunResult const& r) -> std::string
    {
        std::string reasons;
        if (!r.PrePullComplete)
            reasons = "the buff phase was cut short or ended mid-cast";
        if (sawPetAtPull && !r.PetAtPull)
            reasons += std::string(reasons.empty() ? "" : "; ") + "no pet at the pull, earlier iterations had one";
        return reasons;
    };

    for (uint32 i = 0; i < iterations; ++i)
    {
        if (i > 0)
            ResetForNextIteration(player, dummies, bot, recorder, castRecorder, startPosition);

        RunResult result;
        RunPlayerbotIteration(config, player, dummies, map, bot, recorder, castRecorder, result);

        if (std::string const reasons = describeIncomplete(result); !reasons.empty())
        {
            // The marker for log-reading collectors: the attempt's own lines ("auras on the bot at the pull",
            // "iteration pull", "SimActor in-combat sheet") are already in the log just above this one, and the
            // in-combat sheet line right before it must be skipped. Its result is not kept.
            LOG_WARN("server.dpssim", "mod-dpssim: iteration {}/{} - attempt DISCARDED, PRE-PULL INCOMPLETE ({}); the "
                "in-combat sheet line just above belongs to it - running it again.", i + 1, iterations, reasons);
            ResetForNextIteration(player, dummies, bot, recorder, castRecorder, startPosition);
            result = RunResult{};
            RunPlayerbotIteration(config, player, dummies, map, bot, recorder, castRecorder, result);
            result.RerunCount = 1;

            if (std::string const again = describeIncomplete(result); !again.empty())
                LOG_WARN("server.dpssim", "mod-dpssim: iteration {}/{} - PRE-PULL INCOMPLETE again after the rerun "
                    "({}) - kept; drop this iteration from the aggregate.", i + 1, iterations, again);
            else
                LOG_INFO("server.dpssim", "mod-dpssim: iteration {}/{} - the rerun completed its pre-pull setup.",
                    i + 1, iterations);
        }
        sawPetAtPull = sawPetAtPull || result.PetAtPull;

        results.push_back(std::move(result));
    }

    return true;
}

void SimDaemon::Run()
{
    LOG_INFO("server.dpssim", "mod-dpssim: SimDaemon::Run() - M1 harness, hardcoded Frostbolt-only rotation.");

    RunResult result;
    if (!RunOnce(RunConfig{}, result))
    {
        LOG_ERROR("server.dpssim", "mod-dpssim: SimDaemon::Run() - RunOnce() failed - aborting.");
        return;
    }

    double const durationSeconds = double(result.ElapsedMs) / 1000.0;
    double const dps = double(result.TotalDamage) / durationSeconds;
    double const critRate = result.CastCount > 0
        ? 100.0 * double(result.CritCount) / double(result.CastCount)
        : 0.0;

    // CastAttempts (CastSpell() calls that returned SPELL_CAST_OK) and CastCount (landed hits
    // EventRecorder actually observed) can differ by one at the tail end of the run: a cast
    // started just before the duration completes its ~3s cast time slightly after the loop above
    // stops ticking, so its damage event never fires within this run. Logging both makes that
    // visible instead of silently picking one.
    LOG_INFO("server.dpssim", "mod-dpssim: SimDaemon::Run() complete - {}ms sim time, {} cast attempts, {} landed hits ({} crit, {:.1f}% crit rate), {} total damage, {:.1f} DPS.",
        result.ElapsedMs, result.CastAttempts, result.CastCount, result.CritCount, critRate, result.TotalDamage, dps);
}

void SimDaemon::RunPlayerbot(RunConfig const& config)
{
    LOG_INFO("server.dpssim", "mod-dpssim: SimDaemon::RunPlayerbot() - M2a harness, real mod-playerbots "
        "Engine/Strategy selector, actor level {} vs. target level {}, {} target(s) ({}, spread {:.1f} yd).",
        config.ActorLevel, config.TargetLevel, config.TargetCount, SimTarget::RankName(config.TargetRank),
        config.TargetSpreadYards);

    RunResult result;
    if (!RunPlayerbotOnce(config, result))
    {
        LOG_ERROR("server.dpssim", "mod-dpssim: SimDaemon::RunPlayerbot() - RunPlayerbotOnce() failed - aborting.");
        return;
    }

    double const durationSeconds = double(result.ElapsedMs) / 1000.0;
    double const dps = double(result.TotalDamage) / durationSeconds;
    double const critRate = result.CastCount > 0
        ? 100.0 * double(result.CritCount) / double(result.CastCount)
        : 0.0;

    LOG_INFO("server.dpssim", "mod-dpssim: SimDaemon::RunPlayerbot() complete - {} target(s) ({}, spread {:.1f} yd), "
        "{}ms sim time, {} landed hits ({} crit, {:.1f}% crit rate), {} total damage, {:.1f} DPS, {} target switches.",
        config.TargetCount, SimTarget::RankName(config.TargetRank), config.TargetSpreadYards, result.ElapsedMs,
        result.CastCount, result.CritCount, critRate, result.TotalDamage, dps, result.TargetSwitches);

    LOG_INFO("server.dpssim", "mod-dpssim:   {} aura events (buffs/debuffs gained or lost by the actor or target).",
        result.AuraEvents.size());

    // Merged, timestamp-sorted timeline of every hit and aura event - added 2026-09-11 to directly
    // observe whether talent-gated procs (Fingers of Frost, Brain Freeze, Arcane Blast stacks, ...)
    // actually fire, rather than inferring it from which spells get cast. A first step toward M3's
    // full timeline report, not that report itself (no HTML, no per-spell aggregation yet).
    struct TimelineEntry
    {
        uint32 TimestampMs;
        std::string Text;
    };
    std::vector<TimelineEntry> timeline;
    timeline.reserve(result.HitDamages.size() + result.AuraEvents.size());
    for (size_t i = 0; i < result.HitDamages.size(); ++i)
    {
        timeline.push_back({result.HitTimestamps[i], Acore::StringFormat(
            "hit - spell {} - {} damage{}", result.HitSpellIds[i], result.HitDamages[i],
            result.HitCrits[i] ? " (crit)" : "")});
    }
    for (RunResult::AuraEvent const& e : result.AuraEvents)
    {
        timeline.push_back({e.TimestampMs, Acore::StringFormat(
            "aura {} - spell {} on {} (stack {}){}", e.Applied ? "gained" : "lost", e.SpellId,
            e.IsActor ? "actor" : (e.IsPet ? "pet" : "target"), e.StackAmount, e.Positive ? "" : " (debuff)")});
    }
    std::stable_sort(timeline.begin(), timeline.end(),
        [](TimelineEntry const& a, TimelineEntry const& b) { return a.TimestampMs < b.TimestampMs; });

    for (TimelineEntry const& entry : timeline)
        LOG_INFO("server.dpssim", "mod-dpssim:   t={}ms {}", entry.TimestampMs, entry.Text);

    // Opt-in JSON export for the M3 HTML report - off by default like every other DpsSim.* flag in
    // this module. Deliberately no spell-name resolution here - see SimReport.h's doc comment for
    // why that happens outside this process, against the DB directly, when the report is built.
    std::string const reportPath = sConfigMgr->GetOption<std::string>("DpsSim.ReportPath", "");
    if (!reportPath.empty())
        SimReport::WriteJson(reportPath, config, result);
}

void SimDaemon::RunLevelScalingCheck()
{
    LOG_INFO("server.dpssim", "mod-dpssim: SimDaemon::RunLevelScalingCheck() - does spell {} scale with caster level?",
        SINGLE_RANK_FROSTBOLT_SPELL_ID);

    // Same seed, same target (level 80, 0 armor - RunConfig's own defaults, held constant on
    // purpose so caster level is the only thing that differs between the two runs), only
    // ActorLevel changes. RunOnce() rather than RunPlayerbotOnce(): the hardcoded RotationTick()
    // casts one spell id directly regardless of spellbook/level-availability rules, which is
    // exactly what answering "does this spell scale with level" needs - RunPlayerbotOnce()'s real
    // Engine/PlayerbotFactory path would introduce spellbook-by-level as a confound.
    for (uint32 const level : {5u, 60u})
    {
        RunConfig config;
        config.ActorLevel = level;
        config.SpellId = SINGLE_RANK_FROSTBOLT_SPELL_ID;

        RunResult result;
        if (!RunOnce(config, result))
        {
            LOG_ERROR("server.dpssim", "mod-dpssim: SimDaemon::RunLevelScalingCheck() - RunOnce() failed for level {} - aborting.", level);
            return;
        }

        double const avgDamage = result.CastCount > 0
            ? double(result.TotalDamage) / double(result.CastCount)
            : 0.0;

        LOG_INFO("server.dpssim", "mod-dpssim: level {} - {} cast attempts, {} landed hits, {} total damage, {:.1f} average damage per hit.",
            level, result.CastAttempts, result.CastCount, result.TotalDamage, avgDamage);

        for (size_t i = 0; i < result.HitDamages.size(); ++i)
        {
            LOG_INFO("server.dpssim", "mod-dpssim:   level {} hit #{} - {} damage{}",
                level, i, result.HitDamages[i], result.HitCrits[i] ? " (crit)" : "");
        }
    }
}
