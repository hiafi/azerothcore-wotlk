#!/usr/bin/env bash
#
# run-sim.sh - runs a mod-dpssim DpsSim.RunPlayerbot job against this deployment's real live
# Docker stack (same DB, same client data, same worldserver image the real server uses), without
# touching the live ac-worldserver container at all. On success this also bakes
# modules/mod-dpssim/reports/SimProfileReport.html (see build_report_html.py) and prints both the
# report JSON path and that HTML path - open the HTML directly, or browse every past run (this one
# included) via apps/sim-reports (apps/wow-tools-webui's /reports/ page).
#
# This is the exact procedure that used to be run by hand each time (scratch etc/ dir, throwaway
# `docker run`, flip Playerbots.Enabled for the duration of the run) - see
# .agents/plans/dps-sim-module/dps-sim-module.PLAN.md's "Operational recipe" section for the
# original manual version this replaces.
#
# Usage:
#   modules/mod-dpssim/tools/run-sim.sh <profile> [durationSeconds] [level] [race] [iterations] [stepMs] [targets]
#
#   <profile>          Either a bare profile name (FrostMageSim, ArcaneMageSim, ...) resolved
#                       against modules/mod-dpssim/conf/profiles/<name>.conf, or a path to a
#                       profile file directly (relative to the repo root or absolute).
#   [durationSeconds]  Sim duration in simulated seconds (DpsSim.DurationSeconds). Default: 180.
#   [level]            Actor/target level (DpsSim.PlayerbotLevel). Default: 60.
#   [race]             Actor race, RACE_* value from SharedDefines.h (DpsSim.PlayerbotRace).
#                       Default: 1 (Human).
#   [iterations]       Run this many independent samples of the same profile/duration/level/race
#                       and average the results (see aggregate_reports.py) - see
#                       docs/bugs-and-fixes.md's SimDaemon::RunPlayerbot() non-determinism entry
#                       for why: even an identical run produces a different DPS number every time,
#                       so one run alone is a noisy sample. Default: 10 - this is "the config" the
#                       stat-weight tooling means when it says "iterations from the config" (there
#                       is no separate config file for it, this default *is* the config). All N
#                       samples run inside ONE container (DpsSim.Iterations - see
#                       SimDaemon::RunPlayerbotBatch()'s doc comment) rather than one throwaway
#                       `docker run` per sample like this script used to do - container boot/
#                       teardown turned out to dominate the old approach's wall-clock cost far more
#                       than the actual sim work (confirmed 2026-09-13: ~27-34s per sample almost
#                       entirely fixed overhead, regardless of DpsSim.StepMs). Keeps every
#                       iteration's raw report JSON on disk (named "...iterN.report.json")
#                       alongside the averaged one, for anyone who wants to look at a single sample
#                       directly; pass 1 explicitly to skip averaging and go back to a plain single
#                       run.
#   [stepMs]           Fixed-timestep size in simulated ms (DpsSim.StepMs) - see that key's own
#                       doc comment in dpssim.conf.dist for the full precision/cost tradeoff data.
#                       Default: 100 (changed from 10 on 2026-09-13 after a step-size sweep -
#                       10/50/100/200/300/500/1000ms, 100 iterations each, in-process batching -
#                       found 100ms the best trade: 4.6x faster than 10ms with no accuracy cost
#                       distinguishable from run-to-run noise across two independent 100-run
#                       batches, while every coarser step tested (200ms onward) showed severe,
#                       worsening bias - 1000ms undercounts casts by ~24% and DPS by ~26%. 50ms
#                       was worse on *both* axes than 100ms - slower and less accurate - so it's
#                       not a fallback either.
#   [targets]          Number of stacked target dummies (DpsSim.TargetCount), 1-10. Default: 1. All of them
#                       sit within DpsSim.TargetSpreadYards (3) of each other, so every target is inside
#                       every AoE radius - the best case for AoE. For N > 1 the batch files are named
#                       "<Profile>.T<N>.<ts>..." (iteration reports, aggregated report, kept run log);
#                       T1 names are unchanged.
#
# Environment:
#   DPSSIM_TARGET_RANK  Dummy rank (DpsSim.TargetRank): boss, elite or auto. Default: auto.
#   DPSSIM_KEEP_LOG=1   Keep the container's log next to the reports.
#   DPSSIM_BOT_LOG=1    Keep the bot engine's action log ("PUSH:<action>" and "A:<action> - OK|IMPOSSIBLE|USELESS|
#                       FAILED|PREREQ" per tick, the playerbots DEBUG lines of Playerbots.log) next to the reports as
#                       "<batch>.<ts>.playerbots.log", to read skipped or refused casts. Verbose.
#   DPSSIM_IMAGE        Worldserver image to run instead of the one the live ac-worldserver container was started from
#                       (e.g. acore/ac-wotlk-worldserver:master after a `docker compose build` the live container has
#                       not been recreated for).
#   DPSSIM_EXTRA_CONF   Extra lines appended to the generated dpssim.conf (printf %b, so "\n" separates lines).
#   DPSSIM_WORLD_EXTRA_CONF  Extra lines appended to the run's worldserver.conf (printf %b), for core keys under test.
#                       Never Custom.Realm.Classless (refused: Classless bot creation would write the shared
#                       playerbots DB).
#   DPSSIM_PET_FAMILY   Hunter profiles: the pet family to sim instead of the profile's pet, by key, name or number
#                       from modules/mod-dpssim/tools/pet_families.tsv (one creature per family), e.g. "cat",
#                       "bird-of-prey", "Bird of Prey" or 26 (DpsSim.PetCreatureEntry). Adds ".pet-<key>" to the names.
#   DPSSIM_PET_ENTRY    The same with a creature_template entry ("pet<entry>" in the names unless the table has it).
#   DPSSIM_BUFF_SET     self_only (alias self), standard or full_raid (alias all) (DpsSim.BuffSet, DPS profiles at
#                       level 60). standard: the common raid buffs on the actor and its pet, major armor and magic
#                       damage taken on the dummies, Sated and Exhaustion at the pull (no Bloodlust), no flask; the
#                       balance target's set. full_raid: every raid buff and debuff, the flask, Replenishment and
#                       Bloodlust at the pull. Adds ".standard" or ".full_raid" to the names (self_only adds nothing).
#                       Unset: the profile's "BuffSet" key, else self_only.
#   DPSSIM_RAID_BUFFS / DPSSIM_RAID_DEBUFFS / DPSSIM_RAID_PULL_BUFFS / DPSSIM_RAID_FLASKS
#                       full_raid only: replace that list (DpsSim.RaidBuffs / RaidDebuffs / RaidPullBuffs / RaidFlasks,
#                       see dpssim.conf.dist; empty = none of it, e.g. DPSSIM_RAID_PULL_BUFFS= for no Bloodlust); the
#                       names then read ".full_raid-x<hash>".
#   DPSSIM_STANDARD_BUFFS / DPSSIM_STANDARD_DEBUFFS / DPSSIM_STANDARD_PULL_BUFFS
#                       standard only: the same for DpsSim.StandardBuffs / StandardDebuffs / StandardPullBuffs; the
#                       names then read ".standard-x<hash>".
#   DPSSIM_CHARS_EXTRA_SQL  Space-separated SQL files applied to the throwaway characters DB after the clone, e.g. a
#                       branch's new pending_db_characters table the live schema does not have yet.
#   DPSSIM_WORLD_DB     A world schema to read instead of the live one, e.g. acore_world_sim_rbs: a copy of acore_world
#                       made beforehand (mysqldump | mysql inside the database container) with a change under test
#                       applied, so a sim can read data the live server does not have yet. Must be named
#                       acore_world_sim_<name> and exist; the run never creates, changes or drops it, and the DB
#                       updater stays off (AC_UPDATES_ENABLE_DATABASES=0). The names do not carry it.
#   DPSSIM_DISABLE_SPELLS  Spell ids taken out of the actor's and its pet's spellbooks (DpsSim.DisableSpells), e.g.
#                       "24604". Adds ".no24604" to the names.
#   DPSSIM_DUMMY_IMMUNE_AURAS  Spell ids the dummies are immune to (DpsSim.DummyImmuneAuras): the hit that applies the
#                       aura still lands, the aura does not. For an aura whose spell is not in a spellbook, e.g. a
#                       family's owner-only debuff such as Boar's Gore debuff 201665 (DisableSpells would take the
#                       whole ability out). Adds ".imm<ids>" to the names.
#   DPSSIM_ENCHANTS     Classless enchant ids turned on for the actor (DpsSim.Enchants, world table mystic_enchant),
#                       e.g. "2,3" for Pure Shadow with Deepening Shadow. Adds ".ench2-3" to the names.
#   DPSSIM_HERO=1       Run the profile as its Classless Hero twin (DpsSim.HeroProfile, Classless Hero HC10): a Hero
#                       (class 10) bot whose profile class is the profile's Class, same talents, gear and race, through
#                       the Hero paths. Adds ".hero" to the names. DPSSIM_HERO=0 forces the stock actor for a profile
#                       with "HeroProfile = true" (adds ".stock"). Any mode; in a mechanics run, the member under test.
#                       These keys may not be set through DPSSIM_EXTRA_CONF (the names could not show them).
#
# Healing runs: a profile with "Mode = Heal" (see SimProfile.h) runs the healing sim. Everything above applies, with
# these differences: [targets] must be 1, [durationSeconds] is at most 300, the reports are named
# "<Profile>.<group>.<tag>.<ts>..." (the tag is explained below) and the baked page is
# modules/mod-dpssim/reports/HealProfileReport.html. Environment, all optional (without them the profile's own
# HealGroup / HealTargets / InfiniteMana apply):
#   HEALSIM_GROUP          party | raid10 | raid20 (DpsSim.HealGroup). The healer is always one of the members.
#   HEALSIM_TARGETS        what each member suffers (DpsSim.HealTargets). A preset applies one mode to every member
#                          of the group (party = 1 tank, 3 dps and the healer; raid10 = 2 tanks, 7 dps and the healer;
#                          raid20 = 2 tanks, 17 dps and the healer):
#                            pin50 / pin20   every member is kept at 50% / 20% health by real damage hits (the pure
#                                            HPS measurement)
#                            drain:<n>       every member takes <n> damage a second; the tanks take 3x <n>, the DPS and
#                                            the healer <n> (the survival measurement)
#                          or a full list such as "tank:drain:450, 3*dps:drain:150, self:drain:100" (SimHeal.h has the
#                          syntax). The key handed to the worldserver always holds the full expanded list.
#   HEALSIM_INFINITE_MANA  1/true or 0/false (DpsSim.InfiniteMana): keep the healer's mana full during the fight.
#   HEALSIM_DRAIN_NOISE    0 to 1 (DpsSim.DrainNoise; the profile's DrainNoise, default 0). Makes each drain pulse
#                          unequal: every living draining member draws a weight 1 + noise * u (u uniform in [-1, 1]) and
#                          the pulse's damage is shared out by those weights, rescaled so the pulse's total is exactly
#                          what the noiseless pulse deals (the damage per second is unchanged).
#   HEALSIM_DRAIN_PULSE_MS whole ms between the drain pulses, at least 100 (DpsSim.DrainPulseMs; the profile's
#                          DrainPulseMs, default 1000). The drain value stays damage per second: a 3000 ms pulse deals
#                          3x the amount of a 1000 ms one.
# File tag: the preset name (pin50, drain150, ...) or, for a full HEALSIM_TARGETS list (or none at all, the profile's
# own), "x" and a short hash of the list; "-inf" is appended for infinite mana. A run whose drain noise or pulse differs
# from the default (0 / 1000 ms, whether from the environment or the profile) adds a segment after it: ".n50" (noise
# 0.5), ".p3000" (3000 ms pulse) or ".n50p3000" ("Profile.party.drain150.n50p3000.<ts>..."), so runs never overwrite
# each other.
#
# Tank runs: a profile with "Mode = Tank" (see SimProfile.h, plan .agents/plans/tank-sim/tank-sim.PLAN.md) runs the DPS
# sim with the dummies swinging at the actor. Everything above applies, including [targets] (1 = a boss dummy, 2-10 = an
# elite pack, every dummy swings). The reports are named "<Profile>.tank-<scenario>.<targets>t.<ts>..." (so aggregation
# never mixes scenarios or pack sizes) and the baked page is modules/mod-dpssim/reports/TankProfileReport.html. They are
# DPS reports with a tank section ("kind": "tank"). Environment, all optional (without them the profile's own
# TankScenario / TankHitDamage / TankPackHitDamage / TankSwingMs apply; DPSSIM_EXTRA_CONF may not set these keys, the run
# refuses it). A run that overrides the hit or swing numbers adds a tag "x<hash>" after the target count in its names:
#   TANKSIM_SCENARIO   dps | survive (DpsSim.TankScenario). dps: the tank's health is refilled every step, it never
#                      dies (read DPS and TPS). survive: no outside healing, the run ends at its death (read the time to
#                      death and the net damage taken per second).
#   TANKSIM_HIT        the boss's hit before armor (DpsSim.TankHitDamage): "2250-2750" or one value. 1 target only.
#   TANKSIM_PACK_HIT   each pack dummy's hit before armor (DpsSim.TankPackHitDamage), same syntax. 2+ targets only.
#   TANKSIM_SWING_MS   the dummies' swing time, 500-10000 (DpsSim.TankSwingMs).
#
# Mechanics runs (STAGE-M4 dungeon mechanics; README "Mechanics sim"): MECHSIM=1 (or a profile with "Mode = Mechanics")
# runs the profile as one member of a group of real bots (1 tank, 1 healer, 3 DPS by default; the other slots are fixed
# reference profiles) that fights a boss stand-in while mod-boss-mechanics runs drills on it. [targets] must be 1 and
# [race] is ignored (every member is Horde, at the Orc start). The image must be built with mod-boss-mechanics. The
# scratch config turns BossMechanics.Enable / Bots.Enable / Bots.OpenWorldTestScope on and fallibility off. The reports
# are named "<Profile>.mech-<tag>.g<size>[.f1]..." (tag: "rot" for the default program rotation, "base" for the paired
# baseline, "desc" for the M5 descriptor slice MECHSIM_PROGRAMS="descriptor:2", "x<hash>" for any other
# MECHSIM_PROGRAMS) and the baked page is modules/mod-dpssim/reports/MechanicsProfileReport.html.
# Environment, all optional:
#   MECHSIM_BASELINE=1     the paired baseline: every iteration runs the program "none" (DpsSim.MechanicsBaseline)
#   MECHSIM_PROGRAMS       ';'-separated programs, iteration i runs entry i mod n (DpsSim.MechanicsPrograms; default
#                          the five-slice rotation in SimMechanics.h)
#   MECHSIM_GROUP          group size 2-40, default 5 (DpsSim.MechanicsGroup)
#   MECHSIM_SEED           first drill dice seed, iteration i uses seed + i (DpsSim.MechanicsSeed, default 1)
#   MECHSIM_DAMAGE         flat damage of every drill hit (DpsSim.MechanicsDamage, default 1)
#   MECHSIM_ROLE           tank | healer | dps: the slot of the profile under test (default: from its Mode)
#   MECHSIM_TANKS / MECHSIM_HEALERS / MECHSIM_DPS   comma-separated reference profiles (DpsSim.Mechanics*Profiles)
#   MECHSIM_BOSS_SWINGS    0 to keep the boss from swinging at the tank (DpsSim.MechanicsBossSwings, default 1)
#   MECHSIM_FALLIBILITY=1  BossMechanics.Bots.Fallibility.Enable = 1 (adds ".f1" to the names)
#   MECHSIM_DEBUG=1        BossMechanics.Bots.Debug = 1 (the module's debug solve counters; verbose)
#   MECHSIM_ANCHOR         where the fight stands instead of the Orc start: a world boss test spot ("A2", "K2") or
#                          "<map> <x> <y> <z> [<o>]" (DpsSim.MechanicsAnchor; ".at-<spot>" or ".at-x<hash>" in the
#                          names)
#
# Kill runs (SIM-K, T1 world bosses HANDOFF section 3.12; README "Kill mode"): KILLSIM_BOSS=azuregos|kazzak (or the
# entry, 6109 / 12397) makes a mechanics run fight the REAL boss: summoned with its rework AI at its test spot (A2 / K2;
# MECHSIM_ANCHOR overrides), pulled by the first tank, ended by its death, by KILLSIM_WIPES + 1 failed pulls, or by a
# pull reaching [durationSeconds] (the per-pull cap; 600 is the handoff's 10 min). [iterations] must be 1; no
# MECHSIM_PROGRAMS / MECHSIM_BASELINE. The worldserver image needs mod-dungeon-bosses and the world DB the boss rows'
# ScriptNames. Without MECHSIM_DPS the DPS slots rotate one spec of every class (2 tanks, 4 healers, 14 DPS at
# MECHSIM_GROUP=20). The run log is always kept and tools/kill_report.py writes "<batch>.<ts>.kill.json" and ".kill.md"
# (pulls, kill time, deaths by mechanic, healer mana and OOM, tank intake, every boss mechanic line counted, the
# boss's expected mechanics judged for the acceptance bar).
#   KILLSIM_BOSS           azuregos | kazzak | 6109 | 12397 (DpsSim.MechanicsBossEntry)
#   KILLSIM_HEALTH         the boss's test health scale, 1-100 % (DpsSim.MechanicsHealthScale, default 100)
#   KILLSIM_WIPES          wipes allowed before the run stops, 0-3 (DpsSim.MechanicsMaxWipes, default 1)
#   KILLSIM_COUNT_FLOOR    a floor on the boss's held raid count, 0-40 (DpsSim.MechanicsCountFloor, default 0)
#   KILLSIM_TANK_LEAD_MS   the tanks' lead before everyone else engages, 0-30000 (DpsSim.MechanicsTankLeadMs, 3000)
#   KILLSIM_SPEC_DPS       the spec's raid DPS for the health scale suggestion in the kill report (default: by group
#                          size, HANDOFF section 3.6: 10 -> 12000, 20 -> 24800, 30 -> 37600, 40 -> 50400)
# Names: "<Profile>.mech-kill-<boss>-h<pct>[-w<wipes>][-f<floor>][-l<lead>].g<size>...".
#
# Big groups (MECHSIM_GROUP 15 and up, a g20 sim holds several GB) run one at a time: a run waits for the lock
# modules/mod-dpssim/reports/.big-group.lock (DPSSIM_BIG_GROUP_PARALLEL=1 skips it).
#
# Realm flag: every run notes acore_auth realmlist.flag for the sim's RealmID before the boot and, if the run set the
# VERSION_MISMATCH bit (1) that was clear before (an image older than the 2026-10-25 Main.cpp gate), clears it again on
# exit, so the live realm never stays hidden.
#
# Any run: DPSSIM_BATCH_TAG=<[A-Za-z0-9_-]+> adds ".<tag>" to the batch name, so parallel runs of one profile (the
# report timestamp has a 1 s resolution) never write the same files; DPSSIM_NO_HTML=1 skips the HTML page (parallel runs
# would overwrite it) and prints only the report path.
#
# Examples:
#   modules/mod-dpssim/tools/run-sim.sh ArcaneMageSim              # 180s @ level 60, avg of 10 @ 100ms (the defaults)
#   modules/mod-dpssim/tools/run-sim.sh FrostMageSim 300
#   modules/mod-dpssim/tools/run-sim.sh modules/mod-dpssim/conf/profiles/ArcaneMageSim.conf 60 80
#   modules/mod-dpssim/tools/run-sim.sh ArcaneMageSim 180 60 1 1   # single run, no averaging
#   modules/mod-dpssim/tools/run-sim.sh ArcaneMageSim 120 60 1 100 100   # 100 runs at a 100ms step
#   modules/mod-dpssim/tools/run-sim.sh DestructionWarlockSim 300 60 2 10 100 5   # 5 stacked dummies
#   TANKSIM_SCENARIO=survive modules/mod-dpssim/tools/run-sim.sh ProtWarriorTankSim 120 60 1 10   # time to death
#   modules/mod-dpssim/tools/run-sim.sh ProtWarriorTankSim 120 60 1 10 100 5     # tank dps vs 5 dummies
#
# Database isolation: the sim never connects to the live acore_characters. Before booting, this script clones the
# live characters schema (structure plus the small static/bookkeeping tables the worldserver reads at startup, see
# CHARS_COPY_DATA_TABLES) into a throwaway schema "acore_characters_sim_<pid>", points the sim container's
# AC_CHARACTER_DATABASE_INFO at it, and drops it on exit (also after a failed or interrupted run). mod-dpssim itself
# refuses to run on any characters DB not named acore_characters_sim*. The login, world and playerbots databases
# are shared as before (the sim only reads the first two; it doesn't write the playerbots one); DPSSIM_WORLD_DB points
# the world connection at a prepared acore_world_sim_* copy instead.
#
# Requires: the normal Docker stack already up (ac-database healthy, ac-worldserver running -
# its image, network, volume, and DB credentials are all discovered by inspecting that live
# container, not hardcoded here, so this stays correct if any of those ever change).

