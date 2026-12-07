/*
 * mod-dungeon-bosses, Stormwind Stockade D2: Bruegal Ironknuckle (1720), the 30% rare, "Cuffed Together". Build spec:
 * docs/dungeons/stormwind-stockade-rework.md "Bruegal Ironknuckle (rare)" (BR1-BR5, SP 512-711); handoff section 3.5
 * D2 digest, 3.6, 3.8 (his cell), 3.9 drill rows 2 and 3, 3.10 (VR), section 7 #18 A (his spawn moves to the cell's
 * open floor: data/sql/updates/pending_db_world/rev_bruegal_ironknuckle_stormwind_stockade.sql) and section 10.
 * Replaces SmartAI 1720 (its only row, the 70% despawn at AI init, is dropped by WP-S0's rev: the instance's saved
 * DATA_BRUEGAL_ROLL replaces it). He has no stock spells, lines or hostages (ruling 12). Bound by
 * apps/dbc-tools source/npcs/stormwind_stockade/bruegal_ironknuckle.py. Pure rules: BruegalLogic.h.
 *
 *   BR1 Cuffed Together  at 5 s, then every 20 s (heroic 12 s): Slap on the Cuffs, a 1.5 s bar and emote line 1; at
 *                        its end two random players (the tank included) are cuffed for 12 s: a chain beam joins them
 *                        and each is whispered the partner's name. Past 8 yd (after the first 3 s) the chain snaps
 *                        taut: both are dragged to their midpoint (clamped to the cell's floor, rule 44) and take 30%
 *                        Physical plus Weakened; it can snap again 3 s later. Bots: a carried 8 yd Stack per link
 *                        (anchored on one end, the other end its only carrier), registered with the bar.
 *                        Heroic (Chain Gang): the cuffs never come off; each cuffing adds one more player, linked to
 *                        the last one added; once nobody is left to add, every cuffing shortens every link by 1 yd
 *                        (Cancel and re-register the Stacks; technical floor 1 yd, logged). One snap drags the whole
 *                        gang to its middle for 40%. Yell line 5 when the fifth player is chained.
 *   BR3 Rattle the Chain heroic: each cuffing jolts every chained player for 10%, no Weakened
 *   BR2 Haymaker         at 10 s, then every 10 s: he turns to a random player (a cuffed one while any are cuffed; the
 *                        tank included), a 2 s bar and emote line 2; a 5 yd circle on that spot; at its end he lunges
 *                        to it: 40% Physical plus Weakened to everyone inside. Heroic: a second circle on another
 *                        chained player 1.5 s after the first (60% each); he lunges to each in turn
 *   BR4 Prison Shank     at 50% (heroic from the pull): emote line 3 and yell line 4 (heroic: the emote at the pull);
 *                        from then on every landed swing refreshes a 6 s bleed on his target, 2% of the tank row a
 *                        second (not stacking, not dispellable, armor-free)
 *
 * Boss data: no kill order, no interrupt, no dispel. Every timer runs on the AI's own clock; one beat at a time (rule
 * 11). Every firing logs one INFO line "stockade-build bruegal <mechanic> ... hp=<pct> t=<s>"; `.dbtest stockade
 * bruegal ...` fires one on demand.
 */

#include "ArenaGuard.h"
#include "BossMechanics.h"
#include "BruegalLogic.h"
#include "Chat.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "DungeonKitFields.h"
#include "InstanceScript.h"
#include "Map.h"
#include "MotionMaster.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "ScriptedCreature.h"
#include "SpellAuras.h"
#include "StockadeKit.h"
#include "StockadeRework.h"
#include "StockadeTestCommand.h"
#include "StringFormat.h"
#include "ThreatManager.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

using namespace Acore::ChatCommands;
using namespace StockadeRework;
using namespace StockadeBruegal;
using BossMechanics::MechanicHandle;
using BossMechanics::MechanicRef;
using DungeonKit::IsHeroicMap;
using DungeonKit::PlaneOf;

namespace
{
    char constexpr kKey[] = "bruegal";

    Milliseconds Ms(uint32 ms)
    {
        return Milliseconds(ms);
    }

    // A player the fight acts on: in the world, alive, not a game master.
    bool CountsAsPlayer(Player const* player)
    {
        return player && player->IsInWorld() && player->IsAlive() && !player->IsGameMaster();
    }
}

