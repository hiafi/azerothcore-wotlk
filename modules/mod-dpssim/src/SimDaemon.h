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

#ifndef MODULE_DPSSIM_SIMDAEMON_H
#define MODULE_DPSSIM_SIMDAEMON_H

#include "Define.h"
#include "ObjectGuid.h"
#include "SimBuffSet.h"
#include "SimHeal.h"
#include "SimMechanics.h"
#include "SimTank.h"
#include "SimTarget.h"
#include <functional>
#include <map>
#include <string>
#include <utility>
#include <vector>

class Creature;
class Player;

// M1 in-process entry point: wires SimActor + SimTarget + SimClock + the hardcoded Frostbolt
// rotation + EventRecorder together into one fixed-timestep sim run.
//
// Deliberately not yet the job-socket-protocol daemon the design doc's file layout names it after
// (docs/dps-sim-module.md section 4) - Phase 1's own task list says "a single in-process call is
// enough for M1"; the JSON job protocol is M3+ work. Kept the name anyway since this is the
// module's one entry point today and is expected to grow into that daemon rather than be replaced
// by it.
namespace SimDaemon
{
    // Frostbolt Rank 11 (spell_dbc id 25304) - the max rank in a WotLK 3.3.5 client: Blizzard
    // stopped adding new Frostbolt ranks after Rank 11 (learnable at level 60) and let the
    // TBC-era spell-power-coefficient scaling carry it the rest of the way to level 80, rather
    // than shipping a Rank 12+. Confirmed against this deployment's own spell_dbc table rather
    // than assumed. Exposed here (not just SimDaemon.cpp's anonymous namespace) because
    // SimTests.cpp needs it too, for its hand-computed known-value expectations.
    constexpr uint32 FROSTBOLT_SPELL_ID = 25304;

    // Spell 116 ("Frostbolt", no rank suffix, SpellLevel/BaseLevel 4, MaxLevel 80) - this
    // deployment's sole surviving Frostbolt rank after migrating to a single-rank spell system.
    // The higher-rank rows (7322/10179/10180/10181/FROSTBOLT_SPELL_ID above) still exist in
    // spell_dbc but are no longer taught to real characters, so this - not the constant above - is
    // what both a real player and PlayerbotFactory-driven bot actually cast. Used as
    // RunConfig::SpellId's real-world override (RunOnce()). It was also SimBot's pull spell until
    // 2026-10-05; SimBot now pulls by engaging each dummy (Unit::EngageWithTarget()) and casts nothing.
    constexpr uint32 SINGLE_RANK_FROSTBOLT_SPELL_ID = 116;

    // What a batch simulates: the DPS sim (every profile without `Mode = Heal` or `Mode = Tank`), the healing sim
    // (SimHeal.h, SimHealScenario.h), the tank sim (SimTank.h, SimTankDummyAI.h) or the mechanics sim (SimMechanics.h,
    // SimMechanicsScenario.h: `Mode = Mechanics`, or any profile with DpsSim.MechanicsMode = 1)
    enum class Mode : uint8
    {
        Dps,
        Heal,
        Tank,
        Mechanics
    };