set -euo pipefail

PROFILE_ARG="${1:?usage: run-sim.sh <profile> [durationSeconds] [level] [race] [iterations] [stepMs] [targets]}"
DURATION_SECONDS="${2:-180}"
LEVEL="${3:-60}"
RACE="${4:-1}"
ITERATIONS="${5:-10}"
STEP_MS="${6:-100}"
TARGETS="${7:-1}"
TARGET_RANK="${DPSSIM_TARGET_RANK:-auto}"

if ! [[ "$TARGETS" =~ ^([1-9]|10)$ ]]; then
    echo "error: [targets] must be an integer 1-10, got '$TARGETS'" >&2
    exit 1
fi
if ! [[ "$TARGET_RANK" =~ ^(auto|boss|elite)$ ]]; then
    echo "error: DPSSIM_TARGET_RANK must be auto, boss or elite, got '$TARGET_RANK'" >&2
    exit 1
fi

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
cd "$REPO_ROOT"

die() { echo "error: $*" >&2; exit 1; }

# --- resolve the profile file -------------------------------------------------------------
if [[ -f "$PROFILE_ARG" ]]; then
    PROFILE_HOST_PATH="$(cd "$(dirname "$PROFILE_ARG")" && pwd)/$(basename "$PROFILE_ARG")"
elif [[ -f "modules/mod-dpssim/conf/profiles/${PROFILE_ARG}.conf" ]]; then
    PROFILE_HOST_PATH="$REPO_ROOT/modules/mod-dpssim/conf/profiles/${PROFILE_ARG}.conf"
else
    echo "error: no such profile file '$PROFILE_ARG' and no" \
        "modules/mod-dpssim/conf/profiles/${PROFILE_ARG}.conf either" >&2
    exit 1
fi
PROFILE_NAME="$(basename "$PROFILE_HOST_PATH" .conf)"
# modules/ is bind-mounted into the container at /azerothcore/modules (see docker-compose
# override's ac-worldserver.volumes) - translate the host path to that container path.
PROFILE_CONTAINER_PATH="/azerothcore/modules/${PROFILE_HOST_PATH#"$REPO_ROOT"/modules/}"

