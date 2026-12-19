/*
 * mod-dungeon-bosses, T1 world bosses W1: Azuregos (6109, map 1, Azshara), ScriptName boss_azuregos_rework (HANDOFF
 * section 3.7.1; SPEC docs/dungeons/world-bosses-t1-rework.md "## Azuregos", Build spec AZ1-AZ14, rulings 13-25). The
 * world boss frame (WorldBossKit::OpenWorldBossAI) owns the count, the leash at the pull point, the lockout (Mark of
 * Frost, AZ13), the scope, the loot and the respawn; this file runs his fight. Every number is AzuregosLogic.h's.
 *
 *   AZ1  Arcane Vacuum   every 30 s from 30 s: a 2 s bar and the stock yell; every fighting player within 50 yd lands
 *                        3 to 8 yd from him on the ground rule (no threat change); Ascendant Magic +1
 *   AZ2  Frost Breath    } one answer 0.5 s after the landing, never the same twice running: a 3 s bar, a raid emote
 *   AZ3  Flame Nova      } and the school's glow; a registry Frontal (120 / 30, tank exempt: the tank takes his own
 *   AZ4  Implosion       } hit, doubled by Brittle), a Circle 15 or a Donut 10-50 at 50% (x Ascendant Magic)
 *   AZ5  Manastorm       10 and 22 s after each Vacuum: 1 per 10 stalkers on fighting players' spots, a 2 s marker,
 *                        then 20 s at 8 yd: 10% and 4% of maximum mana a second (a persistent Zone the stalker owns);
 *                        a storm live past the next landing sits 18 yd or more from his center (design batch 6 A)
 *   AZ6  Stolen Mana     the meter (stacks on him): 1 per storm per 3 s, 1 per player inside per second
 *   AZ7  Backlash        at 4 per player: a 3 s bar, 30% to everyone fighting him, then Reflection 10 s; never in an
 *                        Arcane Blast window nor with Reflection reaching one (design batch 5 A)
 *   AZ8  Chill           Frost: 8 s after the answer lands, 1 per 5 (tanks too), Magic, a growing slow; undispelled at
 *                        10 s: frozen 2 s and 25%
 *   AZ9  Living Bomb     Fire: 8 and 18 s after the answer lands, 1 per 10, never the current tank: RunOut 10 yd, 6 s
 *   AZ10 Arcane Blast    Arcane: from the answer's landing to the next Vacuum, 2 s casts on the tank (40%), the only
 *                        kickable cast; each landed one gives Arcane Charge (+25%, 60 s); kicked: the next 1 s later
 *   AZ11 Ascendant Magic +5% damage per Vacuum, no cap (a stack aura on him: his melee and Cleave; the script's own
 *                        percents multiply by it, since the custom hits ignore caster modifiers)
 *   AZ12 Brittle         Frost Breath leaves it on the tank it hits (90 s); the double tops out at 75% of maximum
 *                        health (design batch 4 A); the bots swap at one stack
 *   AZ14 Cleave          stock 19983 every 7 s
 *
 * The kick lockout (section 7 #8 A, section 3.2.10): every bar and the Blast are cast with TRIGGERED_IGNORE_GCD, a
 * flag inside TRIGGERED_FULL_MASK, so Spell::IsTriggered() is true and Spell::CheckCast skips
 * SpellHistory::IsSchoolLocked (Spell::CheckCast); the cast time and the bar stay (TRIGGERED_CAST_DIRECTLY is not set,
 * Spell.cpp:3696, :3789; CAST_FLAG_PENDING only for a 0 ms cast, :4916), and Spell::EffectInterruptCast has no
 * triggered check (SpellEffects.cpp:4063-4075), so the Blast stays kickable. The bars have InterruptFlags 0.
 *
 * `.wbtest mech azuregos <vacuum|frost|fire|arcane|storms|chill|bomb|blast|backlash>` fires one mechanic now;
 * `.wbtest state` prints the clock, the cycle, the meter and the handles.
 *
 * Mirrored stock code (AGENTS.md credit rule): the gossip pull (close the menu, turn hostile, attack the chooser) is
 * src/server/scripts/Kalimdor/boss_azuregos.cpp boss_azuregos::OnGossipSelect (git blame -w: 520f0c6a50 Nefertumm,
 * e8e94a0a6 Yehonal), rewritten as an AI gossip hook. Nothing else is mirrored.
 */

#include "AzuregosLogic.h"
#include "BossMechanics.h"
#include "CellImpl.h"
#include "Chat.h"
#include "Creature.h"
#include "CreatureScript.h"
#include "DungeonKit.h"
#include "GridNotifiers.h"
#include "GridNotifiersImpl.h"
#include "Map.h"
#include "MechanicDescriptor.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "Random.h"
#include "ScriptedCreature.h"
#include "ScriptedGossip.h"
#include "SpellAuraEffects.h"
#include "Spell.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "SpellScript.h"
#include "SpellScriptLoader.h"
#include "StringFormat.h"
#include "TemporarySummon.h"
#include "ThreatManager.h"
#include "WorldBossKit.h"
#include "WorldBossesDrillTags.h"
#include "WorldBossesRework.h"
#include "WorldBossesTestCommand.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <list>
#include <memory>
#include <string>
#include <vector>

using namespace Acore::ChatCommands;
using namespace WorldBossesRework;
using namespace WorldBossesAzuregos;
using BossMechanics::MechanicHandle;
using BossMechanics::MechanicRef;

// The live tags are the drill's (U10: one table both sides read).
static_assert(TAG_FROST_BREATH == BossMechanics::Drill::kWbTagFrostBreath, "drill tag AZ2");
static_assert(TAG_FLAME_NOVA == BossMechanics::Drill::kWbTagFlameNova, "drill tag AZ3");
static_assert(TAG_IMPLOSION == BossMechanics::Drill::kWbTagImplosion, "drill tag AZ4");
static_assert(TAG_MANASTORM == BossMechanics::Drill::kWbTagManastorm, "drill tag AZ5");
static_assert(TAG_LIVING_BOMB == BossMechanics::Drill::kWbTagLivingBomb, "drill tag AZ9");

namespace
{
    // Stock gossip (creature_template.gossip_menu_id): "Turn hostile", option 0.
    uint32 constexpr kGossipMenu = 15000;
    uint32 constexpr kGossipOptionFight = 0;

    uint32 constexpr kNever = std::numeric_limits<uint32>::max();
    // Section 3.2.10: the flag the bars and the Blast are cast with (see the file comment).
    TriggerCastFlags constexpr kBarCastFlags = TRIGGERED_IGNORE_GCD;

    Milliseconds Ms(uint32 ms)
    {
        return Milliseconds(ms);
    }

    void LogAz(char const* mechanic, std::string const& detail = {})
    {
        DungeonKit::LogMechanic(kLogDungeon, kAzuregos.key, mechanic, detail);
    }

    std::string Until(uint32 at, uint32 now)
    {
        if (at == kNever)
            return "-";
        return at > now ? std::to_string((at - now) / 1000) + "s" : std::string("now");
    }

    WorldBossKit::BossSpec AzuregosSpec()
    {
        WorldBossKit::BossSpec spec;
        spec.info = &kAzuregos;
        spec.lockoutMark = SPELL_MARK_OF_FROST;
        spec.lockoutEffect = SPELL_AURA_OF_FROST;
        // The distinct loot list (reference_loot_template; items/world_bosses_t1_loot.py).
        spec.lootListRef = 1700900;
        return spec;
    }

