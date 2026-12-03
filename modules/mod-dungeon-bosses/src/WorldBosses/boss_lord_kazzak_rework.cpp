/*
 * mod-dungeon-bosses, T1 world bosses W2: Lord Kazzak (12397, map 0, the Blasted Lands), ScriptName
 * boss_lord_kazzak_rework. Build spec: docs/dungeons/world-bosses-t1-rework.md "## Lord Kazzak" (KZ1-KZ15), rulings 9,
 * 26-44; HANDOFF section 3.7.2, section 3.5 rules 1-39 and the kick and dispel table, section 7 #10 A, #11 A, #18 A,
 * #24 A, #26 A, #27 A, section 10 (STAGE-G1 Q1: Brand is one Soak per bearer). Replaces SmartAI 12397 (17 rows, dropped
 * with AIName by the W2 rev): Shadow Bolt Volley 30354, Thunderclap 36706, Void Bolt 21066, Mark of Kazzak 21056,
 * Twisted Reflection 21063 and Frenzy 32964 are no longer cast (their reworked forms are copies in the slice); Cleave
 * 31779 is cast unchanged. The frame (WorldBossKit::OpenWorldBossAI) owns the count, the health per player, the 50 yd
 * leash at the pull point, the Siphoned Soul lockout (KZ14), the scope, the loot and the 3 day respawn. Bound by
 * apps/dbc-tools source/npcs/world_bosses_t1/lord_kazzak.py; numbers in KazzakLogic.h; texts in the W2 rev.
 *
 *   KZ1   The Doom Clock: Supreme Mode on him for 4 min from the pull; failures bite it; at zero a 30% volley a second.
 *   KZ2   Capture Soul: a shade that reaches him heals him 95,000 and takes 10 s; a player who dies within 50 yd
 *         heals him 47,500 at once and leaves a death shade where they fell.
 *   KZ3   Shadow Bolt Volley: 15% to everyone every 8 s.
 *   KZ4   Twisted Reflection: after every second volley, 1 per 5 (never a tank; players with no wave job first),
 *         Magic, 45 s; a hit on a bearer heals him 33,000 (a normal heal: healing reduction on him cuts it).
 *   KZ5   Mark of Kazzak: from 0:10 every 20 s, 1 per 5 (never a tank), Curse, 8 s: the carrier 25%, the others
 *         within 10 yd 50% and a 5 s bite; a removed curse cancels it.
 *   KZ6/7 Brand of the Legion: with the Marks, 1 per 10 (tanks included), 8 yd: 200% split among everyone inside,
 *         fewer than four a 5 s bite; Legion's Scar makes a second Brand within 1 s eleven-fold. A dead or released
 *         bearer's Brand fizzles.
 *   KZ8   Frenzy at 1:00, 2:00, 3:00: +30% damage done for 10 s, a volley every 2 s (19.5%).
 *   KZ9   Fel rifts as each Frenzy starts: 1 per 10, 25 yd out on ground bearings, at least 16 yd apart; 5 s later an
 *         infernal lands (8 yd, 50%).
 *   KZ10  Kazzak's Infernal: 100,000, the off tank's; Immolation 10% every 2 s within 8 yd (a zone for ranged and
 *         healers, section 7 #11 A; melee and the off tank stand in it).
 *   KZ11  Soul Harvest at 0:30, 1:30, 2:30: 1 per 5 (tanks included); a shade 30 yd out on that player's bearing walks
 *         in over about 12 s.
 *   KZ12  Void Bolt every 16 s: 1.5 s cast on the current tank, 60% of the tank row; Voidbound +50% Shadow taken 20 s;
 *         a bolt on a tank still Voidbound (a missed swap) is capped at 75% of the tank's max health.
 *   KZ13  Thunderclap every 10 to 14 s: 15% within 20 yd, attack speed -30% for 10 s, not Magic.
 *   KZ15  Cleave: stock 31779 every 8 to 12 s.
 *
 * Every mechanic logs one INFO line "world-bosses kazzak <mechanic> ..." (SIM-K parses them); `.wbtest mech kazzak
 * <mechanic>` fires one (volley, twisted, marks, harvest, frenzy, rifts, voidbolt, thunderclap, soul); `.wbtest state`
 * prints the clock, the timers and the live units. Every area hit of his own is limited to units already fighting him
 * (section 3.5 rule 27, WorldBossKit::InFight); the registry's hits are BM-W2's owner scope.
 *
 * Mirrored stock code (AGENTS.md credit rule): spell_kazzak_twisted_reflection follows the proc pattern of
 * src/server/scripts/Outland/boss_doomlord_kazzak.cpp spell_twisted_reflection (PreventDefaultAction, damage above 0,
 * a heal cast), rewritten to heal the aura's caster (the SPEC) instead of the damage dealer.
 */

#include "BossMechanics.h"
#include "Chat.h"
#include "ChatCommand.h"
#include "Creature.h"
#include "CreatureScript.h"
#include "DungeonKit.h"
#include "KazzakLogic.h"
#include "LeashMechanics.h"
#include "Map.h"
#include "MechanicDescriptor.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "PlayerScript.h"
#include "Random.h"
#include "ScriptedCreature.h"
#include "SpellAuraEffects.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "SpellScript.h"
#include "SpellScriptLoader.h"
#include "StringFormat.h"
#include "TemporarySummon.h"
#include "ThreatManager.h"
#include "WorldBossKit.h"
#include "WorldBossesRework.h"
#include "WorldBossesTestCommand.h"
#include <algorithm>
#include <cmath>
#include <functional>
#include <list>
#include <optional>
#include <string>
#include <vector>

using namespace Acore::ChatCommands;
using namespace KazzakRework;
using BossMechanics::MechanicHandle;
using BossMechanics::MechanicRef;
using WorldBossesRework::kKazzak;
using WorldBossesRework::kLogDungeon;
using WorldBossesRework::NPC_LORD_KAZZAK;

namespace
{
    Milliseconds Ms(uint32 ms)
    {
        return Milliseconds(ms);
    }

    void LogKz(char const* mechanic, std::string const& detail = {})
    {
        DungeonKit::LogMechanic(kLogDungeon, kKazzak.key, mechanic, detail);
    }

    // The next due time of a beat (RB-17): on its grid, but never a burst of catch-ups after a stall.
    uint32 NextDue(uint32 due, uint32 period, uint32 now)
    {
        return std::max(due + period, now + period / 2);
    }

    bool CountsAsPlayer(Player const* p)
    {
        return p && p->IsInWorld() && p->IsAlive() && !p->IsGameMaster();
    }

    // Within `yd` on the plane and `zYd` in height (BM's default zTolerance): the Brand's share, the Immolation burn.
    bool WithinBand(WorldObject const* a, WorldObject const* b, float yd, float zYd)
    {
        return a->GetExactDist2d(b) <= yd && std::fabs(a->GetPositionZ() - b->GetPositionZ()) <= zYd;
    }

    std::string Names(std::vector<Player*> const& players)
    {
        std::string out;
        for (Player const* p : players)
            out += (out.empty() ? "" : ",") + std::string(p->GetName());
        return out.empty() ? std::string("-") : out;
    }

    // The marker colors by floor (V, _visuals.py KZ_*_COLOR): Mark rings red, Brand discs blue, rifts and Immolation
    // orange; never teal, white or black at Kazzak.
    BossMechanics::Color constexpr kMarkColor = BossMechanics::Color::Red;
    BossMechanics::Color constexpr kBrandColor = BossMechanics::Color::Blue;
    BossMechanics::Color constexpr kRiftColor = BossMechanics::Color::Orange;
    BossMechanics::Color constexpr kImmolationColor = BossMechanics::Color::Orange;

    // Movement point id of a shade's walk leg.
    uint32 constexpr kShadeMovePoint = 1;
    // An infernal fights inside this far from his pull point (CORE-L's per-creature leash); past it, it walks back to
    // where it landed and re-targets inside his fight (R-1 KZ m4).
    float constexpr kInfernalLeashYd = WorldBossesRework::kLeashRadius + 30.f;
    // Movement point id of an infernal's walk back.
    uint32 constexpr kInfernalHomePoint = 2;
    // An infernal still walking back after this long is lost (it despawns, logged).
    uint32 constexpr kInfernalReturnMaxMs = 20000;
    // The fight's auras are taken from players this far from the pull point at its end (never a zone sweep), and from
    // every player of the fight's seen set wherever they stand on the map (RF-1 n3).
    float constexpr kStripYd = 200.f;
    // A dead unit's corpse goes after this long (shades and infernals).
    uint32 constexpr kAddCorpseMs = 5000;
    // The live mechanic handles kept for the fight's end; the oldest (long resolved) go past the cap.
    std::size_t constexpr kHandleCap = 128;
}

struct boss_lord_kazzak_rework;

namespace
{
    boss_lord_kazzak_rework* KazzakAI(Unit* boss);
}

struct boss_lord_kazzak_rework : public WorldBossKit::OpenWorldBossAI
{
    explicit boss_lord_kazzak_rework(Creature* creature) : OpenWorldBossAI(creature, Spec()) { }

    static WorldBossKit::BossSpec Spec()
    {
        WorldBossKit::BossSpec spec;
        spec.info = &kKazzak;
        // KZ14 Siphoned Soul (rulings 28, 37): the frame marks a player who dies in the fight and releases, and puts
        // the effect on him within 50 yd while Kazzak fights.
        spec.lockoutMark = SPELL_SIPHONED_SOUL_MARK;
        spec.lockoutEffect = SPELL_SIPHONED_SOUL;
        // The distinct loot list (reference_loot_template; items/world_bosses_t1_loot.py).
        spec.lootListRef = 1700901;
        return spec;
    }