# --- healing sim: detect a heal profile and resolve the scenario (group, target list, tag) ---------------------------
# profile_key <Key>: the last "Key = value" line of the profile, without the comment or blanks around the value
profile_key() {
    { grep -iE "^[[:space:]]*$1[[:space:]]*=" "$PROFILE_HOST_PATH" || true; } | tail -1 \
        | sed -E 's/^[^=]*=[[:space:]]*//; s/[[:space:]]*#.*$//; s/[[:space:]]+$//'
}
short_hash() { printf '%s' "$1" | tr -d ' \t' | tr 'A-Z' 'a-z' | sha1sum | cut -c1-6; }

# --- mechanics sim: MECHSIM=1 or a "Mode = Mechanics" profile; it wraps heal and tank profiles too ---------------
IS_MECH=0
if [[ "${MECHSIM:-0}" == 1 || "$(profile_key Mode | tr 'A-Z' 'a-z')" == "mechanics" ]]; then IS_MECH=1; fi
# A kill run is a mechanics run (SIM-K)
IS_KILL=0
if [[ -n "${KILLSIM_BOSS:-}" ]]; then IS_MECH=1; IS_KILL=1; fi

IS_HEAL=0
if [[ "$IS_MECH" -eq 0 && "$(profile_key Mode | tr 'A-Z' 'a-z')" == "heal" ]]; then IS_HEAL=1; fi
HEAL_CONF=""
BATCH_SCENARIO=""
if [[ "$IS_HEAL" -eq 1 ]]; then
    if [[ "$TARGETS" -ne 1 ]]; then
        die "[targets] is for DPS profiles; '$PROFILE_NAME' is a heal profile (its group is HEALSIM_GROUP /" \
            "HEALSIM_TARGETS), got $TARGETS"
    fi
    if ! [[ "$DURATION_SECONDS" =~ ^[0-9]+$ ]]; then
        die "[durationSeconds] must be a whole number, got '$DURATION_SECONDS'"
    fi
    if (( DURATION_SECONDS > 300 )); then
        die "a heal run is at most 300 s (a dead ally would release its spirit after 6 minutes), got $DURATION_SECONDS"
    fi

    PROFILE_GROUP="$(profile_key HealGroup | tr 'A-Z' 'a-z')"
    HEAL_GROUP="$(printf '%s' "${HEALSIM_GROUP:-$PROFILE_GROUP}" | tr 'A-Z' 'a-z')"
    if ! [[ "$HEAL_GROUP" =~ ^(party|raid10|raid20)$ ]]; then
        die "HEALSIM_GROUP must be party, raid10 or raid20," \
            "got '${HEAL_GROUP:-<unset, and the profile has no HealGroup>}'"
    fi

    HEAL_INF=0
    if [[ -n "${HEALSIM_INFINITE_MANA:-}" ]]; then
        case "$(printf '%s' "$HEALSIM_INFINITE_MANA" | tr 'A-Z' 'a-z')" in
            1|true) HEAL_INF=1 ;;
            0|false) HEAL_INF=0 ;;
            *) die "HEALSIM_INFINITE_MANA must be 1/true or 0/false, got '$HEALSIM_INFINITE_MANA'" ;;
        esac
        HEAL_CONF+="DpsSim.InfiniteMana = ${HEAL_INF}"$'\n'
    elif [[ "$(profile_key InfiniteMana | tr 'A-Z' 'a-z')" =~ ^(1|true)$ ]]; then
        HEAL_INF=1
    fi

    # Drain noise and pulse length: the environment wins over the profile; the worldserver validates the profile's own
    DRAIN_NOISE="$(profile_key DrainNoise)"
    DRAIN_PULSE_MS="$(profile_key DrainPulseMs)"
    if [[ -n "${HEALSIM_DRAIN_NOISE:-}" ]]; then
        if ! [[ "$HEALSIM_DRAIN_NOISE" =~ ^([0-9]+([.][0-9]*)?|[.][0-9]+)$ ]] ||
                ! awk -v n="$HEALSIM_DRAIN_NOISE" 'BEGIN { exit !(n >= 0 && n <= 1) }'; then
            die "HEALSIM_DRAIN_NOISE must be a number from 0 to 1, got '$HEALSIM_DRAIN_NOISE'"
        fi
        DRAIN_NOISE="$HEALSIM_DRAIN_NOISE"
        HEAL_CONF+="DpsSim.DrainNoise = ${HEALSIM_DRAIN_NOISE}"$'\n'
    fi
    if [[ -n "${HEALSIM_DRAIN_PULSE_MS:-}" ]]; then
        if ! [[ "$HEALSIM_DRAIN_PULSE_MS" =~ ^[1-9][0-9]*$ ]] || (( ${#HEALSIM_DRAIN_PULSE_MS} > 9 )) ||
                (( HEALSIM_DRAIN_PULSE_MS < 100 )); then
            die "HEALSIM_DRAIN_PULSE_MS must be a whole number of ms, at least 100, got '$HEALSIM_DRAIN_PULSE_MS'"
        fi
        DRAIN_PULSE_MS="$HEALSIM_DRAIN_PULSE_MS"
        HEAL_CONF+="DpsSim.DrainPulseMs = ${HEALSIM_DRAIN_PULSE_MS}"$'\n'
    fi

    HEAL_TAG=""
    HEAL_TARGETS_STR=""
    if [[ -n "${HEALSIM_TARGETS:-}" ]]; then
        T="${HEALSIM_TARGETS}"
        if [[ "$T" =~ (tank|dps|self): ]]; then
            # A full list: the worldserver validates the syntax and the size against the group
            HEAL_TARGETS_STR="$T"
            HEAL_TAG="x$(short_hash "$T")"
        else
            # A preset: one mode for every member. party = 1 tank, 3 dps + the healer; raid10 = 2 tanks, 7 dps + the
            # healer; raid20 = 2 tanks, 17 dps + the healer (the plan's compositions)
            case "$HEAL_GROUP" in
                party) N_TANK=1; N_DPS=3 ;;
                raid10) N_TANK=2; N_DPS=7 ;;
                raid20) N_TANK=2; N_DPS=17 ;;
            esac
            if [[ "$T" =~ ^pin(50|20)$ ]]; then
                TANK_MODE="pin:${T#pin}"
                DPS_MODE="$TANK_MODE"
                HEAL_TAG="$T"
            elif [[ "$T" =~ ^drain:([0-9]+([.][0-9]+)?)$ ]] &&
                    awk -v n="${BASH_REMATCH[1]}" 'BEGIN { exit !(n > 0) }'; then
                N="${BASH_REMATCH[1]}"
                DPS_MODE="drain:${N}"
                TANK_MODE="drain:$(awk -v n="$N" 'BEGIN { printf "%g", n * 3 }')"
                HEAL_TAG="drain${N//./_}"
            else
                die "HEALSIM_TARGETS '$T' is neither a preset (pin50, pin20, drain:<damage per second above 0>)" \
                    "nor a full target list like 'tank:pin:50, 3*dps:pin:50, self:pin:50'"
            fi
            HEAL_TARGETS_STR="${N_TANK}*tank:${TANK_MODE}, ${N_DPS}*dps:${DPS_MODE}, self:${DPS_MODE}"
        fi
        HEAL_CONF+="DpsSim.HealGroup = ${HEAL_GROUP}"$'\n'
        HEAL_CONF+="DpsSim.HealTargets = ${HEAL_TARGETS_STR}"$'\n'
    else
        # Only the group overridden: the profile's own target list must be for the same group
        if [[ -n "${HEALSIM_GROUP:-}" && "$HEAL_GROUP" != "$PROFILE_GROUP" ]]; then
            die "HEALSIM_GROUP=$HEAL_GROUP needs a matching HEALSIM_TARGETS: the profile's own HealTargets is" \
                "for '${PROFILE_GROUP:-no group}'"
        fi
        HEAL_TAG="x$(short_hash "$(profile_key HealTargets)")"
    fi
    if [[ "$HEAL_INF" -eq 1 ]]; then HEAL_TAG+="-inf"; fi
    BATCH_SCENARIO="${HEAL_GROUP}.${HEAL_TAG}"
    # A non-default drain noise / pulse gets its own segment (".n50", ".p3000", ".n50p3000"; see the header)
    DRAIN_SEG=""
    if [[ "$DRAIN_NOISE" =~ ^([0-9]+([.][0-9]*)?|[.][0-9]+)$ ]] &&
            awk -v n="$DRAIN_NOISE" 'BEGIN { exit !(n > 0) }'; then
        DRAIN_SEG+="n$(awk -v n="$DRAIN_NOISE" 'BEGIN { printf "%g", n * 100 }' | tr '.' '_')"
    fi
    if [[ "$DRAIN_PULSE_MS" =~ ^[0-9]+$ ]] && (( 10#$DRAIN_PULSE_MS != 1000 )); then
        DRAIN_SEG+="p$((10#$DRAIN_PULSE_MS))"
    fi
    if [[ -n "$DRAIN_SEG" ]]; then BATCH_SCENARIO+=".${DRAIN_SEG}"; fi
fi

# --- tank sim: detect a tank profile and resolve the scenario (file names, conf overrides) ---------------------------
IS_TANK=0
TANK_CONF=""
TANK_SCENARIO=""
TANK_TAG=""
if [[ "$IS_MECH" -eq 0 && "$(profile_key Mode | tr 'A-Z' 'a-z')" == "tank" ]]; then IS_TANK=1; fi
if [[ "$IS_TANK" -eq 0 ]]; then
    for v in TANKSIM_SCENARIO TANKSIM_HIT TANKSIM_PACK_HIT TANKSIM_SWING_MS; do
        # A mechanics run refuses them below, with its own message
        if [[ -n "${!v:-}" && "$IS_MECH" -eq 0 ]]; then
            die "$v is set but '$PROFILE_NAME' is not a tank profile (Mode = Tank)"
        fi
    done
else
    # The file name carries the scenario and a tag for the overridden numbers, so the tank settings must come from the
    # profile or the TANKSIM_* variables, never from raw config lines that the name cannot see
    TANK_RAW_RE='^[[:space:]]*DpsSim\.Tank(Scenario|HitDamage|PackHitDamage|SwingMs)[[:space:]]*='
    if printf '%b' "${DPSSIM_EXTRA_CONF:-}" | grep -qiE "$TANK_RAW_RE"; then
        die "DPSSIM_EXTRA_CONF sets a DpsSim.Tank* value (Scenario, HitDamage, PackHitDamage or SwingMs): use" \
            "TANKSIM_SCENARIO, TANKSIM_HIT, TANKSIM_PACK_HIT or TANKSIM_SWING_MS instead, so the report file names" \
            "carry the setting"
    fi
    PROFILE_SCENARIO="$(profile_key TankScenario | tr 'A-Z' 'a-z')"
    TANK_SCENARIO="$(printf '%s' "${TANKSIM_SCENARIO:-${PROFILE_SCENARIO:-dps}}" | tr 'A-Z' 'a-z')"
    if ! [[ "$TANK_SCENARIO" =~ ^(dps|survive)$ ]]; then
        if [[ -n "${TANKSIM_SCENARIO:-}" ]]; then
            die "TANKSIM_SCENARIO must be dps or survive, got '$TANK_SCENARIO'"
        fi
        die "TankScenario in the profile '$PROFILE_NAME' must be dps or survive, got '$TANK_SCENARIO'"
    fi
    if [[ -n "${TANKSIM_SCENARIO:-}" ]]; then TANK_CONF+="DpsSim.TankScenario = ${TANK_SCENARIO}"$'\n'; fi

    # "2250-2750" or one value, both above 0 and in order
    check_hit_range() {
        local name="$1" value="$2"
        if ! [[ "$value" =~ ^([0-9]+)(-([0-9]+))?$ ]]; then
            die "$name must be a range like 2250-2750 or one value, got '$value'"
        fi
        local lo="${BASH_REMATCH[1]}" hi="${BASH_REMATCH[3]:-${BASH_REMATCH[1]}}"
        if (( 10#$lo < 1 || 10#$hi < 10#$lo )); then
            die "$name must be above 0 with the minimum first, got '$value'"
        fi
    }
    if [[ -n "${TANKSIM_HIT:-}" ]]; then
        check_hit_range TANKSIM_HIT "$TANKSIM_HIT"
        TANK_CONF+="DpsSim.TankHitDamage = ${TANKSIM_HIT}"$'\n'
    fi
    if [[ -n "${TANKSIM_PACK_HIT:-}" ]]; then
        check_hit_range TANKSIM_PACK_HIT "$TANKSIM_PACK_HIT"
        TANK_CONF+="DpsSim.TankPackHitDamage = ${TANKSIM_PACK_HIT}"$'\n'
    fi
    if [[ -n "${TANKSIM_SWING_MS:-}" ]]; then
        if ! [[ "$TANKSIM_SWING_MS" =~ ^[0-9]+$ ]] ||
                (( 10#$TANKSIM_SWING_MS < 500 || 10#$TANKSIM_SWING_MS > 10000 )); then
            die "TANKSIM_SWING_MS must be a whole number of 500-10000 ms, got '$TANKSIM_SWING_MS'"
        fi
        TANK_CONF+="DpsSim.TankSwingMs = $((10#$TANKSIM_SWING_MS))"$'\n'
    fi
    # A run that overrides the profile's hit / swing numbers gets a short tag in its file name, like the heal sim's
    # scenario tag ("<Profile>.tank-survive.1t.x1a2b3c.<ts>"); the scenario and the target count are in the name already
    if [[ -n "${TANKSIM_HIT:-}${TANKSIM_PACK_HIT:-}${TANKSIM_SWING_MS:-}" ]]; then
        TANK_TAG="x$(short_hash "hit=${TANKSIM_HIT:-};pack=${TANKSIM_PACK_HIT:-};swing=${TANKSIM_SWING_MS:-}")"
    fi
fi

MECH_CONF=""
MECH_TAG=""
MECH_GROUP=""
MECH_FALLIBILITY=0
if [[ "$IS_MECH" -eq 0 ]]; then
    for v in MECHSIM_BASELINE MECHSIM_PROGRAMS MECHSIM_GROUP MECHSIM_SEED MECHSIM_DAMAGE MECHSIM_ROLE MECHSIM_TANKS \
            MECHSIM_HEALERS MECHSIM_DPS MECHSIM_BOSS_SWINGS MECHSIM_FALLIBILITY MECHSIM_DEBUG MECHSIM_ANCHOR \
            KILLSIM_HEALTH KILLSIM_WIPES KILLSIM_COUNT_FLOOR KILLSIM_TANK_LEAD_MS KILLSIM_SPEC_DPS; do
        if [[ -n "${!v:-}" ]]; then
            die "$v is set but this is not a mechanics run (set MECHSIM=1 or use a 'Mode = Mechanics' profile)"
        fi
    done
else
    if [[ "$TARGETS" -ne 1 ]]; then
        die "[targets] must be 1 for a mechanics run (the boss stand-in is the one target), got $TARGETS"
    fi
    for v in HEALSIM_GROUP HEALSIM_TARGETS HEALSIM_INFINITE_MANA HEALSIM_DRAIN_NOISE HEALSIM_DRAIN_PULSE_MS \
            TANKSIM_SCENARIO TANKSIM_HIT TANKSIM_PACK_HIT TANKSIM_SWING_MS; do
        if [[ -n "${!v:-}" ]]; then die "$v is for heal / tank runs; this is a mechanics run"; fi
    done
    if printf '%b' "${DPSSIM_EXTRA_CONF:-}" | grep -qiE '^[[:space:]]*DpsSim\.Mechanics'; then
        die "DPSSIM_EXTRA_CONF sets a DpsSim.Mechanics* key: use the MECHSIM_* variables, so the report file names" \
            "carry the setting"
    fi
    MECH_CONF+="DpsSim.MechanicsMode = 1"$'\n'
    MECH_GROUP="${MECHSIM_GROUP:-5}"
    if ! [[ "$MECH_GROUP" =~ ^[0-9]+$ ]] || (( 10#$MECH_GROUP < 2 || 10#$MECH_GROUP > 40 )); then
        die "MECHSIM_GROUP must be a whole number 2-40, got '$MECH_GROUP'"
    fi
    MECH_GROUP=$((10#$MECH_GROUP))
    MECH_CONF+="DpsSim.MechanicsGroup = ${MECH_GROUP}"$'\n'
    if [[ "$IS_KILL" -eq 0 ]]; then
        for v in KILLSIM_HEALTH KILLSIM_WIPES KILLSIM_COUNT_FLOOR KILLSIM_TANK_LEAD_MS KILLSIM_SPEC_DPS; do
            if [[ -n "${!v:-}" ]]; then die "$v is for kill runs: set KILLSIM_BOSS"; fi
        done
    fi
    if [[ "$IS_KILL" -eq 1 ]]; then
        # Kill mode (SIM-K): the real boss, no drill program
        if [[ -n "${MECHSIM_PROGRAMS:-}" || "${MECHSIM_BASELINE:-0}" == 1 ]]; then
            die "a kill run (KILLSIM_BOSS) runs no drill program: unset MECHSIM_PROGRAMS and MECHSIM_BASELINE"
        fi
        if [[ "$ITERATIONS" -ne 1 ]]; then die "a kill run is one attempt: [iterations] must be 1, got $ITERATIONS"; fi
        case "$(printf '%s' "$KILLSIM_BOSS" | tr 'A-Z' 'a-z')" in
            azuregos|6109) KILL_ENTRY=6109; KILL_KEY=azuregos ;;
            kazzak|lord-kazzak|12397) KILL_ENTRY=12397; KILL_KEY=kazzak ;;
            *) die "KILLSIM_BOSS must be azuregos, kazzak, 6109 or 12397, got '$KILLSIM_BOSS'" ;;
        esac
        MECH_CONF+="DpsSim.MechanicsBossEntry = ${KILL_ENTRY}"$'\n'
        KILL_HEALTH="${KILLSIM_HEALTH:-100}"
        if ! [[ "$KILL_HEALTH" =~ ^[0-9]{1,3}$ ]] || (( 10#$KILL_HEALTH < 1 || 10#$KILL_HEALTH > 100 )); then
            die "KILLSIM_HEALTH must be a whole number 1-100, got '$KILL_HEALTH'"
        fi
        KILL_HEALTH=$((10#$KILL_HEALTH))
        MECH_CONF+="DpsSim.MechanicsHealthScale = ${KILL_HEALTH}"$'\n'
        MECH_TAG="kill-${KILL_KEY}-h${KILL_HEALTH}"
        for triple in "KILLSIM_WIPES:DpsSim.MechanicsMaxWipes:0:3:w" \
                "KILLSIM_COUNT_FLOOR:DpsSim.MechanicsCountFloor:0:40:f" \
                "KILLSIM_TANK_LEAD_MS:DpsSim.MechanicsTankLeadMs:0:30000:l"; do
            IFS=: read -r v key lo hi short <<< "$triple"
            if [[ -n "${!v:-}" ]]; then
                if ! [[ "${!v}" =~ ^[0-9]{1,5}$ ]] || (( 10#${!v} < lo || 10#${!v} > hi )); then
                    die "$v must be a whole number ${lo}-${hi}, got '${!v}'"
                fi
                MECH_CONF+="${key} = $((10#${!v}))"$'\n'
                MECH_TAG+="-${short}$((10#${!v}))"
            fi
        done
        if [[ -n "${KILLSIM_SPEC_DPS:-}" && ! "${KILLSIM_SPEC_DPS}" =~ ^[0-9]{1,7}$ ]]; then
            die "KILLSIM_SPEC_DPS must be a whole number, got '$KILLSIM_SPEC_DPS'"
        fi
    elif [[ "${MECHSIM_BASELINE:-0}" == 1 ]]; then
        if [[ -n "${MECHSIM_PROGRAMS:-}" ]]; then die "MECHSIM_BASELINE=1 and MECHSIM_PROGRAMS exclude each other"; fi
        MECH_CONF+="DpsSim.MechanicsBaseline = 1"$'\n'
        MECH_TAG="base"
    elif [[ -n "${MECHSIM_PROGRAMS:-}" ]]; then
        if [[ "$MECHSIM_PROGRAMS" =~ [\"\\] ]]; then die "MECHSIM_PROGRAMS may not hold quotes or backslashes"; fi
        MECH_CONF+="DpsSim.MechanicsPrograms = \"${MECHSIM_PROGRAMS}\""$'\n'
        MECH_PROGRAMS_BARE="$(printf '%s' "$MECHSIM_PROGRAMS" | tr -d ' \t')"
        if [[ "$MECH_PROGRAMS_BARE" == "none" ]]; then MECH_TAG="base"
        elif [[ "$MECH_PROGRAMS_BARE" == "descriptor:2" ]]; then MECH_TAG="desc"    # the M5 descriptor slice
        else MECH_TAG="x$(short_hash "$MECHSIM_PROGRAMS")"; fi
    else
        MECH_TAG="rot"
    fi
    for pair in "MECHSIM_SEED:DpsSim.MechanicsSeed" "MECHSIM_DAMAGE:DpsSim.MechanicsDamage"; do
        v="${pair%%:*}"; key="${pair#*:}"
        if [[ -n "${!v:-}" ]]; then
            if ! [[ "${!v}" =~ ^[0-9]{1,9}$ ]]; then die "$v must be a whole number, got '${!v}'"; fi
            MECH_CONF+="${key} = $((10#${!v}))"$'\n'
        fi
    done
    # A seed or damage other than the defaults changes the numbers: it goes into the tag
    if [[ -n "${MECHSIM_SEED:-}${MECHSIM_DAMAGE:-}" ]]; then
        MECH_TAG+="-s$(short_hash "seed=${MECHSIM_SEED:-};dmg=${MECHSIM_DAMAGE:-}")"
    fi
    if [[ -n "${MECHSIM_ROLE:-}" ]]; then
        case "$(printf '%s' "$MECHSIM_ROLE" | tr 'A-Z' 'a-z')" in
            tank|healer|heal|dps) MECH_CONF+="DpsSim.MechanicsRole = ${MECHSIM_ROLE}"$'\n' ;;
            *) die "MECHSIM_ROLE must be tank, healer or dps, got '$MECHSIM_ROLE'" ;;
        esac
    fi
    for pair in "MECHSIM_TANKS:DpsSim.MechanicsTankProfiles" "MECHSIM_HEALERS:DpsSim.MechanicsHealerProfiles" \
            "MECHSIM_DPS:DpsSim.MechanicsDpsProfiles"; do
        v="${pair%%:*}"; key="${pair#*:}"
        if [[ -n "${!v:-}" ]]; then
            if ! [[ "${!v}" =~ ^[A-Za-z0-9_.,/\ -]+$ ]]; then die "$v must be a comma-separated profile list"; fi
            MECH_CONF+="${key} = \"${!v}\""$'\n'
        fi
    done
    # Other reference profiles make another group: they go into the tag
    if [[ -n "${MECHSIM_TANKS:-}${MECHSIM_HEALERS:-}${MECHSIM_DPS:-}" ]]; then
        MECH_TAG+="-r$(short_hash "${MECHSIM_TANKS:-}|${MECHSIM_HEALERS:-}|${MECHSIM_DPS:-}")"
    fi
    if [[ -n "${MECHSIM_BOSS_SWINGS:-}" ]]; then
        case "$MECHSIM_BOSS_SWINGS" in
            1) MECH_CONF+="DpsSim.MechanicsBossSwings = 1"$'\n' ;;
            0) MECH_CONF+="DpsSim.MechanicsBossSwings = 0"$'\n'; MECH_TAG+="-ns" ;;
            *) die "MECHSIM_BOSS_SWINGS must be 0 or 1, got '$MECHSIM_BOSS_SWINGS'" ;;
        esac
    fi
    case "${MECHSIM_FALLIBILITY:-0}" in
        0) MECH_FALLIBILITY=0 ;;
        1) MECH_FALLIBILITY=1 ;;
        *) die "MECHSIM_FALLIBILITY must be 0 or 1, got '$MECHSIM_FALLIBILITY'" ;;
    esac
    case "${MECHSIM_DEBUG:-0}" in
        0|1) ;;
        *) die "MECHSIM_DEBUG must be 0 or 1, got '$MECHSIM_DEBUG'" ;;
    esac
    if [[ -n "${MECHSIM_ANCHOR:-}" ]]; then
        if [[ "$MECHSIM_ANCHOR" =~ ^[A-Za-z][A-Za-z0-9_-]*$ ]]; then
            MECH_TAG+=".at-$(printf '%s' "$MECHSIM_ANCHOR" | tr 'A-Z' 'a-z')"
        elif [[ "$MECHSIM_ANCHOR" =~ ^[0-9]+([[:space:]]+-?[0-9]+(\.[0-9]+)?){3,4}$ ]]; then
            MECH_TAG+=".at-x$(short_hash "$MECHSIM_ANCHOR")"
        else
            die "MECHSIM_ANCHOR must be a test spot name (A2, K2) or '<map> <x> <y> <z> [<o>]', got '$MECHSIM_ANCHOR'"
        fi
        MECH_CONF+="DpsSim.MechanicsAnchor = \"${MECHSIM_ANCHOR}\""$'\n'
    fi
fi

BATCH_TAG="${DPSSIM_BATCH_TAG:-}"
if [[ -n "$BATCH_TAG" && ! "$BATCH_TAG" =~ ^[A-Za-z0-9_-]+$ ]]; then
    die "DPSSIM_BATCH_TAG must hold only letters, digits, '_' and '-', got '$BATCH_TAG'"
fi

# --- hunter pet family, buff set, disabled spells (the names carry them, so never via DPSSIM_EXTRA_CONF) -------------
EXTRA_KEYS_RE='^[[:space:]]*DpsSim\.(PetCreatureEntry|BuffSet|RaidBuffs|RaidDebuffs|RaidPullBuffs|RaidFlasks|'
EXTRA_KEYS_RE+='StandardBuffs|StandardDebuffs|StandardPullBuffs|DisableSpells|DummyImmuneAuras|Enchants|HeroProfile)\b'
if printf '%b' "${DPSSIM_EXTRA_CONF:-}" | grep -qiE "$EXTRA_KEYS_RE"; then
    die "DPSSIM_EXTRA_CONF sets DpsSim.PetCreatureEntry / BuffSet / Raid*Buffs / RaidFlasks / Standard*Buffs /" \
        "DisableSpells / DummyImmuneAuras / Enchants / HeroProfile: use DPSSIM_PET_ENTRY," \
        "DPSSIM_PET_FAMILY, DPSSIM_BUFF_SET," \
        "DPSSIM_RAID_BUFFS / DPSSIM_RAID_DEBUFFS / DPSSIM_RAID_PULL_BUFFS / DPSSIM_RAID_FLASKS," \
        "DPSSIM_STANDARD_BUFFS / DPSSIM_STANDARD_DEBUFFS / DPSSIM_STANDARD_PULL_BUFFS, DPSSIM_DISABLE_SPELLS or" \
        "DPSSIM_DUMMY_IMMUNE_AURAS / DPSSIM_ENCHANTS / DPSSIM_HERO" \
        "instead, so the report file names carry the setting"
fi
PET_FAMILIES_TSV="$REPO_ROOT/modules/mod-dpssim/tools/pet_families.tsv"
# pet_family_field <column> <match column> <value>: one field of the pet_families.tsv row whose <match column> is
# <value> (case-insensitive), empty if none. Columns: 1 family, 2 key, 3 name, 4 tree, 5 entry, 6 creature.
pet_family_field() {
    awk -F'\t' -v out="$1" -v col="$2" -v want="$(printf '%s' "$3" | tr 'A-Z' 'a-z')" \
        '/^#/ || $1 == "family" { next } tolower($col) == want { print $out; exit }' "$PET_FAMILIES_TSV"
}
EXTRA_DPS_CONF=""
EXTRA_NAME=""
if [[ -n "${DPSSIM_PET_ENTRY:-}" && -n "${DPSSIM_PET_FAMILY:-}" ]]; then
    die "set DPSSIM_PET_ENTRY or DPSSIM_PET_FAMILY, not both"
fi
PET_ENTRY=""
PET_KEY=""
if [[ -n "${DPSSIM_PET_FAMILY:-}" ]]; then
    # The family key (wolf, bird-of-prey), its name (Bird of Prey) or its number (26)
    for col in 2 3 1; do
        PET_KEY="$(pet_family_field 2 "$col" "$DPSSIM_PET_FAMILY")"
        if [[ -n "$PET_KEY" ]]; then break; fi
    done
    if [[ -z "$PET_KEY" ]]; then
        die "DPSSIM_PET_FAMILY '$DPSSIM_PET_FAMILY' is not a family of $PET_FAMILIES_TSV (key, name or number)"
    fi
    PET_ENTRY="$(pet_family_field 5 2 "$PET_KEY")"
elif [[ -n "${DPSSIM_PET_ENTRY:-}" ]]; then
    if ! [[ "$DPSSIM_PET_ENTRY" =~ ^[1-9][0-9]{0,8}$ ]]; then
        die "DPSSIM_PET_ENTRY must be a creature_template entry, got '$DPSSIM_PET_ENTRY'"
    fi
    PET_ENTRY="$DPSSIM_PET_ENTRY"
    PET_KEY="$(pet_family_field 2 5 "$PET_ENTRY")"
fi
if [[ -n "$PET_ENTRY" ]]; then
    if [[ "$(profile_key Class)" != 3 ]]; then
        die "DPSSIM_PET_ENTRY / DPSSIM_PET_FAMILY are for hunter profiles (Class = 3); '$PROFILE_NAME' is not one"
    fi
    EXTRA_DPS_CONF+="DpsSim.PetCreatureEntry = ${PET_ENTRY}"$'\n'
    # ".pet-wolf" for a family of the table, ".pet26016" for any other entry
    if [[ -n "$PET_KEY" ]]; then EXTRA_NAME+=".pet-${PET_KEY}"; else EXTRA_NAME+=".pet${PET_ENTRY}"; fi
fi

# DPSSIM_BUFF_SET, else the profile's BuffSet key (its DPS runs only: a mechanics run of it stays self_only)
BUFF_SET="${DPSSIM_BUFF_SET:-}"
BUFF_SET_FROM="DPSSIM_BUFF_SET"
if [[ -z "$BUFF_SET" && "$IS_HEAL" -eq 0 && "$IS_TANK" -eq 0 && "$IS_MECH" -eq 0 ]]; then
    BUFF_SET="$(profile_key BuffSet)"
    BUFF_SET_FROM="the profile's BuffSet"
fi
BUFF_SET="$(printf '%s' "${BUFF_SET:-self_only}" | tr 'A-Z' 'a-z')"
# The aliases: self = self_only, all = full_raid (the names always carry the long form)
case "$BUFF_SET" in
    self) BUFF_SET=self_only ;;
    all) BUFF_SET=full_raid ;;
esac
if ! [[ "$BUFF_SET" =~ ^(self_only|standard|full_raid)$ ]]; then
    die "${BUFF_SET_FROM} must be self_only (self), standard or full_raid (all), got '$BUFF_SET'"
fi
# The list variables of each set: "<variable>:<conf key>"
FULL_RAID_LIST_VARS=("DPSSIM_RAID_BUFFS:DpsSim.RaidBuffs" "DPSSIM_RAID_DEBUFFS:DpsSim.RaidDebuffs"
    "DPSSIM_RAID_PULL_BUFFS:DpsSim.RaidPullBuffs" "DPSSIM_RAID_FLASKS:DpsSim.RaidFlasks")
STANDARD_LIST_VARS=("DPSSIM_STANDARD_BUFFS:DpsSim.StandardBuffs" "DPSSIM_STANDARD_DEBUFFS:DpsSim.StandardDebuffs"
    "DPSSIM_STANDARD_PULL_BUFFS:DpsSim.StandardPullBuffs")
SET_LIST_VARS=()
OTHER_LIST_VARS=("${FULL_RAID_LIST_VARS[@]}" "${STANDARD_LIST_VARS[@]}")
if [[ "$BUFF_SET" == full_raid ]]; then
    SET_LIST_VARS=("${FULL_RAID_LIST_VARS[@]}")
    OTHER_LIST_VARS=("${STANDARD_LIST_VARS[@]}")
elif [[ "$BUFF_SET" == standard ]]; then
    SET_LIST_VARS=("${STANDARD_LIST_VARS[@]}")
    OTHER_LIST_VARS=("${FULL_RAID_LIST_VARS[@]}")
fi
for pair in "${OTHER_LIST_VARS[@]}"; do
    v="${pair%%:*}"
    if [[ -n "${!v+x}" ]]; then die "$v is set but the buff set is $BUFF_SET"; fi
done
if [[ "$BUFF_SET" != self_only ]]; then
    if [[ "$IS_HEAL" -eq 1 || "$IS_TANK" -eq 1 || "$IS_MECH" -eq 1 ]]; then
        die "DPSSIM_BUFF_SET=$BUFF_SET is for DPS profiles only"
    fi
    EXTRA_DPS_CONF+="DpsSim.BuffSet = ${BUFF_SET}"$'\n'
    RAID_LISTS=""
    for pair in "${SET_LIST_VARS[@]}"; do
        v="${pair%%:*}"; key="${pair#*:}"
        if [[ -n "${!v+x}" ]]; then
            if ! [[ "${!v}" =~ ^[0-9:@,\ -]*$ ]]; then
                die "$v must be a list like '24932, 202210:01, 21183:0@3', got '${!v}'"
            fi
            EXTRA_DPS_CONF+="${key} = \"${!v}\""$'\n'
            RAID_LISTS+="${key}=${!v};"
        fi
    done
    # ".full_raid" / ".standard" with the default lists, ".full_raid-x1a2b3c" when a list variable replaced one
    EXTRA_NAME+=".${BUFF_SET}"
    if [[ -n "$RAID_LISTS" ]]; then EXTRA_NAME+="-x$(short_hash "$RAID_LISTS")"; fi
else
    # A self_only run of a standard or full_raid profile: the profile's key must not win
    EXTRA_DPS_CONF+="DpsSim.BuffSet = self_only"$'\n'
fi

if [[ -n "${DPSSIM_DISABLE_SPELLS:-}" ]]; then
    if ! [[ "$DPSSIM_DISABLE_SPELLS" =~ ^[0-9,\ ]+$ && "$DPSSIM_DISABLE_SPELLS" =~ [0-9] ]]; then
        die "DPSSIM_DISABLE_SPELLS must be spell ids, comma separated, got '$DPSSIM_DISABLE_SPELLS'"
    fi
    EXTRA_DPS_CONF+="DpsSim.DisableSpells = \"${DPSSIM_DISABLE_SPELLS}\""$'\n'
    # ".no24604-201716"
    EXTRA_NAME+=".no$(printf '%s' "$DPSSIM_DISABLE_SPELLS" | tr -s ', ' '-' | sed -E 's/^-+|-+$//g')"
fi

if [[ -n "${DPSSIM_DUMMY_IMMUNE_AURAS:-}" ]]; then
    if ! [[ "$DPSSIM_DUMMY_IMMUNE_AURAS" =~ ^[0-9,\ ]+$ && "$DPSSIM_DUMMY_IMMUNE_AURAS" =~ [0-9] ]]; then
        die "DPSSIM_DUMMY_IMMUNE_AURAS must be spell ids, comma separated, got '$DPSSIM_DUMMY_IMMUNE_AURAS'"
    fi
    EXTRA_DPS_CONF+="DpsSim.DummyImmuneAuras = \"${DPSSIM_DUMMY_IMMUNE_AURAS}\""$'\n'
    # ".imm201665"
    EXTRA_NAME+=".imm$(printf '%s' "$DPSSIM_DUMMY_IMMUNE_AURAS" | tr -s ', ' '-' | sed -E 's/^-+|-+$//g')"
fi

if [[ -n "${DPSSIM_ENCHANTS:-}" ]]; then
    if ! [[ "$DPSSIM_ENCHANTS" =~ ^[0-9,\ ]+$ && "$DPSSIM_ENCHANTS" =~ [0-9] ]]; then
        die "DPSSIM_ENCHANTS must be enchant ids, comma separated, got '$DPSSIM_ENCHANTS'"
    fi
    EXTRA_DPS_CONF+="DpsSim.Enchants = \"${DPSSIM_ENCHANTS}\""$'\n'
    # ".ench2-3"
    EXTRA_NAME+=".ench$(printf '%s' "$DPSSIM_ENCHANTS" | tr -s ', ' '-' | sed -E 's/^-+|-+$//g')"
fi

# Classless Hero twin (HC10 WP-D): DPSSIM_HERO=1 runs the profile as a Hero with the profile's class as its profile
# class; 0 forces the stock actor, and on a twin profile ("HeroProfile = true", whose name says Hero) adds ".stock" so
# the reports do not pass for Hero runs.
case "${DPSSIM_HERO:-}" in
    "") ;;
    1)
        HERO_CLASS="$(profile_key Class)"
        if ! [[ "$HERO_CLASS" =~ ^([1-9]|11)$ ]]; then
            die "DPSSIM_HERO=1 needs a profile whose Class is a stock playable class (1-9 or 11), got '$HERO_CLASS'"
        fi
        EXTRA_DPS_CONF+="DpsSim.HeroProfile = 1"$'\n'
        EXTRA_NAME+=".hero"
        ;;
    0)
        EXTRA_DPS_CONF+="DpsSim.HeroProfile = 0"$'\n'
        if [[ "$(profile_key HeroProfile | tr 'A-Z' 'a-z')" =~ ^(1|true)$ ]]; then EXTRA_NAME+=".stock"; fi
        ;;
    *) die "DPSSIM_HERO must be 0 or 1, got '$DPSSIM_HERO'" ;;
