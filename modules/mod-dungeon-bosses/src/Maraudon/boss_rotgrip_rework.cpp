/*
 * mod-dungeon-bosses, Maraudon D6: Rotgrip (13596), slot SLOT_ROTGRIP (6), the old crocolisk in the shallows at the
 * head of Pristine Waters (guid 89002 moved by the S0 rev to kRotgripSpot, ruling 3; a 0.45 yd wade). Normal at 48
 * (250,000), heroic (350,000, H's heroic copy). Build spec docs/dungeons/maraudon-rework.md "Rotgrip" (S:1069-1236,
 * Build spec 1200-1236); handoff section 3.5 D6 digest, 3.6, 3.8, 3.11 (P1 BarLatch, P3 KillOrderBook, P5 PuddleField),
 * section 10 (#27 A: the taunt hold stays 6 s; the healer steers him). Bound by apps/dbc-tools
 * source/npcs/maraudon/rotgrip.py (S0's binding, his spells 222620-222632, the slick's look 302070 and the Young Rotjaw
 * 302071); numbers and rules in RotgripLogic.h; health MaraudonRework.h Health::kRotgrip.
 *
 *   Blood Scent   every 250 ms he fixates the fight player with the most Bleeding stacks (a tie keeps his target;
 *                 nobody bleeding: threat). A taunt (an ATTACK_ME effect or a MOD_TAUNT aura on him) holds him on the
 *                 taunter for 6 s whatever the stacks say. A turn to a new bloodiest player is the emote (line 1).
 *   Bleeding      the stack count is the script's (one map, reasserted on the aura every 1 s, rule 25): 1.5% (heroic
 *                 3%) of the reference row a stack every 3 s (a Nature script hit, rule 2); 10 at most on normal;
 *                 heroic none (255, the counter's ceiling, logged).
 *   Stitched Shut every 1 s a bleeding player above 90% health outside every slick loses a stack.
 *   Puncture      every 6 s on his target in reach (else again in 1 s, rule 15): a stack and a 4 yd Blood Slick under
 *                 it. Heroic: a Young Rotjaw comes out of the lake at that slick's edge.
 *   Blood Slick   the PuddleField (telegraph-only zones the bots leave, tag 1300) and a pool look on a helper; 30 s on
 *                 normal; heroic the whole fight, 1 yd wider every Thrash (a 25 yd ceiling, logged). Past 60 live the
 *                 oldest ends early (logged). Every 1 s: his body touching one makes him Frenzied (heroic: and a Blood
 *                 Frenzy stack, 255 ceiling, logged); out of blood he loses both. The Young Rotjaws the same.
 *   Snap          8 s, then every 12 s: a 2 s bar (BarLatch, not kickable), facing a random fight player (the tank
 *                 included), and a 90 degree 12 yd cone fixed on that bearing (registry, tag 1301): 40% (heroic 70%),
 *                 the tank row on the tank, no Weakened; each victim takes 2 (3) stacks and a slick under them (queued
 *                 to the next tick: never registered inside the resolve).
 *   Thrash        every 20 s: 6% (heroic 12%) to every fight player within 60 yd and a stack each; heroic grows every
 *                 slick.
 *   Fatal Bite    when a fight player is at or below 35% and none is pending, at most once per 15 s: the emote
 *                 (line 2) and a 3 s mark on the lowest (the bots' HealUntil 60%). At its end, if that player is still
 *                 at or below 35%: 50% (heroic 150%) of the reference row and he heals 5% (10%) of his health; else
 *                 spared (logged).
 *   Young Rotjaw  heroic (302071, npc_young_rotjaw, 5,000): fixates the bloodiest by the same rule (its own taunt
 *                 hold), bites a stack every 6 s, no slicks; the kill order puts them above him (KT-MAR's
 *                 KillOrderBook, nearest him first, AoE allowed). Past 40 alive no more come (logged).
 *
 * Every firing logs one INFO line "maraudon-build rotgrip <mechanic> ..." (LogFiring); `.dbtest mara rotgrip
 * <subcommand>` fires one (puncture, snap, thrash, fatalbite, rotjaw, bleed) and `state` prints the fight.
 *
 * Mirrored stock code (AGENTS.md credit rule): none. The stock SmartAI (Puncture 21911 on reset, Fatal Bite 16495
 * below 20%) is replaced, not copied; only the looks (SV 372, SV 250) are reused by new spells.
 */

#include "ArenaGuard.h"
#include "BossMechanics.h"
#include "Chat.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "DungeonKitBarLatch.h"
#include "DungeonKitFields.h"
#include "DungeonKitKillOrder.h"
#include "Map.h"
#include "MaraudonRework.h"
#include "MaraudonShared.h"
#include "MaraudonTestCommand.h"
#include "MechanicDescriptor.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "RotgripLogic.h"
#include "ScriptedCreature.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "StringFormat.h"
#include "TemporarySummon.h"
#include <algorithm>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <vector>

using namespace Acore::ChatCommands;
using namespace MaraudonRework;
using namespace Rotgrip;
using BossMechanics::MechanicHandle;
using BossMechanics::MechanicRef;

namespace
{
    Milliseconds Ms(uint32 ms)
    {
        return Milliseconds(ms);
    }

    bool CountsAsPlayer(Player const* player)
    {
        return player && player->IsInWorld() && player->IsAlive() && !player->IsGameMaster();
    }

    // A taunt as the engine sees it: an ATTACK_ME effect (Growl, Taunt, Hand of Reckoning) or a MOD_TAUNT aura.
    bool IsTaunt(SpellInfo const* spell)
    {
        return spell && (spell->HasEffect(SPELL_EFFECT_ATTACK_ME) || spell->HasAura(SPELL_AURA_MOD_TAUNT));
    }

    // Sets a script-owned stack count on `target` (cast by `caster`): 0 removes it. Rule 25: called on every change
    // and reasserted each second by the owner.
    void ShowStacks(Unit* caster, Unit* target, uint32 spellId, uint32 stacks)
    {
        if (!caster || !target)
            return;
        if (!stacks)
        {
            target->RemoveAurasDueToSpell(spellId, caster->GetGUID());
            return;
        }
        Aura* aura = target->GetAura(spellId, caster->GetGUID());
        if (!aura)
            aura = caster->AddAura(spellId, target);
        uint8 const shown = uint8(std::min<uint32>(stacks, Tune::kBleedCeiling));
        if (aura && aura->GetStackAmount() != shown)
            aura->SetStackAmount(shown);
    }

    bool StartRotjaw(Creature* rotjaw, Creature* boss);
}

// Rotgrip 13596 (and the heroic copy)
struct boss_rotgrip_rework : public BossAI
{
    explicit boss_rotgrip_rework(Creature* creature)
        : BossAI(creature, SLOT_ROTGRIP), _arena(ArenaFor(SLOT_ROTGRIP), LeashOptions(kKey)),
          _bounds(FloorBounds(SLOT_ROTGRIP))
    {
    }