    // ---------------------------------------------------------------------------------------------------------------
    // Called from the spell scripts, the death hook and the infernal's AI (all on his map's thread)
    // ---------------------------------------------------------------------------------------------------------------

    // KZ4: a bearer took damage above 0 after absorbs.
    void TwistedHit(Unit* bearer, uint32 damage)
    {
        if (!InFight() || !bearer || !TwistedHealFor(damage))
            return;
        me->CastSpell(me, SPELL_TWISTED_HEAL, true);
        ++_f.twistedHeals;
        LogKz("twisted-heal", Acore::StringFormat("bearer={} damage={} heal={}", bearer->GetName(), damage,
            Tune::kTwistedHeal));
    }

    // KZ5: the curse left its carrier. Before the burst that is a removal (a decurse, a bubble, a death): the burst is
    // canceled (a reward, never required). His own removal at the burst comes after the burst is spent.
    void MarkRemoved(ObjectGuid carrier, AuraRemoveMode mode)
    {
        for (MarkCast& m : _f.marks)
        {
            if (m.carrier != carrier || m.done)
                continue;
            m.done = true;
            if (m.handle)
                Mechanic::Cancel(me, m.handle);
            ++_f.marksCleansed;
            LogKz("mark-cleansed", Acore::StringFormat("carrier={} mode={}", m.name, uint32(mode)));
        }
    }

    // KZ2 (ruling 43): a player of the fight died within 50 yd of him: 47,500 at once and a death shade where they
    // fell.
    void PlayerDied(Player* player)
    {
        if (!InFight() || !player || player->GetMapId() != me->GetMapId())
            return;
        ObjectGuid const guid = player->GetGUID();
        bool const killed = _f.killedByFight.erase(guid) != 0;
        if (me->GetExactDist(player) > Tune::kDeathSoulYd)
            return;
        std::optional<WorldBossKit::FightRecord> const record = WorldBossKit::FightOf(me);
        bool const seen = record && record->book.WasSeen(guid.GetRawValue());
        if (!seen && !killed)
            return;
        me->CastSpell(me, SPELL_DEATH_SOUL, true);
        ++_f.deathSouls;
        Creature* shade = SummonShade(NPC_DEATH_SHADE, player->GetPosition(), Tune::kDeathShadeHealth, "death");
        LogKz("death-soul", Acore::StringFormat("player={} heal={} shade={}", player->GetName(), Tune::kDeathSoulHeal,
            shade ? 1 : 0));
    }

    // The killing blow came from him or a unit of his (a player killed within 1 s of joining counts too).
    void NoteKilledByFight(Player* player)
    {
        if (InFight() && player)
            _f.killedByFight.insert(player->GetGUID());
    }

    // The infernal's own AI asks for a target inside his fight (rule 18: the off tank first, then the nearest), among
    // the players inside its leash (R-1 KZ m4: one past it cannot be attacked, so the infernal would stand idle).
    Unit* InfernalTarget(Creature const* infernal) const
    {
        Player* best = nullptr;
        Player* nearest = nullptr;
        Unit const* tank = me->GetVictim();
        Position const anchor = PullAnchor();
        for (Player* p : FightPlayers())
        {
            if (p->GetExactDist2d(anchor.GetPositionX(), anchor.GetPositionY()) > kInfernalLeashYd)
                continue;
            if (!nearest || infernal->GetExactDist(p) < infernal->GetExactDist(nearest))
                nearest = p;
            if (p != tank && p->HasTankSpec() && (!best || infernal->GetExactDist(p) < infernal->GetExactDist(best)))
                best = p;
        }
        return best ? best : nearest;
    }

    // KZ12 (design batch 9 A): the bolt's hit on `target` before resists and absorbs; capped when still Voidbound.
    uint32 VoidBoltHit(Unit* target, uint32 damage) const
    {
        bool const voidbound = target && target->HasAura(SPELL_VOIDBOUND);
        uint32 const hit = KazzakRework::VoidBoltHit(damage, target ? target->GetMaxHealth() : 0, voidbound);
        if (hit < damage)
            LogKz("void-bolt-capped", Acore::StringFormat("target={} damage={} capped={}", target->GetName(), damage,
                hit));
        return hit;
    }

    // `.wbtest clock <s>`: the Doom Clock to `s` left (test only, logged).
    bool SetTestClock(uint32 secondsLeft) override
    {
        if (!InFight())
            return false;
        uint32 const now = FightMs();
        _f.clock.SetLeft(now, secondsLeft * 1000);
        _f.zero = false;
        SyncClockAura(now);
        LogKz("test", Acore::StringFormat("clock={}s", secondsLeft));
        return true;
    }

    void PrintTestState(ChatHandler* handler) const override
    {
        if (!InFight())
        {
            handler->PSendSysMessage("Lord Kazzak: not in a fight.");
            return;
        }
        uint32 const now = FightMs();
        handler->PSendSysMessage("Lord Kazzak: clock {} s left (bites {}, {} s bitten{}), volleys {}, mark waves {}, "
            "harvests {}, frenzies {}.", _f.clock.LeftAt(now) / 1000, _f.clock.bites, _f.clock.bittenMs / 1000,
            _f.zero ? ", AT ZERO" : "", _f.volleys, _f.markWaves, _f.harvests, _f.frenzies);
        handler->PSendSysMessage("Lord Kazzak: next volley {} ms, void bolt {} ms, thunderclap {} ms, marks {} ms.",
            Until(_f.nextVolleyMs, now), Until(_f.nextVoidBoltMs, now), Until(_f.nextThunderclapMs, now),
            Until(_f.nextMarksMs, now));
        handler->PSendSysMessage("Lord Kazzak: shades {}, infernals {}, rifts pending {}, marks pending {}, brands "
            "pending {}; {}", _f.shades.size(), _f.infernals.size(), _f.rifts.size(), PendingMarks(), PendingBrands(),
            Summary());
    }

    // ---------------------------------------------------------------------------------------------------------------
    // Engine hooks the frame leaves open
    // ---------------------------------------------------------------------------------------------------------------

    void KilledUnit(Unit* victim) override
    {
        if (!victim || !victim->IsPlayer() || !InFight())
            return;
        uint32 const now = std::max<uint32>(FightMs(), 1);
        if (_f.lastKillYellMs && now < _f.lastKillYellMs + Tune::kKillYellCooldownMs)
            return;
        _f.lastKillYellMs = now;
        Talk(SAY_PLAYER_KILL, victim);
    }

    void JustRespawned() override
    {
        OpenWorldBossAI::JustRespawned();
        Talk(SAY_RESPAWN);
    }

    void SpellHitTarget(Unit* target, SpellInfo const* spell) override
    {
        if (!target || !spell || spell->Id != SPELL_VOID_BOLT || !InFight())
            return;
        // KZ12: Voidbound after the bolt (it never raises the bolt that gives it). A target already Voidbound is a
        // missed swap.
        bool const missedSwap = target->HasAura(SPELL_VOIDBOUND);
        me->CastSpell(target, SPELL_VOIDBOUND, true);
        LogKz("void-bolt", Acore::StringFormat("target={} voidbound_before={}", target->GetName(), missedSwap ? 1 : 0));
    }

    void SummonedCreatureDies(Creature* summon, Unit* /*killer*/) override
    {
        if (!summon || !InFight())
            return;
        ObjectGuid const guid = summon->GetGUID();
        uint32 const now = FightMs();
        for (Shade const& s : _f.shades)
            if (s.guid == guid && !s.arrived)
            {
                ++_f.shadesKilled;
                LogKz("shade-killed", Acore::StringFormat("kind={} alive_ms={}", s.kind, now - s.spawnMs));
            }
        for (Infernal const& i : _f.infernals)
            if (i.guid == guid)
            {
                ++_f.infernalsKilled;
                LogKz("infernal-killed", Acore::StringFormat("alive_ms={}", now - i.landMs));
            }
        Forget(guid);
    }

protected:
    // ---------------------------------------------------------------------------------------------------------------
    // The frame's hooks
    // ---------------------------------------------------------------------------------------------------------------

    void OnReset() override
    {
        _f = Fight();
    }

    void OnPull(Unit* /*who*/) override
    {
        _f = Fight();
        uint32 const now = FightMs();
        _f.nextVolleyMs = BeatVolleyAt(1);
        _f.nextMarksMs = MarkWaveAt(1);
        _f.nextVoidBoltMs = Tune::kVoidBoltFirstMs;
        _f.nextThunderclapMs = Tune::kThunderclapFirstMs;
        _f.nextCleaveMs = Tune::kCleaveFirstMs;
        me->AddAura(SPELL_SUPREME_MODE, me);
        SyncClockAura(now);
        Describe();
        Talk(SAY_AGGRO);
        LogKz("clock", Acore::StringFormat("start left={}s", _f.clock.LeftAt(now) / 1000));
    }