    // One sim job's parameters. Defaults match the M1 smoke-test job Run() has always used
    // (level-80 Troll Mage, unbuffed, vs. a level-80 zero-armor target, 30s at a 10ms step) - see
    // SimTests.cpp for the other parameter combinations the four Phase 1 tests actually run.
    struct RunConfig
    {
        uint32 StepMs = 10;
        uint32 DurationMs = 30000;
        // Flat spell power added on top of the level/race/gear baseline - see
        // SimActor::Config::SpellPower's own doc comment for the mechanism
        // (Player::ApplySpellPowerBonus()). Both RunOnce() and RunPlayerbotOnce() honor this.
        // Comes from a loaded DpsSim.Profile's own SpellPower key when one is set (see
        // SimProfile.h) - there is no flat conf-key equivalent for the RunPlayerbot path, only
        // RunOnce()'s own test-authored values (SimTests.cpp) and profiles set this.
        int32 SpellPower = 0;
        // The dummy's armor; comes from a loaded profile's TargetArmor key (SimProfile.h), 0 otherwise.
        uint32 TargetArmor = 0;
        // Caster's level - both RunOnce() and RunPlayerbotOnce() honor this. Added to test whether
        // a single-rank spell's damage actually scales with caster level under this deployment's
        // custom scaling system (see SpellId's doc comment on why RunOnce() alone was the right
        // tool for the original scaling question); threaded through RunPlayerbotOnce() too so the
        // real Engine/Strategy-driven rotation can be exercised at a specific bracket (60/70/80 -
        // see SimTarget::EntryForLevel()), not only at level 80.
        uint32 ActorLevel = 80;
        // Target dummy's level - see SimTarget::EntryForLevel() for how this picks one of the
        // three dedicated dummy entries (900001/900002/900003 for 60/70/80). Independent of
        // ActorLevel so a caller can deliberately test a level gap; the common case (testing "this
        // bracket's own rotation against this bracket's own dummy") sets both to the same value.
        uint32 TargetLevel = 80;
        // Actor's race (a RACE_* constant from SharedDefines.h). Both RunOnce() and
        // RunPlayerbotOnce() pass this straight through to SimActor::CreateInfo::Race - see that
        // field's own doc comment for why this matters beyond cosmetics: racials are real,
        // always-on passives that land in EventRecorder's aura-event stream and in the rotation
        // itself (e.g. RACE_TROLL's Berserking, a self-cast haste proc most Frost mage builds
        // would never have). Defaults to RACE_HUMAN - a mage has no race-locked spec reason to be
        // anything else, and Human carries no racial that touches damage/haste/spellpower, making
        // it the least surprising default for "what does the rotation alone look like." Confirmed
        // live (2026-09-11): the M2a harness had defaulted to RACE_TROLL since Phase 1's original
        // smoke-test job and carried that unnoticed into every Phase 2 run - Troll's Berserking
        // (spell 26297, a 10s self-haste proc on a long cooldown) was firing mid-run and is the
        // actual explanation for a cast-cadence shift (1.26s -> 1.58s) an earlier report flagged
        // as an unidentified buff. Override to test a specific race/class combo deliberately;
        // SimActor::Create() still rejects an invalid race/class pairing the same way it always
        // has (see CharacterCreateInfo's own validation).
        uint8 ActorRace = 1 /* RACE_HUMAN */;
        // Actor's class (a CLASS_* constant from SharedDefines.h). Only RunPlayerbotOnce() honors
        // this today - RunOnce()'s hardcoded RotationTick() always builds a mage regardless, since
        // it casts one fixed SpellId rather than running a real class Strategy. Comes from
        // DpsSim.Profile when set (see SimProfile.h) - a bare DpsSim.PlayerbotTalents-only setup
        // has no way to say "this is an Arcane build vs. a Frost build" since both are still
        // CLASS_MAGE either way, but a genuinely different class needs this. SimBot's pull is
        // class-agnostic (Unit::EngageWithTarget(), no spell - see SimBot::Create()).
        uint8 ActorClass = 8 /* CLASS_MAGE */;
        // Classless Hero HC10 WP-D: create the actor as a Hero (class 10) bot whose profile class is ActorClass, the
        // twin of the stock bot of that class (SimActor::Config::HeroProfileClass). From the profile's HeroProfile key
        // or DpsSim.HeroProfile. False: the stock actor, unchanged.
        bool HeroProfile = false;
        // Positional talent string SimBot::Create() spends on the actor - see
        // DpsSim.PlayerbotTalents' own conf doc comment for the format. Comes from DpsSim.Profile
        // when set, otherwise straight from that flat conf key (DpsSim.cpp reads whichever applies
        // before calling RunPlayerbot()) - RunConfig itself doesn't care which source it came from.
        std::string PlayerbotTalents;
        // Real item ids to equip on the actor, and synthetic combat-rating top-ups on top of
        // them - see SimProfile.h's Profile::GearItemIds/CombatRatings for the full doc comment
        // on both (this is a direct, unmodified copy of a loaded profile's values; RunConfig
        // itself has no opinion on where they came from, same as PlayerbotTalents above). No flat
        // conf-key equivalent exists - gear/stats only come from a profile today.
        std::vector<uint32> GearItemIds;
        std::map<uint8, int32> CombatRatings;
        // Synthetic core-stat top-ups (Strength/Agility/Stamina/Intellect/Spirit) and flat attack
        // power - see SimProfile.h's Profile::Stats/AttackPower for the full doc comment on both.
        // Same sourcing as GearItemIds/CombatRatings above: a direct copy of a loaded profile's
        // values, no flat conf-key equivalent.
        std::map<uint8, float> Stats;
        int32 AttackPower = 0;
        // Dummy health drain and max health - see SimProfile.h's Profile::DummyHealthDrain/DummyMaxHealth. Copied from
        // a loaded profile; 0 max health = SimTarget::Config's default.
        bool DummyHealthDrain = false;
        uint32 DummyMaxHealth = 0;
        // Percent of max health every dummy starts each iteration at (SimProfile.h's DummyStartHealthPct); 0 = full
        float DummyStartHealthPct = 0.0f;
        // Multi-target runs (DpsSim.TargetCount / TargetSpreadYards / TargetRank): how many dummies spawn (1-10,
        // the same for every iteration), the ring radius of the extras around the primary (SimTargetGroup) and which
        // dummy entries they are. Run settings, not profile keys. DpsSim.cpp clamps the first two and resolves
        // "auto" (boss at 1 target, elite at 2+); RunOnce() always spawns one dummy.
        uint32 TargetCount = 1;
        float TargetSpreadYards = 3.0f;
        SimTarget::Rank TargetRank = SimTarget::Rank::Boss;
        // Pre-pull buff phase length in sim ms - see SimProfile.h's Profile::PrePullBuffMs. 0 disables the phase.
        uint32 PrePullBuffMs = 15000;
        // Spell ids whose auras are sampled every step - see SimProfile.h's Profile::AuraSampleIds. Empty = none.
        std::vector<uint32> AuraSampleIds;
        // Give the actor its premade glyphs - see SimProfile.h's Profile::PlayerbotGlyphs.
        bool PlayerbotGlyphs = true;
        // Hunter pet entry the actor tames before the first iteration (0 = none) - see SimProfile.h's
        // Profile::PetCreatureEntry. DpsSim.PetCreatureEntry in the conf overrides the profile's (DpsSim.cpp), so one
        // hunter profile sims any pet family.
        uint32 PetCreatureEntry = 0;
        // Named buff set (DpsSim.BuffSet and its lists, see SimBuffSet.h): self_only (the default, nothing added) or
        // standard / full_raid (raid buffs on the actor and its pet, raid debuffs on the dummies, pull auras). DPS mode
        // only.
        SimBuffSet::Config BuffSet;
        // DpsSim.DisableSpells: spell ids taken out of the actor's and its pet's spellbooks for the run (SimBot), to
        // measure what one ability is worth. A spell another spell triggers still lands.
        std::vector<uint32> DisableSpells;
        // DpsSim.Enchants: classless enchant ids (world table mystic_enchant) turned on for the actor (SimBot): their
        // auras and taught spells. DPS, heal and tank modes.
        std::vector<uint32> Enchants;
        // DpsSim.DummyImmuneAuras: spell ids every dummy is immune to for the run (Unit::ApplySpellImmune by id), so
        // the hit that applies an aura still lands and the aura does not (an owner-only debuff measured on its own).
        std::vector<uint32> DummyImmuneAuras;
        // Which spell RunOnce()'s hardcoded RotationTick() teaches and casts - defaults to
        // FROSTBOLT_SPELL_ID (Rank 11, 25304) to keep every existing Phase 1 test's expectations
        // unchanged. Override this (SINGLE_RANK_FROSTBOLT_SPELL_ID above, typically) to test a
        // specific spell id directly, bypassing whatever spellbook/rank-availability rules a real
        // character or PlayerbotFactory would apply. Not used by RunPlayerbotOnce() - the real
        // Engine/Strategy decides its own spells, and SimBot's pull casts no spell at all.
        uint32 SpellId = FROSTBOLT_SPELL_ID;
        // Paces the loop to real wall-clock time (sleeps StepMs of real time per tick) instead of
        // running flat-out. Only meant for the accelerated-clock test (SimTests.cpp), which needs
        // an actual real-time-paced run to compare against an accelerated one. Never use this for
        // anything else: at a 10ms step it makes a 30s sim job take 30 real seconds.
        bool RealTimePaced = false;