    static boss_rotgrip_rework* AIOf(Creature* boss)
    {
        if (!boss || !boss->IsAIEnabled)
            return nullptr;
        return dynamic_cast<boss_rotgrip_rework*>(boss->AI());
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Encounter
    // ----------------------------------------------------------------------------------------------------------------
    void Reset() override
    {
        Cleanup("reset");
        _Reset();
        _arena.Reset();
        if (me->IsAlive())
            me->SetFullHealth();    // rule 47 (RB-71)
    }

    void JustEngagedWith(Unit* who) override
    {
        BossAI::JustEngagedWith(who);
        if (!me->IsEngaged())
            return;     // BossAI evaded

        Cleanup("pull");      // a `.dbtest` firing out of combat may have left something behind
        _heroic = DungeonKit::IsHeroicMap(me);
        _engaged = true;
        _punctureAt = Tune::kPunctureEveryMs;
        _snapAt = Tune::kSnapFirstMs;
        _thrashAt = Tune::kThrashEveryMs;
        _bleedTickAt = Tune::kBleedTickMs;
        BossMechanics::EncounterOptions options;
        options.bossStateId = SLOT_ROTGRIP;
        Mechanic::BeginEncounter(me, options);
        Describe();
        ConfigureOrder();
        _arena.Engage(me);
        OnBossPull(me, kKey);
        Talk(TEXT_AGGRO);
        Log("engage", Acore::StringFormat("heroic={} who={}", _heroic ? 1 : 0, who ? who->GetName() : "-"));
    }

    void EnterEvadeMode(EvadeReason why) override
    {
        Log("evade", Acore::StringFormat("reason={} {}", uint32(why), Counts()));
        if (me->IsAlive())
            _bars.Cancel(me);
        Cleanup("evade");
        _arena.Reset();
        BossAI::EnterEvadeMode(why);
        if (me->IsAlive())
            me->SetFullHealth();    // rule 47 (RB-71)
    }

    void JustDied(Unit* killer) override
    {
        LogFiring(me, kKey, "death", _now, Acore::StringFormat("killer={} {}", killer ? killer->GetName() : "none",
            Counts()));
        _arena.Reset();
        BossAI::JustDied(killer);   // the summons (the Young Rotjaws) despawn
        Cleanup("death");
    }

    // The Young Rotjaws join the fight (BossAI's summons, zoned in); the slick looks are scenery (their SummonSet).
    void JustSummoned(Creature* summon) override
    {
        if (summon && summon->GetEntry() == NPC_YOUNG_ROTJAW)
            BossAI::JustSummoned(summon);
    }

    void SummonedCreatureDespawn(Creature* summon) override
    {
        if (!summon)
            return;
        BossAI::SummonedCreatureDespawn(summon);
        _looks.Remove(summon->GetGUID());
    }

    // Blood Scent's taunt hold (section 10 #27 A): a taunt from a unit fighting him holds him on it for 6 s.
    void SpellHit(Unit* caster, SpellInfo const* spell) override
    {
        BossAI::SpellHit(caster, spell);
        if (!_engaged || !caster || !IsTaunt(spell) || !me->IsInCombatWith(caster))
            return;
        _taunter = caster->GetGUID();
        _tauntUntil = _now + Tune::kTauntHoldMs;
        ++_taunts;
        Log("taunt-hold", Acore::StringFormat("tag={} by={} spell={} hold={}", uint32(TAG_SCENT), caster->GetName(),
            spell->Id, Tune::kTauntHoldMs));
        ApplyScent(true);
    }

    void OnSpellCast(SpellInfo const* spell) override
    {
        BossAI::OnSpellCast(spell);
        if (auto r = _bars.OnSpellCast(me, spell))
            OnBarEnded(*r);
    }

    void OnSpellFailed(SpellInfo const* spell) override
    {
        BossAI::OnSpellFailed(spell);
        if (auto r = _bars.OnSpellFailed(me, spell))
            OnBarEnded(*r);
    }

    void DoAction(int32 action) override
    {
        if (!_engaged)
            return;
        switch (action)
        {
            case ACTION_TEST_PUNCTURE:
                Puncture(true);
                break;
            case ACTION_TEST_SNAP:
                StartSnap(true);
                break;
            case ACTION_TEST_THRASH:
                Thrash(true);
                break;
            case ACTION_TEST_FATAL_BITE:
                RoarFatalBite(true);
                break;
            case ACTION_TEST_ROTJAW:
                if (Unit* victim = me->GetVictim())
                    SummonRotjaw(victim->GetPosition(), true);
                break;
            default:
                break;
        }
    }

    uint32 GetData(uint32 id) const override
    {
        switch (id)
        {
            case DATA_TEST_ENGAGED:
                return _engaged ? 1 : 0;
            case DATA_TEST_SLICKS:
                return uint32(_slickRecs.size());
            case DATA_TEST_ROTJAWS:
                return uint32(_rotjaws.size());
            default:
                return 0;
        }
    }

    // `.dbtest mara rotgrip state`.
    std::string DescribeState() const
    {
        std::string bleeds;
        for (auto const& [guid, stacks] : _bleed)
            bleeds += Acore::StringFormat("{}{}:{}", bleeds.empty() ? "" : ",", guid.GetCounter(), stacks);
        return Acore::StringFormat("engaged={} heroic={} now={} hp={:.1f} | puncture in {} snap in {} thrash in {} "
            "| scent={} taunt={} hold_left={} | bite_pending={} | bleed=[{}] | inblood={} frenzy={} | {}",
            _engaged ? 1 : 0, _heroic ? 1 : 0, _now, me->GetHealthPct(), Until(_punctureAt), Until(_snapAt),
            Until(_thrashAt), _scent.GetCounter(), _taunter.GetCounter(), Until(_tauntUntil),
            _bitePending ? 1 : 0, bleeds, _inBlood ? 1 : 0, _bloodFrenzy, Counts());
    }

    void UpdateAI(uint32 diff) override
    {
        MaraudonRework::NoAssist(me);       // rule 29, LESSONS L1: every tick, before UpdateVictim
        if (!UpdateVictim())
            return;
        if (!_arena.Update(me, diff))
            return;     // off the arena, or nobody on it for 10 s: evading
        if (!_engaged)
            return;

        _now += diff;
        if (auto r = _bars.Check(me))       // every tick, before any gate (rule 86)
            OnBarEnded(*r);
        // Engine order (M16): the queued Snap victims first (their stacks and slicks were owed by last tick's
        // resolve), the slicks (the field's poll, then their ends), the stack upkeep (ticks, Stitched Shut, the
        // reassert), Blood Scent (it reads this tick's stacks), the frenzy (it reads this tick's slicks), Fatal Bite,
        // the kill order, then the timed casts behind the bar's gate and the melee.
        DrainSnapVictims();
        UpdateSlicks(diff);
        UpdateBleeds(diff);
        _scentMs += diff;
        if (_scentMs >= Tune::kScentPollMs)
        {
            _scentMs = 0;
            ApplyScent(false);
        }
        _frenzyMs += diff;
        if (_frenzyMs >= Tune::kFrenzyStepMs)
        {
            _frenzyMs = 0;
            UpdateFrenzy();
        }
        UpdateFatalBite();
        _order.Update(me, diff);
        if (_now >= _thrashAt)
            Thrash(false);
        if (_bars.Busy(me))
            return;
        if (_now >= _snapAt)
            StartSnap(false);
        if (_bars.Busy(me))
            return;
        if (_now >= _punctureAt)
            Puncture(false);
        DoMeleeAttackIfReady();
    }

    // ---- called by the Young Rotjaws and the test command -------------------------------------------------------

    // The bloodiest fight player for `unit` (its current target keeps a tie); 0 when nobody bleeds.
    ObjectGuid ScentTargetFor(Unit const* unit) const
    {
        Unit const* victim = unit ? unit->GetVictim() : nullptr;
        uint64 const pick = BloodScentPick(Candidates(), victim ? victim->GetGUID().GetRawValue() : 0);
        return pick ? ObjectGuid(pick) : ObjectGuid::Empty;
    }

    void AddBleed(Unit* target, uint32 stacks, char const* why)
    {
        Player* player = target ? target->ToPlayer() : nullptr;
        if (!_engaged || !CountsAsPlayer(player) || !stacks)
            return;
        uint32& count = _bleed[player->GetGUID()];
        uint32 const before = count;
        count = AddStacks(count, stacks, _heroic);
        ShowStacks(me, player, SPELL_BLEEDING, count);
        if (count >= Tune::kBleedCeiling && before < Tune::kBleedCeiling)
            Log("bleed-ceiling", Acore::StringFormat("player={} stacks={} (the counter's 255; heroic has no design "
                "cap)", player->GetName(), count));
        if (count > _peakBleed)
            _peakBleed = count;
        if (std::string_view(why) == "test")
            Log("bleed", Acore::StringFormat("why={} player={} stacks={}", why, player->GetName(), count));
    }

    void OnRotjawDied(Creature* rotjaw)
    {
        if (!rotjaw)
            return;
        ForgetRotjaw(rotjaw->GetGUID());
        ++_rotjawsKilled;
        Log("rotjaw-died", Acore::StringFormat("tag={} killed={} alive={}", uint32(TAG_ROTJAW), _rotjawsKilled,
            _rotjaws.size()));
    }

    bool Engaged() const { return _engaged; }

private:
    struct SlickRec
    {
        uint32 id = 0;
        ObjectGuid look;
        uint32 bornAt = 0;
    };

    struct SnapVictim
    {
        ObjectGuid guid;
        Position at;
    };

    // ---- logs ------------------------------------------------------------------------------------------------------

    void Log(char const* mechanic, std::string const& detail = {}) const
    {
        LogFiring(me, kKey, mechanic, _now, Acore::StringFormat("hp={:.0f} {}", me->GetHealthPct(), detail));
    }

    std::string Until(uint32 at) const
    {
        return at > _now ? std::to_string(at - _now) : std::string("0");
    }

    std::string Counts() const
    {
        return Acore::StringFormat("punctures={} snaps={} snap_hits={} thrashes={} roars={} bites={} spared={} "
            "slicks={} live_slicks={} rotjaws={} rotjaws_alive={} rotjaws_killed={} taunts={} turns={} peak_bleed={}",
            _punctures, _snaps, _snapHits, _thrashes, _roars, _bites, _spared, _slicksSpilled, _slickRecs.size(),
            _rotjawsCalled, _rotjaws.size(), _rotjawsKilled, _taunts, _turns, _peakBleed);
    }

    // ---- picks and places -------------------------------------------------------------------------------------------

    FloorFilter Filter() const
    {
        return FloorFilterFor(SLOT_ROTGRIP, me->GetPositionZ());
    }

    std::vector<Player*> FightPlayers() const
    {
        std::vector<Player*> out;
        for (auto const& ref : me->GetMap()->GetPlayers())
        {
            Player* player = ref.GetSource();
            if (CountsAsPlayer(player) && me->IsInCombatWith(player))
                out.push_back(player);
        }
        return out;
    }

    std::vector<ScentCandidate> Candidates() const
    {
        std::vector<ScentCandidate> out;
        for (Player* player : FightPlayers())
            if (auto it = _bleed.find(player->GetGUID()); it != _bleed.end() && it->second)
                out.emplace_back(player->GetGUID().GetRawValue(), it->second);
        return out;
    }

    // Rule 108: the floor circles drawn, or telegraph-only until the GM water check says they show.
    static void FloorMarker(MechanicRef& ref)
    {
        if (!Tune::kDrawFloorMarkers)
            ref.NoTelegraph();
    }

    void Describe()
    {
        // The bots: no kick, no dispel (s3.5 kick table); the Fatal Bite mark is healed on to 60% (the HealUntil
        // read); the kill order is the book's (ConfigureOrder).
        BossMechanics::Descriptor d;
        d.healUntil.emplace_back(uint32(SPELL_FATAL_BITE_MARK), Tune::kFatalBiteHealUntilPct);
        Mechanic::Describe(me, d);
    }

    void ConfigureOrder()
    {
        DungeonKit::KillOrderSpec spec;
        spec.rule.top = int8(Tune::kOrderTop);
        spec.rule.floor = int8(Tune::kOrderFloor);
        spec.score = DungeonKit::KillOrderScore::NearOwner;
        spec.aoeOk = true;              // "they die to cleave on the tank" (spec)
        spec.periodMs = Tune::kOrderPeriodMs;
        spec.logDungeon = kLogDungeon;
        spec.logPrefix = kKey;
        _order.Configure(spec);
    }

    // ---- Blood Scent -----------------------------------------------------------------------------------------------

    // The taunt hold first (6 s), else the bloodiest fight player, else threat (no fixate).
    void ApplyScent(bool fromTaunt)
    {
        ThreatManager& threat = me->GetThreatMgr();
        Unit* want = nullptr;
        bool held = false;
        if (TauntHolds(_now, _tauntUntil))
        {
            Unit* taunter = ObjectAccessor::GetUnit(*me, _taunter);
            if (taunter && taunter->IsAlive() && me->IsInCombatWith(taunter))
            {
                want = taunter;
                held = true;
            }
        }
        if (!held)
        {
            _taunter.Clear();
            _tauntUntil = 0;
            ObjectGuid const pick = ScentTargetFor(me);
            want = pick ? ObjectAccessor::GetUnit(*me, pick) : nullptr;
            if (pick != _scent)
            {
                if (pick && _scent)
                {
                    ++_turns;
                    if (!_turnEmoted || _now >= _lastTurnEmote + Tune::kTurnEmoteGapMs)
                    {
                        Talk(TEXT_TURN);
                        _turnEmoted = true;
                        _lastTurnEmote = _now;
                    }
                }
                Log("scent", Acore::StringFormat("tag={} to={} stacks={} from_taunt={}", uint32(TAG_SCENT),
                    want ? want->GetName() : "threat", BleedOf(pick), fromTaunt ? 1 : 0));
                _scent = pick;
            }
        }
        if (want)
        {
            if (threat.GetFixateTarget() != want)
                threat.FixateTarget(want);
        }
        else if (threat.GetFixateTarget())
            threat.ClearFixate();
    }

    // ---- Bleeding, Stitched Shut ------------------------------------------------------------------------------------

    uint32 BleedOf(ObjectGuid guid) const
    {
        auto it = _bleed.find(guid);
        return it == _bleed.end() ? 0 : it->second;
    }

    bool PlayerInSlick(Player const* player) const
    {
        return _slicks.Contains(player);
    }

    // The 3 s ticks, Stitched Shut each second and the reassert each second (rule 25). A player gone, dead or out
    // of the fight drops out of the map (the aura goes with them).
    void UpdateBleeds(uint32 diff)
    {
        bool const tick = _now >= _bleedTickAt;
        if (tick)
            _bleedTickAt = uint32(NextDue(_bleedTickAt, Tune::kBleedTickMs, _now));
        _stitchMs += diff;
        bool const stitch = _stitchMs >= Tune::kStitchEveryMs;
        if (stitch)
            _stitchMs = 0;
        _reassertMs += diff;
        bool const reassert = _reassertMs >= Tune::kReassertMs;
        if (reassert)
            _reassertMs = 0;
        if (!tick && !stitch && !reassert)
            return;

        float const perStackPct = Tune::kBleedPctPerStack(_heroic);
        uint32 ticked = 0;
        uint32 closed = 0;
        for (auto it = _bleed.begin(); it != _bleed.end();)
        {
            Player* player = ObjectAccessor::GetPlayer(*me, it->first);
            if (!CountsAsPlayer(player) || !me->IsInCombatWith(player))
            {
                if (player)
                    player->RemoveAurasDueToSpell(SPELL_BLEEDING, me->GetGUID());
                it = _bleed.erase(it);
                continue;
            }
            if (tick && it->second)
            {
                int32 const amount = int32(DungeonKit::RefFlatOn(me, player, BleedTickPct(_heroic, it->second)));
                if (amount > 0)
                    me->CastCustomSpell(player, SPELL_BLEED_TICK, &amount, nullptr, nullptr, true);
                ++ticked;
            }
            if (stitch && it->second && StitchCloses(player->GetHealthPct(), PlayerInSlick(player)))
            {
                it->second -= std::min(it->second, Tune::kStitchStacks);
                ++closed;
                ShowStacks(me, player, SPELL_BLEEDING, it->second);
            }
            if (reassert)
                ShowStacks(me, player, SPELL_BLEEDING, it->second);
            if (!it->second)
            {
                it = _bleed.erase(it);
                continue;
            }
            ++it;
        }
        if (tick && ticked)
            Log("bleed-tick", Acore::StringFormat("players={} pct_per_stack={:.1f}", ticked, perStackPct));
        if (closed)
            Log("stitched-shut", Acore::StringFormat("closed={} (above {:.0f}%, outside the slicks)", closed,
                Tune::kStitchAbovePct));
    }

    // ---- Puncture --------------------------------------------------------------------------------------------------

    void Puncture(bool forced)
    {
        Unit* victim = me->GetVictim();
        if (!victim || !me->IsWithinMeleeRange(victim))
        {
            if (!forced)
                _punctureAt = _now + Tune::kRetryMs;    // rule 15: again in 1 s
            return;
        }
        if (!forced)
            _punctureAt = uint32(NextDue(_punctureAt, Tune::kPunctureEveryMs, _now));
        ++_punctures;
        me->CastSpell(victim, SPELL_PUNCTURE, true);
        AddBleed(victim, Tune::kPunctureStacks, "puncture");
        Position const at = victim->GetPosition();
        AddSlick(at, "puncture");
        Log("puncture", Acore::StringFormat("count={} target={} stacks={}", _punctures, victim->GetName(),
            BleedOf(victim->GetGUID())));
        if (_heroic)
            SummonRotjaw(at, false);
    }

    // ---- Blood Slick -----------------------------------------------------------------------------------------------

    void AddSlick(Position const& where, char const* why)
    {
        if (SlickOverCeiling(uint32(_slickRecs.size())))
        {
            Log("slick-ceiling", Acore::StringFormat("live={} max={}: the oldest ends early", _slickRecs.size(),
                Tune::kSlickCeiling));
            EndSlick(0, "ceiling");
        }
        Position at = where;
        if (std::optional<Position> const cell = FloorAt(me, Filter(), Vec2{ where.GetPositionX(),
            where.GetPositionY() }))
            at.m_positionZ = cell->GetPositionZ();
        else
            Log("slick-off-floor", Acore::StringFormat("at=({:.1f}, {:.1f}, {:.1f}) (spilled where it fell)",
                at.GetPositionX(), at.GetPositionY(), at.GetPositionZ()));
        DungeonKit::PuddleSpec spec;
        spec.radius = Tune::kSlickRadiusYd;
        spec.armAfter = Ms(Tune::kSlickArmMs);
        spec.color = BossMechanics::Color::Red;
        spec.tag = TAG_SLICK;
        DungeonKit::PuddleSet::AddResult const added = _slicks.Add(me, at, spec);
        if (!added.id)
        {
            Log("slick-refused");
            return;
        }
        SlickRec rec;
        rec.id = added.id;
        rec.bornAt = _now;
        if (TempSummon* look = me->SummonCreature(NPC_BLOOD_SLICK, at, TEMPSUMMON_MANUAL_DESPAWN))
        {
            look->SetReactState(REACT_PASSIVE);
            look->SetObjectScale(PoolScale(Tune::kSlickRadiusYd));
            _looks.Add(look);
            rec.look = look->GetGUID();
        }
        _slickRecs.push_back(rec);
        ++_slicksSpilled;
        Log("slick", Acore::StringFormat("tag={} why={} at=({:.1f}, {:.1f}) live={} life={}", uint32(TAG_SLICK), why,
            at.GetPositionX(), at.GetPositionY(), _slickRecs.size(), Tune::kSlickLifeMs(_heroic)));
    }

    // The field's poll (no tick effect: the slicks hurt nobody), then the normal slicks whose 30 s are up.
    void UpdateSlicks(uint32 diff)
    {
        _slicks.Update(me, diff, [](Player* /*player*/, uint32 /*msInside*/) { });
        for (std::size_t i = 0; i < _slickRecs.size();)
        {
            if (!SlickEnds(_now - _slickRecs[i].bornAt, _heroic))
            {
                ++i;
                continue;
            }
            EndSlick(i, "time");    // erases index i
        }
    }

    void EndSlick(std::size_t index, char const* why)
    {
        if (index >= _slickRecs.size())
            return;
        SlickRec const rec = _slickRecs[index];
        _slickRecs.erase(_slickRecs.begin() + std::ptrdiff_t(index));
        _slicks.Remove(me, rec.id);
        _looks.Remove(rec.look);
        if (Creature* look = ObjectAccessor::GetCreature(*me, rec.look))
            look->DespawnOrUnsummon();
        Log("slick-end", Acore::StringFormat("why={} live={}", why, _slickRecs.size()));
    }

    // Heroic Red Water: every slick 1 yd wider (the ceiling logged once), the looks rescaled.
    void GrowSlicks()
    {
        float const grow = Tune::kSlickGrowPerThrashYd(_heroic);
        if (grow <= 0.f || _slickRecs.empty())
            return;
        uint32 const changed = _slicks.GrowAll(me, grow, Tune::kSlickRadiusCeilingYd);
        float widest = 0.f;
        for (SlickRec const& rec : _slickRecs)
        {
            DungeonKit::Puddle const* p = _slicks.Find(rec.id);
            if (!p)
                continue;
            widest = std::max(widest, p->radius);
            if (Creature* look = ObjectAccessor::GetCreature(*me, rec.look))
                look->SetObjectScale(PoolScale(p->radius));
        }
        if (widest >= Tune::kSlickRadiusCeilingYd && !_radiusCeilingLogged)
        {
            _radiusCeilingLogged = true;
            Log("slick-radius-ceiling", Acore::StringFormat("radius={:.0f} (no design cap; the technical ceiling)",
                widest));
        }
        Log("red-water", Acore::StringFormat("grown={} widest={:.0f} covered={:.0f}", changed, widest,
            _slicks.CoveredArea(1.f)));
    }

    std::vector<SlickCircle> SlickCircles() const
    {
        std::vector<SlickCircle> out;
        for (DungeonKit::Puddle const& p : _slicks.All())
            if (p.Armed(_slicks.ClockMs()) && !p.Expired(_slicks.ClockMs()))
                out.push_back({ p.center.x, p.center.y, p.radius });
        return out;
    }

    // Every 1 s: him and each Young Rotjaw, Frenzied in blood (heroic: a Blood Frenzy stack more); out of it, neither.
    void UpdateFrenzy()
    {
        std::vector<SlickCircle> const circles = SlickCircles();
        bool const inBlood = TouchesSlick(me->GetPositionX(), me->GetPositionY(), me->GetObjectSize(), circles);
        if (inBlood != _inBlood)
            Log(inBlood ? "frenzied" : "frenzy-lost", Acore::StringFormat("blood_frenzy={}", _bloodFrenzy));
        _inBlood = inBlood;
        _bloodFrenzy = FrenzyStep(me, inBlood, _bloodFrenzy, _bloodFrenzyCeilingLogged);
        for (auto& [guid, stacks] : _rotjawFrenzy)
        {
            Creature* rotjaw = ObjectAccessor::GetCreature(*me, guid);
            if (!rotjaw || !rotjaw->IsAlive())
                continue;
            bool const jawInBlood = TouchesSlick(rotjaw->GetPositionX(), rotjaw->GetPositionY(),
                rotjaw->GetObjectSize(), circles);
            bool logged = true;     // the boss's line carries the ceiling
            stacks = FrenzyStep(rotjaw, jawInBlood, stacks, logged);
        }
    }

    uint32 FrenzyStep(Creature* unit, bool inBlood, uint32 stacks, bool& ceilingLogged)
    {
        if (!inBlood)
        {
            unit->RemoveAurasDueToSpell(SPELL_FRENZIED);
            unit->RemoveAurasDueToSpell(SPELL_BLOOD_FRENZY);
            return 0;
        }
        if (!unit->HasAura(SPELL_FRENZIED))
            unit->CastSpell(unit, SPELL_FRENZIED, true);
        if (!_heroic)
            return 0;
        uint32 const next = NextBloodFrenzy(stacks);
        if (next >= Tune::kBloodFrenzyCeiling && !ceilingLogged)
        {
            ceilingLogged = true;
            Log("blood-frenzy-ceiling", Acore::StringFormat("unit={} stacks={} (no design cap)", unit->GetEntry(),
                next));
        }
        ShowStacks(unit, unit, SPELL_BLOOD_FRENZY, next);
        return next;
    }

    // ---- Snap ------------------------------------------------------------------------------------------------------

    // The bar, facing a random fight player, and the cone fixed on that bearing from his spot.
    void StartSnap(bool forced)
    {
        Player* aim = RandomPlayer(me);
        if (!aim)
        {
            if (!forced)
                _snapAt = _now + Tune::kRetryMs;
            return;
        }
        me->StopMoving();
        float const facing = me->GetAngle(aim->GetPositionX(), aim->GetPositionY());
        me->SetFacingTo(facing);
        if (_bars.Start(me, me, kSnapBar) != DungeonKit::BarStart::Started)
        {
            if (!forced)
                _snapAt = _now + DungeonKit::BarLatch::RetryMs(kSnapBar);
            return;
        }
        if (!forced)
            _snapAt = uint32(NextDue(_snapAt, Tune::kSnapEveryMs, _now));
        ++_snaps;
        Position apex = me->GetPosition();
        apex.SetOrientation(facing);
        float const pct = Tune::kSnapPct(_heroic);
        ObjectGuid const self = me->GetGUID();
        MechanicRef ref = Mechanic::Zone(me, BossMechanics::Shapes::Cone(BossMechanics::Anchor(apex),
            Tune::kSnapArcDeg, Tune::kSnapLengthYd), Ms(Tune::kSnapCastMs));
        if (ref.IsValid())
        {
            ref.Damage(pct).TankDamage(pct).School(SPELL_SCHOOL_NORMAL).Spell(SPELL_SNAP_HIT).Within(_bounds)
                .Tag(TAG_SNAP).OnHit([self](Unit* hit)
                {
                    if (!hit || !hit->IsPlayer())
                        return;
                    if (boss_rotgrip_rework* ai = AIOf(ObjectAccessor::GetCreature(*hit, self)))
                        ai->QueueSnapVictim(hit);
                });
            FloorMarker(ref);
        }
        else
            Log("snap-refused", "the registry refused the cone");
        Log("snap", Acore::StringFormat("count={} tag={} aim={} facing={:.2f} pct={:.0f} stacks={} forced={}", _snaps,
            uint32(TAG_SNAP), aim->GetName(), facing, pct, Tune::kSnapStacks(_heroic), forced ? 1 : 0));
    }

    // From the resolve's OnHit: queued (no registration inside the resolve, rule 11).
    void QueueSnapVictim(Unit* hit)
    {
        _snapVictims.push_back({ hit->GetGUID(), hit->GetPosition() });
    }

    void DrainSnapVictims()
    {
        if (_snapVictims.empty())
            return;
        std::vector<SnapVictim> const victims = std::move(_snapVictims);
        _snapVictims.clear();
        for (SnapVictim const& v : victims)
        {
            ++_snapHits;
            if (Player* player = ObjectAccessor::GetPlayer(*me, v.guid))
                AddBleed(player, Tune::kSnapStacks(_heroic), "snap");
            AddSlick(v.at, "snap");
        }
    }

    void OnBarEnded(DungeonKit::BarResult const& r)
    {
        // The cone is the registry's: it lands at the bar's end whatever the bar did (a stun or silence does not
        // stop a mechanic already drawn; Rotgrip has no kick, s3.5).
        if (!r.Landed())
            Log("snap-bar", Acore::StringFormat("end={} (the cone still lands)", uint32(r.end)));
    }

    // ---- Thrash ----------------------------------------------------------------------------------------------------

    void Thrash(bool forced)
    {
        if (!forced)
            _thrashAt = uint32(NextDue(_thrashAt, Tune::kThrashEveryMs, _now));
        ++_thrashes;
        me->CastSpell(me, SPELL_THRASH_LOOK, true);
        float const pct = Tune::kThrashPct(_heroic);
        uint32 hit = 0;
        for (Player* player : FightPlayers())
        {
            if (!me->IsWithinDistInMap(player, Tune::kThrashYd))
                continue;
            int32 const amount = int32(DungeonKit::RefFlatOn(me, player, pct));
            if (amount > 0)
                me->CastCustomSpell(player, SPELL_THRASH, &amount, nullptr, nullptr, true);
            AddBleed(player, Tune::kThrashStacks, "thrash");
            ++hit;
        }
        Log("thrash", Acore::StringFormat("count={} hit={} pct={:.0f} forced={}", _thrashes, hit, pct,
            forced ? 1 : 0));
        GrowSlicks();
    }

    // ---- Fatal Bite ------------------------------------------------------------------------------------------------

    Player* LowestPlayer(bool lowOnly) const
    {
        Player* lowest = nullptr;
        for (Player* player : FightPlayers())
        {
            if (lowOnly && !FatalBiteLow(player->GetHealthPct()))
                continue;
            if (!lowest || player->GetHealthPct() < lowest->GetHealthPct())
                lowest = player;
        }
        return lowest;
    }

    void UpdateFatalBite()
    {
        if (_bitePending)
        {
            if (_now >= _biteAt)
                LandFatalBite();
            return;
        }
        Player* low = LowestPlayer(true);
        if (FatalBiteDue(_now, _lastRoar, _roared, _bitePending, low != nullptr))
            RoarFatalBite(false);
    }

    // The emote and the 3 s mark on the lowest player (`forced`: whatever their health).
    void RoarFatalBite(bool forced)
    {
        Player* marked = LowestPlayer(!forced);
        if (!marked)
            return;
        _bitePending = true;
        _roared = true;
        _lastRoar = _now;
        _biteAt = _now + Tune::kFatalBiteWarnMs;
        _marked = marked->GetGUID();
        ++_roars;
        Talk(TEXT_FATAL_BITE);
        me->CastSpell(marked, SPELL_FATAL_BITE_MARK, true);
        Log("fatal-bite-mark", Acore::StringFormat("tag={} marked={} hp={:.0f} warn={} forced={}", uint32(TAG_SCENT),
            marked->GetName(), marked->GetHealthPct(), Tune::kFatalBiteWarnMs, forced ? 1 : 0));
    }

    void LandFatalBite()
    {
        _bitePending = false;
        Player* marked = ObjectAccessor::GetPlayer(*me, _marked);
        _marked.Clear();
        if (marked)
            marked->RemoveAurasDueToSpell(SPELL_FATAL_BITE_MARK, me->GetGUID());
        bool const alive = CountsAsPlayer(marked) && me->IsInCombatWith(marked);
        if (!FatalBiteLands(alive ? marked->GetHealthPct() : 100.f, alive))
        {
            ++_spared;
            Log("fatal-bite-spared", Acore::StringFormat("player={} hp={:.0f}", marked ? marked->GetName() : "-",
                marked ? marked->GetHealthPct() : 0.f));
            return;
        }
        ++_bites;
        float const pct = Tune::kFatalBitePct(_heroic);
        int32 const amount = int32(DungeonKit::RefFlatOn(me, marked, pct));
        if (amount > 0)
            me->CastCustomSpell(marked, SPELL_FATAL_BITE, &amount, nullptr, nullptr, true);
        int32 const heal = int32(double(me->GetMaxHealth()) * double(Tune::kFatalBiteHealPct(_heroic)) / 100.0);
        if (heal > 0 && me->IsAlive())
            me->CastCustomSpell(me, SPELL_FATAL_BITE_HEAL, &heal, nullptr, nullptr, true);
        Log("fatal-bite", Acore::StringFormat("count={} player={} pct={:.0f} heal_pct={:.0f}", _bites,
            marked->GetName(), pct, Tune::kFatalBiteHealPct(_heroic)));
    }

    // ---- Young Rotjaw (heroic) --------------------------------------------------------------------------------------

    // Out of the lake at the slick's edge: a random bearing on the floor, else another, else the slick itself.
    void SummonRotjaw(Position const& slick, bool forced)
    {
        if (_rotjaws.size() >= Tune::kRotjawCeiling)
        {
            Log("rotjaw-ceiling", Acore::StringFormat("alive={} (no design cap; none more)", _rotjaws.size()));
            return;
        }
        FloorFilter filter = Filter();
        filter.minFromCenterYd = 0.f;
        Vec2 const center{ slick.GetPositionX(), slick.GetPositionY() };
        std::optional<Position> spot;
        float const start = frand(0.f, DungeonKit::kTwoPi);
        for (uint32 k = 0; !spot && k < 6; ++k)
            spot = FloorAt(me, filter, DungeonKit::Advance(center, start + float(k) * DungeonKit::kTwoPi / 6.f,
                Tune::kSlickRadiusYd));
        Position at = spot ? *spot : slick;
        at.SetOrientation(me->GetAngle(&at) + DungeonKit::kPi);
        TempSummon* rotjaw = me->SummonCreature(NPC_YOUNG_ROTJAW, at, TEMPSUMMON_CORPSE_TIMED_DESPAWN,
            Tune::kRotjawCorpseMs);
        if (!rotjaw)
        {
            Log("rotjaw-refused");
            return;
        }
        rotjaw->SetMaxHealth(Tune::kRotjawHealth);
        rotjaw->SetFullHealth();
        if (!StartRotjaw(rotjaw, me))
            Log("rotjaw-unscripted", "302071 does not run npc_young_rotjaw (rotgrip.py binds the script)");
        ObjectGuid const guid = rotjaw->GetGUID();
        _rotjaws.push_back(guid);
        _rotjawFrenzy[guid] = 0;
        _order.Add(guid);
        ++_rotjawsCalled;
        if (_rotjawsCalled == 1)
            Talk(TEXT_FIRST_ROTJAW);
        Log("rotjaw", Acore::StringFormat("tag={} count={} alive={} at=({:.1f}, {:.1f}) on_floor={} forced={}",
            uint32(TAG_ROTJAW), _rotjawsCalled, _rotjaws.size(), at.GetPositionX(), at.GetPositionY(),
            spot ? 1 : 0, forced ? 1 : 0));
        if (_rotjaws.size() % Tune::kRotjawLogEvery == 0)
            Log("rotjaws-alive", Acore::StringFormat("alive={} (no design cap)", _rotjaws.size()));
    }

    void ForgetRotjaw(ObjectGuid guid)
    {
        _rotjaws.erase(std::remove(_rotjaws.begin(), _rotjaws.end(), guid), _rotjaws.end());
        _rotjawFrenzy.erase(guid);
        _order.Remove(guid);
    }

    // ---- cleanup ---------------------------------------------------------------------------------------------------

    void ClearPlayers()
    {
        if (Map* map = me->GetMap())
            for (auto const& ref : map->GetPlayers())
                if (Player* player = ref.GetSource())
                {
                    player->RemoveAurasDueToSpell(SPELL_BLEEDING, me->GetGUID());
                    player->RemoveAurasDueToSpell(SPELL_FATAL_BITE_MARK, me->GetGUID());
                }
    }

    // RB-1: everything of the pull in one place: the bar, the kill order, the slicks and their looks, the queued Snap
    // victims, the Rotjaws, his frenzy and the fixate, the stacks and the mark on the players, the clocks, the
    // latches and the counters.
    void Cleanup(char const* why)
    {
        bool const was = _engaged;
        _bars.Reset();
        _order.Clear(me);
        _slicks.Clear(me);
        _looks.DespawnAll(me);
        _slickRecs.clear();
        _snapVictims.clear();
        _rotjaws.clear();
        _rotjawFrenzy.clear();
        summons.DespawnAll();
        me->RemoveAurasDueToSpell(SPELL_FRENZIED);
        me->RemoveAurasDueToSpell(SPELL_BLOOD_FRENZY);
        if (me->GetThreatMgr().GetFixateTarget())
            me->GetThreatMgr().ClearFixate();
        ClearPlayers();
        _bleed.clear();
        _engaged = false;
        _inBlood = false;
        _bitePending = false;
        _roared = false;
        _turnEmoted = false;
        _radiusCeilingLogged = false;
        _bloodFrenzyCeilingLogged = false;
        _scent.Clear();
        _taunter.Clear();
        _marked.Clear();
        _now = 0;
        _punctureAt = 0;
        _snapAt = 0;
        _thrashAt = 0;
        _bleedTickAt = 0;
        _biteAt = 0;
        _lastRoar = 0;
        _lastTurnEmote = 0;
        _tauntUntil = 0;
        _scentMs = 0;
        _frenzyMs = 0;
        _stitchMs = 0;
        _reassertMs = 0;
        _bloodFrenzy = 0;
        _punctures = 0;
        _snaps = 0;
        _snapHits = 0;
        _thrashes = 0;
        _roars = 0;
        _bites = 0;
        _spared = 0;
        _slicksSpilled = 0;
        _rotjawsCalled = 0;
        _rotjawsKilled = 0;
        _taunts = 0;
        _turns = 0;
        _peakBleed = 0;
        if (was)
            DungeonKit::LogMechanic(kLogDungeon, kKey, "cleanup", why);
    }

    static inline DungeonKit::BarSpec const kSnapBar{ .spell = SPELL_SNAP_BAR, .tag = TAG_SNAP, .name = "snap",
        .kickable = false };

    DungeonKit::ArenaGuard _arena;
    DungeonKit::BarLatch _bars{ kLogDungeon, kKey };    // rule 86: Snap
    DungeonKit::KillOrderBook _order;
    DungeonKit::PuddleField _slicks;
    MaraudonShared::SummonSet _looks;           // the slicks' looks
    BossMechanics::SpotBounds _bounds;
    std::vector<SlickRec> _slickRecs;           // in spill order (the oldest first)
    std::vector<SnapVictim> _snapVictims;       // queued by the cone's OnHit, drained next tick
    std::unordered_map<ObjectGuid, uint32> _bleed;      // the Bleeding stacks (the script's count)
    std::vector<ObjectGuid> _rotjaws;           // the living Young Rotjaws
    std::unordered_map<ObjectGuid, uint32> _rotjawFrenzy;   // ... and their Blood Frenzy stacks
    ObjectGuid _scent;                          // the bloodiest at the last poll (empty: threat)
    ObjectGuid _taunter;
    ObjectGuid _marked;                         // Fatal Bite's mark
    uint32 _now = 0;                            // ms since the pull: every timer of the fight
    uint32 _punctureAt = 0;
    uint32 _snapAt = 0;
    uint32 _thrashAt = 0;
    uint32 _bleedTickAt = 0;
    uint32 _biteAt = 0;
    uint32 _lastRoar = 0;
    uint32 _lastTurnEmote = 0;
    uint32 _tauntUntil = 0;
    uint32 _scentMs = 0;
    uint32 _frenzyMs = 0;
    uint32 _stitchMs = 0;
    uint32 _reassertMs = 0;
    uint32 _bloodFrenzy = 0;
    uint32 _punctures = 0;
    uint32 _snaps = 0;
    uint32 _snapHits = 0;
    uint32 _thrashes = 0;
    uint32 _roars = 0;
    uint32 _bites = 0;
    uint32 _spared = 0;
    uint32 _slicksSpilled = 0;
    uint32 _rotjawsCalled = 0;
    uint32 _rotjawsKilled = 0;
    uint32 _taunts = 0;
    uint32 _turns = 0;
    uint32 _peakBleed = 0;
    bool _heroic = false;
    bool _engaged = false;
    bool _inBlood = false;
    bool _bitePending = false;
    bool _roared = false;
    bool _turnEmoted = false;
    bool _radiusCeilingLogged = false;
    bool _bloodFrenzyCeilingLogged = false;
};

// The Young Rotjaw 302071 (heroic only, summon only): it hunts by blood like him (its own taunt hold), bites a stack
// every 6 s and spills no slick. Rotgrip keeps its frenzy and its place in the kill order.
struct npc_young_rotjaw : public ScriptedAI
{
    explicit npc_young_rotjaw(Creature* creature) : ScriptedAI(creature)
    {
    }