    void OnFightEnd(WorldBossKit::FightEnd why) override
    {
        for (MarkCast& m : _f.marks)
            m.done = true;
        for (BrandCast& b : _f.brands)
            b.done = true;
        for (MechanicHandle h : _f.handles)
            if (h)
                Mechanic::Cancel(me, h);
        me->RemoveAurasDueToSpell(SPELL_SUPREME_MODE);
        me->RemoveAurasDueToSpell(SPELL_FRENZY);
        std::vector<uint32> const fightAuras{ SPELL_TWISTED_REFLECTION, SPELL_MARK_OF_KAZZAK, SPELL_BRAND,
            SPELL_LEGIONS_SCAR, SPELL_VOIDBOUND, SPELL_SOUL_HARVEST, SPELL_THUNDERCLAP };
        WorldBossKit::StripPlayerAuras(me, PullAnchor(), kStripYd, fightAuras);
        // RF-1 n3: and from every player of the fight's seen set on this map, however far from the pull point, so a
        // stale Twisted Reflection never heals him in a re-pull (the record is still open here; the frame closes it
        // after this hook).
        if (std::optional<WorldBossKit::FightRecord> const record = WorldBossKit::FightOf(me))
            for (WorldBossKit::Key k : record->book.SeenPlayers())
                if (Player* p = ObjectAccessor::GetPlayer(*me, ObjectGuid(k)))
                    for (uint32 spell : fightAuras)
                        p->RemoveAurasDueToSpell(spell);
        LogKz("summary", Acore::StringFormat("end={} {}", WorldBossKit::FightEndName(why), Summary()));
        switch (why)
        {
            case WorldBossKit::FightEnd::Kill:
                Talk(SAY_DEATH);
                break;
            case WorldBossKit::FightEnd::Evade:
            case WorldBossKit::FightEnd::Leash:
            case WorldBossKit::FightEnd::Wipe:
                Talk(SAY_EVADE);
                break;
            default:
                break;
        }
        // The frame despawns every summon (shades, infernals, rifts) after this hook.
        _f = Fight();
    }

    std::string DeathDetail() const override
    {
        return " " + Summary();
    }

    void OnBeat() override
    {
        SyncClockAura(FightMs());
        Prune();
    }

    void OnSummonDespawned(Creature* summon) override
    {
        Forget(summon->GetGUID());
    }

    void OnAction(int32 action) override
    {
        if (!InFight())
            return;
        uint32 const now = FightMs();
        switch (action)
        {
            case ACTION_TEST_VOLLEY:
                CastVolley(SPELL_SHADOW_BOLT_VOLLEY, "test");
                break;
            case ACTION_TEST_TWISTED:
                CastTwisted();
                break;
            case ACTION_TEST_MARKS:
                MarkWaveNow();
                break;
            case ACTION_TEST_HARVEST:
                HarvestNow();
                break;
            case ACTION_TEST_FRENZY:
                FrenzyNow(now);
                break;
            case ACTION_TEST_RIFTS:
                PlantRifts(now);
                break;
            case ACTION_TEST_VOID_BOLT:
                _f.nextVoidBoltMs = now;
                break;
            case ACTION_TEST_THUNDERCLAP:
                CastThunderclap();
                break;
            case ACTION_TEST_SOUL:
                if (Player* p = WorldBossKit::NearestPullTarget(me))
                    HarvestOne(p, 0);
                break;
            default:
                break;
        }
    }

    void UpdateFight(uint32 /*diff*/) override
    {
        uint32 const now = FightMs();
        UpdateClock(now);
        UpdateVolleys(now);
        UpdateFrenzy(now);
        UpdateTwisted(now);
        UpdateMarks(now);
        UpdateHarvest(now);
        UpdateRifts(now);
        UpdateShades(now);
        UpdateInfernals(now);
        UpdateThunderclap(now);
        if (me->HasUnitState(UNIT_STATE_CASTING))
            return;
        UpdateVoidBolt(now);
        if (me->HasUnitState(UNIT_STATE_CASTING))
            return;
        UpdateCleave(now);
        DoMeleeAttackIfReady();
    }

private:
    // ---------------------------------------------------------------------------------------------------------------
    // State: one container, reset at the pull, at the fight's end and on a reset (rule 4)
    // ---------------------------------------------------------------------------------------------------------------

    struct MarkCast
    {
        ObjectGuid carrier;
        std::string name;
        MechanicHandle handle;
        bool done = false;
    };

    struct BrandCast
    {
        ObjectGuid bearer;
        std::string name;
        MechanicHandle handle;
        bool done = false;
    };

    struct Rift
    {
        ObjectGuid stalker;
        Position spot;
        uint32 infernoAtMs = 0;
        uint32 landAtMs = 0;
        bool inferno = false;
    };

    struct Shade
    {
        ObjectGuid guid;
        char const* kind = "harvest";
        uint32 spawnMs = 0;
        uint32 nextLegMs = 0;
        bool arrived = false;
    };

    struct Infernal
    {
        ObjectGuid guid;
        MechanicHandle zone;
        uint32 landMs = 0;
        uint32 nextBurnMs = 0;
    };

    struct Fight
    {
        DoomClock clock;
        bool zero = false;
        uint32 nextClockVolleyMs = 0;
        uint32 nextVolleyMs = 0;
        uint32 volleys = 0;             // beat volleys counted (Twisted Reflection's cadence)
        uint32 twistedAtMs = 0;         // 0: none pending
        uint32 nextMarksMs = 0;
        uint32 markWaves = 0;
        uint32 harvests = 0;
        uint32 frenzies = 0;
        uint32 frenzyStartMs = 0;
        uint32 frenzyVolleysDone = 0;
        bool frenzyActive = false;
        uint32 nextVoidBoltMs = 0;
        uint32 nextThunderclapMs = 0;
        uint32 nextCleaveMs = 0;
        uint32 lastKillYellMs = 0;
        std::vector<MarkCast> marks;
        std::vector<BrandCast> brands;
        std::vector<Rift> rifts;
        std::vector<Shade> shades;
        std::vector<Infernal> infernals;
        std::vector<MechanicHandle> handles;
        GuidSet killedByFight;
        // the summary (SIM-K)
        uint32 souls = 0;
        uint32 deathSouls = 0;
        uint32 shadesKilled = 0;
        uint32 infernalsKilled = 0;
        uint32 marksFailed = 0;
        uint32 marksCleansed = 0;
        uint32 brandsShort = 0;
        uint32 scarHits = 0;
        uint32 twistedHeals = 0;
        uint32 riftsSkipped = 0;
    };

    Fight _f;

    static std::string Until(uint32 at, uint32 now)
    {
        return at > now ? std::to_string(at - now) : std::string("0");
    }

    std::size_t PendingMarks() const
    {
        return std::count_if(_f.marks.begin(), _f.marks.end(), [](MarkCast const& m) { return !m.done; });
    }

    std::size_t PendingBrands() const
    {
        return std::count_if(_f.brands.begin(), _f.brands.end(), [](BrandCast const& b) { return !b.done; });
    }

    // R-1 KZ m5: at the fight's end the fight clock reads 0, so the summary takes the time left at the last update.
    uint32 ClockLeftMs() const
    {
        return InFight() ? _f.clock.LeftAt(FightMs()) : _f.clock.lastLeftMs;
    }

    std::string Summary() const
    {
        return Acore::StringFormat("clock_left={} bites={} bitten={} souls={} death_souls={} shades_killed={} "
            "infernals_killed={} marks_failed={} marks_cleansed={} brands_short={} scar_hits={} twisted_heals={} "
            "volleys={} frenzies={} rifts_skipped={}", ClockLeftMs() / 1000, _f.clock.bites,
            _f.clock.bittenMs / 1000, _f.souls, _f.deathSouls, _f.shadesKilled, _f.infernalsKilled, _f.marksFailed,
            _f.marksCleansed, _f.brandsShort, _f.scarHits, _f.twistedHeals, _f.volleys, _f.frenzies, _f.riftsSkipped);
    }

    // Runs `fn(ai, result)` on this boss when the registry calls back, if he is still there (captures the map and his
    // guid only: a lambda the registry keeps never holds a Unit*).
    template <typename Fn>
    std::function<void(BossMechanics::ResolveResult const&)> OnKazzak(Fn fn)
    {
        Map* map = me->GetMap();
        ObjectGuid const guid = me->GetGUID();
        return [map, guid, fn](BossMechanics::ResolveResult const& result)
        {
            if (!map)
                return;
            if (boss_lord_kazzak_rework* ai = KazzakAI(map->GetCreature(guid)))
                fn(*ai, result);
        };
    }

    void Track(MechanicHandle h)
    {
        if (h)
            _f.handles.push_back(h);
    }

    // The players fighting him now: on his threat list, alive, in the world, not game masters (section 3.5 rule 27).
    std::vector<Player*> FightPlayers() const
    {
        std::vector<Player*> out;
        for (ThreatReference const* ref : me->GetThreatMgr().GetUnsortedThreatList())
        {
            Unit* victim = ref->GetVictim();
            Player* p = victim ? victim->ToPlayer() : nullptr;
            if (CountsAsPlayer(p) && p->GetMap() == me->GetMap())
                out.push_back(p);
        }
        return out;
    }

    // The bearers of the Brands still to burst (their shares are a wave job for Twisted Reflection's pick).
    std::vector<Player*> LiveBrandBearers() const
    {
        std::vector<Player*> out;
        for (BrandCast const& b : _f.brands)
            if (!b.done)
                if (Player* p = ObjectAccessor::GetPlayer(*me, b.bearer))
                    if (CountsAsPlayer(p) && p->IsInMap(me))
                        out.push_back(p);
        return out;
    }