    // What a registry callback hands the update (RB-19: never register inside a resolve callback; capture guids only).
    enum class ResolveKind : uint8
    {
        Answer,         // the answer landed: `hits` are the units its shape hit
        Bomb,           // a Living Bomb burst: `carrier`, and `hits` the bystanders
    };

    struct ResolveEvent
    {
        ResolveKind kind = ResolveKind::Answer;
        uint32 fight = 0;
        ObjectGuid carrier;
        std::vector<ObjectGuid> hits;
    };

    using ResolveQueue = std::vector<ResolveEvent>;

    // The storms (AZ5): a stalker owns each zone (rule 28) and casts the effect-27 ground when its marker ends.
    struct Storm
    {
        ObjectGuid stalker;
        MechanicHandle zone;
        uint32 liveAt = 0;          // the marker ends, the ticks start
        uint32 endAt = 0;
        bool looked = false;
        uint32 insideSeconds = 0;   // fighting players inside, summed per second (SIM-K's failure count)
    };

    struct Bomb
    {
        ObjectGuid carrier;
        MechanicHandle run;
        uint32 burstAt = 0;
    };

    // Everything one fight owns (RB-1: reset as one value in OnPull and OnFightEnd; nothing is saved, RB-2).
    struct FightState
    {
        uint32 clock = 0;
        uint32 vacuumAt = Tune::kFirstVacuumMs;     // the next Vacuum is due
        uint32 vacuums = 0;                         // Ascendant Magic's stacks
        bool gathering = false;                     // from a Vacuum's bar to its answer's landing
        Cycle cycle;                                // the current cycle's times (from the last Vacuum)
        uint32 landingAt = kNever;
        uint32 answerAt = kNever;
        uint32 resolveAt = kNever;
        std::optional<Answer> pendingAnswer;        // picked, its bar not yet cast (a refused bar retries it)
        std::optional<Answer> attunement;           // the glow on him until the next Vacuum
        MechanicHandle answerZone;
        float breathHitPct = 0.f;                   // the tank hit's percent while its synchronous cast runs
        bool breathCapped = false;                  // a Brittle double: capped at 75% of maximum health
        float breathConePct = 0.f;                  // what the cone already dealt the target (the raid double)

        std::array<uint32, 2> stormAt{ { kNever, kNever } };
        uint32 chillAt = kNever;
        std::array<uint32, 2> bombAt{ { kNever, kNever } };

        // AZ10
        bool blastWindow = false;
        uint32 blastAt = kNever;
        bool blastCasting = false;
        bool blastStopByUs = false;
        uint32 charges = 0;
        uint32 chargesUntil = 0;

        // AZ6 / AZ7
        StolenMana meter;
        bool backlashPending = false;
        uint32 backlashRetryAt = 0;
        uint32 backlashHitAt = kNever;

        uint32 barUntil = 0;                        // one of his bars is up until then
        uint32 cleaveAt = Tune::kCleaveEveryMs;
        uint32 killYellAt = 0;

        std::vector<Storm> storms;
        std::vector<Bomb> bombs;

        // Counts for the kill line and `.wbtest state` (SIM-K reads the per-mechanic lines).
        uint32 answers = 0;
        uint32 answerHits = 0;
        uint32 backlashes = 0;
        uint32 blastsStarted = 0;
        uint32 blastsLanded = 0;
        uint32 blastsStopped = 0;
        uint32 blastsFailed = 0;                    // ended with neither hook (R-1 AZ m1)
        uint32 chillsFrozen = 0;
        uint32 chillsCleared = 0;
        uint32 bombsBurst = 0;
        uint32 bombBystanders = 0;
        uint32 stormSeconds = 0;
    };

    // The fight's player auras, stripped near the pull point at its end (never a zone sweep).
    std::vector<uint32> const kPlayerAuras{ SPELL_FROST_BREATH_SLOW, SPELL_BRITTLE, SPELL_CHILL, SPELL_CHILL_FREEZE,
        SPELL_BOMB_FUSE };
    // His own auras of the fight.
    std::vector<uint32> const kOwnAuras{ SPELL_GLOW_FROST, SPELL_GLOW_FIRE, SPELL_GLOW_ARCANE, SPELL_STOLEN_MANA,
        SPELL_REFLECTION, SPELL_ARCANE_CHARGE, SPELL_ASCENDANT_MAGIC };
}

struct boss_azuregos_rework : public WorldBossKit::OpenWorldBossAI
{
    explicit boss_azuregos_rework(Creature* creature)
        : OpenWorldBossAI(creature, AzuregosSpec()), _queue(std::make_shared<ResolveQueue>())
    {
    }

    static boss_azuregos_rework* Of(Unit* unit)
    {
        Creature* c = unit ? unit->ToCreature() : nullptr;
        if (!c || c->GetEntry() != NPC_AZUREGOS || !c->IsAIEnabled)
            return nullptr;
        return dynamic_cast<boss_azuregos_rework*>(c->AI());
    }

    void sGossipSelect(Player* player, uint32 menuId, uint32 gossipListId) override
    {
        if (!player || menuId != kGossipMenu || gossipListId != kGossipOptionFight)
            return;
        CloseGossipMenuFor(player);
        PullNow(player);
    }

    void KilledUnit(Unit* victim) override
    {
        if (!victim || !victim->IsPlayer() || !InFight())
            return;
        if (_f.killYellAt && _f.clock < _f.killYellAt)
            return;
        Talk(SAY_KILL);
        _f.killYellAt = _f.clock + Tune::kKillYellCooldownMs;
    }

    // ---- the Blast's two ends (AZ10) ----
    void OnSpellCast(SpellInfo const* spell) override
    {
        if (!spell || spell->Id != SPELL_ARCANE_BLAST || !_f.blastCasting)
            return;
        // The hit launched before this hook (Spell::_cast), so the new charge raises the next Blast, not this one.
        _f.blastCasting = false;
        ++_f.blastsLanded;
        ++_f.charges;
        _f.chargesUntil = _f.clock + Tune::kChargeMs;
        if (Aura* charge = SetStacks(me, SPELL_ARCANE_CHARGE, _f.charges))
            charge->RefreshDuration();
        LogAz("blast", Acore::StringFormat("landed n={} charges={} pct={:.1f}", _f.blastsStarted, _f.charges,
            BlastPct(_f.charges - 1, _f.vacuums)));
        _f.blastAt = _f.clock + Tune::kBlastGapAfterLandMs;
    }

    void OnSpellFailed(SpellInfo const* spell) override
    {
        if (!spell || spell->Id != SPELL_ARCANE_BLAST || !_f.blastCasting)
            return;
        _f.blastCasting = false;
        if (_f.blastStopByUs)
            return;
        // Rule 14: a kicked Blast ends what it started (nothing: its hit never launched); the next 1 s later, with the
        // trigger flag that skips the school lockout (section 3.2.10).
        ++_f.blastsStopped;
        LogAz("blast", Acore::StringFormat("kicked n={} charges={}", _f.blastsStarted, _f.charges));
        _f.blastAt = _f.clock + Tune::kBlastRestartMs;
        if (_f.blastWindow)
            Mechanic::NoteNextCastIn(me, SPELL_ARCANE_BLAST, Ms(Tune::kBlastRestartMs));
    }