    void Begin(Creature* boss)
    {
        _boss = boss->GetGUID();
        _biteAt = Tune::kRotjawBiteMs;
        _now = 0;
    }

    void SpellHit(Unit* caster, SpellInfo const* spell) override
    {
        if (!caster || !IsTaunt(spell) || !me->IsInCombatWith(caster))
            return;
        _taunter = caster->GetGUID();
        _tauntUntil = _now + Tune::kTauntHoldMs;
    }

    void UpdateAI(uint32 diff) override
    {
        MaraudonRework::NoAssist(me);       // rule 29: boss adds too, every tick
        if (!UpdateVictim())
            return;
        _now += diff;
        boss_rotgrip_rework* boss = boss_rotgrip_rework::AIOf(ObjectAccessor::GetCreature(*me, _boss));
        _scentMs += diff;
        if (_scentMs >= Tune::kScentPollMs)
        {
            _scentMs = 0;
            Scent(boss);
        }
        if (_now >= _biteAt)
        {
            Unit* victim = me->GetVictim();
            if (victim && me->IsWithinMeleeRange(victim))
            {
                _biteAt = uint32(NextDue(_biteAt, Tune::kRotjawBiteMs, _now));
                me->CastSpell(victim, SPELL_ROTJAW_BITE, true);
                if (boss && boss->Engaged())
                    boss->AddBleed(victim, Tune::kRotjawBiteStacks, "rotjaw");
            }
            else
                _biteAt = _now + Tune::kRetryMs;    // rule 15
        }
        DoMeleeAttackIfReady();
    }