    std::vector<Candidate> Candidates(std::vector<Player*> const& players) const
    {
        std::vector<Candidate> out;
        Unit const* tank = me->GetVictim();
        std::vector<Player*> const bearers = LiveBrandBearers();
        for (Player* p : players)
        {
            Candidate c;
            c.key = p->GetGUID().GetRawValue();
            c.currentTank = p == tank;
            c.tankSpec = p->HasTankSpec();
            c.twisted = p->HasAura(SPELL_TWISTED_REFLECTION);
            // Design batch 7 A: a Mark carrier, a Brand bearer or a player inside a live Brand's share has a wave job.
            c.busy = p->HasAura(SPELL_MARK_OF_KAZZAK) || p->HasAura(SPELL_BRAND)
                || std::any_of(bearers.begin(), bearers.end(), [p](Player const* b)
                {
                    return WithinBand(b, p, Tune::kBrandYd, Tune::kBrandZYd);
                });
            c.x = p->GetPositionX();
            c.y = p->GetPositionY();
            out.push_back(c);
        }
        return out;
    }

    static Player* ByKey(std::vector<Player*> const& players, Key key)
    {
        for (Player* p : players)
            if (p->GetGUID().GetRawValue() == key)
                return p;
        return nullptr;
    }

    static uint32 Rand(uint32 n)
    {
        return n ? urand(0, n - 1) : 0;
    }

    // ---------------------------------------------------------------------------------------------------------------
    // Boss data (SPEC "Bots"; HANDOFF kick and dispel table): Twisted Reflection first, Mark of Kazzak (Curse) second;
    // shades first, infernals second (the off tank picks them up), then him; the Voidbound swap; no interrupts.
    // ---------------------------------------------------------------------------------------------------------------

    void Describe()
    {
        BossMechanics::Descriptor d;
        d.dispels.emplace_back(uint32(SPELL_TWISTED_REFLECTION), uint8(2));
        d.dispels.emplace_back(uint32(SPELL_MARK_OF_KAZZAK), uint8(1));
        d.targets.emplace_back(uint32(NPC_HARVESTED_SOUL), int8(3));
        d.targets.emplace_back(uint32(NPC_DEATH_SHADE), int8(3));
        d.targets.emplace_back(uint32(NPC_KAZZAK_INFERNAL), int8(2));
        d.targets.emplace_back(uint32(NPC_KAZZAK_INFERNAL), int8(2), BossMechanics::Who::AssistTank);
        d.tauntSwaps.emplace_back(NPC_LORD_KAZZAK, uint32(SPELL_VOIDBOUND), uint8(1));
        Mechanic::Describe(me, std::move(d));
    }

    // ---------------------------------------------------------------------------------------------------------------
    // KZ1 The Doom Clock
    // ---------------------------------------------------------------------------------------------------------------

    // Rule 23: the countdown on his frame is the clock, reasserted every second and on every change.
    void SyncClockAura(uint32 now)
    {
        uint32 const left = _f.clock.LeftAt(now);
        if (!left)
        {
            me->RemoveAurasDueToSpell(SPELL_SUPREME_MODE);
            return;
        }
        Aura* aura = me->GetAura(SPELL_SUPREME_MODE);
        if (!aura)
            aura = me->AddAura(SPELL_SUPREME_MODE, me);
        if (!aura)
            return;
        aura->SetMaxDuration(int32(std::max(left, Tune::kClockMs)));
        aura->SetDuration(int32(left));
    }

    void Bite(uint32 ms, char const* why)
    {
        uint32 const now = FightMs();
        uint32 const left = _f.clock.Bite(now, ms);
        SyncClockAura(now);
        LogKz("clock", Acore::StringFormat("bite={}s why={} left={}s", ms / 1000, why, left / 1000));
    }

    void UpdateClock(uint32 now)
    {
        _f.clock.Note(now);
        if (!_f.zero && _f.clock.ZeroAt(now))
        {
            _f.zero = true;
            _f.nextClockVolleyMs = now;
            Talk(SAY_CLOCK_ZERO);
            LogKz("clock-zero", Acore::StringFormat("time={}s bites={}", now / 1000, _f.clock.bites));
        }
        if (_f.zero && now >= _f.nextClockVolleyMs)
        {
            _f.nextClockVolleyMs = NextDue(_f.nextClockVolleyMs, Tune::kClockVolleyEveryMs, now);
            CastVolley(SPELL_CLOCK_VOLLEY, "clock");
        }
    }

    // ---------------------------------------------------------------------------------------------------------------
    // KZ3 / KZ8 The volleys
    // ---------------------------------------------------------------------------------------------------------------

    void CastVolley(uint32 spell, char const* kind)
    {
        // Rule 27: the spell's target filter keeps only units fighting him (spell_kazzak_fight_only).
        me->CastSpell(me, spell, true);
        LogKz("volley", Acore::StringFormat("kind={} targets={}", kind, FightPlayers().size()));
    }

    // A Frenzy volley still to come within half a second of `at` (the beat merges into it).
    bool FrenzyVolleyNear(uint32 at) const
    {
        if (!_f.frenzyActive)
            return false;
        for (uint32 j = _f.frenzyVolleysDone + 1; j <= Tune::kFrenzyVolleys; ++j)
        {
            uint32 const v = _f.frenzyStartMs + j * Tune::kFrenzyVolleyEveryMs;
            if ((v > at ? v - at : at - v) <= 500)
                return true;
        }
        return false;
    }

    void UpdateVolleys(uint32 now)
    {
        if (now < _f.nextVolleyMs)
            return;
        uint32 const due = _f.nextVolleyMs;
        _f.nextVolleyMs = NextDue(due, Tune::kVolleyEveryMs, now);
        ++_f.volleys;
        if (!FrenzyVolleyNear(due))
            CastVolley(SPELL_SHADOW_BOLT_VOLLEY, "beat");
        if (TwistedAfterVolley(_f.volleys))
            _f.twistedAtMs = now + Tune::kTwistedDelayMs;
    }

    void FrenzyNow(uint32 now)
    {
        ++_f.frenzies;
        _f.frenzyActive = true;
        _f.frenzyStartMs = now;
        _f.frenzyVolleysDone = 0;
        me->CastSpell(me, SPELL_FRENZY, true);
        Talk(EMOTE_FRENZY);
        Talk(SAY_RIFTS);
        LogKz("frenzy", Acore::StringFormat("n={}", _f.frenzies));
        PlantRifts(now);
    }

    void UpdateFrenzy(uint32 now)
    {
        if (!_f.frenzyActive && _f.frenzies < Tune::kFrenzyAtMs.size() && now >= Tune::kFrenzyAtMs[_f.frenzies])
            FrenzyNow(now);
        if (!_f.frenzyActive)
            return;
        uint32 const next = _f.frenzyStartMs + (_f.frenzyVolleysDone + 1) * Tune::kFrenzyVolleyEveryMs;
        if (now >= next)
        {
            ++_f.frenzyVolleysDone;
            CastVolley(SPELL_FRENZY_VOLLEY, "frenzy");
        }
        if (_f.frenzyVolleysDone >= Tune::kFrenzyVolleys)
            _f.frenzyActive = false;
    }

    // ---------------------------------------------------------------------------------------------------------------
    // KZ4 Twisted Reflection
    // ---------------------------------------------------------------------------------------------------------------

    void UpdateTwisted(uint32 now)
    {
        if (!_f.twistedAtMs || now < _f.twistedAtMs)
            return;
        _f.twistedAtMs = 0;
        CastTwisted();
    }

    // Design batch 7 A (R-1 KZ M1): players with no wave job first; a pick that had to fall back on a busy player
    // (a Mark carrier, a Brand bearer or sharer) is counted in `busy=` and named in `busy_bearers=`.
    void CastTwisted()
    {
        std::vector<Player*> const players = FightPlayers();
        uint32 const count = Targets(Tune::kTwistedPerPlayers);
        std::vector<Candidate> const candidates = Candidates(players);
        std::vector<Player*> bearers;
        std::vector<Player*> busy;
        for (Key k : PickTwisted(candidates, count, Rand))
            if (Player* p = ByKey(players, k))
            {
                me->CastSpell(p, SPELL_TWISTED_REFLECTION, true);
                if (!p->HasAura(SPELL_TWISTED_REFLECTION))
                    continue;
                bearers.push_back(p);
                for (Candidate const& c : candidates)
                    if (c.key == k && c.busy)
                        busy.push_back(p);
            }
        uint32 const noJob = uint32(std::count_if(candidates.begin(), candidates.end(),
            [](Candidate const& c) { return !IsTank(c) && !c.busy; }));
        LogKz("twisted", Acore::StringFormat("n={} asked={} bearers={} free={} busy={} busy_bearers={}", bearers.size(),
            count, Names(bearers), noJob, busy.size(), Names(busy)));
    }

    // ---------------------------------------------------------------------------------------------------------------
    // KZ5 / KZ6 / KZ7 The two marks
    // ---------------------------------------------------------------------------------------------------------------

    void UpdateMarks(uint32 now)
    {
        if (now < _f.nextMarksMs)
            return;
        _f.nextMarksMs = NextDue(_f.nextMarksMs, Tune::kMarksEveryMs, now);
        MarkWaveNow();
    }