esac

# Every sim runs with the Classic settings. With Custom.Realm.Classless on, the random-bot creation at boot makes
# Classless Heroes and writes their profiles to the playerbots DB, which the sim shares with the live Classic realm
# (keyed by the scratch guids, which are live Classic characters' guids).
if [[ -n "${DPSSIM_WORLD_EXTRA_CONF:-}" ]] \
    && printf '%b\n' "$DPSSIM_WORLD_EXTRA_CONF" | grep -qiE '^[[:space:]]*Custom\.Realm\.Classless[[:space:]]*='; then
    die "DPSSIM_WORLD_EXTRA_CONF may not set Custom.Realm.Classless: the sim shares Classic's playerbots DB, and" \
        "Classless random-bot creation would write Hero profiles (playerbots_hero_profile) there. Hero twins run" \
        "with the Classic settings (DPSSIM_HERO=1)."
fi

# --- discover the live stack's real network / image / volume / DB creds ------------------
if ! docker inspect ac-worldserver >/dev/null 2>&1; then
    echo "error: no 'ac-worldserver' container found - is the normal stack up" \
        "('docker compose up -d')?" >&2
    exit 1
fi

NETWORK="$(docker inspect ac-worldserver --format '{{range $k, $v := .NetworkSettings.Networks}}{{$k}}{{end}}')"
IMAGE="${DPSSIM_IMAGE:-$(docker inspect ac-worldserver --format '{{.Config.Image}}')}"
CLIENT_DATA_VOLUME="$(docker inspect ac-worldserver --format '{{range .Mounts}}{{if eq .Type "volume"}}{{.Name}}{{end}}{{end}}')"