        // ---- Heal mode (RunMode == Mode::Heal) ----
        // The actor is the healer. It heals a group of HealGroupSize members (HealTargets, one per member in index
        // order, the healer's own slot included) that a boss damages with real hits; see SimHealScenario.h. The
        // profile's Mode / HealGroup / HealTargets / Ally* / DrainPulseMs / DrainNoise keys, with DpsSim.HealGroup /
        // DpsSim.HealTargets / DpsSim.DrainPulseMs / DpsSim.DrainNoise in the conf overriding the profile's
        // (DpsSim.cpp). TargetCount, TargetRank and the dummy settings play no part.
        Mode RunMode = Mode::Dps;
        uint32 HealGroupSize = SimHeal::PARTY_SIZE;
        std::vector<SimHeal::TargetSpec> HealTargets;
        uint32 AllyMaxHealthTank = 9000;
        uint32 AllyMaxHealthDps = 5000;
        uint32 PinMaxHealth = 30000;
        std::string AllyTankTalents;
        float AllySpreadYards = 10.0f;
        uint32 DrainPulseMs = 1000;
        // 0 to 1, see SimProfile.h's Profile::DrainNoise
        float DrainNoise = 0.0f;
        // Heal mode: set the healer's mana to full every step of the measured fight (profile key InfiniteMana, with
        // DpsSim.InfiniteMana overriding it). The buff phase is untouched.
        bool InfiniteMana = false;
        // Tests only (SimTests.cpp). When set, a heal-mode iteration calls it every step instead of running the
        // healer's bot AI, after the damage drivers and the InfiniteMana refill: (ms into the iteration, the healer,
        // the group in target index order). The healer then does exactly what the hook casts, so a known-value test
        // controls every heal.
        std::function<void(uint32, Player*, std::vector<Player*> const&)> HealStepHook;