    void MarkWaveNow()
    {
        ++_f.markWaves;
        std::vector<Player*> const players = FightPlayers();
        uint32 const brands = Targets(Tune::kBrandPerPlayers);
        uint32 const marks = Targets(Tune::kMarkPerPlayers);
        MarkWave const wave = PickMarkWave(Candidates(players), brands, marks, Rand);
        std::vector<Player*> branded;
        std::vector<Player*> marked;
        for (Key k : wave.brands)
            if (Player* p = ByKey(players, k))
                if (StartBrand(p, uint32(branded.size())))
                    branded.push_back(p);
        for (Key k : wave.marks)
            if (Player* p = ByKey(players, k))
                if (StartMark(p))
                    marked.push_back(p);
        Talk(EMOTE_MARKS);
        LogKz("marks", Acore::StringFormat("wave={} brands={} marks={} brand={} mark={}", _f.markWaves,
            branded.size(), marked.size(), Names(branded), Names(marked)));
    }

    bool StartMark(Player* carrier)
    {
        // The drain: 5% of max mana a second (flavor); a carrier without mana keeps a 1 point leech (no effect).
        int32 const drain = int32(std::max<uint32>(1, carrier->GetMaxPower(POWER_MANA) * Tune::kMarkManaPct / 100));
        me->CastCustomSpell(SPELL_MARK_OF_KAZZAK, SPELLVALUE_BASE_POINT0, drain, carrier, TRIGGERED_FULL_MASK);
        if (!carrier->HasAura(SPELL_MARK_OF_KAZZAK))
            return false;
        MarkCast m;
        m.carrier = carrier->GetGUID();
        m.name = carrier->GetName();
        ObjectGuid const guid = m.carrier;
        MechanicRef ref = Mechanic::RunOut(me, carrier, Tune::kMarkYd, Ms(Tune::kMarkFuseMs));
        ref.Damage(Tune::kMarkOthersPct).TankDamage(Tune::kMarkOthersPct).Spell(SPELL_MARK_BURST).Color(kMarkColor)
            .Tag(TAG_MARK_OF_KAZZAK);
        ref.OnResolve(OnKazzak([guid](boss_lord_kazzak_rework& ai, BossMechanics::ResolveResult const& result)
        {
            ai.MarkBurst(guid, result);
        }));
        m.handle = ref.Handle();
        Track(m.handle);
        _f.marks.push_back(std::move(m));
        return true;
    }

    // The RunOut resolved (8 s): the carrier's 25% and the curse off; anyone else of the fight hit: 5 s off the clock.
    void MarkBurst(ObjectGuid carrierGuid, BossMechanics::ResolveResult const& result)
    {
        MarkCast* mark = nullptr;
        for (MarkCast& m : _f.marks)
            if (m.carrier == carrierGuid && !m.done && m.handle.id == result.mechanicId)
                mark = &m;
        if (!mark)
            return;
        mark->done = true;
        uint32 others = 0;
        for (ObjectGuid const& g : result.hits)
            if (g != carrierGuid)
                if (Player* p = ObjectAccessor::GetPlayer(*me, g))
                    if (WorldBossKit::InFight(me, p))
                        ++others;
        Player* carrier = ObjectAccessor::GetPlayer(*me, carrierGuid);
        bool const carrierHit = CountsAsPlayer(carrier) && carrier->IsInMap(me);
        if (carrierHit)
        {
            me->CastSpell(carrier, SPELL_MARK_CARRIER_BURST, true);
            carrier->RemoveAurasDueToSpell(SPELL_MARK_OF_KAZZAK, me->GetGUID());
        }
        if (others)
        {
            ++_f.marksFailed;
            Bite(Tune::kBiteMarkMs, "mark");
        }
        LogKz("mark-burst", Acore::StringFormat("carrier={} carrier_hit={} others={} bite={}", mark->name,
            carrierHit ? 1 : 0, others, others ? 1 : 0));
    }

    bool StartBrand(Player* bearer, uint32 index)
    {
        if (!me->AddAura(SPELL_BRAND, bearer))
            return false;
        BrandCast b;
        b.bearer = bearer->GetGUID();
        b.name = bearer->GetName();
        ObjectGuid const guid = b.bearer;
        // STAGE-G1 Q1: one Soak per bearer with exclusive claims. Bearers carry the glow, which no Brand lets in, so
        // the Soak asks for the three others its bearer needs (and no bearer is ever drawn into another Brand);
        // Twisted Reflection, Mark of Kazzak and Legion's Scar bearers are not eligible (section 7 #10 A).
        BossMechanics::Eligibility who;
        who.excludeAuras = { SPELL_TWISTED_REFLECTION, SPELL_MARK_OF_KAZZAK, SPELL_LEGIONS_SCAR, SPELL_BRAND };
        MechanicRef ref = Mechanic::Soak(me, BossMechanics::Anchor(bearer), Tune::kBrandYd,
            uint8(Tune::kBrandSoakCount), Ms(BrandBurstDelay(index)));
        // F-1b KeepOutIneligible: a bot that is a candidate but not eligible (a Twisted Reflection bearer, a Mark
        // carrier, the other Brand's bearer) keeps out of this share instead of standing in it by chance.
        ref.Eligible(who).OneClaimPerBot().KeepOutIneligible().Color(kBrandColor).Tag(TAG_BRAND);
        ref.OnResolve(OnKazzak([guid](boss_lord_kazzak_rework& ai, BossMechanics::ResolveResult const& result)
        {
            ai.BrandBurst(guid, result);
        }));
        b.handle = ref.Handle();
        Track(b.handle);
        _f.brands.push_back(std::move(b));
        return true;
    }

    // The Soak resolved: 200% of the non-tank row split evenly among everyone of the fight within 8 yd of the bearer
    // (eligible or not, the bearer included), each share x11 on a Scarred player; then the Scar on every sharer; fewer
    // than four inside: 5 s off the clock. A bearer dead, released or gone at the burst: the Brand fizzles (R-1 KZ
    // m2: no shares, no bite; the death already healed him and left a shade).
    void BrandBurst(ObjectGuid bearerGuid, BossMechanics::ResolveResult const& result)
    {
        BrandCast* brand = nullptr;
        for (BrandCast& b : _f.brands)
            if (b.bearer == bearerGuid && !b.done && b.handle.id == result.mechanicId)
                brand = &b;
        if (!brand)
            return;
        brand->done = true;
        Player* bearer = ObjectAccessor::GetPlayer(*me, bearerGuid);
        bool const present = bearer && bearer->IsInMap(me);
        if (BrandFizzles(present, present && CountsAsPlayer(bearer)))
        {
            if (present)
                bearer->RemoveAurasDueToSpell(SPELL_BRAND, me->GetGUID());
            LogKz("brand-fizzled", Acore::StringFormat("bearer={} reason={}", brand->name, present ? "dead" : "gone"));
            return;
        }
        std::vector<Unit*> takers;
        takers.push_back(bearer);
        for (Player* p : FightPlayers())
            if (p != bearer && WithinBand(bearer, p, Tune::kBrandYd, Tune::kBrandZYd))
                takers.push_back(p);
        uint32 scarred = 0;
        uint32 share = 0;
        for (auto const& [takerGuid, amount] : DungeonKit::SplitShares(me, takers, Tune::kBrandTotalPct))
        {
            Player* p = ObjectAccessor::GetPlayer(*me, takerGuid);
            if (!p)
                continue;
            bool const scar = p->HasAura(SPELL_LEGIONS_SCAR);
            scarred += scar ? 1 : 0;
            share = amount;
            me->CastCustomSpell(SPELL_BRAND_BURST, SPELLVALUE_BASE_POINT0, int32(BrandHit(amount, scar)), p,
                TRIGGERED_FULL_MASK);
        }
        for (Unit* u : takers)
            if (u->IsAlive())
                me->AddAura(SPELL_LEGIONS_SCAR, u);
        bearer->RemoveAurasDueToSpell(SPELL_BRAND, me->GetGUID());
        _f.scarHits += scarred;
        bool const shortGroup = BrandShort(uint32(takers.size()));
        if (shortGroup)
        {
            ++_f.brandsShort;
            Bite(Tune::kBiteBrandMs, "brand");
        }
        LogKz("brand-burst", Acore::StringFormat("bearer={} inside={} share={} scarred={} bite={}", brand->name,
            takers.size(), share, scarred, shortGroup ? 1 : 0));
    }

    // ---------------------------------------------------------------------------------------------------------------
    // KZ11 / KZ2 Soul Harvest and the shades
    // ---------------------------------------------------------------------------------------------------------------

    void UpdateHarvest(uint32 now)
    {
        if (_f.harvests < Tune::kHarvestAtMs.size() && now >= Tune::kHarvestAtMs[_f.harvests])
            HarvestNow();
    }

    void HarvestNow()
    {
        ++_f.harvests;
        std::vector<Player*> const players = FightPlayers();
        uint32 const count = Targets(Tune::kHarvestPerPlayers);
        // Tanks included: any player of the fight.
        auto const anyone = [](Candidate const&) { return true; };
        std::vector<Player*> torn;
        uint32 shades = 0;
        for (Key k : DrawDistinct(Candidates(players), count, anyone, anyone, Rand))
            if (Player* p = ByKey(players, k))
            {
                torn.push_back(p);
                shades += HarvestOne(p, _f.harvests) ? 1 : 0;
            }
        Talk(EMOTE_SOUL_HARVEST);
        LogKz("harvest", Acore::StringFormat("wave={} n={} shades={} players={}", _f.harvests, torn.size(), shades,
            Names(torn)));
    }