if [[ -z "$NETWORK" || -z "$IMAGE" || -z "$CLIENT_DATA_VOLUME" ]]; then
    echo "error: couldn't work out ac-worldserver's network/image/client-data volume from" \
        "'docker inspect' - inspect it by hand and fix this script's discovery logic." >&2
    exit 1
fi

# Pull out just the AC_*_DATABASE_INFO env vars the live container was actually launched with,
# rather than re-guessing credentials - stays correct if DOCKER_DB_ROOT_PASSWORD is ever changed.
mapfile -t DB_ENV < <(docker inspect ac-worldserver --format '{{range .Config.Env}}{{println .}}{{end}}' \
    | grep -E '^AC_(LOGIN|WORLD|CHARACTER|PLAYERBOTS)_DATABASE_INFO=')
if [[ "${#DB_ENV[@]}" -lt 4 ]]; then
    echo "error: expected 4 AC_*_DATABASE_INFO env vars on ac-worldserver, found ${#DB_ENV[@]}." \
        "DB env discovery may need updating." >&2
    exit 1
fi

# The characters DB is the one connection that is NOT passed through: the sim gets a throwaway clone (below).
# DPSSIM_WORLD_DB replaces the world DB's name (an acore_world_sim_* schema someone prepared, see the header).
SIM_CHARS_DB="acore_characters_sim_$$"
SIM_WORLD_DB="${DPSSIM_WORLD_DB:-}"
DB_ENV_ARGS=()
LIVE_CHARS_INFO=""
LIVE_WORLD_DB=""
for kv in "${DB_ENV[@]}"; do
    if [[ "$kv" == AC_CHARACTER_DATABASE_INFO=* ]]; then
        LIVE_CHARS_INFO="${kv#AC_CHARACTER_DATABASE_INFO=}"
    elif [[ -n "$SIM_WORLD_DB" && "$kv" == AC_WORLD_DATABASE_INFO=* ]]; then
        # "host;port;user;password;database": keep the connection, swap the schema
        LIVE_WORLD_DB="${kv##*;}"
        DB_ENV_ARGS+=(-e "${kv%;*};${SIM_WORLD_DB}")
    else
        DB_ENV_ARGS+=(-e "$kv")
    fi