    void JustDied(Unit* /*killer*/) override
    {
        if (me->GetThreatMgr().GetFixateTarget())
            me->GetThreatMgr().ClearFixate();
        if (boss_rotgrip_rework* boss = boss_rotgrip_rework::AIOf(ObjectAccessor::GetCreature(*me, _boss)))
            boss->OnRotjawDied(me);
    }

private:
    void Scent(boss_rotgrip_rework* boss)
    {
        ThreatManager& threat = me->GetThreatMgr();
        Unit* want = nullptr;
        if (TauntHolds(_now, _tauntUntil))
            want = ObjectAccessor::GetUnit(*me, _taunter);
        if (!want || !want->IsAlive() || !me->IsInCombatWith(want))
        {
            ObjectGuid const pick = boss ? boss->ScentTargetFor(me) : ObjectGuid::Empty;
            want = pick ? ObjectAccessor::GetUnit(*me, pick) : nullptr;
        }
        if (want)
        {
            if (threat.GetFixateTarget() != want)
                threat.FixateTarget(want);
        }
        else if (threat.GetFixateTarget())
            threat.ClearFixate();
    }

    ObjectGuid _boss;
    ObjectGuid _taunter;
    uint32 _now = 0;
    uint32 _biteAt = 0;
    uint32 _scentMs = 0;
    uint32 _tauntUntil = 0;
};

namespace
{
    bool StartRotjaw(Creature* rotjaw, Creature* boss)
    {
        auto* ai = rotjaw && boss && rotjaw->IsAIEnabled ? dynamic_cast<npc_young_rotjaw*>(rotjaw->AI()) : nullptr;
        if (!ai)
            return false;
        ai->Begin(boss);
        return true;
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// `.dbtest mara rotgrip <subcommand>`
// ---------------------------------------------------------------------------------------------------------------------

namespace
{
    uint32 constexpr kTestBleedStacks = 3;

    boss_rotgrip_rework* RotgripAI(ChatHandler* handler)
    {
        Creature* boss = MaraudonTest::FindBoss(handler, Rotgrip::kEntry);
        if (!boss)
            return nullptr;
        auto* ai = boss_rotgrip_rework::AIOf(boss);
        if (!ai)
            handler->SendErrorMessage("Rotgrip does not run boss_rotgrip_rework.");
        return ai;
    }

    boss_rotgrip_rework* EngagedAI(ChatHandler* handler)
    {
        boss_rotgrip_rework* ai = RotgripAI(handler);
        if (ai && !ai->GetData(DATA_TEST_ENGAGED))
        {
            handler->SendErrorMessage("Rotgrip is not in combat: pull him first.");
            return nullptr;
        }
        return ai;
    }

    bool Fire(ChatHandler* handler, int32 action, char const* what)
    {
        boss_rotgrip_rework* ai = EngagedAI(handler);
        if (!ai)
            return false;
        ai->DoAction(action);
        handler->PSendSysMessage("rotgrip {}: fired. {}", what, ai->DescribeState());
        return true;
    }

    bool HandleInfo(ChatHandler* handler)
    {
        return MaraudonTest::ShowBossInfo(handler, Rotgrip::kEntry, SLOT_ROTGRIP);
    }

    bool HandleState(ChatHandler* handler)
    {
        boss_rotgrip_rework* ai = RotgripAI(handler);
        if (!ai)
            return false;
        handler->PSendSysMessage("rotgrip: {}", ai->DescribeState());
        return true;
    }

    // Three Bleeding stacks on the GM (the Blood Scent turn and Stitched Shut by hand).
    bool HandleBleed(ChatHandler* handler)
    {
        boss_rotgrip_rework* ai = EngagedAI(handler);
        Player* self = handler->GetSession() ? handler->GetSession()->GetPlayer() : nullptr;
        if (!ai || !self)
            return false;
        ai->AddBleed(self, kTestBleedStacks, "test");
        handler->PSendSysMessage("rotgrip bleed: +{} on you. {}", kTestBleedStacks, ai->DescribeState());
        return true;
    }

    bool HandlePuncture(ChatHandler* handler) { return Fire(handler, ACTION_TEST_PUNCTURE, "puncture"); }
    bool HandleSnap(ChatHandler* handler) { return Fire(handler, ACTION_TEST_SNAP, "snap"); }
    bool HandleThrash(ChatHandler* handler) { return Fire(handler, ACTION_TEST_THRASH, "thrash"); }
    bool HandleFatalBite(ChatHandler* handler) { return Fire(handler, ACTION_TEST_FATAL_BITE, "fatal bite mark"); }
    bool HandleRotjaw(ChatHandler* handler) { return Fire(handler, ACTION_TEST_ROTJAW, "young rotjaw"); }

    ChatCommandTable const& TestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info",      HandleInfo,      SEC_GAMEMASTER, Console::No },
            { "state",     HandleState,     SEC_GAMEMASTER, Console::No },
            { "puncture",  HandlePuncture,  SEC_GAMEMASTER, Console::No },
            { "snap",      HandleSnap,      SEC_GAMEMASTER, Console::No },
            { "thrash",    HandleThrash,    SEC_GAMEMASTER, Console::No },
            { "fatalbite", HandleFatalBite, SEC_GAMEMASTER, Console::No },
            { "rotjaw",    HandleRotjaw,    SEC_GAMEMASTER, Console::No },
            { "bleed",     HandleBleed,     SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_boss_rotgrip_rework()
{
    RegisterDungeonReworkCreatureAI(boss_rotgrip_rework, MaraudonRework::kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(npc_young_rotjaw, MaraudonRework::kInstanceScriptName);
    MaraudonTest::RegisterBoss(kKey, TestCommands());
}