        // ---- Tank mode (RunMode == Mode::Tank) ----
        // The DPS sim with the dummies swinging at the actor (plan .agents/plans/tank-sim/tank-sim.PLAN.md). The
        // profile's Tank* keys, with DpsSim.Tank* in the conf overriding them (DpsSim.cpp). TargetCount and TargetRank
        // work as in DPS mode: 1 target is the boss dummy, 2+ the elite pack; every dummy swings. TankHit applies to
        // the boss, and TankPackHit to each dummy of a pack.
        SimTank::Scenario TankScenario = SimTank::Scenario::Dps;
        SimTank::HitRange TankHit = SimTank::DEFAULT_BOSS_HIT;
        SimTank::HitRange TankPackHit = SimTank::DEFAULT_PACK_HIT;
        uint32 TankSwingMs = SimTank::DEFAULT_SWING_MS;
        bool TankDummyCrit = true;
        // Spell ids the actor casts (triggered) on every dummy at the pull, for known-value runs: Thunder Clap 6343 and
        // Demoralizing Shout 1160 show how a slow and an attack-power debuff change the swings. DpsSim.TankPullAuras in
        // the conf only (no profile key); empty = none.
        std::vector<uint32> TankPullAuras;
        // Tests only (SimTests.cpp, the tank.* known-value tests). TankStepHook, when set, is called every step of the
        // measured fight after the tick and the samples, before the bot's AI: (ms into the iteration, the actor, the
        // dummies in target index order). TankSilenceBot keeps the actor's bot AI quiet for the whole fight (the actor
        // then does only what the hook casts: no stance, no defensives, no auto attack), as HealStepHook does for a
        // healer.
        std::function<void(uint32, Player*, std::vector<Creature*> const&)> TankStepHook;
        bool TankSilenceBot = false;

        // ---- Mechanics mode (RunMode == Mode::Mechanics; STAGE-M4-HANDOFF section 3.4) ----
        // A group of real bots (MechMembers, in group order: tanks, healers, DPS; the profile under test is the one
        // with UnderTest set) fights the boss stand-in while mod-boss-mechanics runs a drill program on it. Built by
        // DpsSim.cpp from DpsSim.Profile, the reference profiles and the DpsSim.Mechanics* keys. ActorLevel and
        // TargetLevel apply to every member and to the boss; ActorRace, TargetCount and TargetRank play no part.
        std::vector<SimMechanics::MemberSpec> MechMembers;
        // Iteration i runs MechPrograms[i % size] (Drill::ParseProgram text); {"none"} is the paired baseline
        std::vector<std::string> MechPrograms;
        // Per program: when its last entry ends (ms); and every entry of a ',' chain that starts at or after the
        // fight's end, "<drill> at <s> s" (it never runs; SimMech::CheckProgram)
        std::vector<uint32> MechProgramLengthsMs;
        std::vector<std::string> MechProgramLateEntries;
        // Iteration i's drill dice seed is MechSeed + i, the same in the mechanics run and its baseline
        uint32 MechSeed = 1;
        // Flat damage of every damage step (DrillOptions::dmg)
        int32 MechDamage = 1;
        // The race whose start position anchors the fight (SimMechanicsScenario)
        uint8 MechAnchorRace = 2;
        // The boss stand-in swings at the first tank (SimTankDummyAI) with these settings
        bool MechBossSwings = true;
        SimTank::HitRange MechBossHit = SimTank::DEFAULT_BOSS_HIT;
        uint32 MechBossSwingMs = SimTank::DEFAULT_SWING_MS;
        bool MechBossCrit = true;
        // DpsSim.MechanicsAnchor: a map position replacing the race start (MechAnchorRace is then unused). The
        // stand-in stands 10 yd ahead of it; a kill run summons the boss on it.
        bool MechAnchorSet = false;
        uint32 MechAnchorMapId = 0;
        float MechAnchorX = 0.0f;
        float MechAnchorY = 0.0f;
        float MechAnchorZ = 0.0f;
        float MechAnchorO = 0.0f;
        // The anchor as written ("A2", "K2", "<map> <x> <y> <z> [<o>]"), for the report
        std::string MechAnchorText;
        // ---- Kill mode (SIM-K; DpsSim.MechanicsBossEntry != 0) ----
        // The real boss entry (a world boss: SimWorldBoss.h), its test health scale (1-100 %) and count floor, the
        // wipes allowed before the run stops, and how long the tanks hold the boss before the rest of the group
        // engages. DurationMs is each pull's time cap. One iteration; no drill program runs (the boss's own
        // mechanics do).
        uint32 MechKillEntry = 0;
        uint32 MechKillHealthPct = 100;
        uint32 MechKillCountFloor = 0;
        uint32 MechKillMaxWipes = 1;
        uint32 MechKillTankLeadMs = 3000;
    };