struct boss_bruegal_ironknuckle_rework : public BossAI
{
    explicit boss_bruegal_ironknuckle_rework(Creature* creature)
        : BossAI(creature, BOSS_BRUEGAL), _arena(BruegalArena(), LeashOptions(kKey))
    {
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Encounter
    // ----------------------------------------------------------------------------------------------------------------

    void Reset() override
    {
        _Reset();
        Cleanup();
        if (me->IsAlive())
            me->SetFullHealth();    // rule 47 (RB-71)
        HoldAbsentRoll();           // after _Reset: its KillAllEvents cancels a despawn queued before it
    }

    // Section 3.2 item 7 (CLEAR1 DIAG Q3): an absent roll keeps him away. The instance's despawn at his create is a
    // queued event that _Reset cancels on his first update; this queues it again (the instance's watch backs it up).
    void HoldAbsentRoll()
    {
        InstanceScript* stockade = StockadeInstance(me);
        if (!stockade || !me->IsInWorld())
            return;
        if (!BruegalDespawnNow(stockade->GetData(DATA_BRUEGAL_ROLL), SlotState(stockade, BOSS_BRUEGAL), me->IsAlive(),
            me->IsInCombat()))
            return;
        DungeonKit::LogMechanic(kLogDungeon, kKey, "roll", "absent (despawned at reset)");
        me->DespawnOrUnsummon(Milliseconds(kBruegalDespawnDelayMs));
    }

    void JustEngagedWith(Unit* who) override
    {
        BossAI::JustEngagedWith(who);
        if (!me->IsEngaged())
            return;     // BossAI evaded

        Cleanup();      // a `.dbtest` mechanic out of combat may have left something behind
        _heroic = IsHeroicMap(me);
        _arena.Engage(me);
        OnBossPull(me, kKey);
        BossMechanics::EncounterOptions options;
        options.bossStateId = BOSS_BRUEGAL;
        Mechanic::BeginEncounter(me, options);
        Talk(SAY_AGGRO);
        _cuffDueMs = Tune::kCuffFirstMs;
        _haymakerDueMs = Tune::kHaymakerFirstMs;
        if (ShankDue(_heroic, _shankOut, me->GetHealthPct()))
            DrawShank();
        Log("engage", Acore::StringFormat("heroic={} at=({:.1f}, {:.1f}, {:.1f})", _heroic ? 1 : 0,
            me->GetPositionX(), me->GetPositionY(), me->GetPositionZ()));
    }

    void EnterEvadeMode(EvadeReason why) override
    {
        Cleanup();
        BossAI::EnterEvadeMode(why);
        if (me->IsAlive())
            me->SetFullHealth();    // rule 47 (RB-71)
    }

    void JustDied(Unit* killer) override
    {
        BossAI::JustDied(killer);
        Log("death", Acore::StringFormat("cuffings={} snaps={} haymakers={} rattles={} shanks={} shrinks={} "
            "killer={}", _cuffings, _snaps, _haymakers, _rattles, _shanks, _shrinks,
            killer ? killer->GetName() : "none"));
        Cleanup();
    }

    // Yell line 6 on a player's death, at most every 5 s.
    void KilledUnit(Unit* victim) override
    {
        if (!victim || !victim->IsPlayer())
            return;
        if (_yelledKill && _clockMs < _lastKillYellMs + kKillYellGapMs)
            return;
        Talk(SAY_KILL);
        _yelledKill = true;
        _lastKillYellMs = _clockMs;
    }

    // BR4: a landed swing refreshes the bleed on its target (a miss, a dodge and a full absorb deal 0).
    void DamageDealt(Unit* victim, uint32& damage, DamageEffectType type, SpellSchoolMask mask) override
    {
        BossAI::DamageDealt(victim, damage, type, mask);
        if (!_shankOut || type != DIRECT_DAMAGE || !damage || !victim || !victim->IsAlive() || !me->IsEngaged())
            return;
        // A refresh keeps the 1 s tick's phase (a plain triggered cast restarts it: R-1-A n2).
        me->CastSpell(victim, SPELL_PRISON_SHANK, TriggerCastFlags(TRIGGERED_FULL_MASK | TRIGGERED_NO_PERIODIC_RESET));
        ++_shanks;
    }

    void UpdateAI(uint32 diff) override
    {
        StockadeRework::NoAssist(me);   // rule 29, LESSONS L1: every tick, before UpdateVictim
        _clockMs += diff;
        if (!UpdateVictim())
            return;
        if (!_arena.Update(me, diff))
            return;     // off his arena, or nobody on it for 10 s: evading

        if (ShankDue(_heroic, _shankOut, me->GetHealthPct()))
            DrawShank();
        UpdateCuffLanding();
        UpdateChain(diff);
        UpdateHaymaker();
        UpdateBeats();
        if (me->HasUnitState(UNIT_STATE_CASTING) || _haymaker.active)
            return;
        DoMeleeAttackIfReady();
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The beats: one cast bar or Haymaker at a time; a due beat waits (rule 11: the next one at max(due + period,
    // now + period / 2))
    // ----------------------------------------------------------------------------------------------------------------

    bool Busy() const
    {
        return me->HasUnitState(UNIT_STATE_CASTING) || _haymaker.active || _cuff.pending;
    }

    void UpdateBeats()
    {
        if (Busy())
            return;
        if (_cuffDueMs && _clockMs >= _cuffDueMs)
        {
            if (StartCuffing(nullptr))
                _cuffDueMs = NextDue(_cuffDueMs, _clockMs, Tune::kCuffEveryMs(_heroic));
            else
                _cuffDueMs = _clockMs + Tune::kRetryMs;
            return;
        }
        if (_haymakerDueMs && _clockMs >= _haymakerDueMs)
        {
            if (StartHaymaker(nullptr))
                _haymakerDueMs = NextDue(_haymakerDueMs, _clockMs, Tune::kHaymakerEveryMs);
            else
                _haymakerDueMs = _clockMs + Tune::kRetryMs;
        }
    }

    // ----------------------------------------------------------------------------------------------------------------
    // BR1 Cuffed Together (and BR3 Rattle the Chain on heroic)
    // ----------------------------------------------------------------------------------------------------------------

    // The bar and the bots' Stacks now; the cuffs land at the bar's end (UpdateCuffLanding). `forced` (the `.dbtest`
    // player) is one of the new pair, or the heroic chain's next link. False: the bar was refused (retry in 1 s).
    // True with nothing done: nobody to cuff (logged; the beat keeps its cadence).
    bool StartCuffing(Player* forced)
    {
        std::vector<Player*> const fighters = Fighters();
        std::vector<ObjectGuid> fresh;
        bool shrink = false;
        if (_heroic && _chain.Size() >= 2)
        {
            // the chain grows by one: a random unchained player, linked to the last one added
            std::vector<Player*> free;
            for (Player* p : fighters)
                if (!_chain.Contains(p->GetGUID().GetRawValue()))
                    free.push_back(p);
            if (forced && std::find(free.begin(), free.end(), forced) != free.end())
                fresh.push_back(forced->GetGUID());
            else if (!free.empty())
                fresh.push_back(free[urand(0, uint32(free.size()) - 1)]->GetGUID());
            shrink = fresh.empty();     // nobody left to add: the chain shortens
        }
        else
        {
            // a new pair (heroic: the chain's first two, or one more for a lone survivor of it)
            uint32 const want = _heroic && _chain.Size() == 1 ? 1 : 2;
            // normal: a new pair from everyone (the last pair's cuffs are off by now); heroic: the unchained
            auto const eligible = [this](Player const* p)
            {
                return !_heroic || !_chain.Contains(p->GetGUID().GetRawValue());
            };
            std::vector<Player*> pool;
            for (Player* p : fighters)
                if (eligible(p) && p != forced)
                    pool.push_back(p);
            if (CountsAsPlayer(forced) && eligible(forced))
                fresh.push_back(forced->GetGUID());
            while (fresh.size() < want && !pool.empty())
            {
                uint32 const i = urand(0, uint32(pool.size()) - 1);
                fresh.push_back(pool[i]->GetGUID());
                pool.erase(pool.begin() + i);
            }
            if (fresh.size() < want)
            {
                Log("cuffs-skip", Acore::StringFormat("fighters={} chained={}", fighters.size(), _chain.Size()));
                return true;
            }
        }
        if (fresh.empty() && !shrink)
            return true;

        SpellCastResult const result = me->CastSpell(me, SPELL_SLAP_ON_THE_CUFFS, false);
        if (result != SPELL_CAST_OK)
        {
            Log("cuffs-refused", Acore::StringFormat("result={}", uint32(result)));
            return false;
        }
        if (!fresh.empty())
            Talk(EMOTE_CUFFS);

        _cuff = CuffState();
        _cuff.pending = true;
        _cuff.landAtMs = _clockMs + Tune::kCuffCastMs;
        _cuff.fresh = fresh;
        _cuff.shrink = shrink;
        ++_cuffings;

        // The bots' Stacks with the bar (the drill's 4.5 s: the bar and the 3 s to close).
        std::vector<uint64> planned = _chain.Members();
        if (!_heroic)
            planned.clear();
        for (ObjectGuid const& guid : fresh)
            planned.push_back(guid.GetRawValue());
        float const yd = shrink ? LinkYdAfter(_shrinks + 1) : _linkYd;
        SyncLinks(planned, yd, LinkWarnMs());

        std::string names;
        for (ObjectGuid const& guid : fresh)
            if (Player* p = ObjectAccessor::GetPlayer(*me, guid))
                names += " " + p->GetName();
        Log("cuffs", Acore::StringFormat("n={} chain={} shrink={} link={:.0f}{}{}", _cuffings, planned.size(),
            shrink ? 1 : 0, yd, names.empty() ? "" : " new:", names));
        return true;
    }

    // The bar has ended: the cuffs land (the chain, the auras, the beams, the whispers; heroic: the shrink and the
    // Rattle).
    void UpdateCuffLanding()
    {
        if (!_cuff.pending || _clockMs < _cuff.landAtMs)
            return;
        CuffState const cuff = _cuff;
        _cuff = CuffState();
        uint64 const armAt = _clockMs + Tune::kCuffGraceMs;
        if (!_heroic)
        {
            // a new pair: the last one's cuffs off (its Stack was replaced at the bar's start)
            for (uint64 id : _chain.Members())
                if (Player* p = PlayerOf(id, false))
                    StripCuffs(p);
            _chain.Clear();
            for (ObjectGuid const& guid : cuff.fresh)
                if (CountsAsPlayer(ObjectAccessor::GetPlayer(*me, guid)))
                    _chain.Append(guid.GetRawValue(), armAt);
            if (_chain.Size() < 2)
            {
                EndCuffs("fizzle");
                return;
            }
            _cuffEndsAtMs = _clockMs + Tune::kCuffMs;
        }
        else
        {
            for (ObjectGuid const& guid : cuff.fresh)
                if (CountsAsPlayer(ObjectAccessor::GetPlayer(*me, guid)))
                    _chain.Append(guid.GetRawValue(), armAt);
            if (cuff.shrink && _chain.Links())
            {
                ++_shrinks;
                _linkYd = LinkYdAfter(_shrinks);
                _chain.ArmAll(armAt);
                if (LinkAtFloor(_shrinks) && !_loggedFloor)
                {
                    _loggedFloor = true;
                    Log("chain-ceiling", Acore::StringFormat("link={:.0f} shrinks={} (technical floor, rule 48)",
                        _linkYd, _shrinks));
                }
            }
        }
        ReassertCuffs(true);
        SyncLinks(_chain.Members(), _linkYd, Tune::kCuffGraceMs);

        // Each new player is whispered the partner (the neighbors in the chain).
        for (ObjectGuid const& guid : cuff.fresh)
            if (Player* p = PlayerOf(guid.GetRawValue()); p && _chain.Contains(guid.GetRawValue()))
                WhisperPartners(p);

        if (_heroic && _chain.Size() >= 2)
            Rattle();
        if (_heroic && _chain.Size() >= Tune::kChainMax && !_yelledFullChain)
        {
            _yelledFullChain = true;
            Talk(SAY_FULL_CHAIN);
        }
        Log("cuffs-land", Acore::StringFormat("chain={} link={:.0f} shrinks={}", _chain.Size(), _linkYd, _shrinks));
    }

    void WhisperPartners(Player* player)
    {
        std::string partners;
        auto const& members = _chain.Members();
        auto const it = std::find(members.begin(), members.end(), player->GetGUID().GetRawValue());
        if (it == members.end())
            return;
        std::size_t const i = std::size_t(it - members.begin());
        for (std::size_t j : { i - 1, i + 1 })
        {
            if (j >= members.size())
                continue;
            if (Player* other = PlayerOf(members[j]))
                partners += (partners.empty() ? "" : " and ") + other->GetName();
        }
        if (partners.empty())
            return;
        me->Whisper(Acore::StringFormat("You are cuffed to {}. Stay within {:.0f} yards!", partners, _linkYd),
            LANG_UNIVERSAL, player, true);
    }

    // BR3 (heroic): every chained player takes 10%, no Weakened.
    void Rattle()
    {
        GuidSet targets;
        for (uint64 id : _chain.Members())
            if (Player* p = PlayerOf(id))
                targets.insert(p->GetGUID());
        if (targets.empty())
            return;
        DungeonKit::RegistryHitSpec spec;
        spec.pct = Tune::kRattlePct;
        spec.tankPct = Tune::kRattlePct;
        spec.school = SPELL_SCHOOL_NORMAL;
        spec.spellId = SPELL_RATTLE_THE_CHAIN;
        spec.weakened = false;
        spec.tag = TAG_RATTLE;
        Track(DungeonKit::RegistryHit(me, targets, spec));
        ++_rattles;
        Log("rattle", Acore::StringFormat("chained={} pct={:.0f}", targets.size(), Tune::kRattlePct));
    }

    // The cuffs of the normal pair come off (expired, a partner gone, a new pair, a reset). `why` nullptr: silent.
    void EndCuffs(char const* why)
    {
        for (uint64 id : _chain.Members())
            if (Player* p = PlayerOf(id, false))
                StripCuffs(p);
        _chain.Clear();
        SyncLinks({}, _linkYd, 0);
        _cuffEndsAtMs = 0;
        if (why)
            Log("cuffs-off", why);
    }

    void StripCuffs(Player* player)
    {
        player->RemoveAurasDueToSpell(SPELL_CUFFED, me->GetGUID());
        player->RemoveAurasDueToSpell(SPELL_CUFF_CHAIN);
    }

    // Every 250 ms: a member gone leaves the chain (its neighbors join with a fresh 3 s); the normal cuffs expire; the
    // auras are reasserted every 1 s (rule 25); a stretched armed link snaps.
    void UpdateChain(uint32 diff)
    {
        if (_cuffEndsAtMs && _clockMs >= _cuffEndsAtMs)
            EndCuffs("expired");
        if (_chain.Empty())
            return;
        _reassertMs += diff;
        _snapCheckMs += diff;
        if (_snapCheckMs < Tune::kSnapCheckMs)
            return;
        _snapCheckMs = 0;

        bool changed = false;
        for (uint64 id : std::vector<uint64>(_chain.Members()))
        {
            Player* p = PlayerOf(id);
            if (p)
                continue;
            std::optional<std::size_t> joined;
            _chain.Remove(id, _clockMs + Tune::kCuffGraceMs, &joined);
            if (Player* gone = PlayerOf(id, false))
                StripCuffs(gone);
            for (uint64 other : _chain.Members())
                if (Player* q = PlayerOf(other, false))
                    q->RemoveAurasDueToSpell(SPELL_CUFF_CHAIN, ObjectGuid(id));
            changed = true;
            Log("chain-leave", Acore::StringFormat("left={} chain={} joined={}", id, _chain.Size(),
                joined ? int32(*joined) : -1));
        }
        if (!_heroic && changed)
        {
            EndCuffs("partner-gone");
            return;
        }
        if (changed)
        {
            ReassertCuffs(false);
            SyncLinks(_chain.Members(), _linkYd, Tune::kCuffGraceMs);
        }
        if (_reassertMs >= Tune::kReassertMs)
        {
            _reassertMs = 0;
            ReassertCuffs(_heroic);
        }

        std::vector<Vec2> at;
        for (uint64 id : _chain.Members())
            if (Player* p = PlayerOf(id))
                at.push_back(PlaneOf(p));
        if (std::optional<std::size_t> link = SnappingLink(_chain, at, _linkYd, _clockMs, _lastSnapMs))
            Snap(*link, at);
    }

    // Rule 25: each chained player wears Cuffed (from him) and, past the first, the chain beam from the previous one
    // (link end A as the beam's caster). `refresh`: the heroic cuffs never come off (their 12 s restarts).
    void ReassertCuffs(bool refresh)
    {
        auto const& members = _chain.Members();
        for (std::size_t i = 0; i < members.size(); ++i)
        {
            Player* p = PlayerOf(members[i]);
            if (!p)
                continue;
            if (Aura* cuffed = p->GetAura(SPELL_CUFFED, me->GetGUID()))
            {
                if (refresh)
                    cuffed->RefreshDuration();
            }
            else
                me->CastSpell(p, SPELL_CUFFED, true);

            if (i == 0)
            {
                p->RemoveAurasDueToSpell(SPELL_CUFF_CHAIN);
                continue;
            }
            Player* prev = PlayerOf(members[i - 1]);
            if (!prev)
                continue;
            if (Aura* beam = p->GetAura(SPELL_CUFF_CHAIN, prev->GetGUID()))
            {
                if (refresh)
                    beam->RefreshDuration();
            }
            else
                me->CastSpell(p, SPELL_CUFF_CHAIN, TRIGGERED_FULL_MASK, nullptr, nullptr, prev->GetGUID());
        }
    }

    // The snap: every chained player (normal: the pair) is dragged to the gang's middle on the floor and takes 30%
    // (heroic 40%) plus Weakened. `at` runs parallel to the members.
    void Snap(std::size_t link, std::vector<Vec2> const& at)
    {
        std::vector<Player*> victims;
        for (uint64 id : _chain.Members())
            if (Player* p = PlayerOf(id))
                victims.push_back(p);
        if (victims.size() < 2)
            return;
        float const stretched = DungeonKit::Distance(at[link], at[link + 1]);
        Position const dest = SnapDestination(GangMiddle(at), victims);
        GuidSet targets;
        for (std::size_t i = 0; i < victims.size(); ++i)
        {
            Player* p = victims[i];
            Player* neighbor = victims[i ? i - 1 : 1];
            me->CastSpell(p, SPELL_SNAP_DRAG, TRIGGERED_FULL_MASK, nullptr, nullptr, neighbor->GetGUID());
            DungeonKit::JumpTo(p, dest, Tune::kDragSpeedXY, Tune::kDragMinSpeedZ);
            targets.insert(p->GetGUID());
        }
        float const pct = Tune::kSnapPct(_heroic);
        DungeonKit::RegistryHitSpec spec;
        spec.pct = pct;
        spec.tankPct = pct;
        spec.school = SPELL_SCHOOL_NORMAL;
        spec.spellId = SPELL_SNAPPED_TAUT;
        spec.weakened = true;
        spec.tag = TAG_SNAP;
        Track(DungeonKit::RegistryHit(me, targets, spec));
        _lastSnapMs = _clockMs;
        ++_snaps;
        Log("snap", Acore::StringFormat("link={} stretched={:.1f} max={:.0f} dragged={} to=({:.1f}, {:.1f}) pct={:.0f}",
            link, stretched, _linkYd, victims.size(), dest.GetPositionX(), dest.GetPositionY(), pct));
    }

    // Rule 44: the middle clamped to the cell's floor, then the fallbacks, the first with a floor and line of sight
    // from every dragged player (the partition); the clamped middle when none has.
    Position SnapDestination(Vec2 middle, std::vector<Player*> const& victims) const
    {
        std::vector<Vec2> const candidates = SnapCandidates(middle);
        std::optional<Position> first;
        for (Vec2 const& c : candidates)
        {
            float const z = FloorZ(c);
            Position const p(c.x, c.y, z);
            if (!first)
                first = p;
            bool seen = true;
            for (Player* v : victims)
                if (!v->IsWithinLOS(p.GetPositionX(), p.GetPositionY(), p.GetPositionZ()))
                    seen = false;
            if (seen)
                return p;
        }
        return *first;
    }

    // The vmap floor under a cell point (rule 51), the cell's DB floor when the map has none near it.
    float FloorZ(Vec2 p) const
    {
        float const h = me->GetMap()->GetHeight(me->GetPhaseMask(), p.x, p.y, kCellFloorZ + 2.f, true, 6.f);
        if (h <= INVALID_HEIGHT + 1.f || std::fabs(h - kCellFloorZ) > 3.f)
            return kCellFloorZ;
        return h + 0.1f;
    }

    // The bots' carried Stacks for `members` (link i: anchored on member i, member i + 1 its only carrier) at `yd`:
    // registrations that still match (the same pair and length) are kept; the rest are canceled; the missing ones are
    // registered with `warnMs` (heroic links for the whole fight, a normal pair for its 9 s after the grace).
    void SyncLinks(std::vector<uint64> const& members, float yd, uint32 warnMs)
    {
        std::vector<LinkReg> keep;
        std::vector<std::pair<uint64, uint64>> wanted;
        for (std::size_t i = 1; i < members.size(); ++i)
            wanted.emplace_back(members[i - 1], members[i]);
        for (LinkReg const& reg : _links)
        {
            bool const still = std::find(wanted.begin(), wanted.end(), std::make_pair(reg.a, reg.b)) != wanted.end()
                && reg.yd == yd;
            if (still)
                keep.push_back(reg);
            else
                Mechanic::Cancel(me, reg.handle);
        }
        for (auto const& [a, b] : wanted)
        {
            bool const have = std::any_of(keep.begin(), keep.end(), [a, b](LinkReg const& r)
            {
                return r.a == a && r.b == b;
            });
            if (have || !warnMs)
                continue;
            Player* anchor = PlayerOf(a);
            Player* carrier = PlayerOf(b);
            if (!anchor || !carrier)
                continue;
            BossMechanics::Eligibility partner;
            partner.carriers.insert(carrier->GetGUID());
            partner.playersOnly = true;
            uint32 const persist = _heroic ? Tune::kHeroicLinkMs : NormalLinkPersistMs();
            MechanicRef ref = Mechanic::Stack(me, anchor, yd, Ms(warnMs));
            ref.AnchorOn(anchor).Eligible(partner).Persistent(Ms(persist), Ms(Tune::kStackTickMs))
                .Within(BruegalFloorBounds()).Tag(LinkTag(_heroic, yd));
            keep.push_back({ a, b, yd, ref.Handle() });
        }
        _links = std::move(keep);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // BR2 Haymaker
    // ----------------------------------------------------------------------------------------------------------------

    // The first wind-up: the bar, the emote and the first circle; heroic: the second follows at the first's landing.
    bool StartHaymaker(Player* forced)
    {
        Player* target = CountsAsPlayer(forced) ? forced : PickHaymakerTarget(ObjectGuid::Empty);
        if (!target)
            return false;
        me->StopMoving();
        me->SetFacingToObject(target);
        SpellCastResult const result = me->CastSpell(me, SPELL_HAYMAKER_CAST, false);
        if (result != SPELL_CAST_OK)
        {
            Log("haymaker-refused", Acore::StringFormat("result={}", uint32(result)));
            return false;
        }
        _haymaker = HaymakerState();
        _haymaker.active = true;
        _haymaker.count = Tune::kHaymakerCount(_heroic);
        _haymaker.first = target->GetGUID();
        AimHaymaker(target, Tune::kHaymakerCastMs);
        _haymaker.secondAtMs = _clockMs + Tune::kHaymakerCastMs;
        return true;
    }

    // A circle on `target`'s spot now, landing in `warnMs`; he lunges to it when it lands.
    void AimHaymaker(Player* target, uint32 warnMs)
    {
        if (_haymaker.aimed >= _haymaker.swings.size())
            return;
        Position const spot = target->GetPosition();
        float const pct = Tune::kHaymakerPct(_heroic);
        MechanicRef ref = Mechanic::Circle(me, spot, Tune::kHaymakerRadiusYd, Ms(warnMs));
        ref.Damage(pct).TankDamage(pct).School(SPELL_SCHOOL_NORMAL).Spell(SPELL_HAYMAKER).Weakened()
            .Within(BruegalFloorBounds()).Tag(HaymakerTag(_heroic, _linkYd));
        ref.OnResolve(OnBruegal([](boss_bruegal_ironknuckle_rework& ai, BossMechanics::ResolveResult const& result)
        {
            ai._haymakerHits += uint32(result.hits.size());
        }));
        Track(ref.Handle());
        Talk(EMOTE_HAYMAKER, target);
        HaymakerState::Swing& swing = _haymaker.swings[_haymaker.aimed++];
        swing.spot = spot;
        swing.landAtMs = _clockMs + warnMs;
        ++_haymakers;
        Log("haymaker", Acore::StringFormat("n={}/{} target={} tank={} chained={} pct={:.0f} warn={}",
            _haymaker.aimed, _haymaker.count, target->GetName(), target == me->GetVictim() ? 1 : 0,
            _chain.Contains(target->GetGUID().GetRawValue()) ? 1 : 0, pct, warnMs));
    }

    // A random fighter: a chained one while any are chained (not `exclude`), the tank included (ruling 17).
    Player* PickHaymakerTarget(ObjectGuid exclude)
    {
        std::vector<uint64> ids;
        for (Player* p : Fighters())
            ids.push_back(p->GetGUID().GetRawValue());
        std::vector<uint64> const pool = HaymakerPool(ids, _chain, exclude.GetRawValue());
        if (pool.empty())
            return nullptr;
        return PlayerOf(pool[urand(0, uint32(pool.size()) - 1)]);
    }

    void UpdateHaymaker()
    {
        if (!_haymaker.active)
            return;
        // heroic: the second circle on another chained player as the first lands
        if (_haymaker.aimed < _haymaker.count && _clockMs >= _haymaker.secondAtMs)
        {
            if (Player* second = PickHaymakerTarget(_haymaker.first))
                AimHaymaker(second, Tune::kHaymakerSecondMs);
            else
                _haymaker.count = _haymaker.aimed;
        }
        while (_haymaker.landed < _haymaker.aimed && _clockMs >= _haymaker.swings[_haymaker.landed].landAtMs)
            _haymaker.lungeEndMs = _clockMs + Lunge(_haymaker.swings[_haymaker.landed++].spot);
        // Busy until the last lunge has arrived (RB-19: no bar or facing change in the middle of the charge); then he
        // goes back to his top threat target (the chase resumes), threat unchanged.
        if (_haymaker.landed >= _haymaker.count && _clockMs >= _haymaker.lungeEndMs)
            _haymaker.active = false;
    }

    // The lunge to a landed circle's spot; returns its travel time (ms) plus a short settle.
    uint32 Lunge(Position const& spot)
    {
        me->CastSpell(me, SPELL_HAYMAKER_LUNGE, true);
        me->GetMotionMaster()->MoveCharge(spot.GetPositionX(), spot.GetPositionY(), spot.GetPositionZ(),
            Tune::kLungeSpeed, EVENT_CHARGE, nullptr, true);
        float const yd = me->GetExactDist2d(spot.GetPositionX(), spot.GetPositionY());
        return uint32(yd / Tune::kLungeSpeed * 1000.f) + Tune::kLungeSettleMs;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // BR4 Prison Shank
    // ----------------------------------------------------------------------------------------------------------------

    void DrawShank()
    {
        _shankOut = true;
        Talk(EMOTE_SHANK);
        if (!_heroic)
            Talk(SAY_SHANK);
        me->CastSpell(me, SPELL_PRISON_SHANK_DRAW, true);
        Log("shank", Acore::StringFormat("heroic={}", _heroic ? 1 : 0));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // `.dbtest stockade bruegal` entry points (the numbers are the map's difficulty)
    // ----------------------------------------------------------------------------------------------------------------

    enum class TestMechanic : uint8
    {
        Cuff,
        Haymaker,
        Shank,
        Snap,
    };

    // An empty string when fired; otherwise why not. `who` is the GM's selected player (or the GM).
    std::string TestFire(TestMechanic mechanic, Player* who)
    {
        if (!me->IsEngaged())
            return "Bruegal must be in combat (the picks read his threat list, the mechanics his encounter).";
        Player* forced = CountsAsPlayer(who) ? who : nullptr;
        switch (mechanic)
        {
            case TestMechanic::Cuff:
                if (Busy())
                    return "He is casting or swinging already.";
                if (!StartCuffing(forced))
                    return "The bar was refused (see the log).";
                break;
            case TestMechanic::Haymaker:
                if (Busy())
                    return "He is casting or swinging already.";
                if (!StartHaymaker(forced))
                    return "Nobody to swing at.";
                break;
            case TestMechanic::Shank:
                if (_shankOut)
                    return "The shank is out already.";
                DrawShank();
                break;
            case TestMechanic::Snap:
            {
                if (_chain.Links() == 0)
                    return "Nobody is cuffed.";
                std::vector<Vec2> at;
                for (uint64 id : _chain.Members())
                    if (Player* p = PlayerOf(id))
                        at.push_back(PlaneOf(p));
                if (at.size() != _chain.Size())
                    return "A cuffed player is gone (the chain updates within 250 ms).";
                Snap(0, at);
                break;
            }
        }
        return {};
    }

    bool HeroicMap() const { return IsHeroicMap(me); }

    std::string TestState() const
    {
        std::string chain;
        for (uint64 id : _chain.Members())
            if (Player* p = PlayerOf(id, false))
                chain += " " + p->GetName();
        return Acore::StringFormat("t={}s heroic={} hp={:.1f} cuffings={} chain={}{} link={:.0f} shrinks={} snaps={} "
            "haymakers={} hits={} rattles={} shank={} bleeds={} links={} live={}", _clockMs / 1000, _heroic ? 1 : 0,
            me->GetHealthPct(), _cuffings, _chain.Size(), chain, _linkYd, _shrinks, _snaps, _haymakers, _haymakerHits,
            _rattles, _shankOut ? 1 : 0, _shanks, _links.size(), _live.size());
    }

private:
    struct CuffState
    {
        bool pending = false;           // the bar runs: the cuffs land at landAtMs
        uint64 landAtMs = 0;
        std::vector<ObjectGuid> fresh;  // the players it cuffs (normal: the pair; heroic: the next link)
        bool shrink = false;            // heroic: nobody left to add, every link shortens
    };

    struct HaymakerState
    {
        struct Swing
        {
            Position spot;
            uint64 landAtMs = 0;
        };

        bool active = false;
        uint32 count = 1;
        uint32 aimed = 0;
        uint32 landed = 0;
        uint64 secondAtMs = 0;
        uint64 lungeEndMs = 0;
        ObjectGuid first;
        std::array<Swing, 2> swings;
    };

    struct LinkReg
    {
        uint64 a = 0;
        uint64 b = 0;
        float yd = 0.f;
        MechanicHandle handle;
    };

    void Log(char const* mechanic, std::string const& detail) const
    {
        DungeonKit::LogMechanic(kLogDungeon, kKey, mechanic, Acore::StringFormat("{} hp={:.1f} t={:.1f}", detail,
            me->GetHealthPct(), float(_clockMs) / 1000.f));
    }

    // A chained player by raw guid: alive and in his map (`fighting`), else just in the world (to strip auras).
    Player* PlayerOf(uint64 id, bool fighting = true) const
    {
        Player* p = ObjectAccessor::GetPlayer(*me, ObjectGuid(id));
        if (!p || !p->IsInWorld() || p->GetMap() != me->GetMap())
            return nullptr;
        if (fighting && !CountsAsPlayer(p))
            return nullptr;
        return p;
    }

    // The players the fight acts on: on his threat list, alive, in his map and on the cell's floor (rule 5: a corpse
    // runner or someone left in the corridor is never picked).
    std::vector<Player*> Fighters() const
    {
        std::vector<Player*> out;
        Arena const arena = BruegalArena();
        for (ThreatReference const* ref : me->GetThreatMgr().GetUnsortedThreatList())
        {
            Unit* unit = ref->GetVictim();
            Player* player = unit ? unit->ToPlayer() : nullptr;
            if (!CountsAsPlayer(player) || !player->IsInMap(me))
                continue;
            if (!arena.Contains(PlaneOf(player), player->GetPositionZ()))
                continue;
            out.push_back(player);
        }
        return out;
    }

    // Runs `fn(ai, result)` on this boss when the registry calls back, if he is still there. Captures the map and the
    // guid only (a lambda the registry keeps must not hold a Unit*).
    template <typename Fn>
    std::function<void(BossMechanics::ResolveResult const&)> OnBruegal(Fn fn)
    {
        Map* map = me->GetMap();
        ObjectGuid const guid = me->GetGUID();
        return [map, guid, fn](BossMechanics::ResolveResult const& result)
        {
            if (boss_bruegal_ironknuckle_rework* ai = From(map, guid))
                fn(*ai, result);
        };
    }

    static boss_bruegal_ironknuckle_rework* From(Map* map, ObjectGuid guid)
    {
        if (!map)
            return nullptr;
        Creature* boss = map->GetCreature(guid);
        if (!boss || !boss->IsAIEnabled)
            return nullptr;
        return dynamic_cast<boss_bruegal_ironknuckle_rework*>(boss->AI());
    }

    void Track(MechanicHandle handle)
    {
        if (!handle)
            return;
        _live.push_back(handle);
        if (_live.size() > 64)      // the oldest ones resolved long ago
            _live.erase(_live.begin(), _live.begin() + 32);
    }

    // The pull's state (reset, evade, death, a new pull; RB-1): nothing registered, no aura of his on anyone, the
    // chain empty, every clock stopped, every latch open.
    void Cleanup()
    {
        for (LinkReg const& reg : _links)
            Mechanic::Cancel(me, reg.handle);
        _links.clear();
        for (MechanicHandle const& handle : _live)
            Mechanic::Cancel(me, handle);
        _live.clear();
        for (uint64 id : _chain.Members())
            if (Player* p = PlayerOf(id, false))
                StripCuffs(p);
        _chain.Clear();
        if (instance)
            for (uint32 const spell : { uint32(SPELL_CUFFED), uint32(SPELL_CUFF_CHAIN), uint32(SPELL_PRISON_SHANK) })
                instance->DoRemoveAurasDueToSpellOnPlayers(spell);
        _cuff = CuffState();
        _haymaker = HaymakerState();
        _clockMs = 0;
        _cuffDueMs = 0;
        _haymakerDueMs = 0;
        _cuffEndsAtMs = 0;
        _lastSnapMs = 0;
        _snapCheckMs = 0;
        _reassertMs = 0;
        _lastKillYellMs = 0;
        _linkYd = Tune::kLinkYd;
        _shrinks = 0;
        _cuffings = 0;
        _snaps = 0;
        _haymakers = 0;
        _haymakerHits = 0;
        _rattles = 0;
        _shanks = 0;
        _shankOut = false;
        _yelledKill = false;
        _yelledFullChain = false;
        _loggedFloor = false;
        _arena.Reset();
    }

    DungeonKit::ArenaGuard _arena;
    Chain _chain;
    CuffState _cuff;
    HaymakerState _haymaker;
    std::vector<LinkReg> _links;
    std::vector<MechanicHandle> _live;
    uint64 _clockMs = 0;            // ms since the pull: every timer of the fight
    uint64 _cuffDueMs = 0;          // 0: stopped
    uint64 _haymakerDueMs = 0;
    uint64 _cuffEndsAtMs = 0;       // normal: the pair's cuffs come off
    uint64 _lastSnapMs = 0;
    uint64 _lastKillYellMs = 0;
    uint32 _snapCheckMs = 0;
    uint32 _reassertMs = 0;
    float _linkYd = Tune::kLinkYd;
    uint32 _shrinks = 0;
    uint32 _cuffings = 0;
    uint32 _snaps = 0;
    uint32 _haymakers = 0;
    uint32 _haymakerHits = 0;
    uint32 _rattles = 0;
    uint32 _shanks = 0;
    bool _heroic = false;
    bool _shankOut = false;
    bool _yelledKill = false;
    bool _yelledFullChain = false;
    bool _loggedFloor = false;
};

namespace
{
    boss_bruegal_ironknuckle_rework* FindBruegalAI(ChatHandler* handler)
    {
        Creature* boss = StockadeTest::FindBoss(handler, NPC_BRUEGAL);
        if (!boss)
            return nullptr;
        auto* ai = boss->IsAIEnabled ? dynamic_cast<boss_bruegal_ironknuckle_rework*>(boss->AI()) : nullptr;
        if (!ai)
            handler->SendErrorMessage("{}", "Bruegal is not running boss_bruegal_ironknuckle_rework (check the "
                "ScriptName, or `.dbtest stockade spawn bruegal present`).");
        return ai;
    }

    bool Fire(ChatHandler* handler, boss_bruegal_ironknuckle_rework::TestMechanic mechanic, char const* what)
    {
        boss_bruegal_ironknuckle_rework* ai = FindBruegalAI(handler);
        if (!ai)
            return false;
        Player* who = handler->GetSession() ? handler->getSelectedPlayerOrSelf() : nullptr;
        std::string const error = ai->TestFire(mechanic, who);
        if (!error.empty())
        {
            handler->SendErrorMessage("{}", error);
            return false;
        }
        handler->PSendSysMessage("Bruegal: {} fired ({}).", what,
            ai->HeroicMap() ? "heroic numbers" : "normal numbers");
        return true;
    }

    bool HandleInfo(ChatHandler* handler)
    {
        return StockadeTest::ShowBossInfo(handler, NPC_BRUEGAL, BOSS_BRUEGAL);
    }

    bool HandleState(ChatHandler* handler)
    {
        boss_bruegal_ironknuckle_rework* ai = FindBruegalAI(handler);
        if (!ai)
            return false;
        handler->PSendSysMessage("Bruegal: {}", ai->TestState());
        return true;
    }

    bool HandleCuff(ChatHandler* handler)
    {
        return Fire(handler, boss_bruegal_ironknuckle_rework::TestMechanic::Cuff,
            "Slap on the Cuffs (BR1: the selected player and a random one; heroic: the next link, or a shrink)");
    }

    bool HandleHaymaker(ChatHandler* handler)
    {
        return Fire(handler, boss_bruegal_ironknuckle_rework::TestMechanic::Haymaker,
            "Haymaker (BR2: a 5 yd circle on the selected player, else random; heroic: a second on a chained one)");
    }

    bool HandleShank(ChatHandler* handler)
    {
        return Fire(handler, boss_bruegal_ironknuckle_rework::TestMechanic::Shank,
            "Prison Shank (BR4: his swings bleed from now on)");
    }

    bool HandleSnap(ChatHandler* handler)
    {
        return Fire(handler, boss_bruegal_ironknuckle_rework::TestMechanic::Snap,
            "the snap (BR1: the chain dragged to its middle now, ignoring the grace and the lockout)");
    }

    // `.dbtest stockade bruegal <sub>`: the numbers are the map's difficulty. `.dbtest stockade spawn bruegal present`
    // (WP-S0) brings him up when the roll left him out.
    ChatCommandTable const& TestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info",     HandleInfo,     SEC_GAMEMASTER, Console::No },
            { "state",    HandleState,    SEC_GAMEMASTER, Console::No },
            { "cuff",     HandleCuff,     SEC_GAMEMASTER, Console::No },
            { "haymaker", HandleHaymaker, SEC_GAMEMASTER, Console::No },
            { "shank",    HandleShank,    SEC_GAMEMASTER, Console::No },
            { "snap",     HandleSnap,     SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_boss_bruegal_ironknuckle_rework()
{
    RegisterDungeonReworkCreatureAI(boss_bruegal_ironknuckle_rework, StockadeRework::kInstanceScriptName);
    StockadeTest::RegisterBoss("bruegal", TestCommands());
}