    // The tear's look on the player and a shade 30 yd out on his bearing (the ground rule, section 7 #18 A), else the
    // nearer ring, else where the player stands.
    bool HarvestOne(Player* p, uint32 wave)
    {
        me->AddAura(SPELL_SOUL_HARVEST, p);
        float const bearing = me->GetAbsoluteAngle(p);
        std::optional<Position> spot = WorldBossKit::RingSpot(me, Tune::kShadeRingYd, bearing);
        char const* where = "ring";
        if (!spot)
        {
            spot = WorldBossKit::RingSpot(me, Tune::kRiftFallbackYd, bearing);
            where = "near";
        }
        if (!spot)
        {
            spot = p->GetPosition();
            where = "player";
        }
        Creature* shade = SummonShade(NPC_HARVESTED_SOUL, *spot, Tune::kShadeHealth, "harvest");
        if (shade)
            LogKz("shade", Acore::StringFormat("kind=harvest wave={} from={} at=({:.1f}, {:.1f}, {:.1f}) spot={} "
                "dist={:.1f}", wave, p->GetName(), spot->GetPositionX(), spot->GetPositionY(), spot->GetPositionZ(),
                where, me->GetExactDist2d(shade)));
        return shade != nullptr;
    }

    // The shade's scale is its template's (lord_kazzak.py: 2.0 harvested, 1.5 a death's), its health the flat 50,000
    // at the test scale.
    Creature* SummonShade(uint32 entry, Position const& at, uint32 health, char const* kind)
    {
        Creature* shade = me->SummonCreature(entry, at, TEMPSUMMON_CORPSE_TIMED_DESPAWN, kAddCorpseMs);
        if (!shade)
            return nullptr;
        ApplyAddHealth(shade, health);
        shade->SetWalk(true);
        Mechanic::TrackUnit(me, shade);
        Shade s;
        s.guid = shade->GetGUID();
        s.kind = kind;
        s.spawnMs = FightMs();
        _f.shades.push_back(s);
        return shade;
    }

    void UpdateShades(uint32 now)
    {
        for (Shade& s : _f.shades)
        {
            if (s.arrived)
                continue;
            Creature* shade = me->GetMap()->GetCreature(s.guid);
            if (!shade || !shade->IsAlive())
                continue;
            // Arrived: within kShadeArriveYd of his body.
            if (shade->GetExactDist2d(me) <= Tune::kShadeArriveYd + me->GetObjectSize())
            {
                SoulArrives(s, shade);
                continue;
            }
            if (now < s.nextLegMs)
                continue;
            s.nextLegMs = now + Tune::kShadeLegMs;
            // Rule 29: legs by MovePoint toward where he stands now; a stun, root, fear or confuse holds the leg (a
            // reward, ruling 42).
            if (shade->HasUnitState(UNIT_STATE_STUNNED | UNIT_STATE_ROOT | UNIT_STATE_CONFUSED | UNIT_STATE_FLEEING))
                continue;
            shade->GetMotionMaster()->MovePoint(kShadeMovePoint, me->GetPosition());
        }
    }

    // KZ2: 95,000 on him, 10 s off the clock, the stock yell; the shade is spent.
    void SoulArrives(Shade& s, Creature* shade)
    {
        s.arrived = true;
        shade->CastSpell(me, SPELL_SOUL_STREAK, true);
        shade->CastSpell(shade, SPELL_SOUL_RELEASE, true);
        me->CastSpell(me, SPELL_CAPTURE_SOUL, true);
        ++_f.souls;
        Talk(SAY_SOUL_ARRIVES);
        Bite(Tune::kBiteSoulMs, "soul");
        LogKz("soul-arrived", Acore::StringFormat("kind={} walk_ms={} heal={} clock_left={}s", s.kind,
            FightMs() - s.spawnMs, Tune::kCaptureSoulHeal, _f.clock.LeftAt(FightMs()) / 1000));
        shade->DespawnOrUnsummon(Milliseconds(500));
    }

    // ---------------------------------------------------------------------------------------------------------------
    // KZ9 / KZ10 The fel rifts and the infernals
    // ---------------------------------------------------------------------------------------------------------------

    // R-1 KZ m3: each asked bearing tries the ground rule one bearing at a time (22.5 degree steps, the 25 yd ring then
    // the 15 yd ring) and takes the first spot at least 16 yd from the wave's earlier rifts, so two landings never
    // overlap (PlaceRifts).
    void PlantRifts(uint32 now)
    {
        uint32 const count = Targets(Tune::kRiftPerPlayers);
        float const start = frand(0.f, 2.f * DungeonKit::kPi);
        std::vector<float> const asked = RiftBearings(count, start);
        WorldBossKit::GroundRule one;
        one.bearings = 1;
        std::vector<std::optional<RiftSpot>> const spots = PlaceRifts(asked,
            [this, &one](float ringYd, float bearing) -> std::optional<RiftSpot>
            {
                std::optional<Position> const p = WorldBossKit::RingSpot(me, ringYd, bearing, one);
                if (!p)
                    return std::nullopt;
                RiftSpot s;
                s.x = p->GetPositionX();
                s.y = p->GetPositionY();
                s.z = p->GetPositionZ();
                return s;
            });
        uint32 placed = 0;
        for (std::size_t n = 0; n < spots.size(); ++n)
        {
            if (!spots[n])
            {
                ++_f.riftsSkipped;
                LogKz("rift-skipped", Acore::StringFormat("bearing={:.2f}", asked[n]));
                continue;
            }
            Position spot(spots[n]->x, spots[n]->y, spots[n]->z);
            spot.SetOrientation(spot.GetAbsoluteAngle(me));
            Creature* rift = me->SummonCreature(NPC_FEL_RIFT, spot, TEMPSUMMON_TIMED_DESPAWN,
                Tune::kRiftLandMs + Tune::kRiftLingerMs);
            if (!rift)
                continue;
            rift->AddAura(SPELL_FEL_RIFT, rift);
            rift->AddAura(SPELL_FEL_RIFT_GROUND, rift);
            // The ground disc under the BM orange circle (V K26): the same stalker entry wearing the fire disc.
            if (Creature* disc = me->SummonCreature(NPC_FEL_RIFT, spot, TEMPSUMMON_TIMED_DESPAWN, Tune::kRiftLandMs))
                disc->SetDisplayId(Tune::kRiftDiscDisplay, Tune::kRiftDiscScale);
            Track(Mechanic::Circle(me, spot, Tune::kLandYd, Ms(Tune::kRiftLandMs)).Damage(Tune::kLandPct)
                .TankDamage(Tune::kLandPct).Spell(SPELL_INFERNAL_LANDING).Color(kRiftColor).Tag(TAG_FEL_RIFT));
            Rift r;
            r.stalker = rift->GetGUID();
            r.spot = spot;
            r.infernoAtMs = now + Tune::kRiftLandMs - Tune::kInfernoLeadMs;
            r.landAtMs = now + Tune::kRiftLandMs;
            _f.rifts.push_back(r);
            ++placed;
        }
        LogKz("rifts", Acore::StringFormat("n={} placed={} frenzy={}", count, placed, _f.frenzies));
    }

    void UpdateRifts(uint32 now)
    {
        for (auto it = _f.rifts.begin(); it != _f.rifts.end();)
        {
            if (!it->inferno && now >= it->infernoAtMs)
            {
                it->inferno = true;
                if (Creature* rift = me->GetMap()->GetCreature(it->stalker))
                    rift->CastSpell(rift, SPELL_INFERNO, true);
            }
            if (now >= it->landAtMs)
            {
                Position const spot = it->spot;
                it = _f.rifts.erase(it);
                LandInfernal(spot, now);
            }
            else
                ++it;
        }
    }

    void LandInfernal(Position const& spot, uint32 now)
    {
        Creature* infernal = me->SummonCreature(NPC_KAZZAK_INFERNAL, spot, TEMPSUMMON_CORPSE_TIMED_DESPAWN,
            kAddCorpseMs);
        if (!infernal)
            return;
        ApplyAddHealth(infernal, Tune::kInfernalHealth);
        infernal->AddAura(SPELL_IMMOLATION, infernal);
        LeashMechanics::Set(infernal, PullAnchor(), kInfernalLeashYd);
        Mechanic::TrackUnit(me, infernal);
        // Section 7 #11 A: the zone keeps the ranged and the healers out (they take its tick); melee and the off tank
        // stand in it and take the burn from the script (UpdateInfernals), healed.
        BossMechanics::Eligibility rangedHeal;
        rangedHeal.roles = BossMechanics::Role::Healer | BossMechanics::Role::Ranged;
        Infernal i;
        i.guid = infernal->GetGUID();
        i.zone = Mechanic::Zone(me, BossMechanics::Shapes::Circle(BossMechanics::Anchor(infernal),
            Tune::kImmolationYd), Ms(Tune::kImmolationTickMs))
            .Persistent(Ms(Tune::kImmolationZoneMs), Ms(Tune::kImmolationTickMs)).Damage(Tune::kImmolationPct)
            .TankDamage(Tune::kImmolationPct).Spell(SPELL_IMMOLATION_ZONE).Eligible(rangedHeal)
            .Color(kImmolationColor).Tag(TAG_IMMOLATION);
        Track(i.zone);
        i.landMs = now;
        i.nextBurnMs = now + Tune::kImmolationTickMs;
        _f.infernals.push_back(i);
        Unit* target = InfernalTarget(infernal);
        if (target)
        {
            infernal->GetThreatMgr().AddThreat(target, 1000.f);
            infernal->AI()->AttackStart(target);
        }
        LogKz("infernal-land", Acore::StringFormat("at=({:.1f}, {:.1f}, {:.1f}) target={}", spot.GetPositionX(),
            spot.GetPositionY(), spot.GetPositionZ(), target ? target->GetName() : std::string("-")));
    }