done
if [[ -n "$SIM_WORLD_DB" ]]; then
    if [[ ! "$SIM_WORLD_DB" =~ ^acore_world_sim_[A-Za-z0-9_]+$ || -z "$LIVE_WORLD_DB" ||
            "$SIM_WORLD_DB" == "$LIVE_WORLD_DB" ]]; then
        echo "error: refusing to run: DPSSIM_WORLD_DB '$SIM_WORLD_DB' must be named acore_world_sim_<name> and" \
            "must not be the live world DB." >&2
        exit 1
    fi
    # The DB updater stays off, so the sim never applies or records a migration in the scratch world schema
    # (the image sets this too; the explicit value keeps a differently built image from running it)
    DB_ENV_ARGS+=(-e "AC_UPDATES_ENABLE_DATABASES=0")
fi
# "host;port;user;password;database"
IFS=';' read -r DB_HOST DB_PORT DB_USER DB_PASS LIVE_CHARS_DB <<< "$LIVE_CHARS_INFO"
if [[ -z "$DB_HOST" || -z "$DB_USER" || -z "$LIVE_CHARS_DB" ]]; then
    echo "error: couldn't parse AC_CHARACTER_DATABASE_INFO from ac-worldserver." >&2
    exit 1
fi
if [[ "$SIM_CHARS_DB" == "$LIVE_CHARS_DB" || "$SIM_CHARS_DB" != acore_characters_sim_* ]]; then
    echo "error: refusing to run: scratch characters DB '$SIM_CHARS_DB' must not be the live one." >&2
    exit 1
fi
DB_ENV_ARGS+=(-e "AC_CHARACTER_DATABASE_INFO=${DB_HOST};${DB_PORT};${DB_USER};${DB_PASS};${SIM_CHARS_DB}")

# The mysql client lives in the database container: find the one on the stack's network that answers to $DB_HOST.
DB_CONTAINER=""
for c in $(docker network inspect "$NETWORK" --format '{{range .Containers}}{{.Name}} {{end}}'); do
    if docker inspect "$c" --format "{{range \$k, \$v := .NetworkSettings.Networks}}{{range \$v.Aliases}}{{println .}}{{end}}{{end}}" \
            | grep -qx "$DB_HOST"; then
        DB_CONTAINER="$c"
        break
    fi
done
if [[ -z "$DB_CONTAINER" ]]; then
    echo "error: no container on network '$NETWORK' with the alias '$DB_HOST' - can't create the scratch DB." >&2
    exit 1
fi
# MYSQL_PWD keeps the password out of the process list; mysql on stdin so the multi-statement scripts need no quoting.
db_sql() { docker exec -i -e MYSQL_PWD="$DB_PASS" "$DB_CONTAINER" mysql -u"$DB_USER" -N -B "$@"; }
if [[ -n "$SIM_WORLD_DB" ]] && [[ -z "$(db_sql -e "SELECT 1 FROM information_schema.schemata
        WHERE schema_name = '${SIM_WORLD_DB}'")" ]]; then
    die "DPSSIM_WORLD_DB '$SIM_WORLD_DB' does not exist (create it first: a copy of the live world DB)"
fi
if [[ -n "$SIM_WORLD_DB" ]]; then echo "World DB: ${SIM_WORLD_DB} (DPSSIM_WORLD_DB), not ${LIVE_WORLD_DB}." >&2; fi

# --- big groups one at a time (a g20 sim holds several GB; T1 world bosses LESSONS 7.4 #9) -------------------------
if [[ "$IS_MECH" -eq 1 && "$MECH_GROUP" -ge 15 && "${DPSSIM_BIG_GROUP_PARALLEL:-0}" != 1 ]]; then
    BIG_LOCK="$REPO_ROOT/modules/mod-dpssim/reports/.big-group.lock"
    mkdir -p "$(dirname "$BIG_LOCK")"
    exec 9> "$BIG_LOCK"
    if ! flock -n 9; then
        echo "A group of ${MECH_GROUP} runs one at a time: waiting for the other big-group sim ($BIG_LOCK)..." >&2
        flock 9
    fi
fi

# --- realm flag guard: an image without the Main.cpp DpsSim gate sets VERSION_MISMATCH (1) on the live realm -------
AUTH_DB=""
for kv in "${DB_ENV[@]}"; do
    if [[ "$kv" == AC_LOGIN_DATABASE_INFO=* ]]; then AUTH_DB="${kv##*;}"; fi
done
REALM_ID="$(sed -nE 's/^[[:space:]]*RealmID[[:space:]]*=[[:space:]]*([0-9]+).*/\1/p' env/dist/etc/worldserver.conf \
    2>/dev/null | tail -1)"