    // One sim job's result. HitDamages/HitCrits are parallel vectors, one entry per landed hit, in
    // landing order - see EventRecorder's doc comment for why total damage and crit info come
    // from two different hooks and how RunOnce() correlates them back into per-hit pairs.
    struct RunResult
    {
        bool Success = false;
        // The configured duration even when the actor died early (see RunPlayerbotIteration()), so DPS = damage /
        // ElapsedMs always divides by the full fight
        uint32 ElapsedMs = 0;
        // The actor died mid-iteration, at ActorDiedAtMs sim ms into the fight (meaningless when ActorDied is false)
        bool ActorDied = false;
        uint32 ActorDiedAtMs = 0;
        // DPS mode: the pre-pull buff phase ran its full length with nothing still being cast at its end (true
        // without a buff phase), and whether the actor had a pet at the pull. RunPlayerbotBatch() runs an iteration
        // again, once, when its phase was cut short or it pulled without the pet an earlier iteration had;
        // RerunCount is how many attempts it discarded before this one (0 or 1). All three go into the report JSON.
        bool PrePullComplete = true;
        bool PetAtPull = false;
        uint32 RerunCount = 0;
        uint32 CastAttempts = 0;
        uint64 TotalDamage = 0;
        uint32 CastCount = 0;
        uint32 CritCount = 0;
        std::vector<uint32> HitDamages;
        std::vector<bool> HitCrits;
        std::vector<uint32> HitSpellIds;

        // Per-hit sim-clock timestamp, parallel to HitDamages/HitCrits/HitSpellIds - see
        // EventRecorder::GetHitTimestamps()'s doc comment. Playerbot runs rebase this and the aura/cast
        // event timestamps to ms since the iteration start (RunPlayerbotIteration() in SimDaemon.cpp).
        std::vector<uint32> HitTimestamps;
        // Per-hit "dealt by the actor's pet/guardian/totem, not the actor", parallel to HitDamages - see
        // EventRecorder::GetHitIsPet().
        std::vector<bool> HitIsPet;
        // Per-hit index of the dummy hit (SimTargetGroup order), parallel to HitDamages - see
        // EventRecorder::GetHitTargetIndex().
        std::vector<uint8> HitTargetIndex;
        // Per-hit creature entry of the attacker (0 for the actor), parallel to HitDamages - see
        // EventRecorder::GetHitSourceEntries().
        std::vector<uint32> HitSourceEntries;
        // Times the bot AI's "current target" changed to a different unit during the iteration, sampled after every
        // tick; ticks with no current target are ignored. A DoT spread onto another dummy is not a switch.
        uint32 TargetSwitches = 0;

        // One entry per aura the actor or a target gained/lost during the run - a deliberately
        // separate, decoupled copy of EventRecorder::AuraEvent's fields rather than reusing that
        // type directly, so this header doesn't need to pull in EventRecorder.h (and therefore
        // ScriptMgr.h) just to describe a result struct. See EventRecorder::GetAuraEvents()'s doc
        // comment for what each field means.
        struct AuraEvent
        {
            uint32 TimestampMs = 0;
            ObjectGuid UnitGuid;
            bool IsActor = false;
            uint32 SpellId = 0;
            uint8 StackAmount = 0;
            bool Positive = false;
            bool Applied = false;
            // The dummy's index, or -1 when the aura is on the actor (or on a unit it owns)
            int8 TargetIndex = -1;
            // The aura is on a unit the actor owns (a pet, guardian or totem), UnitEntry its creature entry
            bool IsPet = false;
            uint32 UnitEntry = 0;
        };
        std::vector<AuraEvent> AuraEvents;

        // Actor's mana, sampled periodically (MANA_SAMPLE_INTERVAL_MS, see SimDaemon.cpp) rather
        // than every StepMs tick - a 180s run at the default 10ms step would otherwise produce
        // 18000 points for a value that only meaningfully moves a handful of times a second.
        // Sampled directly in RunOnce()/RunPlayerbotOnce()'s own loop (Unit::GetPowerPct(POWER_MANA))
        // rather than via an EventRecorder hook - there's no natural "mana changed" event to hang a
        // UnitScript override off of, unlike the hit/aura hooks EventRecorder already has.
        struct ManaSample
        {
            uint32 TimestampMs = 0;
            float ManaPct = 0.0f;
        };
        std::vector<ManaSample> ManaSamples;