    // The percent a script hit of his deals (spell_azuregos_percent_hit), read at its launch.
    float HitPctFor(uint32 spellId) const
    {
        switch (spellId)
        {
            case SPELL_ARCANE_BLAST:
                return BlastPct(_f.charges, _f.vacuums);
            case SPELL_BACKLASH_HIT:
                return Scaled(Tune::kBacklashPct, _f.vacuums);
            case SPELL_CHILL_FREEZE:
                return Scaled(Tune::kChillFreezePct, _f.vacuums);
            case SPELL_BOMB_CARRIER:
                return Scaled(Tune::kBombCarrierPct, _f.vacuums);
            case SPELL_FROST_BREATH_TANK:
                return _f.breathHitPct;
            default:
                return 0.f;
        }
    }

    // Design batch 4 A: a Brittle double never takes `target` past 75% of its maximum health with this breath (the
    // cone's own hit counted as dealt in full). `flat` is the uncapped damage.
    uint32 CapHit(uint32 spellId, Unit const* target, uint32 flat) const
    {
        if (spellId != SPELL_FROST_BREATH_TANK || !_f.breathCapped || !target)
            return flat;
        float const dealt = _f.breathConePct > 0.f ? float(DungeonKit::RefFlatOn(me, target, _f.breathConePct)) : 0.f;
        return std::min(flat, uint32(BrittleCapDamage(float(target->GetMaxHealth()), dealt)));
    }

    // AZ8: Chill ran out on `target` (spell_azuregos_chill): frozen 2 s and 25%. A dispel only logs it cleared.
    void ChillEnded(Unit* target, bool expired)
    {
        if (!InFight() || !target)
            return;
        if (!expired)
        {
            ++_f.chillsCleared;
            LogAz("chill", Acore::StringFormat("cleared player={}", target->GetName()));
            return;
        }
        if (!WorldBossKit::InFight(me, target))
            return;
        ++_f.chillsFrozen;
        me->CastSpell(target, SPELL_CHILL_FREEZE, true);
        LogAz("chill", Acore::StringFormat("frozen player={} pct={:.1f}", target->GetName(),
            Scaled(Tune::kChillFreezePct, _f.vacuums)));
    }

    // ---- `.wbtest mech azuregos <mechanic>` ----
    bool TestVacuum()
    {
        if (!InFight())
            return false;
        _f.vacuumAt = _f.clock;
        return true;
    }

    bool TestAnswer(Answer a)
    {
        if (!InFight() || _f.gathering || Busy() || !_picker.Force(a))
            return false;
        _f.pendingAnswer = a;
        _f.answerAt = _f.clock;
        _f.gathering = true;
        return true;
    }

    bool TestStorms()
    {
        if (!InFight())
            return false;
        StormWave();
        return true;
    }

    bool TestChill()
    {
        if (!InFight())
            return false;
        CastChill();
        return true;
    }

    bool TestBomb()
    {
        if (!InFight())
            return false;
        CastBombs();
        return true;
    }

    bool TestBlast()
    {
        if (!InFight() || _f.gathering)
            return false;
        OpenBlastWindow();
        return true;
    }

    bool TestBacklash()
    {
        if (!InFight())
            return false;
        _f.meter.Fill(Count().Clamped());
        _f.backlashPending = true;
        return true;
    }

    void PrintTestState(ChatHandler* handler) const override
    {
        uint32 const now = _f.clock;
        handler->PSendSysMessage("azuregos: clock {}s, vacuums {} (x{:.2f}), next vacuum {}, gathering {}, "
            "attunement {}", now / 1000, _f.vacuums, AscendantFactor(_f.vacuums), Until(_f.vacuumAt, now),
            _f.gathering ? 1 : 0, _f.attunement ? AnswerName(*_f.attunement) : "none");
        handler->PSendSysMessage("azuregos: landing {}, answer {}, resolve {}, storms {}/{}, chill {}, bombs {}/{}",
            Until(_f.landingAt, now), Until(_f.answerAt, now), Until(_f.resolveAt, now), Until(_f.stormAt[0], now),
            Until(_f.stormAt[1], now), Until(_f.chillAt, now), Until(_f.bombAt[0], now), Until(_f.bombAt[1], now));
        handler->PSendSysMessage("azuregos: stolen mana {} / {} (pending {}, hit {}), live storms {}, bombs {}",
            _f.meter.Mana(), BacklashThreshold(Count().Clamped()), _f.backlashPending ? 1 : 0,
            Until(_f.backlashHitAt, now), _f.storms.size(), _f.bombs.size());
        handler->PSendSysMessage("azuregos: blast window {} next {} casting {}, charges {} ({}), started {} landed {} "
            "kicked {} failed {}", _f.blastWindow ? 1 : 0, Until(_f.blastAt, now), _f.blastCasting ? 1 : 0,
            _f.charges, Until(_f.chargesUntil, now), _f.blastsStarted, _f.blastsLanded, _f.blastsStopped,
            _f.blastsFailed);
        handler->PSendSysMessage("azuregos: answers {} (hits {}), backlashes {}, chills frozen {} cleared {}, bombs {} "
            "(bystanders {}), storm seconds {}", _f.answers, _f.answerHits, _f.backlashes, _f.chillsFrozen,
            _f.chillsCleared, _f.bombsBurst, _f.bombBystanders, _f.stormSeconds);
    }

protected:
    void OnReset() override
    {
        me->RestoreFaction();
        me->SetNpcFlag(UNIT_NPC_FLAG_GOSSIP);
    }

    void PullTarget(Player* who) override
    {
        TurnHostile();
        AttackStart(who);
    }

    // A damage pull turns him hostile too (section 7 #27 A); the gossip is gone while he fights.
    void OnPull(Unit* /*who*/) override
    {
        TurnHostile();
        _f = FightState{};
        _picker.Reset();
        _queue->clear();
        ++_fightSerial;
        Talk(SAY_AGGRO);

        BossMechanics::Descriptor d;
        // AZ10: the interrupt list; the overload hold reads the 3 s cadence (a 2 s cast and the 1 s restart).
        d.interrupts.emplace_back(NPC_AZUREGOS, SPELL_ARCANE_BLAST, Tune::kBlastKickPriority,
            Ms(Tune::kBlastCastMs + Tune::kBlastRestartMs));
        // AZ8: the expected Magic dispel, urgent with 4 s left.
        d.dispels.emplace_back(SPELL_CHILL, Tune::kChillDispelPriority, false, Ms(Tune::kChillDispelDeadlineMs));
        // AZ12: the tanks trade at one Brittle stack (L27).
        d.tauntSwaps.emplace_back(NPC_AZUREGOS, SPELL_BRITTLE, 1);
        // AZ7: no magic damage on him while Reflection is up.
        d.holds.push_back(BossMechanics::HoldEntry::Damage(NPC_AZUREGOS, SPELL_REFLECTION));
        Mechanic::Describe(me, std::move(d));

        LogAz("plan", Acore::StringFormat("first_vacuum={}s every={}s threshold={}", Tune::kFirstVacuumMs / 1000,
            Tune::kVacuumEveryMs / 1000, BacklashThreshold(Count().Clamped())));
    }

    void OnFightEnd(WorldBossKit::FightEnd /*why*/) override
    {
        StopBlast();
        for (Storm const& s : _f.storms)
            if (Creature* stalker = me->GetMap()->GetCreature(s.stalker))
                Mechanic::Cancel(stalker, s.zone);
        for (Bomb const& b : _f.bombs)
            Mechanic::Cancel(me, b.run);
        if (_f.answerZone)
            Mechanic::Cancel(me, _f.answerZone);
        for (uint32 spell : kOwnAuras)
            me->RemoveAurasDueToSpell(spell);
        WorldBossKit::StripPlayerAuras(me, PullAnchor(), Tune::kStripRadiusYd, kPlayerAuras);
        LogAz("end", Acore::StringFormat("vacuums={} answers={} backlashes={} blasts={}/{}/{} chills={}/{} bombs={} "
            "storm_seconds={} blasts_failed={}", _f.vacuums, _f.answers, _f.backlashes, _f.blastsStarted,
            _f.blastsLanded, _f.blastsStopped, _f.chillsFrozen, _f.chillsCleared, _f.bombsBurst, _f.stormSeconds,
            _f.blastsFailed));
        _f = FightState{};
        _picker.Reset();
        _queue->clear();
        ++_fightSerial;
    }