REALM_ID="${REALM_ID:-1}"
REALM_FLAG_BEFORE=""
if [[ "$AUTH_DB" =~ ^[A-Za-z0-9_]+$ ]]; then
    REALM_FLAG_BEFORE="$(db_sql -e "SELECT flag FROM \`${AUTH_DB}\`.realmlist WHERE id = ${REALM_ID}" \
        2>/dev/null || true)"
fi
restore_realm_flag() {
    if ! [[ "$REALM_FLAG_BEFORE" =~ ^[0-9]+$ ]] || (( REALM_FLAG_BEFORE & 1 )); then return 0; fi
    local now
    now="$(db_sql -e "SELECT flag FROM \`${AUTH_DB}\`.realmlist WHERE id = ${REALM_ID}" 2>/dev/null || true)"
    if [[ "$now" =~ ^[0-9]+$ ]] && (( now & 1 )); then
        db_sql -e "UPDATE \`${AUTH_DB}\`.realmlist SET flag = flag & ~1 WHERE id = ${REALM_ID}" \
            && echo "realm flag: the run set VERSION_MISMATCH on realm ${REALM_ID} (flag ${now}); cleared it." >&2 \
            || echo "warning: couldn't clear the realm flag: UPDATE ${AUTH_DB}.realmlist SET flag = flag & ~1 WHERE" \
                "id = ${REALM_ID};" >&2
    fi
}

# --- build a scratch etc/ + logs/ dir for this one run ------------------------------------
SCRATCH="$(mktemp -d -t dpssim-run.XXXXXX)"
cleanup() {
    rm -rf "$SCRATCH"
    # Always drop the throwaway characters schema, whether the run succeeded, failed or was interrupted.
    if [[ "$SIM_CHARS_DB" == acore_characters_sim_* ]]; then
        db_sql -e "DROP DATABASE IF EXISTS \`${SIM_CHARS_DB}\`" || echo "warning: couldn't drop '$SIM_CHARS_DB'" >&2
    fi
    restore_realm_flag
}
trap cleanup EXIT
trap 'exit 130' INT TERM
mkdir -p "$SCRATCH/logs"
cp -r env/dist/etc/. "$SCRATCH/etc/"

# Boot this throwaway worldserver in sim-daemon mode - never a connectable realm (no socket
# listeners at all in this mode), so it's safe to run alongside the real ac-worldserver.
printf '\nDpsSim.Enabled = 1\n' >> "$SCRATCH/etc/worldserver.conf"
# DPSSIM_WORLD_EXTRA_CONF: extra worldserver.conf lines for this run only (printf %b), e.g. a core key under test
# ("WeaponScaling.ApPotencyReferenceItemLevel = 60"). Never DpsSim.* keys (those go through DPSSIM_EXTRA_CONF).
if [[ -n "${DPSSIM_WORLD_EXTRA_CONF:-}" ]]; then printf '%b\n' "$DPSSIM_WORLD_EXTRA_CONF" >> "$SCRATCH/etc/worldserver.conf"; fi

# SimBot::Create() needs a real, working PlayerbotAI - flip this on for the sim run regardless
# of the live deployment's own playerbots.conf (confirmed 2026-09-12: the live server currently
# runs with Playerbots.Enabled = 0, which makes SimBot::Create() fail outright). Only affects
# this throwaway scratch copy, never the real env/dist/etc/modules/playerbots.conf.
set_playerbots_key() {
    local key="$1" value="$2" conf="$SCRATCH/etc/modules/playerbots.conf"
    if grep -q "^Playerbots\.${key}\b" "$conf"; then
        sed -i "s/^Playerbots\.${key}\b.*/Playerbots.${key} = ${value}/" "$conf"
    else
        printf '\nPlayerbots.%s = %s\n' "$key" "$value" >> "$conf"
    fi
}
set_playerbots_key Enabled 1

# The pre-pull buff phase (SimProfile.h's PrePullBuffMs) runs the bot out of combat, alone, on an overworld map,
# where the live BotActiveAlone (10%) parks it in minimal mode most of the time: only relevance >= 100 triggers,
# so no aura, self-buff or pet summon. Every bot always active for the sim, regardless of the live settings.
set_playerbots_key BotActiveAlone 100
set_playerbots_key botActiveAloneSmartScale 0
# Defensive pets only: an aggressive pet would pick the dummy during the buff phase and pull the bot into combat.
set_playerbots_key DefaultPetStance 1

# DPSSIM_BOT_LOG=1: Engine::LogAction writes only for a bot in a group with a client master unless LogInGroupOnly is
# 0. The live worldserver.conf already sends the "playerbots" logger at DEBUG to Playerbots.log (copied out below).
if [[ "${DPSSIM_BOT_LOG:-0}" == 1 ]]; then
    set_playerbots_key LogInGroupOnly 0
fi

# mod-ollama-chat off for the sim: its bot chatter would make paid LLM API calls. (Its tables must still exist in
# acore_characters: the module loads its personality templates at startup even when disabled, and aborts without
# them.) Only the scratch copy changes.
if [[ -f "$SCRATCH/etc/modules/mod_ollama_chat.conf" ]]; then
    if grep -q '^OllamaChat\.Enable\b' "$SCRATCH/etc/modules/mod_ollama_chat.conf"; then
        sed -i 's/^OllamaChat\.Enable\b.*/OllamaChat.Enable = 0/' "$SCRATCH/etc/modules/mod_ollama_chat.conf"
    else
        printf '\nOllamaChat.Enable = 0\n' >> "$SCRATCH/etc/modules/mod_ollama_chat.conf"
    fi
fi

# mod-dungeon-clear off for the sim: it registers its bot values on the first world tick, which a sim (run from
# OnDpsSimRun, before the world loop) never reaches, so its OnPlayerEnterCombat hook dereferences a missing value and
# segfaults on the actor's first engage. Only the scratch copy changes.
if [[ -f "$SCRATCH/etc/modules/mod_dungeon_clear.conf" ]]; then
    if grep -q '^DungeonClear\.Enable\b' "$SCRATCH/etc/modules/mod_dungeon_clear.conf"; then
        sed -i 's/^DungeonClear\.Enable\b.*/DungeonClear.Enable = 0/' "$SCRATCH/etc/modules/mod_dungeon_clear.conf"
    else
        printf '\nDungeonClear.Enable = 0\n' >> "$SCRATCH/etc/modules/mod_dungeon_clear.conf"
    fi
fi

# mod-boss-mechanics for a mechanics run: the module and its bot glue on, the open-world gate on (the sim group fights
# in the open world), fallibility and debug as asked. The scratch file is created when the live config has none (the
# module then reads its .dist defaults plus these keys). Only the scratch copy changes.
set_conf_key() {
    local conf="$1" key="$2" value="$3"
    touch "$conf"
    if grep -q "^${key//./\\.}\b" "$conf"; then
        sed -i "s/^${key//./\\.}\b.*/${key} = ${value}/" "$conf"
    else
        printf '\n%s = %s\n' "$key" "$value" >> "$conf"
    fi
}
if [[ "$IS_MECH" -eq 1 ]]; then
    BM_CONF="$SCRATCH/etc/modules/mod_boss_mechanics.conf"
    set_conf_key "$BM_CONF" BossMechanics.Enable 1
    set_conf_key "$BM_CONF" BossMechanics.Bots.Enable 1
    set_conf_key "$BM_CONF" BossMechanics.Bots.OpenWorldTestScope 1
    set_conf_key "$BM_CONF" BossMechanics.Bots.Fallibility.Enable "$MECH_FALLIBILITY"
    set_conf_key "$BM_CONF" BossMechanics.Bots.Debug "${MECHSIM_DEBUG:-0}"
fi

REPORT_CONTAINER_PATH="/azerothcore/env/dist/logs/${PROFILE_NAME}.report.json"
cat > "$SCRATCH/etc/modules/dpssim.conf" <<EOF
DpsSim.Enabled = 1
DpsSim.RunPlayerbot = 1
DpsSim.Profile = ${PROFILE_CONTAINER_PATH}
DpsSim.DurationSeconds = ${DURATION_SECONDS}
DpsSim.PlayerbotLevel = ${LEVEL}
DpsSim.PlayerbotRace = ${RACE}
DpsSim.StepMs = ${STEP_MS}
DpsSim.TargetCount = ${TARGETS}
DpsSim.TargetRank = ${TARGET_RANK}
DpsSim.TargetSpreadYards = 3
DpsSim.Iterations = ${ITERATIONS}
DpsSim.ReportPath = ${REPORT_CONTAINER_PATH}
EOF
if [[ -n "$HEAL_CONF" ]]; then printf '%s' "$HEAL_CONF" >> "$SCRATCH/etc/modules/dpssim.conf"; fi
if [[ -n "$TANK_CONF" ]]; then printf '%s' "$TANK_CONF" >> "$SCRATCH/etc/modules/dpssim.conf"; fi
if [[ -n "$MECH_CONF" ]]; then printf '%s' "$MECH_CONF" >> "$SCRATCH/etc/modules/dpssim.conf"; fi
if [[ -n "$EXTRA_DPS_CONF" ]]; then printf '%s' "$EXTRA_DPS_CONF" >> "$SCRATCH/etc/modules/dpssim.conf"; fi
if [[ -n "${DPSSIM_EXTRA_CONF:-}" ]]; then printf '%b\n' "$DPSSIM_EXTRA_CONF" >> "$SCRATCH/etc/modules/dpssim.conf"; fi

REPORTS_DIR="$REPO_ROOT/modules/mod-dpssim/reports"
mkdir -p "$REPORTS_DIR"
BATCH_TS="$(date +%Y%m%d-%H%M%S)"
# Multi-target batches carry the count in their file names ("<Profile>.T5.<ts>..."); T1 keeps the old names.
BATCH_NAME="${PROFILE_NAME}"
if [[ "$TARGETS" -gt 1 ]]; then BATCH_NAME="${PROFILE_NAME}.T${TARGETS}"; fi
# Heal batches carry the group and the scenario tag ("<Profile>.party.pin50.<ts>...")
if [[ "$IS_HEAL" -eq 1 ]]; then BATCH_NAME="${PROFILE_NAME}.${BATCH_SCENARIO}"; fi
# Tank batches carry the scenario and the dummy count ("<Profile>.tank-survive.5t.<ts>..."), plus "x<hash>" when
# TANKSIM_HIT / TANKSIM_PACK_HIT / TANKSIM_SWING_MS override the profile ("<Profile>.tank-survive.5t.x1a2b3c.<ts>...")
if [[ "$IS_TANK" -eq 1 ]]; then BATCH_NAME="${PROFILE_NAME}.tank-${TANK_SCENARIO}.${TARGETS}t${TANK_TAG:+.$TANK_TAG}"; fi
# Mechanics batches carry the program tag and the group size ("<Profile>.mech-rot.g5...", ".mech-base.g5" for the
# baseline), plus ".f1" with fallibility on
if [[ "$IS_MECH" -eq 1 ]]; then
    BATCH_NAME="${PROFILE_NAME}.mech-${MECH_TAG}.g${MECH_GROUP}"
    if [[ "$MECH_FALLIBILITY" -eq 1 ]]; then BATCH_NAME+=".f1"; fi
fi
# The pet family, the buff set and the disabled spells ("<Profile>.T3.pet-cat.full_raid.no24604.<ts>..."; none of them
# for a self_only run with the profile's pet, so those names are unchanged)
BATCH_NAME+="${EXTRA_NAME}"
# DPSSIM_BATCH_TAG keeps parallel runs of one profile apart (the timestamp below has a 1 s resolution)
if [[ -n "$BATCH_TAG" ]]; then BATCH_NAME+=".${BATCH_TAG}"; fi

if [[ "$IS_MECH" -eq 1 ]]; then
    echo "Running mechanics profile '${PROFILE_NAME}' (${ITERATIONS} iteration(s), in one container)" \
        "for ${DURATION_SECONDS}s (sim time) each at level ${LEVEL}, ${STEP_MS}ms step, group of ${MECH_GROUP}," \
        "programs ${MECH_TAG}, fallibility ${MECH_FALLIBILITY}..." >&2
elif [[ "$IS_HEAL" -eq 1 ]]; then
    echo "Running heal profile '${PROFILE_NAME}' (${ITERATIONS} iteration(s), in one container)" \
        "for ${DURATION_SECONDS}s (sim time) each at level ${LEVEL}, race ${RACE}, ${STEP_MS}ms step," \
        "group ${HEAL_GROUP}, scenario ${HEAL_TAG}${DRAIN_SEG:+.$DRAIN_SEG}," \
        "infinite mana $([[ "$HEAL_INF" -eq 1 ]] && echo on || echo off)..." >&2
elif [[ "$IS_TANK" -eq 1 ]]; then
    echo "Running tank profile '${PROFILE_NAME}' (${ITERATIONS} iteration(s), in one container)" \
        "for ${DURATION_SECONDS}s (sim time) each at level ${LEVEL}, race ${RACE}, ${STEP_MS}ms step," \
        "scenario ${TANK_SCENARIO}, ${TARGETS} dummy(ies), rank ${TARGET_RANK}..." >&2
else
    echo "Running '${PROFILE_NAME}' (${ITERATIONS} iteration(s), in one container) for ${DURATION_SECONDS}s" \
        "(sim time) each at level ${LEVEL}, race ${RACE}, ${STEP_MS}ms step," \
        "${TARGETS} target(s), rank ${TARGET_RANK}..." >&2
fi

# --- throwaway characters DB ----------------------------------------------------------------------------------------
# Structure of every live base table (CREATE TABLE ... LIKE keeps columns, keys and defaults), then the rows of only
# the static / bookkeeping tables the worldserver and its modules read at startup:
#   updates, updates_include   the DB updater's applied-migration records (an empty `updates` would make the sim try
#                              to re-apply every characters migration)
#   worldstates, active_arena_season, mail_server_template*   core startup loads
#   mod_ollama_chat_personality_templates   mod-ollama-chat aborts at startup without them, even when disabled
#   playerbots_*_names         name pools playerbots loads at startup
# Everything player-owned (characters, items, pets, mail, ...) stays empty. If a new module's startup load of
# another table aborts a sim boot, add that table here.
CHARS_COPY_DATA_TABLES=(updates updates_include worldstates active_arena_season mail_server_template
    mail_server_template_conditions mail_server_template_items mod_ollama_chat_personality_templates
    playerbots_names playerbots_guild_names playerbots_arena_team_names)

echo "Creating throwaway characters DB ${SIM_CHARS_DB}..." >&2
LIVE_TABLES="$(db_sql -e "SELECT table_name FROM information_schema.tables WHERE table_schema = '${LIVE_CHARS_DB}'
    AND table_type = 'BASE TABLE' ORDER BY table_name")"
SIM_DB_SCRIPT="$SCRATCH/create-sim-db.sql"
{
    echo "DROP DATABASE IF EXISTS \`${SIM_CHARS_DB}\`;"
    echo "CREATE DATABASE \`${SIM_CHARS_DB}\` DEFAULT CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci;"
    while read -r t; do
        echo "CREATE TABLE \`${SIM_CHARS_DB}\`.\`${t}\` LIKE \`${LIVE_CHARS_DB}\`.\`${t}\`;"
    done <<< "$LIVE_TABLES"
    for t in "${CHARS_COPY_DATA_TABLES[@]}"; do
        # A module that isn't installed has no table to copy; skip it rather than fail the run.
        if grep -qx "$t" <<< "$LIVE_TABLES"; then
            echo "INSERT INTO \`${SIM_CHARS_DB}\`.\`${t}\` SELECT * FROM \`${LIVE_CHARS_DB}\`.\`${t}\`;"
        fi
    done
} > "$SIM_DB_SCRIPT"
db_sql < "$SIM_DB_SCRIPT"
# DPSSIM_CHARS_EXTRA_SQL: space-separated SQL files (e.g. a branch's new pending_db_characters tables, which the live
# schema the clone copies does not have yet) applied to the throwaway characters DB only, after the clone.
for extra in ${DPSSIM_CHARS_EXTRA_SQL:-}; do
    [[ -f "$extra" ]] || die "DPSSIM_CHARS_EXTRA_SQL: no such file: $extra"
    echo "Applying ${extra} to ${SIM_CHARS_DB}..." >&2
    { echo "USE \`${SIM_CHARS_DB}\`;"; cat "$extra"; } | db_sql
done

RUN_LOG="$SCRATCH/run.log"
set +e
docker run --rm --network "$NETWORK" \
    -v "$SCRATCH/etc:/azerothcore/env/dist/etc:ro" \
    -v "$CLIENT_DATA_VOLUME:/azerothcore/env/dist/data:ro" \
    -v "$SCRATCH/logs:/azerothcore/env/dist/logs" \
    -v "$REPO_ROOT/modules:/azerothcore/modules:ro" \
    -e AC_DATA_DIR="/azerothcore/env/dist/data" \
    -e AC_LOGS_DIR="/azerothcore/env/dist/logs" \
    "${DB_ENV_ARGS[@]}" \
    "$IMAGE" \
    > "$RUN_LOG" 2>&1
STATUS=$?
set -e
# DPSSIM_KEEP_LOG=1 keeps the container's log next to the reports (the scratch dir is deleted on exit) - for
# debugging a run, e.g. the Engine's opening actions.
if [[ "${DPSSIM_KEEP_LOG:-0}" == 1 || "$IS_KILL" -eq 1 ]]; then
    cp "$RUN_LOG" "$REPORTS_DIR/${BATCH_NAME}.${BATCH_TS}.run.log"
    echo "kept run log: $REPORTS_DIR/${BATCH_NAME}.${BATCH_TS}.run.log" >&2
fi
if [[ "${DPSSIM_BOT_LOG:-0}" == 1 ]]; then
    if [[ -f "$SCRATCH/logs/Playerbots.log" ]]; then
        cp "$SCRATCH/logs/Playerbots.log" "$REPORTS_DIR/${BATCH_NAME}.${BATCH_TS}.playerbots.log"
        echo "kept bot action log: $REPORTS_DIR/${BATCH_NAME}.${BATCH_TS}.playerbots.log" >&2
    else
        echo "warning: DPSSIM_BOT_LOG=1 but the run wrote no Playerbots.log (check Appender.Playerbots)" >&2
    fi
fi

if [[ $STATUS -ne 0 ]]; then
    echo "error: sim run failed - last 40 lines of container output:" >&2
    tail -40 "$RUN_LOG" >&2
    exit 1
fi
# A heal run's per-iteration summary lines (the JSON reports carry the same numbers)
if [[ "$IS_HEAL" -eq 1 ]]; then
    { grep -E "heal mode - group|heal iteration [0-9]+/[0-9]+ - |healer DIED" "$RUN_LOG" || true; } \
        | sed -E 's/^.*mod-dpssim: *//' >&2
fi

# A tank run's per-iteration summary lines (the JSON reports carry the same numbers)
if [[ "$IS_TANK" -eq 1 ]]; then
    { grep -E "tank mode - scenario|tank iteration [0-9]+/[0-9]+ \(|tank batch complete|actor DIED" "$RUN_LOG" \
        || true; } | sed -E 's/^.*mod-dpssim: *//' >&2
fi

# A mechanics run's group, per-iteration and per-member summary lines (the JSON reports carry the same numbers)
if [[ "$IS_MECH" -eq 1 ]]; then
    MECH_LINES="mechanics mode - |mechanics iteration [0-9]+/[0-9]+ - |member [0-9]+ \(.*DPS|program '.*' did not"
    MECH_LINES+="|KILL mode - |kill pull [0-9]+ (start|end)|kill outcome=|kill run error"
    MECH_LINES+="|world-bosses [a-z]+ (pull|kill|evade) "
    { grep -E "$MECH_LINES" "$RUN_LOG" || true; } | sed -E 's/^.*mod-dpssim: *//' >&2
fi

# Collect every iteration's report out of the scratch dir before the EXIT trap removes it, renaming
# into $REPORTS_DIR under the same external naming convention (aggregate_reports.py, apps/
# sim-reports) already expects - nothing downstream of this needs to know the container ran N
# samples internally instead of N separate containers. DpsSim.Iterations = 1 has SimDaemon write
# the bare "<profile>.report.json" (see IterationReportPath()'s doc comment, DpsSim.cpp) - anything
# higher writes "<profile>.report.iterN.json" per sample instead, addressed by exact name (not a
# glob+sort) so "iter10" can never sort before "iter2".
ITERATION_PATHS=()
if [[ "$ITERATIONS" -gt 1 ]]; then
    for ((i = 1; i <= ITERATIONS; i++)); do
        SRC="$SCRATCH/logs/${PROFILE_NAME}.report.iter${i}.json"
        if [[ ! -f "$SRC" ]]; then
            echo "error: expected iteration ${i}/${ITERATIONS}'s report at '$SRC' but it's missing -" \
                "last 40 lines of container output:" >&2
            tail -40 "$RUN_LOG" >&2
            exit 1
        fi
        DEST="$REPORTS_DIR/${BATCH_NAME}.${BATCH_TS}.iter${i}.report.json"
        cp "$SRC" "$DEST"
        ITERATION_PATHS+=("$DEST")
    done
else
    SRC="$SCRATCH/logs/${PROFILE_NAME}.report.json"
    if [[ ! -f "$SRC" ]]; then
        echo "error: sim run produced no report - last 40 lines of container output:" >&2
        tail -40 "$RUN_LOG" >&2
        exit 1
    fi
    DEST="$REPORTS_DIR/${BATCH_NAME}.${BATCH_TS}.report.json"
    cp "$SRC" "$DEST"
    ITERATION_PATHS+=("$DEST")
fi

if [[ "$ITERATIONS" -gt 1 ]]; then
    FINAL_PATH="$REPORTS_DIR/${BATCH_NAME}.${BATCH_TS}.report.json"
    python3 "$REPO_ROOT/modules/mod-dpssim/tools/aggregate_reports.py" "$FINAL_PATH" "${ITERATION_PATHS[@]}" >&2
else
    FINAL_PATH="${ITERATION_PATHS[0]}"
fi

# A kill run's summary: the report plus the boss's mechanic lines of the run log (tools/kill_report.py)
if [[ "$IS_KILL" -eq 1 ]]; then
    KILL_ARGS=(--log "$REPORTS_DIR/${BATCH_NAME}.${BATCH_TS}.run.log"
        --out "$REPORTS_DIR/${BATCH_NAME}.${BATCH_TS}.kill")
    if [[ -n "${KILLSIM_SPEC_DPS:-}" ]]; then KILL_ARGS+=(--spec-dps "$KILLSIM_SPEC_DPS"); fi
    python3 -I "$REPO_ROOT/modules/mod-dpssim/tools/kill_report.py" "$FINAL_PATH" "${KILL_ARGS[@]}" >&2 \
        || echo "warning: kill_report.py failed; the JSON report and the run log are kept" >&2
fi

# Bake this run straight into SimProfileReport.html - single spec, no comparison slot, no
# "load report" click needed, just open the file.
HTML_PATH="$REPORTS_DIR/SimProfileReport.html"
# Heal pages are baked to their own file, so a heal run never overwrites the last DPS page
if [[ "$IS_HEAL" -eq 1 ]]; then HTML_PATH="$REPORTS_DIR/HealProfileReport.html"; fi
# ... and so are tank pages
if [[ "$IS_TANK" -eq 1 ]]; then HTML_PATH="$REPORTS_DIR/TankProfileReport.html"; fi
# ... and so are mechanics pages
if [[ "$IS_MECH" -eq 1 ]]; then HTML_PATH="$REPORTS_DIR/MechanicsProfileReport.html"; fi
if [[ "${DPSSIM_NO_HTML:-0}" == 1 ]]; then
    echo "$FINAL_PATH"
    exit 0
fi
python3 "$REPO_ROOT/modules/mod-dpssim/tools/build_report_html.py" "$HTML_PATH" \
    "$PROFILE_NAME" "$FINAL_PATH" >&2

echo "$FINAL_PATH"
echo "$HTML_PATH"