        // The actor's class power and, for a Death Knight, its runes, sampled every POWER_SAMPLE_INTERVAL_MS (see
        // SimDaemon.cpp) in the DPS bot run and the tank run: what the resource-based rotations are judged by (Runic
        // Power at the cap, Breath's drain, an idle Frost Rune). Power and MaxPower are in the unit the core stores
        // (rage and runic power x10; the report divides them). The rune counts are the READY runes by their current
        // type (a Death Rune counts as death only); HasRunes is false for every class but the Death Knight.
        struct PowerSample
        {
            uint32 TimestampMs = 0;
            uint8 PowerType = 0;
            uint32 Power = 0;
            uint32 MaxPower = 0;
            bool HasRunes = false;
            uint8 RunesBlood = 0;
            uint8 RunesFrost = 0;
            uint8 RunesUnholy = 0;
            uint8 RunesDeath = 0;
        };
        std::vector<PowerSample> PowerSamples;

        // The units the actor controls (its pet, guardians, totems, summons) alive at each sample, counted per creature
        // entry, every POWER_SAMPLE_INTERVAL_MS in the same two runs as PowerSamples: how many Lesser Ghouls stood
        // beside a Death Knight, whether the Gargoyle or the Abomination was out. Counts are (entry, number) in entry
        // order; a sample with no controlled unit has an empty list.
        struct MinionSample
        {
            uint32 TimestampMs = 0;
            std::vector<std::pair<uint32, uint32>> Counts;
        };
        std::vector<MinionSample> MinionSamples;

        // One entry per sampled aura per sim step (RunConfig::AuraSampleIds; empty when the profile lists none),
        // only for an aura that exists at that step: TimestampMs is ms since the iteration start (the sim clock's
        // elapsed time), OnTarget false = the aura on the actor (any caster), true = the actor's own aura on the
        // primary dummy (target 0); Stacks is the stack amount and RemainingMs the time left (-1 for a permanent aura).
        struct AuraSample
        {
            uint32 TimestampMs = 0;
            uint32 SpellId = 0;
            bool OnTarget = false;
            uint32 Stacks = 0;
            int32 RemainingMs = 0;
        };
        std::vector<AuraSample> AuraSamples;

        // One entry per spell the actor actually cast, in cast order - a "cast log" alongside the
        // hit log above, so non-damage abilities (Evocation, self-buffs, ...) show up too, not just
        // landed direct-damage hits. See CastRecorder's own doc comment for why this comes from a
        // separate class/hook (AllSpellScript::OnSpellCast) rather than EventRecorder, and for why
        // there's no per-spell filter the way EventRecorder's rotationSpellId is - every cast counts.
        struct CastEvent
        {
            uint32 TimestampMs = 0;
            uint32 SpellId = 0;
            // See CastRecorder::CastEvent::IsTriggered's doc comment - false means a deliberate,
            // non-triggered cast ("requires a button press"), true means a proc/internal cast.
            bool Triggered = false;
            // See CastRecorder::CastEvent::TargetIndex - the explicit target's dummy index, else -1
            int8 TargetIndex = -1;
            // See CastRecorder::CastEvent::PowerCost
            int32 PowerCost = 0;
        };
        std::vector<CastEvent> CastEvents;

        // ---- Heal mode (RunConfig::RunMode == Mode::Heal; empty in a DPS run) ----
        // Timestamps are ms since the iteration start. In a heal run the DPS fields above describe the healer's damage
        // to the boss (the EventRecorder pointed at it), CastEvents' TargetIndex is the group member index, and the
        // mana samples are the healer's.
        bool HealMode = false;
        // One per group member in target index order: role, mode, raid subgroup and max health at the pull
        std::vector<SimHeal::TargetInfo> HealTargetInfo;
        std::vector<SimHeal::HealEvent> HealEvents;
        std::vector<SimHeal::AbsorbEvent> AbsorbEvents;
        std::vector<SimHeal::DamageEvent> DamageTakenEvents;
        std::vector<SimHeal::GroupAuraEvent> GroupAuraEvents;
        std::vector<SimHeal::HealthSample> HealthSamples;
        std::vector<SimHeal::LifeEvent> Deaths;
        std::vector<SimHeal::LifeEvent> Resurrections;
        // The damage drivers' counters: Sim Pin Hits and Sim Damage Pulses landed, raw SetHealth raises after a pin hit
        // left a target below its pin (a high count means the pin formula is off), and boss casts that failed
        uint32 PinHits = 0;
        uint32 PinRaises = 0;
        uint32 DrainHits = 0;
        uint32 DriverCastFailures = 0;
        std::vector<uint32> TargetPinHits;
        std::vector<uint32> TargetPinRaises;
        // Wall-clock time the iteration took, ms (plan R9: the cost of 20 headless players)
        uint32 WallClockMs = 0;