    std::string DeathDetail() const override
    {
        return Acore::StringFormat(" vacuums={} backlashes={} blasts_landed={} blasts_kicked={} ascendant={:.2f}",
            _f.vacuums, _f.backlashes, _f.blastsLanded, _f.blastsStopped, AscendantFactor(_f.vacuums));
    }

    void OnBeat() override
    {
        FeedMeter();
        // Rule 23: every scripted count is reasserted each second.
        SetStacks(me, SPELL_ASCENDANT_MAGIC, _f.vacuums);
        if (_f.charges && _f.clock >= _f.chargesUntil)
        {
            LogAz("blast", Acore::StringFormat("charges_expired charges={}", _f.charges));
            _f.charges = 0;
        }
        SetStacks(me, SPELL_ARCANE_CHARGE, _f.charges);
        SetStacks(me, SPELL_STOLEN_MANA, _f.meter.Shown());
        if (!_f.backlashPending && _f.backlashHitAt == kNever && _f.meter.Full(Count().Clamped()))
        {
            _f.backlashPending = true;
            LogAz("stolen-mana", Acore::StringFormat("full meter={} threshold={}", _f.meter.Mana(),
                BacklashThreshold(Count().Clamped())));
        }
    }

    void UpdateFight(uint32 diff) override
    {
        _f.clock += diff;
        uint32 const now = _f.clock;

        DrainQueue();

        // AZ1: the Vacuum waits for a bar of his (a Backlash) to finish; a Blast is stopped for it.
        if (now >= _f.vacuumAt && now >= _f.barUntil && !_f.gathering)
            StartVacuum(now);
        if (now >= _f.landingAt)
            Landing(now);
        if (now >= _f.answerAt)
            StartAnswer(now);
        if (now >= _f.resolveAt)
            AnswerLanded();

        for (uint32& at : _f.stormAt)
            if (now >= at)
            {
                at = kNever;
                StormWave();
            }
        if (now >= _f.chillAt)
        {
            _f.chillAt = kNever;
            CastChill();
        }
        for (uint32& at : _f.bombAt)
            if (now >= at)
            {
                at = kNever;
                CastBombs();
            }
        UpdateStorms(now);
        UpdateBombs(now);

        // R-1 AZ m1: a Blast that ended with neither hook (the tank died, released or logged out mid-cast: the spell
        // finishes without Unit::InterruptSpell, so OnSpellFailed never runs) frees the window here.
        if (_f.blastCasting)
        {
            Spell const* blast = me->FindCurrentSpellBySpellId(SPELL_ARCANE_BLAST);
            if (!blast || blast->getState() == SPELL_STATE_FINISHED)
                BlastFailed(now);
        }

        // AZ7: never into a Vacuum, never in an Arcane Blast window, and Reflection gone before the next window could
        // open (design batch 5 A: Reflection never bounces a Blast kick).
        bool const arcaneNext = !_f.attunement || *_f.attunement != Answer::Arcane;
        bool const backlashReady = _f.backlashPending && !_f.gathering
            && BacklashFits(now, _f.vacuumAt, _f.blastWindow, arcaneNext);
        if (backlashReady && !Busy() && now >= _f.backlashRetryAt)
            StartBacklash(now);
        if (now >= _f.backlashHitAt)
            BacklashHit();

        // AZ10: a Blast yields only to a Backlash that can start now.
        if (_f.blastWindow && !_f.blastCasting && now >= _f.blastAt && !Busy() && !backlashReady)
            NextBlast(now);

        // AZ14
        if (now >= _f.cleaveAt)
        {
            if (Busy())
                _f.cleaveAt = now + Tune::kRetryMs;
            else
            {
                DoCastVictim(SPELL_CLEAVE);
                _f.cleaveAt = now + Tune::kCleaveEveryMs;
            }
        }

        DoMeleeAttackIfReady();
    }

private:
    void TurnHostile()
    {
        if (me->GetFaction() != FACTION_ENEMY)
            me->SetFaction(FACTION_ENEMY);
        me->RemoveNpcFlag(UNIT_NPC_FLAG_GOSSIP);
    }

    bool Busy() const
    {
        return _f.clock < _f.barUntil || _f.blastCasting || me->HasUnitState(UNIT_STATE_CASTING);
    }

    // A 3 s or 2 s bar (InterruptFlags 0; section 3.2.10's flag). Rule 14: the caller retries a refusal 1 s later.
    bool Bar(uint32 spell, uint32 barMs)
    {
        SpellCastResult const result = me->CastSpell(me, spell, kBarCastFlags);
        if (result != SPELL_CAST_OK)
        {
            LogAz("bar", Acore::StringFormat("refused spell={} result={} retry={}ms", spell, uint32(result),
                Tune::kRetryMs));
            return false;
        }
        _f.barUntil = _f.clock + barMs;
        return true;
    }

    // Sets `spell`'s stacks (his own aura on `target`) to n; 0 removes it. Rule 23.
    Aura* SetStacks(Unit* target, uint32 spell, uint32 n)
    {
        if (!n)
        {
            target->RemoveAurasDueToSpell(spell, me->GetGUID());
            return nullptr;
        }
        uint8 const stacks = uint8(std::min<uint32>(n, Tune::kMaxShownStacks));
        Aura* aura = target->GetAura(spell, me->GetGUID());
        if (!aura)
            aura = me->AddAura(spell, target);
        if (aura && aura->GetStackAmount() != stacks)
            aura->SetStackAmount(stacks);
        return aura;
    }

    // HANDOFF section 3.10 (R-1 AZ m4): a shipped ground disc, a passive stalker wearing the disc display at the
    // radius's scale (rule 3: display and scale in one call) for `ms`. Look only; the registry marker draws the shape.
    void Disc(Position const& at, uint32 display, float radiusYd, uint32 ms)
    {
        if (Creature* disc = me->SummonCreature(NPC_MANASTORM, at, TEMPSUMMON_TIMED_DESPAWN, ms))
            disc->SetDisplayId(display, DiscScale(radiusYd));
    }

    // ---- AZ1 the Vacuum ----
    void StartVacuum(uint32 now)
    {
        StopBlast();
        if (!Bar(SPELL_VACUUM_BAR, Tune::kVacuumBarMs))
        {
            _f.vacuumAt = now + Tune::kRetryMs;
            return;
        }
        Talk(SAY_VACUUM);
        ++_f.vacuums;
        SetStacks(me, SPELL_ASCENDANT_MAGIC, _f.vacuums);
        for (uint32 glow : kGlows)
            me->RemoveAurasDueToSpell(glow);
        _f.attunement.reset();
        _f.gathering = true;
        _f.cycle = CycleFrom(now);
        _f.landingAt = _f.cycle.landingAt;
        _f.stormAt = _f.cycle.stormAt;
        _f.chillAt = kNever;
        _f.bombAt = { { kNever, kNever } };
        _f.vacuumAt = NextBeat(_f.vacuumAt, now, Tune::kVacuumEveryMs);
        _f.cycle.nextVacuumAt = _f.vacuumAt;
        LogAz("vacuum", Acore::StringFormat("n={} ascendant={:.2f} next={}s", _f.vacuums, AscendantFactor(_f.vacuums),
            (_f.vacuumAt - now) / 1000));
    }