    // KZ10: every 2 s each infernal burns the players of the fight within 8 yd whom its zone does not take (melee and
    // tanks), so everyone inside takes 10% a tick once.
    void UpdateInfernals(uint32 now)
    {
        BossMechanics::Registry const* reg = BossMechanics::Registry::Get(me->GetMap());
        for (Infernal& i : _f.infernals)
        {
            if (now < i.nextBurnMs)
                continue;
            i.nextBurnMs = NextDue(i.nextBurnMs, Tune::kImmolationTickMs, now);
            Creature* infernal = me->GetMap()->GetCreature(i.guid);
            if (!infernal || !infernal->IsAlive())
                continue;
            BossMechanics::ActiveMechanic const* zone = reg && i.zone ? reg->Find(i.zone.id) : nullptr;
            for (Player* p : FightPlayers())
            {
                if (!WithinBand(infernal, p, Tune::kImmolationYd, Tune::kBrandZYd))
                    continue;
                if (zone && reg->IsEligible(*zone, p))
                    continue;
                infernal->CastSpell(p, SPELL_IMMOLATION_BURN, true);
            }
        }
    }

    // ---------------------------------------------------------------------------------------------------------------
    // KZ12 / KZ13 / KZ15 The tank kit
    // ---------------------------------------------------------------------------------------------------------------

    void UpdateVoidBolt(uint32 now)
    {
        if (now < _f.nextVoidBoltMs)
            return;
        Unit* tank = me->GetVictim();
        if (!tank)
            return;
        // Rule 14: a refused cast retries in 1 s; the bar lands (he is interrupt immune, InterruptFlags 0).
        SpellCastResult const result = me->CastSpell(tank, SPELL_VOID_BOLT, false);
        if (result != SPELL_CAST_OK)
        {
            _f.nextVoidBoltMs = now + Tune::kVoidBoltRetryMs;
            LogKz("void-bolt-refused", Acore::StringFormat("result={}", uint32(result)));
            return;
        }
        _f.nextVoidBoltMs = NextDue(_f.nextVoidBoltMs, Tune::kVoidBoltEveryMs, now);
    }

    void UpdateThunderclap(uint32 now)
    {
        if (now < _f.nextThunderclapMs)
            return;
        _f.nextThunderclapMs = now + urand(Tune::kThunderclapMinMs, Tune::kThunderclapMaxMs);
        CastThunderclap();
    }

    void CastThunderclap()
    {
        uint32 near = 0;
        for (Player* p : FightPlayers())
            if (me->GetExactDist(p) <= Tune::kThunderclapYd)
                ++near;
        me->CastSpell(me, SPELL_THUNDERCLAP, true);
        LogKz("thunderclap", Acore::StringFormat("near={}", near));
    }

    void UpdateCleave(uint32 now)
    {
        if (now < _f.nextCleaveMs)
            return;
        Unit* victim = me->GetVictim();
        if (!victim || !me->IsWithinMeleeRange(victim))
            return;
        _f.nextCleaveMs = now + urand(Tune::kCleaveMinMs, Tune::kCleaveMaxMs);
        me->CastSpell(victim, SPELL_STOCK_CLEAVE, false);
    }

    // ---------------------------------------------------------------------------------------------------------------
    // Bookkeeping
    // ---------------------------------------------------------------------------------------------------------------

    void Forget(ObjectGuid guid)
    {
        for (Infernal& i : _f.infernals)
            if (i.guid == guid && i.zone)
            {
                Mechanic::Cancel(me, i.zone);
                i.zone = MechanicHandle();
            }
        _f.infernals.erase(std::remove_if(_f.infernals.begin(), _f.infernals.end(),
            [guid](Infernal const& i) { return i.guid == guid; }), _f.infernals.end());
        _f.shades.erase(std::remove_if(_f.shades.begin(), _f.shades.end(),
            [guid](Shade const& s) { return s.guid == guid; }), _f.shades.end());
    }

    // RB-3 / RB-25: units are known by this fight's own guids; one that left the map or died is dropped (the "all
    // dead" fallback that survives a despawn the hooks missed). Spent marks and Brands go too.
    void Prune()
    {
        std::vector<ObjectGuid> gone;
        for (Shade const& s : _f.shades)
            if (!me->GetMap()->GetCreature(s.guid))
                gone.push_back(s.guid);
        for (Infernal const& i : _f.infernals)
        {
            Creature const* c = me->GetMap()->GetCreature(i.guid);
            if (!c || !c->IsAlive())
                gone.push_back(i.guid);
        }
        for (ObjectGuid const& g : gone)
            Forget(g);
        _f.marks.erase(std::remove_if(_f.marks.begin(), _f.marks.end(), [](MarkCast const& m) { return m.done; }),
            _f.marks.end());
        _f.brands.erase(std::remove_if(_f.brands.begin(), _f.brands.end(), [](BrandCast const& b) { return b.done; }),
            _f.brands.end());
        if (_f.handles.size() > kHandleCap)
            _f.handles.erase(_f.handles.begin(), _f.handles.begin() + std::ptrdiff_t(kHandleCap / 2));
    }
};

namespace
{
    boss_lord_kazzak_rework* KazzakAI(Unit* boss)
    {
        Creature* c = boss ? boss->ToCreature() : nullptr;
        if (!c || c->GetEntry() != NPC_LORD_KAZZAK || !c->IsAIEnabled)
            return nullptr;
        return dynamic_cast<boss_lord_kazzak_rework*>(c->AI());
    }

    // The boss that summoned `summon` (a shade, an infernal), if he still fights.
    boss_lord_kazzak_rework* OwnerOf(Creature const* summon)
    {
        TempSummon const* ts = summon ? summon->ToTempSummon() : nullptr;
        boss_lord_kazzak_rework* ai = KazzakAI(ts ? ts->GetSummonerUnit() : nullptr);
        return ai && ai->InFight() ? ai : nullptr;
    }
}

// KZ11 / KZ2: a shade (harvested or a dead player's). It never attacks; the boss walks it in by MovePoint legs; it
// never evades (his fight owns it: the frame despawns it at the fight's end). Not immune to stuns, roots or slows
// (ruling 42).
struct npc_kazzak_shade : public ScriptedAI
{
    explicit npc_kazzak_shade(Creature* creature) : ScriptedAI(creature)
    {
        me->SetReactState(REACT_PASSIVE);
    }

    void Reset() override { }
    void AttackStart(Unit* /*who*/) override { }
    void MoveInLineOfSight(Unit* /*who*/) override { }
    void EnterEvadeMode(EvadeReason /*why*/) override { }
    void UpdateAI(uint32 /*diff*/) override { }
};

// KZ10: Kazzak's Infernal. Fights its target until killed (tauntable); when it loses its target while he fights it
// takes another from his fight inside its leash (rule 18), else it goes. Past its leash (his leash plus 30 yd) it
// cannot attack anyone (CORE-L), so it first walks back to where it landed (R-1 KZ m4); one that cannot get back in
// time is lost.
struct npc_kazzak_infernal : public ScriptedAI
{
    explicit npc_kazzak_infernal(Creature* creature) : ScriptedAI(creature) { }

    void AttackStart(Unit* who) override
    {
        if (_returning)
            return;
        ScriptedAI::AttackStart(who);
    }

    void EnterEvadeMode(EvadeReason /*why*/) override
    {
        if (_returning)
            return;
        boss_lord_kazzak_rework* boss = OwnerOf(me);
        if (boss && !InsideLeash())
        {
            WalkBack();
            return;
        }
        if (boss && Retarget(*boss))
            return;
        Lose(boss ? "no-target" : nullptr);
    }

    void MovementInform(uint32 type, uint32 id) override
    {
        if (!_returning || type != POINT_MOTION_TYPE || id != kInfernalHomePoint)
            return;
        _returning = false;
        me->SetReactState(REACT_AGGRESSIVE);
        boss_lord_kazzak_rework* boss = OwnerOf(me);
        if (boss && Retarget(*boss))
        {
            LogKz("infernal-return", Acore::StringFormat("back=1 walk_ms={}", _returnMs));
            return;
        }
        Lose(boss ? "no-target" : nullptr);
    }

    void JustDied(Unit* /*killer*/) override
    {
        LeashMechanics::Clear(me);
    }

    void UpdateAI(uint32 diff) override
    {
        if (_returning)
        {
            _returnMs += diff;
            if (_returnMs >= kInfernalReturnMaxMs)
                Lose(OwnerOf(me) ? "stuck" : nullptr);
            return;
        }
        if (!UpdateVictim())
            return;
        DoMeleeAttackIfReady();
    }

private:
    bool _returning = false;
    uint32 _returnMs = 0;

    bool InsideLeash() const
    {
        float x = 0.f;
        float y = 0.f;
        float z = 0.f;
        float r = 0.f;
        return !LeashMechanics::Resolve(me, x, y, z, r) || me->IsInDist2d(x, y, r);
    }

    bool Retarget(boss_lord_kazzak_rework& boss)
    {
        Unit* target = boss.InfernalTarget(me);
        if (!target)
            return false;
        me->GetThreatMgr().AddThreat(target, 1000.f);
        AttackStart(target);
        return true;
    }