        // ---- Tank mode (RunConfig::RunMode == Mode::Tank; empty otherwise) ----
        // The DPS fields above are the actor's own output against the dummies, as in a DPS run;
        // ActorDied/ActorDiedAtMs are the death (the time of death is the survive scenario's TTD, and ElapsedMs stays
        // the full duration, so DPS keeps dividing by it). HealEvents/AbsorbEvents (heal-mode structs, target index 0)
        // are the actor's own healing and shields. Timestamps are ms since the iteration start (time bases: SimTank.h).
        bool TankMode = false;
        SimTank::Scenario TankScenario = SimTank::Scenario::Dps;
        // The actor's character sheet: TankActor is the one to show, taken after the first second of the fight (stance
        // and the first buffs up; a Prot Warrior is only crit immune once in Defensive Stance). TankActorAtPull is the
        // same read at the pull, before the bot acted, kept for comparison.
        SimTank::ActorInfo TankActor;
        SimTank::ActorInfo TankActorAtPull;
        // Survive scenario only: the actor was alive at the end of the full duration (plan T11). Its TTD then counts as
        // the duration (ActorDied is false and ActorDiedAtMs 0).
        bool TankSurvived = false;
        // One per dummy, in target index order
        std::vector<SimTank::DummyInfo> TankDummies;
        std::vector<SimTank::SwingEvent> Swings;
        std::vector<SimTank::SwingAbsorb> SwingAbsorbs;
        std::vector<SimTank::Sample> TankSamples;
        std::vector<SimTank::ThreatSample> ThreatSamples;
        // The lowest health the actor reached at the end of any step, percent of max (before the dps scenario's refill)
        float TankMinHealthPct = 100.0f;

        // ---- Mechanics mode (RunConfig::RunMode == Mode::Mechanics; empty otherwise) ----
        // The DPS fields above stay empty; every member's numbers are in MechMembers (index = group order). Times are
        // ms since the pull. WallClockMs (above) is the iteration's wall time.
        bool MechanicsMode = false;
        std::string MechProgram;
        uint32 MechSeed = 0;
        // StartProgram succeeded; MechProgramError holds the module's reason when it did not
        bool MechProgramStarted = false;
        std::string MechProgramError;
        // Program entries that failed during the iteration (a drill step that no longer parses, nobody to land on):
        // the slice did not run. The count, and the module's messages (capped). STAGE-M4-R-REPORT M-1.
        uint32 MechProgramEntryErrors = 0;
        std::vector<std::string> MechProgramEntryErrorMessages;
        // GameTime::GetGameTimeMS() minus the pull's sim time when the program started (the program schedules every
        // entry from that clock): 0 unless the cached game clock was stale (Stratholme SWEEP-1 D3)
        int64 MechProgramStartLagMs = 0;
        std::vector<SimMechanics::MemberResult> MechMembers;
        // Failures without a player (MissedSoak), by type and "<Kind>/<tag>"
        std::map<std::string, std::map<std::string, uint32>> MechGroupFailures;
        // Every failure of the iteration in order (capped at SimMechanics::MAX_FAILURE_LOG; the rest only counted)
        std::vector<SimMechanics::FailureRecord> MechFailureLog;
        uint32 MechFailuresDropped = 0;
        // Failures the sink saw for a player outside the group or on another map (should be 0)
        uint32 MechStrayFailures = 0;
        // The boss's swings at the tank: damage taken, swings, and lethal swings turned into a refill (a healer that
        // could not keep the tank up)
        uint64 MechTankDamageTaken = 0;
        uint32 MechTankSwings = 0;
        uint32 MechTankSaves = 0;
        // Kill mode: the pulls, deaths, healer mana, intake and boss health (Enabled false otherwise)
        SimMechanics::KillResult MechKill;
    };

    // Runs one sim job per `config` and fills `result`. Returns false (result.Success also false)
    // if actor/target construction failed - check LOG_ERROR output for why rather than assuming a
    // false return means the hardcoded rotation itself is broken.
    bool RunOnce(RunConfig const& config, RunResult& result);

    // Phase 2 (M2a) version of RunOnce(): same actor/target/clock setup, but drives a real
    // mod-playerbots Engine/Strategy (via SimBot) each tick instead of the hardcoded Frostbolt-only
    // RotationTick(). Reuses RunConfig/RunResult unchanged - neither struct had anything
    // Frostbolt-specific in it. See SimBot.h for what strategy ends up driving the actor (an
    // untalented mage defaults to Frost) and why combat has to be bootstrapped before the Engine acts.
    bool RunPlayerbotOnce(RunConfig const& config, RunResult& result);