    void Landing(uint32 now)
    {
        _f.landingAt = kNever;
        std::list<Player*> players;
        // The check and the grid search add both combat reaches (about 68 yd for him): the center filter below keeps
        // the 50 yd of the registry shapes (R-1 AZ N1).
        Acore::AnyPlayerInObjectRangeCheck check(me, Tune::kVacuumRadiusYd, true);
        Acore::PlayerListSearcher<Acore::AnyPlayerInObjectRangeCheck> searcher(me, players, check);
        Cell::VisitObjects(me, searcher, Tune::kVacuumRadiusYd);

        float const cx = me->GetPositionX();
        float const cy = me->GetPositionY();
        float const cz = me->GetPositionZ();
        // Design batch 6 A: nobody lands in a live storm (one gone within the slack is ignored).
        std::vector<Point2> storms;
        for (Storm const& s : _f.storms)
            if (s.endAt > now + Tune::kStormLandingSlackMs)
                if (Creature* stalker = me->GetMap()->GetCreature(s.stalker))
                    storms.push_back({ stalker->GetPositionX(), stalker->GetPositionY() });
        WorldBossKit::GroundRule const rule;
        auto floor = [this, &rule](float x, float y, float refZ)
        {
            return WorldBossKit::FloorAt(me, x, y, refZ, rule.maxDz + 2.f);
        };
        // WS0 open issue 7: no path check per player; the storm check only.
        auto reach = [&storms](float x, float y, float) { return ClearOfStorms(x, y, storms); };
        auto rng = [] { return float(rand_norm()); };

        uint32 moved = 0;
        uint32 fallbacks = 0;
        for (Player* p : players)
        {
            // Rule 27: only players fighting him move; never a GM, a ghost or a passer-by.
            if (p->IsGameMaster() || !WorldBossKit::InFight(me, p)
                || !InVacuumReach(me->GetExactDist2d(p), p->GetPositionZ() - cz))
                continue;
            std::optional<WorldBossKit::GroundSpot> const spot = WorldBossKit::PickAnnulusSpot(cx, cy, cz,
                Tune::kRingMinYd, Tune::kRingMaxYd, floor, reach, rng, Tune::kRingTries, rule);
            Position dest;
            if (spot)
                dest.Relocate(spot->x, spot->y, spot->z);
            else
            {
                // No cell passed: the ring's middle on the player's own bearing, or the first of the 45 degree steps
                // from it that is clear of the storms, on that cell's floor (the ground rule is not asked again).
                ++fallbacks;
                float const angle = me->GetAbsoluteAngle(p);
                float const r = (Tune::kRingMinYd + Tune::kRingMaxYd) / 2.f;
                float bearing = angle;
                for (uint32 i = 0; i < rule.bearings; ++i)
                {
                    float const b = WorldBossKit::BearingAt(angle, i, rule.stepRad);
                    if (ClearOfStorms(cx + r * std::cos(b), cy + r * std::sin(b), storms))
                    {
                        bearing = b;
                        break;
                    }
                }
                dest = WorldBossKit::FloorPosition(me, cx + r * std::cos(bearing), cy + r * std::sin(bearing), cz);
            }
            dest.SetOrientation(dest.GetAbsoluteAngle(cx, cy));
            p->NearTeleportTo(dest.GetPositionX(), dest.GetPositionY(), dest.GetPositionZ(), dest.GetOrientation());
            p->CastSpell(p, SPELL_VACUUM_LANDING, true);
            ++moved;
        }
        _f.answerAt = now + Tune::kAnswerDelayMs;
        LogAz("vacuum", Acore::StringFormat("landing moved={} storms={} fallbacks={}", moved, storms.size(),
            fallbacks));
    }

    // ---- AZ2-AZ4 the answer ----
    void StartAnswer(uint32 now)
    {
        Answer const a = _f.pendingAnswer ? *_f.pendingAnswer
            : _picker.Next([](uint32 n) { return urand(0, n - 1); });
        _f.pendingAnswer = a;
        AnswerLook const look = LookOf(a);
        if (!Bar(look.bar, Tune::kAnswerBarMs))
        {
            _f.answerAt = now + Tune::kRetryMs;
            return;
        }
        _f.pendingAnswer.reset();
        _f.answerAt = kNever;
        _f.attunement = a;
        for (uint32 glow : kGlows)
            if (glow != look.glow)
                me->RemoveAurasDueToSpell(glow);
        me->AddAura(look.glow, me);
        Talk(look.emote);
        ++_f.answers;

        float const pct = Scaled(Tune::kAnswerPct, _f.vacuums);
        std::weak_ptr<ResolveQueue> queue = _queue;
        uint32 const serial = _fightSerial;
        auto onResolve = [queue, serial](BossMechanics::ResolveResult const& r)
        {
            if (std::shared_ptr<ResolveQueue> q = queue.lock())
                q->push_back({ ResolveKind::Answer, serial, ObjectGuid::Empty, r.hits });
        };
        Milliseconds const warn = Ms(Tune::kAnswerBarMs);
        switch (a)
        {
            case Answer::Frost:
                // The tank is exempt from the cone and takes his own hit (AnswerResolved), doubled by Brittle.
                _f.answerZone = Mechanic::Cone(me, me, Tune::kBreathAngleDeg, Tune::kBreathLengthYd, warn,
                    BossMechanics::TankExempt::Yes).Damage(pct).School(SPELL_SCHOOL_FROST)
                    .Spell(SPELL_FROST_BREATH_HIT).Rider(SPELL_FROST_BREATH_SLOW).Tag(TAG_FROST_BREATH)
                    .Color(BossMechanics::Color::Blue).OnResolve(onResolve);
                break;
            case Answer::Fire:
                _f.answerZone = Mechanic::Circle(me, me, Tune::kNovaRadiusYd, warn).Damage(pct).TankDamage(pct)
                    .School(SPELL_SCHOOL_FIRE).Spell(SPELL_FLAME_NOVA_HIT).Tag(TAG_FLAME_NOVA)
                    .Color(BossMechanics::Color::Red).OnResolve(onResolve);
                Disc(*me, Tune::kDiscFireDisplay, Tune::kNovaRadiusYd, Tune::kAnswerBarMs);
                break;
            case Answer::Arcane:
                _f.answerZone = Mechanic::Donut(me, me, Tune::kImplosionInnerYd, Tune::kImplosionOuterYd, warn)
                    .Damage(pct).TankDamage(pct).School(SPELL_SCHOOL_ARCANE).Spell(SPELL_IMPLOSION_HIT)
                    .Tag(TAG_IMPLOSION).Color(BossMechanics::Color::Purple).OnResolve(onResolve);
                Disc(*me, Tune::kDiscArcaneDisplay, Tune::kImplosionInnerYd, Tune::kAnswerBarMs);
                break;
        }
        _f.resolveAt = now + Tune::kAnswerBarMs;
        LogAz("answer", Acore::StringFormat("kind={} n={} pct={:.1f}", AnswerName(a), _f.answers, pct));
    }