    // Out of its leash: drop the fight, walk to the landing spot (its home position, inside the leash), then re-target.
    void WalkBack()
    {
        _returning = true;
        _returnMs = 0;
        me->SetReactState(REACT_PASSIVE);
        me->GetThreatMgr().ClearAllThreat();
        me->CombatStop(true);
        me->GetMotionMaster()->Clear();
        me->GetMotionMaster()->MovePoint(kInfernalHomePoint, me->GetHomePosition());
        LogKz("infernal-return", Acore::StringFormat("back=0 dist={:.1f}", me->GetExactDist2d(me->GetHomePosition())));
    }

    // Goes; `why` is logged while his fight lasts (nullptr: the fight is over, the frame's cleanup).
    void Lose(char const* why)
    {
        _returning = false;
        if (why)
            LogKz("infernal-lost", Acore::StringFormat("why={}", why));
        LeashMechanics::Clear(me);
        me->DespawnOrUnsummon();
    }
};

// Rule 27: an area hit of his (the volleys, the Thunderclap) lands only on units already fighting him.
class spell_kazzak_fight_only : public SpellScript
{
    PrepareSpellScript(spell_kazzak_fight_only);

    void Filter(std::list<WorldObject*>& targets)
    {
        Creature const* boss = GetCaster() ? GetCaster()->ToCreature() : nullptr;
        targets.remove_if([boss](WorldObject* obj)
        {
            Unit const* u = obj ? obj->ToUnit() : nullptr;
            return !boss || !u || !WorldBossKit::InFight(boss, u);
        });
    }

    void Register() override
    {
        OnObjectAreaTargetSelect += SpellObjectAreaTargetSelectFn(spell_kazzak_fight_only::Filter, EFFECT_ALL,
            TARGET_UNIT_SRC_AREA_ENEMY);
    }
};

// KZ12 (design batch 9 A): a Void Bolt on a tank still Voidbound (a missed swap) hits for at most 75% of the tank's
// max health. Beside the kit's spell_dungeon_refflat_damage (which sets the 60% at launch, before Voidbound's +50%).
class spell_kazzak_void_bolt : public SpellScript
{
    PrepareSpellScript(spell_kazzak_void_bolt);

    void Cap(SpellEffIndex /*effIndex*/)
    {
        Unit* target = GetHitUnit();
        boss_lord_kazzak_rework const* boss = KazzakAI(GetCaster());
        if (!target || !boss || GetHitDamage() <= 0)
            return;
        uint32 const damage = uint32(GetHitDamage());
        uint32 const hit = boss->VoidBoltHit(target, damage);
        if (hit < damage)
            SetHitDamage(int32(hit));
    }

    void Register() override
    {
        OnEffectHitTarget += SpellEffectFn(spell_kazzak_void_bolt::Cap, EFFECT_0, SPELL_EFFECT_SCHOOL_DAMAGE);
    }
};

// KZ4 Twisted Reflection: any hit above 0 after absorbs on the bearer heals Kazzak 33,000 (the SPEC; stock 21063 healed
// the damage dealer). The proc pattern follows the stock spell_twisted_reflection (boss_doomlord_kazzak.cpp).
class spell_kazzak_twisted_reflection : public AuraScript
{
    PrepareAuraScript(spell_kazzak_twisted_reflection);

    void HandleProc(AuraEffect const* /*aurEff*/, ProcEventInfo& eventInfo)
    {
        PreventDefaultAction();
        DamageInfo* damageInfo = eventInfo.GetDamageInfo();
        if (!damageInfo || !damageInfo->GetDamage())
            return;
        if (boss_lord_kazzak_rework* boss = KazzakAI(GetCaster()))
            boss->TwistedHit(GetTarget(), damageInfo->GetDamage());
    }

    void Register() override
    {
        OnEffectProc += AuraEffectProcFn(spell_kazzak_twisted_reflection::HandleProc, EFFECT_0, SPELL_AURA_DUMMY);
    }
};

// KZ5 Mark of Kazzak: the curse leaving its carrier tells the boss (a removal before the burst cancels the burst).
class spell_kazzak_mark_of_kazzak : public AuraScript
{
    PrepareAuraScript(spell_kazzak_mark_of_kazzak);

    void AfterRemove(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        if (boss_lord_kazzak_rework* boss = KazzakAI(GetCaster()))
            boss->MarkRemoved(GetTarget()->GetGUID(), GetTargetApplication()->GetRemoveMode());
    }

    void Register() override
    {
        AfterEffectRemove += AuraEffectRemoveFn(spell_kazzak_mark_of_kazzak::AfterRemove, EFFECT_0,
            SPELL_AURA_PERIODIC_MANA_LEECH, AURA_EFFECT_HANDLE_REAL);
    }
};

// KZ2 (ruling 43): a death within 50 yd of a fighting Kazzak is half a heal and a soul. The frame's lockout hooks count
// the same deaths for Siphoned Soul; this one only feeds the boss.
class world_bosses_kazzak_playerscript : public PlayerScript
{
public:
    world_bosses_kazzak_playerscript() : PlayerScript("world_bosses_kazzak_playerscript", {
        PLAYERHOOK_ON_PLAYER_JUST_DIED, PLAYERHOOK_ON_PLAYER_KILLED_BY_CREATURE }) { }

    void OnPlayerKilledByCreature(Creature* killer, Player* killed) override
    {
        if (!killer || !killed)
            return;
        Unit* boss = killer;
        if (killer->GetEntry() != NPC_LORD_KAZZAK)
        {
            TempSummon const* ts = killer->ToTempSummon();
            boss = ts ? ts->GetSummonerUnit() : nullptr;
        }
        if (boss_lord_kazzak_rework* ai = KazzakAI(boss))
            ai->NoteKilledByFight(killed);
    }

    void OnPlayerJustDied(Player* player) override
    {
        if (!player || !player->IsInWorld() || player->GetMapId() != kKazzak.map)
            return;
        Creature* boss = player->FindNearestCreature(NPC_LORD_KAZZAK, Tune::kDeathSoulYd, true);
        if (boss_lord_kazzak_rework* ai = KazzakAI(boss))
            ai->PlayerDied(player);
    }
};

// `.wbtest mech kazzak <mechanic>`: one mechanic now on the fighting Kazzak near the GM.
namespace
{
    bool Fire(ChatHandler* handler, int32 action, char const* what)
    {
        WorldBossKit::OpenWorldBossAI* ai = WorldBossTest::FindBossAI(handler, NPC_LORD_KAZZAK);
        if (!ai)
            return false;
        if (!ai->InFight())
        {
            handler->SendErrorMessage("Lord Kazzak is not fighting: pull him first (.wbtest pull).");
            return false;
        }
        ai->DoAction(action);
        handler->PSendSysMessage("Lord Kazzak: {} fired.", what);
        return true;
    }

    bool HandleVolley(ChatHandler* handler)
    {
        return Fire(handler, ACTION_TEST_VOLLEY, "Shadow Bolt Volley");
    }

    bool HandleTwisted(ChatHandler* handler)
    {
        return Fire(handler, ACTION_TEST_TWISTED, "Twisted Reflection");
    }

    bool HandleMarks(ChatHandler* handler)
    {
        return Fire(handler, ACTION_TEST_MARKS, "the marks (Mark of Kazzak and Brand of the Legion)");
    }

    bool HandleHarvest(ChatHandler* handler)
    {
        return Fire(handler, ACTION_TEST_HARVEST, "Soul Harvest");
    }

    bool HandleFrenzy(ChatHandler* handler)
    {
        return Fire(handler, ACTION_TEST_FRENZY, "Frenzy and its fel rifts");
    }

    bool HandleRifts(ChatHandler* handler)
    {
        return Fire(handler, ACTION_TEST_RIFTS, "the fel rifts");
    }

    bool HandleVoidBolt(ChatHandler* handler)
    {
        return Fire(handler, ACTION_TEST_VOID_BOLT, "Void Bolt");
    }

    bool HandleThunderclap(ChatHandler* handler)
    {
        return Fire(handler, ACTION_TEST_THUNDERCLAP, "Thunderclap");
    }

    bool HandleSoul(ChatHandler* handler)
    {
        return Fire(handler, ACTION_TEST_SOUL, "one harvested shade (the nearest player's bearing)");
    }

    ChatCommandTable const& KazzakMechCommands()
    {
        static ChatCommandTable const commands =
        {
            { "volley",      HandleVolley,      SEC_GAMEMASTER, Console::No },
            { "twisted",     HandleTwisted,     SEC_GAMEMASTER, Console::No },
            { "marks",       HandleMarks,       SEC_GAMEMASTER, Console::No },
            { "harvest",     HandleHarvest,     SEC_GAMEMASTER, Console::No },
            { "frenzy",      HandleFrenzy,      SEC_GAMEMASTER, Console::No },
            { "rifts",       HandleRifts,       SEC_GAMEMASTER, Console::No },
            { "voidbolt",    HandleVoidBolt,    SEC_GAMEMASTER, Console::No },
            { "thunderclap", HandleThunderclap, SEC_GAMEMASTER, Console::No },
            { "soul",        HandleSoul,        SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_boss_lord_kazzak_rework()
{
    RegisterCreatureAI(boss_lord_kazzak_rework);
    RegisterCreatureAI(npc_kazzak_shade);
    RegisterCreatureAI(npc_kazzak_infernal);
    RegisterSpellScript(spell_kazzak_fight_only);
    RegisterSpellScript(spell_kazzak_twisted_reflection);
    RegisterSpellScript(spell_kazzak_void_bolt);
    RegisterSpellScript(spell_kazzak_mark_of_kazzak);
    new world_bosses_kazzak_playerscript();
    WorldBossTest::RegisterMechanics(kKazzak.key, KazzakMechCommands());
}