    // Runs `iterations` independent samples of the same `config` in one process, one actor/target/
    // bot setup shared across all of them - added 2026-09-13 because a fresh RunPlayerbotOnce()
    // call per sample (what modules/mod-dpssim/tools/run-sim.sh's [iterations] argument used to do,
    // one throwaway `docker run` per sample) spends most of its wall-clock time on container
    // boot/teardown, not on the sim itself (confirmed empirically: ~27-34s per sample end to end,
    // most of it fixed overhead, regardless of DpsSim.StepMs). Between iterations, resets the
    // actor's health/mana to full, clears all spell cooldowns, and strips every *non-passive* aura
    // from the actor and every dummy (SpellInfo::IsPassive() - a talent's permanent self-buff, applied
    // once by SimBot::Create()'s bootstrap, is never reapplied between iterations, so removing it
    // would silently run every iteration after the first without that talent), and puts the actor and every dummy
    // back on their iteration-1 spawn spots (2026-11-22) - see ResetForNextIteration() in SimDaemon.cpp for the exact
    // call sequence.
    //
    // **Failure found, root-caused, and fixed 2026-09-13**: a batch had been observed landing real
    // hits on iteration 1, then zero casts on every iteration after it, forever - three separate
    // times, surviving two earlier fix attempts. Temporary diagnostic logging (this function's own
    // loop, in SimDaemon.cpp - pending removal once this fix is validated clean across a few more
    // batches) settled it: a caught reproduction showed
    // `actor alive=true inCombat=false engine=combat` on every affected iteration - ruling out
    // death and confirming PlayerbotAI's own cached engine state was never actually the problem
    // (it correctly still said BOT_STATE_COMBAT) - Unit::IsInCombat() itself was reading false, for
    // real. See SimBot::ReestablishCombatState()'s own doc comment for the confirmed mechanism
    // (npc_training_dummy's own no-damage combat timeout, tracked with zero awareness that sim
    // iterations exist, ending combat for real between one iteration's cutoff and the next
    // iteration's first new hit) and the fix (Unit::SetInCombatWith() - the real CombatManager
    // primitive combat entry itself uses, not a spell cast or other AI-visible action).
    //
    // Validate any future change here the same way this was confirmed: run a same-config batch a
    // few times and check aggregate.perIteration's cast counts for a long tail of zeros before
    // trusting it - the earlier caveat about aggregate_reports.py's trim only surviving ~10% of a
    // batch being bad (this failure, when it happened, took out 90%+ of one) still applies to any
    // *new* failure mode, even though this specific one is now fixed.
    //
    // Separately: mod-playerbots' own Strategy/Trigger/Value classes keep "don't reconsider this for N
    // ms" caches that none of the reset clears. Root-caused 2026-10-05: with the sim clock restarting
    // at 0 each iteration, those caches froze for whole iterations (RetPaladinSim iterations 2-10 each
    // locked onto one seal). Fixed by a sim clock that only moves forward, with an ITERATION_GAP_MS gap
    // so getMSTime()-based state ages out (RunPlayerbotIteration()). Core proc internal cooldowns follow the
    // sim clock too since Stage S0 (Acore::Time::SteadyNow(), Timer.h; Unit.cpp's AddProcCooldown(),
    // Aura::IsProcOnCooldown()). Still open: anything timed with time(nullptr) or GameTime::GetGameTime()
    // (e.g. "combat start time") is on the real clock and not simulated at all.
    // If a batch run ever shows a systematic drift from separate-process runs of the same config (the
    // same check that caught the StepMs=100 accuracy issue), look there first.
    //
    // `results` is cleared and filled with exactly `iterations` entries in order on success; left
    // however many entries had already been produced before a failure on partial failure (check
    // its size against `iterations`, not just the return value, if that matters to a caller).
    bool RunPlayerbotBatch(RunConfig const& config, uint32 iterations, std::vector<RunResult>& results);

    // Runs the M1 smoke-test job (RunConfig{} defaults) and logs a human-readable summary. This is
    // what DpsSimWorldScript::OnDpsSimRun() calls by default (DpsSim.Enabled=1 alone) - see
    // DpsSim.cpp. SimTests::RunAll() (DpsSim.RunTests=1 too) is the test-suite entry point.
    void Run();

    // Runs one RunPlayerbotOnce() job and logs a human-readable summary, including a per-hit
    // spell-id/damage/crit breakdown so a human can see the real rotation in action rather than
    // trusting the aggregate alone. `config` defaults to RunConfig{} (level 80 vs. level 80) -
    // DpsSim.cpp passes ActorLevel/TargetLevel from DpsSim.PlayerbotLevel when set.
    // DpsSim.RunPlayerbot=1 - see DpsSim.cpp.
    void RunPlayerbot(RunConfig const& config = RunConfig{});

    // One-off diagnostic (not part of the M1/M2a milestones): runs RunOnce() twice, back to back,
    // with everything held constant except RunConfig::ActorLevel, and logs both runs' per-hit
    // damage so a human can see directly whether this deployment's single-rank spell system
    // actually scales a spell's damage with the caster's level (as opposed to relying on the old
    // per-level rank spells, which this deployment has moved away from - see RunConfig::SpellId's
    // doc comment). DpsSim.RunLevelCheck=1 - see DpsSim.cpp. Candidate for deletion or promotion to
    // a permanent, parameterized test once this specific question is answered - ask before either.
    void RunLevelScalingCheck();
}

#endif