    // The answer's bar ended: the attunement's timers start from here (SPEC: "8 sec after the answer").
    void AnswerLanded()
    {
        uint32 const now = _f.clock;
        _f.resolveAt = kNever;
        _f.gathering = false;
        if (!_f.attunement)
            return;
        switch (*_f.attunement)
        {
            case Answer::Frost:
                _f.chillAt = now + Tune::kChillAfterAnswerMs;
                break;
            case Answer::Fire:
                for (std::size_t i = 0; i < _f.bombAt.size(); ++i)
                    _f.bombAt[i] = now + Tune::kBombAfterAnswerMs[i];
                break;
            case Answer::Arcane:
                OpenBlastWindow();
                break;
        }
    }

    // The resolves' follow-ups: the answer's count and the Frost tank hit; the bombs' carrier hit.
    void DrainQueue()
    {
        if (_queue->empty())
            return;
        ResolveQueue events;
        events.swap(*_queue);
        for (ResolveEvent const& e : events)
        {
            if (e.fight != _fightSerial)
                continue;
            if (e.kind == ResolveKind::Answer)
                AnswerResolved(e);
            else
                BombResolved(e);
        }
    }

    void AnswerResolved(ResolveEvent const& e)
    {
        _f.answerZone = MechanicHandle{};
        _f.answerHits += uint32(e.hits.size());
        Answer const a = _f.attunement ? *_f.attunement : Answer::Frost;
        uint32 doubled = 0;
        if (a == Answer::Frost)
        {
            // AZ2 + AZ12: the tank's own hit (tank row), doubled on a Brittle bearer, then the slow and Brittle.
            if (Unit* tank = me->GetVictim())
            {
                bool const brittle = tank->HasAura(SPELL_BRITTLE);
                _f.breathHitPct = FrostBreathTankPct(brittle, _f.vacuums);
                _f.breathCapped = brittle;
                _f.breathConePct = 0.f;
                me->CastSpell(tank, SPELL_FROST_BREATH_TANK, true);
                me->AddAura(SPELL_FROST_BREATH_SLOW, tank);
                me->AddAura(SPELL_BRITTLE, tank);
                LogAz("frost-breath", Acore::StringFormat("tank={} brittle={} pct={:.1f}", tank->GetName(),
                    brittle ? 1 : 0, _f.breathHitPct));
            }
            // A Brittle player the cone caught takes the rest of the double (Brittle doubles Frost Breath on the
            // bearer, design batch 4 A: 75% of maximum health in all, the cone's hit included).
            _f.breathHitPct = BrittleExtraPct(_f.vacuums);
            _f.breathCapped = true;
            _f.breathConePct = Scaled(Tune::kAnswerPct, _f.vacuums);
            if (_f.breathHitPct > 0.f)
                for (ObjectGuid const& guid : e.hits)
                    if (Player* p = ObjectAccessor::GetPlayer(*me, guid))
                        if (p->IsAlive() && p->HasAura(SPELL_BRITTLE) && WorldBossKit::InFight(me, p))
                        {
                            me->CastSpell(p, SPELL_FROST_BREATH_TANK, true);
                            ++doubled;
                        }
            _f.breathHitPct = 0.f;
            _f.breathCapped = false;
            _f.breathConePct = 0.f;
        }
        LogAz("answer", Acore::StringFormat("resolve kind={} hits={} brittle_doubled={}", AnswerName(a), e.hits.size(),
            doubled));
    }

    // ---- AZ5 Manastorm and AZ6 the meter ----
    void StormWave()
    {
        uint32 const count = Targets(Tune::kStormPerK);
        DungeonKit::PickRule rule;
        rule.nonTank = false;       // section 7 #27 A: any player
        std::vector<Player*> const picks = DungeonKit::PickPlayers(me, rule, count);
        float const pct = Scaled(Tune::kStormTickPct, _f.vacuums);
        // Design batch 6 A: a storm still live after the next landing stays off the landing ring and the Implosion's
        // safe center (pushed out along his bearing to the player).
        bool const keepOut = StormOutlivesLanding(_f.clock, _f.vacuumAt);
        Point2 const center{ me->GetPositionX(), me->GetPositionY() };
        uint32 placed = 0;
        uint32 pushed = 0;
        for (Player* p : picks)
        {
            Point2 spot{ p->GetPositionX(), p->GetPositionY() };
            if (keepOut)
            {
                Point2 const out = KeepOut(center, spot, Tune::kStormKeepOutYd, me->GetAbsoluteAngle(p));
                if (out.x != spot.x || out.y != spot.y)
                    ++pushed;
                spot = out;
            }
            Position const at = WorldBossKit::FloorPosition(me, spot.x, spot.y, p->GetPositionZ());
            TempSummon* stalker = me->SummonCreature(NPC_MANASTORM, at, TEMPSUMMON_TIMED_DESPAWN,
                Tune::kStormMarkerMs + Tune::kStormLifeMs + Tune::kStormStalkerSlackMs);
            if (!stalker)
                continue;
            Disc(at, Tune::kDiscFrostDisplay, Tune::kStormRadiusYd, Tune::kStormMarkerMs + Tune::kStormLifeMs);
            ObjectGuid const boss = me->GetGUID();
            MechanicHandle const zone = Mechanic::Circle(stalker, at, Tune::kStormRadiusYd, Ms(Tune::kStormMarkerMs))
                .Persistent(Ms(Tune::kStormLifeMs), Ms(Tune::kStormTickMs)).Damage(pct).TankDamage(pct)
                .School(SPELL_SCHOOL_FROST).Spell(SPELL_MANASTORM_TICK).Tag(TAG_MANASTORM)
                .Color(BossMechanics::Color::Teal).NoCross().OnHit([boss](Unit* hit)
                {
                    // AZ5: 4% of maximum mana a tick, players fighting him only (rule 27).
                    Player* player = hit ? hit->ToPlayer() : nullptr;
                    Creature* azuregos = player ? player->GetMap()->GetCreature(boss) : nullptr;
                    if (!azuregos || !WorldBossKit::InFight(azuregos, player))
                        return;
                    if (uint32 const maxMana = player->GetMaxPower(POWER_MANA))
                        player->ModifyPower(POWER_MANA, -int32(maxMana * Tune::kStormManaPct / 100));
                });
            _f.storms.push_back({ stalker->GetGUID(), zone, _f.clock + Tune::kStormMarkerMs,
                _f.clock + Tune::kStormMarkerMs + Tune::kStormLifeMs, false, 0 });
            ++placed;
        }
        LogAz("storm", Acore::StringFormat("wave count={} placed={} pct={:.1f} kept_out={}", count, placed, pct,
            pushed));
    }

    void UpdateStorms(uint32 now)
    {
        for (auto it = _f.storms.begin(); it != _f.storms.end();)
        {
            Creature* stalker = me->GetMap()->GetCreature(it->stalker);
            if (!it->looked && now >= it->liveAt)
            {
                it->looked = true;
                if (stalker)
                    stalker->CastSpell(stalker, SPELL_MANASTORM_LOOK, true);
            }
            if (now >= it->endAt || !stalker)
            {
                _f.stormSeconds += it->insideSeconds;
                LogAz("storm", Acore::StringFormat("end inside_seconds={}", it->insideSeconds));
                it = _f.storms.erase(it);
                continue;
            }
            ++it;
        }
    }

    // The 1 s feed (AZ6): each live storm, and each fighting player inside one.
    void FeedMeter()
    {
        uint32 live = 0;
        uint32 inside = 0;
        for (Storm& s : _f.storms)
        {
            if (_f.clock < s.liveAt || _f.clock >= s.endAt)
                continue;
            Creature* stalker = me->GetMap()->GetCreature(s.stalker);
            if (!stalker)
                continue;
            ++live;
            uint32 in = 0;
            for (ThreatReference const* ref : me->GetThreatMgr().GetUnsortedThreatList())
            {
                Unit const* u = ref->GetVictim();
                if (!u || !u->IsPlayer() || !u->IsAlive())
                    continue;
                if (u->GetExactDist2d(stalker) <= Tune::kStormRadiusYd
                    && std::fabs(u->GetPositionZ() - stalker->GetPositionZ()) <= Tune::kStormZBandYd)
                    ++in;
            }
            s.insideSeconds += in;
            inside += in;
        }
        _f.meter.Feed(live, inside);
    }

    // ---- AZ7 Backlash, then Reflection ----
    void StartBacklash(uint32 now)
    {
        if (!Bar(SPELL_BACKLASH_BAR, Tune::kBacklashBarMs))
        {
            _f.backlashRetryAt = now + Tune::kRetryMs;     // rule 14: still pending, tried again 1 s later
            return;
        }
        _f.backlashPending = false;
        _f.backlashHitAt = now + Tune::kBacklashBarMs;
        Talk(EMOTE_BACKLASH);
        LogAz("backlash", Acore::StringFormat("cast meter={} threshold={}", _f.meter.Mana(),
            BacklashThreshold(Count().Clamped())));
    }

    void BacklashHit()
    {
        _f.backlashHitAt = kNever;
        ++_f.backlashes;
        std::vector<Unit*> targets;
        for (ThreatReference const* ref : me->GetThreatMgr().GetUnsortedThreatList())
            if (Unit* u = ref->GetVictim())
                if (u->IsPlayer() && WorldBossKit::InFight(me, u))
                    targets.push_back(u);
        for (Unit* u : targets)
            me->CastSpell(u, SPELL_BACKLASH_HIT, true);
        me->AddAura(SPELL_REFLECTION, me);
        uint32 const emptied = _f.meter.Mana();
        _f.meter.Empty();
        SetStacks(me, SPELL_STOLEN_MANA, 0);
        LogAz("backlash", Acore::StringFormat("hit n={} players={} pct={:.1f} emptied={} reflection={}s",
            _f.backlashes, targets.size(), Scaled(Tune::kBacklashPct, _f.vacuums), emptied,
            Tune::kReflectionMs / 1000));
    }

    // ---- AZ8 Chill ----
    void CastChill()
    {
        uint32 const count = Targets(Tune::kChillPerK);
        DungeonKit::PickRule rule;
        rule.nonTank = false;       // ruling 25: the tanks are in the pool
        for (ThreatReference const* ref : me->GetThreatMgr().GetUnsortedThreatList())
            if (Unit const* u = ref->GetVictim())
                if (u->HasAura(SPELL_CHILL))
                    rule.exclude.push_back(u->GetGUID().GetRawValue());
        std::string names;
        for (Player* p : DungeonKit::PickPlayers(me, rule, count))
            if (me->AddAura(SPELL_CHILL, p))
                names += (names.empty() ? "" : ",") + p->GetName();
        LogAz("chill", Acore::StringFormat("cast count={} targets={}", count, names));
    }

    // ---- AZ9 Living Bomb ----
    void CastBombs()
    {
        uint32 const count = Targets(Tune::kBombPerK);
        DungeonKit::PickRule rule;
        rule.nonTank = true;        // ruling 25: never the current tank (RB-22: the melee stay on him)
        rule.tankIfAlone = false;
        for (Bomb const& b : _f.bombs)
            rule.exclude.push_back(b.carrier.GetRawValue());
        float const pct = Scaled(Tune::kBombBystanderPct, _f.vacuums);
        std::weak_ptr<ResolveQueue> queue = _queue;
        uint32 const serial = _fightSerial;
        std::string names;
        for (Player* carrier : DungeonKit::PickPlayers(me, rule, count))
        {
            me->AddAura(SPELL_BOMB_FUSE, carrier);
            ObjectGuid const guid = carrier->GetGUID();
            MechanicHandle const run = Mechanic::RunOut(me, carrier, Tune::kBombRadiusYd, Ms(Tune::kBombFuseMs))
                .Damage(pct).TankDamage(pct).School(SPELL_SCHOOL_FIRE).Spell(SPELL_BOMB_BURST).Weakened()
                .Tag(TAG_LIVING_BOMB).Color(BossMechanics::Color::Red)
                .OnResolve([queue, serial, guid](BossMechanics::ResolveResult const& r)
                {
                    if (std::shared_ptr<ResolveQueue> q = queue.lock())
                        q->push_back({ ResolveKind::Bomb, serial, guid, r.hits });
                });
            _f.bombs.push_back({ guid, run, _f.clock + Tune::kBombFuseMs });
            names += (names.empty() ? "" : ",") + carrier->GetName();
        }
        LogAz("bomb", Acore::StringFormat("cast count={} carriers={}", count, names));
    }

    void BombResolved(ResolveEvent const& e)
    {
        ++_f.bombsBurst;
        _f.bombBystanders += uint32(e.hits.size());
        Player* carrier = ObjectAccessor::GetPlayer(*me, e.carrier);
        if (carrier && carrier->IsAlive() && WorldBossKit::InFight(me, carrier))
            me->CastSpell(carrier, SPELL_BOMB_CARRIER, true);
        LogAz("bomb", Acore::StringFormat("burst carrier={} bystanders={}", carrier ? carrier->GetName() : "?",
            e.hits.size()));
    }

    // The fuse's end: the fuse look comes off (the RunOut dealt the bystanders' hits).
    void UpdateBombs(uint32 now)
    {
        for (auto it = _f.bombs.begin(); it != _f.bombs.end();)
        {
            if (now < it->burstAt)
            {
                ++it;
                continue;
            }
            if (Player* carrier = ObjectAccessor::GetPlayer(*me, it->carrier))
                carrier->RemoveAurasDueToSpell(SPELL_BOMB_FUSE, me->GetGUID());
            it = _f.bombs.erase(it);
        }
    }

    // ---- AZ10 Arcane Blast ----
    void OpenBlastWindow()
    {
        _f.blastWindow = true;
        _f.blastAt = _f.clock;
        Mechanic::NoteNextCastIn(me, SPELL_ARCANE_BLAST, Ms(0));
        uint32 const left = _f.vacuumAt > _f.clock ? _f.vacuumAt - _f.clock : 0;
        LogAz("blast", Acore::StringFormat("window left={}s charges={}", left / 1000, _f.charges));
    }

    void NextBlast(uint32 now)
    {
        if (!BlastFits(now, _f.vacuumAt))
        {
            _f.blastWindow = false;
            _f.blastAt = kNever;
            return;
        }
        Unit* tank = me->GetVictim();
        if (!tank)
        {
            _f.blastAt = now + Tune::kRetryMs;
            return;
        }
        _f.blastCasting = true;
        _f.blastStopByUs = false;
        SpellCastResult const result = me->CastSpell(tank, SPELL_ARCANE_BLAST, kBarCastFlags);
        if (result != SPELL_CAST_OK)
        {
            _f.blastCasting = false;
            _f.blastAt = now + Tune::kRetryMs;
            LogAz("blast", Acore::StringFormat("refused result={}", uint32(result)));
            return;
        }
        ++_f.blastsStarted;
        _f.blastAt = kNever;
        LogAz("blast", Acore::StringFormat("start n={} tank={} charges={} pct={:.1f}", _f.blastsStarted,
            tank->GetName(), _f.charges, BlastPct(_f.charges, _f.vacuums)));
    }

    // R-1 AZ m1: a Blast that ended with neither OnSpellCast nor OnSpellFailed (no kick): the next as after a kick.
    void BlastFailed(uint32 now)
    {
        _f.blastCasting = false;
        ++_f.blastsFailed;
        LogAz("blast", Acore::StringFormat("failed n={} charges={}", _f.blastsStarted, _f.charges));
        if (!_f.blastWindow)
            return;
        _f.blastAt = now + Tune::kBlastRestartMs;
        Mechanic::NoteNextCastIn(me, SPELL_ARCANE_BLAST, Ms(Tune::kBlastRestartMs));
    }

    // The window closes (a Vacuum, the fight's end): a Blast in its bar is stopped, not counted as kicked.
    void StopBlast()
    {
        _f.blastWindow = false;
        _f.blastAt = kNever;
        if (_f.blastCasting)
        {
            _f.blastStopByUs = true;
            me->InterruptNonMeleeSpells(false);
            _f.blastCasting = false;
        }
        _f.blastStopByUs = false;
    }

    FightState _f;
    AnswerPicker _picker;
    std::shared_ptr<ResolveQueue> _queue;
    uint32 _fightSerial = 0;
};

// The percent hits of his own (Backlash, Chill's freeze, the bomb carrier, Arcane Blast, the Frost Breath tank hit and
// Brittle's double): the reference row (the tank row on the tank, RefFlatOn) times the boss's live percent, set at
// launch so the target's own reductions apply (rule 2); a Brittle double is capped at 75% of maximum health.
class spell_azuregos_percent_hit : public SpellScript
{
    PrepareSpellScript(spell_azuregos_percent_hit);

    void SetDamage(SpellEffIndex /*effIndex*/)
    {
        Unit* caster = GetCaster();
        Unit* target = GetHitUnit();
        boss_azuregos_rework* ai = boss_azuregos_rework::Of(caster);
        if (!caster || !target || !ai)
        {
            SetEffectValue(0);
            return;
        }
        uint32 const id = GetSpellInfo()->Id;
        SetEffectValue(int32(ai->CapHit(id, target, DungeonKit::RefFlatOn(caster, target, ai->HitPctFor(id)))));
    }

    void Register() override
    {
        OnEffectLaunchTarget += SpellEffectFn(spell_azuregos_percent_hit::SetDamage, EFFECT_0,
            SPELL_EFFECT_SCHOOL_DAMAGE);
    }
};

// AZ8 Chill: the slow grows each second (effect 1 ticks, effect 0 holds the slow; rule 23); running out undispelled
// freezes (the boss casts the freeze, rule 37: the expiry acts from this script); a dispel only logs.
class spell_azuregos_chill : public AuraScript
{
    PrepareAuraScript(spell_azuregos_chill);

    void Grow(AuraEffect const* /*aurEff*/)
    {
        int32 const elapsed = std::max(0, GetMaxDuration() - GetDuration());
        if (AuraEffect* slow = GetEffect(EFFECT_0))
        {
            int32 const amount = -int32(ChillSlowPct(uint32(elapsed)));
            if (slow->GetAmount() != amount)
                slow->ChangeAmount(amount);
        }
    }

    void Ended(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        boss_azuregos_rework* ai = boss_azuregos_rework::Of(GetCaster());
        if (!ai)
            return;
        AuraRemoveMode const why = GetTargetApplication()->GetRemoveMode();
        if (why == AURA_REMOVE_BY_EXPIRE)
            ai->ChillEnded(GetTarget(), true);
        else if (why == AURA_REMOVE_BY_ENEMY_SPELL)
            ai->ChillEnded(GetTarget(), false);
    }

    void Register() override
    {
        OnEffectPeriodic += AuraEffectPeriodicFn(spell_azuregos_chill::Grow, EFFECT_1, SPELL_AURA_PERIODIC_DUMMY);
        AfterEffectRemove += AuraEffectRemoveFn(spell_azuregos_chill::Ended, EFFECT_0, SPELL_AURA_MOD_DECREASE_SPEED,
            AURA_EFFECT_HANDLE_REAL);
    }
};

namespace
{
    boss_azuregos_rework* FindAzuregos(ChatHandler* handler)
    {
        WorldBossKit::OpenWorldBossAI* ai = WorldBossTest::FindBossAI(handler, NPC_AZUREGOS);
        return ai ? dynamic_cast<boss_azuregos_rework*>(ai) : nullptr;
    }

    template <class Fn>
    bool Mech(ChatHandler* handler, char const* what, Fn&& fn)
    {
        boss_azuregos_rework* ai = FindAzuregos(handler);
        if (!ai)
            return false;
        if (fn(ai))
            handler->PSendSysMessage("azuregos: {} now", what);
        else
            handler->PSendSysMessage("azuregos: {} refused (not in a fight, a Vacuum or a bar in progress, or the "
                "same answer twice running)", what);
        return true;
    }

    bool HandleVacuum(ChatHandler* handler)
    {
        return Mech(handler, "vacuum", [](boss_azuregos_rework* ai) { return ai->TestVacuum(); });
    }

    bool HandleFrost(ChatHandler* handler)
    {
        return Mech(handler, "frost", [](boss_azuregos_rework* ai) { return ai->TestAnswer(Answer::Frost); });
    }

    bool HandleFire(ChatHandler* handler)
    {
        return Mech(handler, "fire", [](boss_azuregos_rework* ai) { return ai->TestAnswer(Answer::Fire); });
    }

    bool HandleArcane(ChatHandler* handler)
    {
        return Mech(handler, "arcane", [](boss_azuregos_rework* ai) { return ai->TestAnswer(Answer::Arcane); });
    }

    bool HandleStorms(ChatHandler* handler)
    {
        return Mech(handler, "storms", [](boss_azuregos_rework* ai) { return ai->TestStorms(); });
    }

    bool HandleChill(ChatHandler* handler)
    {
        return Mech(handler, "chill", [](boss_azuregos_rework* ai) { return ai->TestChill(); });
    }

    bool HandleBomb(ChatHandler* handler)
    {
        return Mech(handler, "bomb", [](boss_azuregos_rework* ai) { return ai->TestBomb(); });
    }

    bool HandleBlast(ChatHandler* handler)
    {
        return Mech(handler, "blast", [](boss_azuregos_rework* ai) { return ai->TestBlast(); });
    }

    bool HandleBacklash(ChatHandler* handler)
    {
        return Mech(handler, "backlash", [](boss_azuregos_rework* ai) { return ai->TestBacklash(); });
    }

    ChatCommandTable const& AzuregosMechCommands()
    {
        static ChatCommandTable const commands =
        {
            { "vacuum",   HandleVacuum,   SEC_GAMEMASTER, Console::No },
            { "frost",    HandleFrost,    SEC_GAMEMASTER, Console::No },
            { "fire",     HandleFire,     SEC_GAMEMASTER, Console::No },
            { "arcane",   HandleArcane,   SEC_GAMEMASTER, Console::No },
            { "storms",   HandleStorms,   SEC_GAMEMASTER, Console::No },
            { "chill",    HandleChill,    SEC_GAMEMASTER, Console::No },
            { "bomb",     HandleBomb,     SEC_GAMEMASTER, Console::No },
            { "blast",    HandleBlast,    SEC_GAMEMASTER, Console::No },
            { "backlash", HandleBacklash, SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_boss_azuregos_rework()
{
    RegisterCreatureAI(boss_azuregos_rework);
    RegisterSpellScript(spell_azuregos_percent_hit);
    RegisterSpellScript(spell_azuregos_chill);
    WorldBossTest::RegisterMechanics(kAzuregos.key, AzuregosMechCommands());
}
