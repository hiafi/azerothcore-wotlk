/*
 * mod-dungeon-bosses, Zul'Gurub D4H: High Priest Thekal's hard mode, Tigers (heroic only; the altar of Shirvallah's
 * offering arms it). Build spec: docs/dungeons/zul-gurub-rework.md "## High Priest Thekal", "Hard mode" (rulings 86,
 * 95-98) and the Build spec's HM columns; HANDOFF section 3.7.4, section 3.5 rules 1-40 (rule 32 the hard mode shape).
 * Numbers in ThekalHardModeLogic.h; spells in apps/dbc-tools source/npcs/zul_gurub/thekal_hard_mode.py; the yell in
 * the D4H rev.
 *
 * It fights on WP-D4's AI (boss_thekal_rework) through ThekalFight.h, without editing it. S0 already owns the trigger
 * (the altar, heroic only, held through wipes), the pull latch, the kill slot and the loot bit (the raid frame at the
 * pull); bots never arm it (the altar refuses them).
 *
 *   Phase 1   D4's heroic on the hard mode's health (HealthPerPlayer: 70,000 / 57,000 / 66,000, ruling 97).
 *   Rise      all three down together: OnAllDown takes phase 2. 3 s to stand ("RISE, brothers! ..."), 6 s more to
 *             the form: Thekal the stock Tigon, Lor'Khan the pale one (CDI 90924), Zath the black (CDI 90925), each at
 *             full health, 113,000 a player.
 *   TK1       the Blood Oath holds: a tiger that falls lies dead 10 s; the others not all down by then, it rises at
 *             full health with a Broken Oath stack on all three, and the living have Oathbound Fury meanwhile (the
 *             heroic's growth). All three down: they die (Thekal last, by an event outside every hook: his death ends
 *             the fight and frees this object).
 *   Thekal    the Rage, tanked: the heroic tiger's Pounce (15 s), Force Punch (18 s), Maul (20 s, the tanks trade
 *             tigers at every second Maul), Frenzy and Enrage at 20%; the Roar (20 s): 20% and 2% more a Lacerate
 *             stack on the player, then a stack on everyone (ruling 96).
 *   Lor'Khan  the Pale Tiger, tanked by the other tank at D4's Zath spot: Lick Wounds (25 s, 4 s cast, the lowest
 *             tiger 10%: interrupt); Bloodletting (30 s, 1 per 5 marked for 6 s: everyone within 8 yd of a marked
 *             player then gains half that player's stacks).
 *   Zath      the Stalker, no tank: Scent of Blood, a hunt every 8 s on the most-bled player: a 6 yd circle on their
 *             spot, 1.5 s, 30% and a stack; he leaps there, then rakes whoever is nearest.
 *   TK17      every 20 s the troll spirit of one oathbrother rises for 8 s, in turn: Thekal's Bladestorm (the heroic
 *             storm: 10 yd growing 2 yd a second, at the farthest player at 30%, Rend), Lor'Khan's Prayer of Healing
 *             on the three tigers (kick it; the heroic Smite volley while he prays), Zath's Shadowstrike (D4's).
 *   TK21      the hard enrage at 7:00 (D4's aura).
 *   No Zulian Guardians in phase 2 (ruling 96): D4's tiger kit does not run (OnAllDown returned true).
 *
 * Every mechanic logs one INFO line "zg thekal hm-<mechanic> ..." with the three bars (hp=t/l/z).
 * `.dbtest zg thekalhm info|state|fire <mechanic>|fall <member>`; `.dbtest zg thekal tiger` brings phase 2 on.
 *
 * No stock code is mirrored here: the Pounce, Force Punch, Maul and spirit moves follow WP-D4's own code in this
 * module (boss_thekal_rework.cpp), whose tiger kit does not run in the hard mode's phase 2.
 */

#include "BossMechanics.h"
#include "Chat.h"
#include "ChatCommand.h"
#include "Creature.h"
#include "CreatureAI.h"
#include "DungeonKit.h"
#include "InstanceScript.h"
#include "Map.h"
#include "MechanicDescriptor.h"
#include "MotionMaster.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "Random.h"
#include "Spell.h"
#include "SpellAuraEffects.h"
#include "SpellAuras.h"
#include "StringFormat.h"
#include "TemporarySummon.h"
#include "ThekalFight.h"
#include "ThekalHardModeLogic.h"
#include "ThekalLogic.h"
#include "ZulGurubKit.h"
#include "ZulGurubRework.h"
#include "ZulGurubTestCommand.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <optional>
#include <string>
#include <vector>

using namespace Acore::ChatCommands;
using namespace ZulGurubRework;
using namespace ZgThekal;
using BossMechanics::MechanicHandle;
using BossMechanics::MechanicRef;

namespace HM = ZgThekalHardMode;
namespace HmTune = ZgThekalHardMode::Tune;

namespace
{
    Milliseconds Ms(uint32 ms)
    {
        return Milliseconds(ms);
    }

    std::string Names(std::vector<Player*> const& players)
    {
        std::string out;
        for (Player const* p : players)
            out += (out.empty() ? "" : ",") + std::string(p->GetName());
        return out.empty() ? std::string("-") : out;
    }

    // `n` distinct entries of `from` in random order (fewer when `from` is short).
    std::vector<Player*> PickRandom(std::vector<Player*> from, uint32 n)
    {
        for (std::size_t i = from.size(); i > 1; --i)
            std::swap(from[i - 1], from[urand(0, uint32(i - 1))]);
        if (from.size() > n)
            from.resize(n);
        return from;
    }

    // D4's AI as the hard mode sees it (boss_thekal_rework derives from ThekalFight).
    ThekalFight* FightOf(Creature* thekal)
    {
        if (!thekal || thekal->GetEntry() != NPC_THEKAL || !thekal->IsAIEnabled)
            return nullptr;
        return dynamic_cast<ThekalFight*>(thekal->AI());
    }

    // The Lacerate stacks on `u` (all of them are Thekal's: every source casts it from him so they add up).
    uint32 LacerateStacks(Creature const* thekal, Unit const* u)
    {
        if (!thekal || !u)
            return 0;
        Aura const* a = u->GetAura(SPELL_LACERATE, thekal->GetGUID());
        return a ? a->GetStackAmount() : 0;
    }

    void AddLacerate(Creature* thekal, Unit* u, uint32 n)
    {
        if (!thekal || !u || !n || !u->IsAlive())
            return;
        Aura* a = u->GetAura(SPELL_LACERATE, thekal->GetGUID());
        if (!a)
        {
            thekal->CastSpell(u, SPELL_LACERATE, true);
            if (--n == 0)
                return;
            a = u->GetAura(SPELL_LACERATE, thekal->GetGUID());
        }
        if (a)
            a->ModStackAmount(int32(n));
    }

    // The fight's auras of this WP on players (the frame strips D4's list; these two are the hard mode's).
    constexpr std::array<uint32, 2> kPlayerAuras = { { HM::SPELL_BLOODLETTING, HM::SPELL_SCENT_OF_BLOOD } };

    // The tigers' displays (apps/dbc-tools source/npcs/zul_gurub/_visuals.py DISPLAY_LORKHAN_TIGER /
    // DISPLAY_ZATH_TIGER, WP-V; lib/test_zul_gurub_thekal_hard_mode.py pins both). No scale: the rows carry it.
    uint32 constexpr kDisplayLorkhanTiger = 90924;
    uint32 constexpr kDisplayZathTiger = 90925;
}

class TigersHardMode;

namespace
{
    void FinishTheOath(Creature* thekal);
}

// -------------------------------------------------------------------------------------------------------------------
// The hard mode's pull
// -------------------------------------------------------------------------------------------------------------------

class TigersHardMode final : public ThekalHardMode
{
public:
    explicit TigersHardMode(Creature* boss) : _map(boss ? boss->GetMap() : nullptr),
        _thekal(boss ? boss->GetGUID() : ObjectGuid::Empty) { }

    // ================================================================================================================
    // The hooks (ThekalFight.h)
    // ================================================================================================================

    void OnEngage(ThekalFight& fight) override
    {
        fight.FightLog("hm-engage", Acore::StringFormat("tigers=1 health={}/{}/{} tiger={} held={} enrage={}s",
            HM::HealthPerPlayer(MEMBER_THEKAL), HM::HealthPerPlayer(MEMBER_LORKHAN), HM::HealthPerPlayer(MEMBER_ZATH),
            HmTune::kTigerHealth, fight.Held(), HmTune::kHardEnrageMs / 1000));
    }

    uint32 HealthPerPlayer(ThekalFight const& /*fight*/, Member m) const override
    {
        return HM::HealthPerPlayer(m);
    }

    bool OnAllDown(ThekalFight& fight) override
    {
        uint32 const now = fight.FightMs();
        _stage = Stage::Rising;
        _standAtMs = now + HmTune::kRiseStandMs;
        _formAtMs = _standAtMs + HmTune::kRiseFormMs;
        _stood = false;
        fight.FightLog("hm-all-down", Acore::StringFormat("time={}s rise_in={}s", now / 1000,
            (HmTune::kRiseStandMs + HmTune::kRiseFormMs) / 1000));
        return true;
    }

    bool OnLethal(ThekalFight& fight, Member m, Creature* body, uint32& damage) override
    {
        if (_stage != Stage::Tigers || !body || m >= MEMBER_COUNT || _oath.IsDown(m))
        {
            damage = 0;     // standing up, lying dead, or the oath already ended: nothing dies by a hit
            return true;
        }
        damage = body->GetHealth() > 1 ? body->GetHealth() - 1 : 0;
        uint32 const now = fight.FightMs();
        OathBook::FallResult const fall = _oath.Fall(m, now);
        if (!fall.accepted)
        {
            damage = 0;
            return true;
        }
        fight.LayDown(body);
        fight.Say(body, m == MEMBER_THEKAL ? uint8(EMOTE_THEKAL_DIES) : uint8(EMOTE_ZEALOT_DIES));
        if (m == MEMBER_THEKAL)
            _pounces.clear();
        else if (m == MEMBER_LORKHAN)
            _lick = CastWatch();
        else
            _scent = ScentRun();
        fight.FightLog("hm-fall", Acore::StringFormat("member={} down={} window={}s broken={} {}", kMemberKeys[m],
            3 - _oath.LivingCount(), HmTune::kDownWindowMs / 1000, _oath.BrokenOaths(), Bars(fight)));
        if (fall.allDown)
        {
            // The oath is kept: all three die. Thekal's death ends the fight (and frees this object), so it runs
            // from an event on him, outside every hook of this pull.
            _stage = Stage::Killing;
            UpdateFury(fight, now);
            if (Creature* thekal = fight.Thekal())
                thekal->m_Events.AddEventAtOffset([thekal]() { FinishTheOath(thekal); }, Ms(0));
            fight.FightLog("hm-oath-kept", Acore::StringFormat("time={}s broken={}", now / 1000,
                _oath.BrokenOaths()));
            return true;
        }
        if (fall.windowOpened)
            fight.FightLog("hm-fury", Acore::StringFormat("on pct={}", FuryDamagePct(true, 0)));
        UpdateFury(fight, now);
        return true;
    }

    void OnBeat(ThekalFight& fight) override
    {
        uint32 const now = fight.FightMs();
        if (!_hardEnraged && now >= HmTune::kHardEnrageMs && _stage != Stage::Killing)
            HardEnrage(fight, now);
        if (_stage != Stage::Tigers)
            return;

        // TK1: the risers, then Fury on the living.
        std::array<bool, MEMBER_COUNT> const due = _oath.DueRisers(now);
        for (uint8 i = 0; i < MEMBER_COUNT; ++i)
            if (due[i])
                RiseTiger(fight, Member(i), now);
        UpdateFury(fight, now);

        if (now >= _parkRenewMs)
        {
            ParkLorkhan(fight);
            _parkRenewMs = now + HmTune::kParkRenewMs;
        }
        if (now >= _nextSpiritMs)
        {
            _nextSpiritMs = NextDue(_nextSpiritMs, HmTune::kSpiritEveryMs, now);
            NextSpirit(fight, now);
        }
        if (Standing(fight, MEMBER_THEKAL))
            BeatThekal(fight, now);
        if (Standing(fight, MEMBER_LORKHAN))
            BeatLorkhan(fight, now);
        if (Standing(fight, MEMBER_ZATH) && now >= _nextScentMs)
        {
            _nextScentMs = NextDue(_nextScentMs, HmTune::kScentEveryMs, now);
            StartScent(fight, now);
        }
    }

    void OnUpdate(ThekalFight& fight, uint32 /*diff*/) override
    {
        uint32 const now = fight.FightMs();
        if (_stage == Stage::Rising)
        {
            UpdateRise(fight, now);
            return;
        }
        if (_stage != Stage::Tigers)
            return;
        UpdatePounces(fight, now);
        UpdateScent(fight, now);
        UpdateStorm(fight, now);
        UpdatePrayer(fight, now);
        UpdateLick(fight, now);
        // D4's own swing stays off after the oath book of phase 1 closed: the tiger swings from here.
        if (Standing(fight, MEMBER_THEKAL))
        {
            Creature* thekal = fight.Thekal();
            if (thekal->GetVictim() && !thekal->HasUnitState(UNIT_STATE_CASTING) && thekal->IsAIEnabled)
                thekal->AI()->DoMeleeAttackIfReady();
        }
    }

    void ConfigureDescriptor(ThekalFight& fight, BossMechanics::Descriptor& d) override
    {
        if (_stage != Stage::Tigers)
            return;     // phase 1 and the rise are D4's
        // TK1: the three tigers die together (a floor where damage holds, leveled).
        BossMechanics::KillTogetherSpec together;
        for (uint8 i = 0; i < MEMBER_COUNT; ++i)
            if (Creature* b = fight.Body(Member(i)))
                together.units.push_back(b->GetGUID());
        together.priority = 1;
        together.who = BossMechanics::Who::Dps;
        together.levelPct = HmTune::kOathLevelPct;
        together.floorPct = HmTune::kOathFloorPct;
        together.evenPct = ZgThekal::Tune::kOathEvenPct;              // BR-TK: as phase 1
        together.levelHoldPct = ZgThekal::Tune::kOathLevelHoldPct;
        Mechanic::AddKillTogether(d, together);
        // Lor'Khan, the Pale Tiger: the other tank's (rule 17), Lick Wounds on the kick list, the Maul swap trades him.
        d.targets.emplace_back(kEntryLorkhan, int8(1), BossMechanics::Who::AssistTank);
        d.interrupts.emplace_back(kEntryLorkhan, uint32(HM::SPELL_LICK_WOUNDS), uint8(3), Ms(HmTune::kLickEveryMs));
        d.tauntSwaps.emplace_back(kEntryLorkhan, uint32(SPELL_LACERATE), uint8(0));
    }

    void OnEnd(ThekalFight& fight, bool died) override
    {
        Creature* thekal = fight.Thekal();
        for (MechanicHandle const& h : { _parkLorkhan, _storm.zone })
            if (h && thekal)
                Mechanic::Cancel(thekal, h);
        if (thekal && thekal->IsInWorld())
        {
            for (auto const& ref : thekal->GetMap()->GetPlayers())
                if (Player* p = ref.GetSource())
                    for (uint32 spell : kPlayerAuras)
                        p->RemoveAurasDueToSpell(spell);
            for (ObjectGuid const& g : { _storm.guid, _prayer.guid })
                if (Creature* spirit = thekal->GetMap()->GetCreature(g))
                    spirit->DespawnOrUnsummon();
        }
        // The zealots' tiger looks: a corpse keeps its form on the kill; any living body goes back to the troll.
        for (Member m : { MEMBER_LORKHAN, MEMBER_ZATH })
        {
            Creature* z = fight.Body(m);
            if (!z || !z->IsAlive() || _stage == Stage::PhaseOne)
                continue;
            z->DeMorph();
            z->LoadEquipment(z->GetOriginalEquipmentId(), true);
            z->GetMotionMaster()->Clear();
        }
        fight.FightLog("hm-end", Acore::StringFormat("died={} stage={} broken={} roars={} pounces={} punches={} "
            "mauls={} swaps={} licks={} licks_kicked={} bloodlettings={} scents={} spirits={} prayers_kicked={}",
            died ? 1 : 0, StageName(), _oath.BrokenOaths(), _roars, _pouncesMade, _punches, _mauls, _swaps, _licks,
            _licksKicked, _bloodlettings, _scents, _spirits, _prayersKicked));
    }

    // ================================================================================================================
    // `.dbtest zg thekalhm ...`
    // ================================================================================================================

    bool KillPending() const { return _stage == Stage::Killing; }

    std::string TestState(ThekalFight& fight) const
    {
        uint32 const now = fight.FightMs();
        auto left = [now](uint32 due) { return due > now ? (due - now) / 1000 : 0; };
        std::string members;
        for (uint8 i = 0; i < MEMBER_COUNT; ++i)
            members += Acore::StringFormat(" {}={}", kMemberKeys[i], _oath.IsDown(Member(i))
                ? Acore::StringFormat("down({}s)", _oath.LeftMs(Member(i), now) / 1000) : std::string("up"));
        return Acore::StringFormat("stage={}{} broken={} next: spirit={}s({}) roar={}s pounce={}s punch={}s maul={}s "
            "lick={}s bloodletting={}s scent={}s; holder_mauls={} storm={} prayer={} hard_enrage={} {}", StageName(),
            members, _oath.BrokenOaths(), left(_nextSpiritMs), kMemberKeys[HM::SpiritFor(_spiritTurn)],
            left(_nextRoarMs), left(_nextPounceMs), left(_nextPunchMs), left(_nextMaulMs), left(_nextLickMs),
            left(_nextBloodlettingMs), left(_nextScentMs), _maulsOnHolder, _storm.active ? 1 : 0,
            _prayer.active ? 1 : 0, _hardEnraged ? 1 : 0, Bars(fight));
    }

    // `fire <mechanic>`: phase 2 only (the tigers up); `forced` the target where the mechanic takes one.
    bool FireNow(ThekalFight& fight, std::string const& what, Player* forced)
    {
        uint32 const now = fight.FightMs();
        if (what == "enrage")
            return !_hardEnraged && (HardEnrage(fight, now), true);
        if (_stage != Stage::Tigers)
            return false;
        if (what == "spiritthekal")
            return StartSpiritStorm(fight, now);
        if (what == "spiritlorkhan")
            return StartSpiritPrayer(fight, now);
        if (what == "spiritzath")
            return fight.FireNow(Kit::SpiritZath, nullptr);
        if (what == "pounce" || what == "punch" || what == "maul" || what == "roar")
        {
            if (!Standing(fight, MEMBER_THEKAL))
                return false;
            if (what == "pounce")
                return Pounce(fight, forced, now);
            if (what == "punch")
                return ForcePunch(fight);
            if (what == "maul")
                return Maul(fight);
            return Roar(fight);
        }
        if (what == "lick")
            return Standing(fight, MEMBER_LORKHAN) && StartLick(fight, now);
        if (what == "bloodletting")
            return Standing(fight, MEMBER_LORKHAN) && Bloodletting(fight);
        if (what == "scent")
            return Standing(fight, MEMBER_ZATH) && StartScent(fight, now, forced);
        return false;
    }

    // `fall <member>`: that tiger takes a lethal hit now (the oath's path).
    bool TestFall(ThekalFight& fight, Member m)
    {
        Creature* body = fight.Body(m);
        if (_stage != Stage::Tigers || !body || !body->IsAlive() || _oath.IsDown(m))
            return false;
        uint32 damage = body->GetHealth();
        OnLethal(fight, m, body, damage);
        body->SetHealth(std::max<uint32>(1, body->GetHealth() - std::min(damage, body->GetHealth() - 1)));
        return true;
    }

    // ================================================================================================================
    // Registry and event callbacks
    // ================================================================================================================

    // The kill (FinishTheOath): the zealots die first; Thekal's killer is his loot recipient (else a player of the
    // fight), so the kill binds and loots as a player kill.
    Player* KillZealotsAndPickKiller(ThekalFight& fight)
    {
        for (Member m : { MEMBER_LORKHAN, MEMBER_ZATH })
            if (Creature* z = fight.Body(m))
                if (z->IsAlive())
                {
                    z->SetControlled(false, UNIT_STATE_ROOT);
                    Unit::Kill(z, z);
                }
        Creature* thekal = fight.Thekal();
        Player* killer = thekal ? thekal->GetLootRecipient() : nullptr;
        if (!killer || !killer->IsInMap(thekal))
        {
            std::vector<Player*> const players = fight.FightPlayers();
            killer = players.empty() ? nullptr : players.front();
        }
        fight.FightLog("hm-kill", Acore::StringFormat("killer={} broken={}", killer ? killer->GetName() : "-",
            _oath.BrokenOaths()));
        return killer;
    }

private:
    enum class Stage : uint8
    {
        PhaseOne,   // D4's heroic phase 1
        Rising,     // all three down: standing up, then the forms
        Tigers,     // phase 2
        Killing,    // all three tigers down: the kill event is queued
    };

    struct CastWatch
    {
        bool active = false;
        uint32 startMs = 0;
        uint32 castMs = 0;
        ObjectGuid target;
    };

    struct PounceRun
    {
        ObjectGuid target;
        uint32 jumpAtMs = 0;
    };

    struct ScentRun
    {
        bool active = false;
        uint32 jumpAtMs = 0;
        Position spot;
    };

    struct StormRun
    {
        bool active = false;
        ObjectGuid guid;
        uint32 startMs = 0;
        uint32 step = 0;
        uint32 nextMoveMs = 0;
        MechanicHandle zone;
    };

    struct PrayerRun
    {
        bool active = false;
        ObjectGuid guid;
        uint32 startMs = 0;
        uint32 castMs = 0;
        uint32 nextVolleyMs = 0;
    };

    char const* StageName() const
    {
        switch (_stage)
        {
            case Stage::PhaseOne: return "phase1";
            case Stage::Rising: return "rising";
            case Stage::Tigers: return "tigers";
            case Stage::Killing: return "killing";
        }
        return "?";
    }

    // The three bars on every cycle line (LS Z62: raid DPS from the log).
    std::string Bars(ThekalFight& fight) const
    {
        std::array<float, MEMBER_COUNT> pct = { { 0.f, 0.f, 0.f } };
        for (uint8 i = 0; i < MEMBER_COUNT; ++i)
            if (Creature* b = fight.Body(Member(i)))
                pct[i] = b->IsAlive() ? b->GetHealthPct() : 0.f;
        return Acore::StringFormat("hp={:.1f}/{:.1f}/{:.1f}", pct[0], pct[1], pct[2]);
    }

    bool Standing(ThekalFight& fight, Member m) const
    {
        if (_stage != Stage::Tigers || _oath.IsDown(m))
            return false;
        Creature* body = fight.Body(m);
        return body && body->IsAlive();
    }

    // ---- the rise of the three tigers -----------------------------------------------------------------------------

    void UpdateRise(ThekalFight& fight, uint32 now)
    {
        if (!_stood && now >= _standAtMs)
        {
            _stood = true;
            for (uint8 i = 0; i < MEMBER_COUNT; ++i)
                if (Creature* b = fight.Body(Member(i)))
                    if (b->IsAlive())
                    {
                        b->SetStandState(UNIT_STAND_STATE_STAND);
                        b->CastSpell(b, SPELL_RISE_IMPACT_VISUAL, true);
                    }
            fight.Say(fight.Thekal(), HM::SAY_THREE_TIGERS);
            fight.FightLog("hm-rise", Acore::StringFormat("form_in={}s", HmTune::kRiseFormMs / 1000));
        }
        if (now >= _formAtMs)
            FormTigers(fight, now);
    }

    void FormTigers(ThekalFight& fight, uint32 now)
    {
        Creature* thekal = fight.Thekal();
        Creature* lorkhan = fight.Body(MEMBER_LORKHAN);
        Creature* zath = fight.Body(MEMBER_ZATH);
        thekal->CastSpell(thekal, SPELL_TIGER_FORM, true);
        thekal->LoadEquipment(0, true);
        if (lorkhan && lorkhan->IsAlive())
        {
            lorkhan->SetDisplayId(kDisplayLorkhanTiger);
            lorkhan->LoadEquipment(0, true);
        }
        if (zath && zath->IsAlive())
        {
            zath->SetDisplayId(kDisplayZathTiger);
            zath->LoadEquipment(0, true);
        }
        _oath.Reset();
        _stage = Stage::Tigers;
        for (uint8 i = 0; i < MEMBER_COUNT; ++i)
            if (Creature* b = fight.Body(Member(i)))
                if (b->IsAlive())
                {
                    fight.SetBodyHealth(b, HmTune::kTigerHealth, 100.f);
                    fight.StandUp(b, b->GetMaxHealth());
                    FixReact(fight, Member(i), true);
                }

        _nextPounceMs = now + HmTune::kPounceFirstMs;
        _nextPunchMs = now + HmTune::kPunchFirstMs;
        _nextMaulMs = now + HmTune::kMaulFirstMs;
        _nextRoarMs = now + HmTune::kRoarFirstMs;
        _nextFrenzyMs = now + HmTune::kFrenzyFirstMs;
        _nextLickMs = now + HmTune::kLickFirstMs;
        _nextBloodlettingMs = now + HmTune::kBloodlettingFirstMs;
        _nextScentMs = now + HmTune::kScentFirstMs;
        _nextSpiritMs = now + HmTune::kSpiritFirstMs;
        _spiritTurn = 0;
        _parkRenewMs = now + HmTune::kParkRenewMs;
        ParkLorkhan(fight);
        fight.RefreshDescriptor();
        fight.FightLog("hm-tigers", Acore::StringFormat("time={}s held={} health={}/{}/{} enrage_in={}s",
            now / 1000, fight.Held(), thekal->GetMaxHealth(), lorkhan ? lorkhan->GetMaxHealth() : 0,
            zath ? zath->GetMaxHealth() : 0, now < HmTune::kHardEnrageMs ? (HmTune::kHardEnrageMs - now) / 1000 : 0));
    }

    // A tiger on its feet: Thekal fights his tank (StandUp did it); Lor'Khan is the other tank's (StandUp leaves him
    // passive, his phase 1 rule); Zath has no tank.
    void FixReact(ThekalFight& fight, Member m, bool formed)
    {
        Creature* body = fight.Body(m);
        if (!body || !body->IsAlive())
            return;
        if (m == MEMBER_LORKHAN)
        {
            body->SetControlled(false, UNIT_STATE_ROOT);
            body->SetReactState(REACT_AGGRESSIVE);
            if (formed)
            {
                // Rule 17: the assist tank first (a tank not on Thekal), else the nearest player.
                if (Player* tank = AssistTank(fight, body))
                {
                    body->GetThreatMgr().ResetAllThreat();
                    body->GetThreatMgr().AddThreat(tank, 1000.f);
                }
            }
            if (Unit* victim = body->SelectVictim())
                body->AI()->AttackStart(victim);
        }
        else if (m == MEMBER_ZATH)
        {
            body->SetReactState(REACT_PASSIVE);
            body->AttackStop();
        }
    }

    Player* AssistTank(ThekalFight& fight, Creature* add)
    {
        Unit const* main = fight.Thekal()->GetVictim();
        Player* best = nullptr;
        Player* nearest = nullptr;
        for (Player* p : fight.FightPlayers())
        {
            if (!nearest || add->GetExactDist(p) < add->GetExactDist(nearest))
                nearest = p;
            if (p == main || !p->HasTankSpec())
                continue;
            if (!best || add->GetExactDist(p) < add->GetExactDist(best))
                best = p;
        }
        return best ? best : nearest;
    }

    // The Lor'Khan tiger's tank spot (within taunt range of Thekal's tank for the Maul trade), bots' tanks only.
    void ParkLorkhan(ThekalFight& fight)
    {
        Creature* thekal = fight.Thekal();
        if (_parkLorkhan)
            Mechanic::Cancel(thekal, _parkLorkhan);
        _parkLorkhan = {};
        Creature* lorkhan = fight.Body(MEMBER_LORKHAN);
        if (!lorkhan || !lorkhan->IsAlive())
            return;
        BossMechanics::Eligibility tankOnly;
        tankOnly.roles = BossMechanics::Role::Tank;
        Position const spot(HM::kLorkhanTigerSpot.x, HM::kLorkhanTigerSpot.y, HM::kLorkhanTigerSpot.z, 0.f);
        MechanicRef ref = Mechanic::Circle(thekal, BossMechanics::Anchor(spot), kParkYd, Ms(HmTune::kParkMs));
        ref.Park(lorkhan).NoTelegraph().Eligible(tankOnly).Tag(TAG_PARK);
        _parkLorkhan = ref.Handle();
    }

    // ---- TK1, TK2 in phase 2 ----------------------------------------------------------------------------------------

    void RiseTiger(ThekalFight& fight, Member m, uint32 now)
    {
        uint32 const stacks = _oath.Rise(m);
        Creature* body = fight.Body(m);
        if (!body || !body->IsAlive())
            return;
        fight.StandUp(body, body->GetMaxHealth());
        FixReact(fight, m, false);
        body->CastSpell(body, SPELL_RISE_IMPACT_VISUAL, true);
        for (uint8 i = 0; i < MEMBER_COUNT; ++i)
            if (Creature* other = fight.Body(Member(i)))
                if (other->IsAlive())
                    other->CastSpell(other, SPELL_BROKEN_OATH, true);
        fight.Say(body, m == MEMBER_THEKAL ? uint8(EMOTE_THEKAL_RISES) : uint8(EMOTE_ZEALOT_RISES));
        // Its kit picks up a few seconds later, not in a burst of the beats it missed.
        uint32 const grace = now + HmTune::kRiseGraceMs;
        auto push = [grace](uint32& due) { due = std::max(due, grace); };
        if (m == MEMBER_THEKAL)
        {
            for (uint32* due : { &_nextPounceMs, &_nextPunchMs, &_nextMaulMs, &_nextRoarMs, &_nextFrenzyMs })
                push(*due);
        }
        else if (m == MEMBER_LORKHAN)
        {
            push(_nextLickMs);
            push(_nextBloodlettingMs);
            ParkLorkhan(fight);
        }
        else
            push(_nextScentMs);
        fight.FightLog("hm-broken-oath", Acore::StringFormat("member={} stacks={} health={} time={}s {}",
            kMemberKeys[m], stacks, body->GetHealth(), now / 1000, Bars(fight)));
    }

    // Oathbound Fury on the living while one lies dead, the heroic's growth (rule 31: reasserted every beat).
    void UpdateFury(ThekalFight& fight, uint32 now)
    {
        bool const on = _stage == Stage::Tigers && _oath.AnyDown();
        int32 const pct = int32(FuryDamagePct(true, now - _oath.WindowOpenAt()));
        for (uint8 i = 0; i < MEMBER_COUNT; ++i)
        {
            Creature* body = fight.Body(Member(i));
            if (!body || !body->IsAlive())
                continue;
            if (!on || _oath.IsDown(Member(i)))
            {
                body->RemoveAurasDueToSpell(SPELL_OATHBOUND_FURY);
                continue;
            }
            Aura* aura = body->GetAura(SPELL_OATHBOUND_FURY);
            if (!aura)
                aura = body->AddAura(SPELL_OATHBOUND_FURY, body);
            if (aura)
                if (AuraEffect* eff = aura->GetEffect(EFFECT_0))
                    if (eff->GetAmount() != pct)
                        eff->ChangeAmount(pct);
        }
        if (_furyOn && !on)
            fight.FightLog("hm-fury", "off");
        _furyOn = on;
    }

    // ---- TK21 HM ----------------------------------------------------------------------------------------------------

    void HardEnrage(ThekalFight& fight, uint32 now)
    {
        _hardEnraged = true;
        for (uint8 i = 0; i < MEMBER_COUNT; ++i)
            if (Creature* b = fight.Body(Member(i)))
                if (b->IsAlive())
                    b->CastSpell(b, SPELL_LOST_TO_THE_TIGER, true);
        fight.Say(fight.Thekal(), EMOTE_LOST_TO_THE_TIGER);
        fight.FightLog("hm-hard-enrage", Acore::StringFormat("time={}s stage={} {}", now / 1000, StageName(),
            Bars(fight)));
    }

    // ---- Thekal, the Rage -------------------------------------------------------------------------------------------

    void BeatThekal(ThekalFight& fight, uint32 now)
    {
        Creature* thekal = fight.Thekal();
        if (!_enraged && thekal->HealthBelowPct(int32(HmTune::kEnrageBelowPct)))
        {
            _enraged = true;
            thekal->CastSpell(thekal, SPELL_ENRAGE, true);
            fight.FightLog("hm-enrage", Bars(fight));
        }
        if (now >= _nextFrenzyMs)
        {
            _nextFrenzyMs = NextDue(_nextFrenzyMs, HmTune::kFrenzyEveryMs, now);
            thekal->CastSpell(thekal, SPELL_FRENZY, true);
            fight.FightLog("hm-frenzy", Bars(fight));
        }
        if (now >= _nextRoarMs)
        {
            _nextRoarMs = NextDue(_nextRoarMs, HmTune::kRoarEveryMs, now);
            Roar(fight);
        }
        if (now >= _nextMaulMs)
        {
            _nextMaulMs = NextDue(_nextMaulMs, HmTune::kMaulEveryMs, now);
            Maul(fight);
        }
        bool const busy = thekal->HasUnitState(UNIT_STATE_CASTING) || thekal->HasUnitState(UNIT_STATE_JUMPING);
        if (now >= _nextPunchMs && !busy)
        {
            _nextPunchMs = NextDue(_nextPunchMs, HmTune::kPunchEveryMs, now);
            ForcePunch(fight);
        }
        else if (now >= _nextPounceMs && !busy)
        {
            _nextPounceMs = NextDue(_nextPounceMs, HmTune::kPounceEveryMs, now);
            Pounce(fight, nullptr, now);
        }
    }

    // TK13 HM: 20% and 2% more a Lacerate stack on each player, then a stack on everyone (ruling 96).
    bool Roar(ThekalFight& fight)
    {
        Creature* thekal = fight.Thekal();
        std::vector<Player*> const players = fight.FightPlayers();
        fight.Say(thekal, EMOTE_ROAR);
        uint32 most = 0;
        for (Player* p : players)
        {
            uint32 const stacks = LacerateStacks(thekal, p);
            most = std::max(most, stacks);
            int32 const amount = int32(DungeonKit::RefFlatOn(thekal, p, HM::RoarPct(stacks)));
            thekal->CastCustomSpell(p, HM::SPELL_HM_ROAR, &amount, nullptr, nullptr, true);
            AddLacerate(thekal, p, 1);
        }
        ++_roars;
        fight.FightLog("hm-roar", Acore::StringFormat("hit={} most_stacks={} top_pct={:.0f} {}", players.size(), most,
            HM::RoarPct(most), Bars(fight)));
        return true;
    }

    // TK16 HM: a Lacerate stack on his tank; at every second Maul on the same tank the tanks trade tigers.
    bool Maul(ThekalFight& fight)
    {
        Creature* thekal = fight.Thekal();
        Unit* victim = thekal->GetVictim();
        if (!victim)
            return false;
        thekal->CastSpell(victim, SPELL_MAUL, true);
        AddLacerate(thekal, victim, 1);
        if (victim->GetGUID() != _maulHolder)
        {
            _maulHolder = victim->GetGUID();
            _maulsOnHolder = 0;
        }
        ++_maulsOnHolder;
        ++_mauls;
        bool swap = false;
        if (HM::MaulSwapDue(_maulsOnHolder))
        {
            _maulsOnHolder = 0;
            swap = Mechanic::TauntSwapNow(thekal, thekal);
            if (Standing(fight, MEMBER_LORKHAN))
                Mechanic::TauntSwapNow(thekal, fight.Body(MEMBER_LORKHAN));
            if (swap)
                ++_swaps;
        }
        fight.FightLog("hm-maul", Acore::StringFormat("tank={} stacks={} holder_mauls={} swap={} {}",
            victim->GetName(), LacerateStacks(thekal, victim), _maulsOnHolder, swap ? 1 : 0, Bars(fight)));
        return true;
    }

    bool ForcePunch(ThekalFight& fight)
    {
        Creature* thekal = fight.Thekal();
        thekal->CastSpell(thekal, SPELL_FORCE_PUNCH_CAST, false);
        MechanicRef ref = Mechanic::Circle(thekal, BossMechanics::Anchor(thekal), HmTune::kPunchYd,
            Ms(HmTune::kPunchCastMs));
        ref.Damage(HmTune::kPunchPct).TankDamage(HmTune::kPunchPct).Spell(SPELL_FORCE_PUNCH_HIT)
            .Color(BossMechanics::Color::Red).Tag(TAG_FORCE_PUNCH);
        ref.OnHit(OnHit([](TigersHardMode&, ThekalFight&, Creature* boss, Unit* hit)
        {
            boss->CastSpell(hit, SPELL_FORCE_PUNCH_KNOCKBACK, true);
        }));
        fight.Track(ref.Handle());
        ++_punches;
        fight.FightLog("hm-force-punch", Bars(fight));
        return true;
    }

    bool Pounce(ThekalFight& fight, Player* forced, uint32 now)
    {
        Creature* thekal = fight.Thekal();
        Player* target = forced;
        if (!target)
        {
            std::vector<Player*> const players = fight.FightPlayers();
            std::vector<Player*> far;
            for (Player* p : players)
                if (thekal->GetExactDist2d(p) > HmTune::kPounceMinRangeYd)
                    far.push_back(p);
            std::vector<Player*> const& from = far.empty() ? players : far;
            if (from.empty())
                return false;
            target = from[urand(0, uint32(from.size() - 1))];
        }
        thekal->AddAura(SPELL_POUNCE_MARK, target);
        ObjectGuid const guid = target->GetGUID();
        MechanicRef ref = Mechanic::RunOut(thekal, target, HmTune::kPounceYd, Ms(HmTune::kPounceWarnMs));
        ref.Damage(HmTune::kPouncePct).TankDamage(HmTune::kPouncePct).Spell(SPELL_POUNCE_SPLASH)
            .Rider(SPELL_POUNCE_KNOCKDOWN).Color(BossMechanics::Color::Red).Tag(TAG_POUNCE);
        ref.OnHit(OnHit([](TigersHardMode&, ThekalFight&, Creature* boss, Unit* hit)
        {
            AddLacerate(boss, hit, 1);
        }));
        ref.OnResolve(OnResolve([guid](TigersHardMode&, ThekalFight& f, Creature* boss,
            BossMechanics::ResolveResult const& r)
        {
            Player* p = ObjectAccessor::GetPlayer(*boss, guid);
            bool const present = p && p->IsAlive() && p->IsInMap(boss);
            if (present)
            {
                boss->CastSpell(p, SPELL_POUNCE_HIT, true);
                boss->CastSpell(p, SPELL_POUNCE_KNOCKDOWN, true);
                AddLacerate(boss, p, 1);
                p->RemoveAurasDueToSpell(SPELL_POUNCE_MARK);
            }
            f.FightLog("hm-pounce-land", Acore::StringFormat("target_hit={} others={}", present ? 1 : 0,
                r.hits.size()));
        }));
        fight.Track(ref.Handle());
        _pounces.push_back({ guid, now + HmTune::kPounceWarnMs - HmTune::kPounceJumpLeadMs });
        ++_pouncesMade;
        fight.FightLog("hm-pounce", Acore::StringFormat("target={} {}", target->GetName(), Bars(fight)));
        return true;
    }

    void UpdatePounces(ThekalFight& fight, uint32 now)
    {
        Creature* thekal = fight.Thekal();
        for (auto it = _pounces.begin(); it != _pounces.end();)
        {
            if (now < it->jumpAtMs)
            {
                ++it;
                continue;
            }
            if (Standing(fight, MEMBER_THEKAL))
                if (Player* p = ObjectAccessor::GetPlayer(*thekal, it->target))
                    if (p->IsAlive() && p->IsInMap(thekal))
                    {
                        float const d = thekal->GetExactDist2d(p);
                        float const speedXY = std::max(10.f, d * 1000.f / float(HmTune::kPounceJumpLeadMs));
                        thekal->GetMotionMaster()->MoveJump(p->GetPositionX(), p->GetPositionY(), p->GetPositionZ(),
                            speedXY, HmTune::kPounceJumpSpeedZ);
                    }
            it = _pounces.erase(it);
        }
    }

    // ---- Lor'Khan, the Pale Tiger -----------------------------------------------------------------------------------

    void BeatLorkhan(ThekalFight& fight, uint32 now)
    {
        if (now >= _nextBloodlettingMs)
        {
            _nextBloodlettingMs = NextDue(_nextBloodlettingMs, HmTune::kBloodlettingEveryMs, now);
            Bloodletting(fight);
        }
        if (now >= _nextLickMs && !_lick.active)
        {
            Creature* lorkhan = fight.Body(MEMBER_LORKHAN);
            // A stun or a silence holds the heal back (the rewards of his -225 immunity set); it goes when he can.
            if (lorkhan->HasUnitState(UNIT_STATE_CASTING) || lorkhan->HasUnitState(UNIT_STATE_STUNNED)
                || lorkhan->HasUnitFlag(UNIT_FLAG_SILENCED))
                return;
            _nextLickMs = NextDue(_nextLickMs, HmTune::kLickEveryMs, now);
            StartLick(fight, now);
        }
    }

    // TK18: a 4 s cast that heals the lowest standing tiger 10% (a kick, a stun or a silence stops it).
    bool StartLick(ThekalFight& fight, uint32 now)
    {
        Creature* lorkhan = fight.Body(MEMBER_LORKHAN);
        Creature* target = nullptr;
        for (uint8 i = 0; i < MEMBER_COUNT; ++i)
        {
            if (!Standing(fight, Member(i)))
                continue;
            Creature* b = fight.Body(Member(i));
            if (!target || b->GetHealthPct() < target->GetHealthPct())
                target = b;
        }
        if (!lorkhan || !target || _lick.active)
            return false;
        int32 const amount = int32(uint64(target->GetMaxHealth()) * HmTune::kLickHealPct / 100);
        lorkhan->CastCustomSpell(target, HM::SPELL_LICK_WOUNDS, &amount, nullptr, nullptr, false);
        Spell const* cast = lorkhan->FindCurrentSpellBySpellId(HM::SPELL_LICK_WOUNDS);
        if (!cast)
        {
            fight.FightLog("hm-lick-refused", Acore::StringFormat("target={}", target->GetName()));
            return false;
        }
        _lick = CastWatch();
        _lick.active = true;
        _lick.startMs = now;
        _lick.castMs = uint32(std::max(0, cast->GetCastTime()));
        _lick.target = target->GetGUID();
        ++_licks;
        fight.FightLog("hm-lick", Acore::StringFormat("target={} amount={} cast={}ms {}", target->GetName(), amount,
            _lick.castMs, Bars(fight)));
        return true;
    }

    // Rule 21: the cast is polled (the zealot's AI reports its ends to D4, not here).
    void UpdateLick(ThekalFight& fight, uint32 now)
    {
        if (!_lick.active)
            return;
        Creature* lorkhan = fight.Body(MEMBER_LORKHAN);
        bool const casting = lorkhan && lorkhan->IsAlive()
            && lorkhan->FindCurrentSpellBySpellId(HM::SPELL_LICK_WOUNDS);
        if (casting || now < _lick.startMs + 250)
            return;
        bool const done = HM::CastFinished(now, _lick.startMs, _lick.castMs);
        if (!done)
            ++_licksKicked;
        _lick = CastWatch();
        fight.FightLog("hm-lick-end", Acore::StringFormat("why={} {}", done ? "cast" : "kicked", Bars(fight)));
    }

    // TK19: 1 per 5 marked for 6 s; then everyone within 8 yd of a marked player gains half its stacks.
    bool Bloodletting(ThekalFight& fight)
    {
        Creature* thekal = fight.Thekal();
        Creature* lorkhan = fight.Body(MEMBER_LORKHAN);
        std::vector<Player*> const marked = PickRandom(fight.FightPlayers(), fight.Targets(HmTune::kBloodlettingPer));
        if (marked.empty() || !lorkhan)
            return false;
        for (Player* p : marked)
        {
            lorkhan->AddAura(HM::SPELL_BLOODLETTING, p);
            ObjectGuid const guid = p->GetGUID();
            MechanicRef ref = Mechanic::RunOut(thekal, p, HmTune::kBloodlettingYd, Ms(HmTune::kBloodlettingMs));
            ref.Color(BossMechanics::Color::Purple).Tag(HM::TAG_BLOODLETTING);
            ref.OnResolve(OnResolve([guid](TigersHardMode&, ThekalFight& f, Creature* boss,
                BossMechanics::ResolveResult const& r)
            {
                Player* carrier = ObjectAccessor::GetPlayer(*boss, guid);
                uint32 const stacks = carrier && carrier->IsAlive() ? LacerateStacks(boss, carrier) : 0;
                uint32 const share = HM::BloodlettingShare(stacks);
                uint32 spread = 0;
                for (ObjectGuid const& g : r.hits)
                {
                    if (g == guid)
                        continue;
                    if (Player* p = ObjectAccessor::GetPlayer(*boss, g))
                        if (p->IsAlive() && share)
                        {
                            AddLacerate(boss, p, share);
                            ++spread;
                        }
                }
                if (carrier)
                    carrier->RemoveAurasDueToSpell(HM::SPELL_BLOODLETTING);
                f.FightLog("hm-bloodletting-end", Acore::StringFormat("marked={} stacks={} share={} near={}",
                    carrier ? carrier->GetName() : "-", stacks, share, spread));
            }));
            fight.Track(ref.Handle());
        }
        ++_bloodlettings;
        fight.FightLog("hm-bloodletting", Acore::StringFormat("n={} marked={} {}", marked.size(), Names(marked),
            Bars(fight)));
        return true;
    }

    // ---- Zath, the Stalker ------------------------------------------------------------------------------------------

    // TK20: the most-bled player's spot (ties random); he leaps there, then rakes whoever is nearest.
    bool StartScent(ThekalFight& fight, uint32 now, Player* forced = nullptr)
    {
        Creature* thekal = fight.Thekal();
        Creature* zath = fight.Body(MEMBER_ZATH);
        std::vector<Player*> const players = fight.FightPlayers();
        if (!zath || players.empty())
            return false;
        Player* prey = forced;
        if (!prey)
        {
            std::vector<uint32> stacks;
            stacks.reserve(players.size());
            for (Player* p : players)
                stacks.push_back(LacerateStacks(thekal, p));
            int const idx = HM::MostBled(stacks, urand(0, 1023));
            if (idx < 0)
                return false;
            prey = players[std::size_t(idx)];
        }
        Position const spot = prey->GetPosition();
        zath->AddAura(HM::SPELL_SCENT_OF_BLOOD, prey);
        MechanicRef ref = Mechanic::Circle(thekal, BossMechanics::Anchor(spot), HmTune::kScentYd,
            Ms(HmTune::kScentWarnMs));
        ref.Damage(HmTune::kScentPct).TankDamage(HmTune::kScentPct).Spell(HM::SPELL_SCENT_LEAP_HIT)
            .Color(BossMechanics::Color::Red).Tag(HM::TAG_SCENT_OF_BLOOD);
        ref.OnHit(OnHit([](TigersHardMode&, ThekalFight&, Creature* boss, Unit* hit)
        {
            AddLacerate(boss, hit, 1);
        }));
        ref.OnResolve(OnResolve([spot](TigersHardMode& hm, ThekalFight& f, Creature* /*boss*/,
            BossMechanics::ResolveResult const& r)
        {
            hm.ScentLands(f, spot, r);
        }));
        fight.Track(ref.Handle());
        _scent = ScentRun();
        _scent.active = true;
        _scent.jumpAtMs = now + HmTune::kScentWarnMs - HmTune::kScentJumpLeadMs;
        _scent.spot = spot;
        ++_scents;
        fight.FightLog("hm-scent", Acore::StringFormat("prey={} stacks={} {}", prey->GetName(),
            LacerateStacks(thekal, prey), Bars(fight)));
        return true;
    }

    void UpdateScent(ThekalFight& fight, uint32 now)
    {
        if (!_scent.active || now < _scent.jumpAtMs)
            return;
        _scent.active = false;
        if (!Standing(fight, MEMBER_ZATH))
            return;
        Creature* zath = fight.Body(MEMBER_ZATH);
        float const d = zath->GetExactDist2d(_scent.spot.GetPositionX(), _scent.spot.GetPositionY());
        float const speedXY = std::max(8.f, d * 1000.f / float(HmTune::kScentJumpLeadMs));
        zath->GetMotionMaster()->MoveJump(_scent.spot, speedXY, HmTune::kScentJumpSpeedZ);
    }

public:
    // The landing: Zath rakes the player nearest his landing spot (within reach).
    void ScentLands(ThekalFight& fight, Position const& spot, BossMechanics::ResolveResult const& r)
    {
        Creature* zath = fight.Body(MEMBER_ZATH);
        Player* nearest = nullptr;
        if (Standing(fight, MEMBER_ZATH))
            for (Player* p : fight.FightPlayers())
            {
                float const d = p->GetExactDist2d(spot.GetPositionX(), spot.GetPositionY());
                if (d <= HmTune::kRakeReachYd && (!nearest
                    || d < nearest->GetExactDist2d(spot.GetPositionX(), spot.GetPositionY())))
                    nearest = p;
            }
        if (nearest)
            zath->CastSpell(nearest, HM::SPELL_RAKE, true);
        fight.FightLog("hm-scent-land", Acore::StringFormat("hit={} rake={}", r.hits.size(),
            nearest ? nearest->GetName() : "-"));
    }

private:
    // ---- TK17 HM: the troll spirits ---------------------------------------------------------------------------------

    void NextSpirit(ThekalFight& fight, uint32 now)
    {
        Member const m = HM::SpiritFor(_spiritTurn++);
        bool ok = false;
        switch (m)
        {
            case MEMBER_THEKAL: ok = StartSpiritStorm(fight, now); break;
            case MEMBER_LORKHAN: ok = StartSpiritPrayer(fight, now); break;
            default: ok = fight.FireNow(Kit::SpiritZath, nullptr); break;
        }
        fight.FightLog("hm-spirit", Acore::StringFormat("member={} move={} turn={} {}", kMemberKeys[m], ok ? 1 : 0,
            _spiritTurn, Bars(fight)));
    }

    Creature* RaiseSpirit(ThekalFight& fight, uint32 entry, Member at)
    {
        Creature* thekal = fight.Thekal();
        Creature* body = fight.Body(at);
        Position const pos = body ? body->GetPosition() : thekal->GetPosition();
        Creature* spirit = thekal->SummonCreature(entry, pos, TEMPSUMMON_TIMED_DESPAWN, HmTune::kSpiritMs + 1000);
        if (!spirit)
            return nullptr;
        spirit->CastSpell(spirit, SPELL_SPIRIT_RISE, true);
        fight.Say(spirit, EMOTE_SPIRIT_RISES);
        ++_spirits;
        return spirit;
    }

    // Thekal's spirit: the heroic Bladestorm (10 yd growing 2 yd a second to 26, at the farthest player at 30%).
    bool StartSpiritStorm(ThekalFight& fight, uint32 now)
    {
        if (_storm.active)
            StopStorm(fight, "restart");
        Creature* spirit = RaiseSpirit(fight, NPC_SPIRIT_THEKAL, MEMBER_THEKAL);
        if (!spirit)
            return false;
        spirit->AddAura(SPELL_BLADESTORM_STATE, spirit);
        _storm = StormRun();
        _storm.active = true;
        _storm.guid = spirit->GetGUID();
        _storm.startMs = now;
        _storm.nextMoveMs = now;
        RegisterStorm(fight, spirit, now, ZgThekal::Tune::kBladestormWarnMs);
        fight.FightLog("hm-spirit-storm", Acore::StringFormat("radius={:.0f} walk={}%", BladestormRadius(true, 0),
            BladestormWalkPct(true)));
        return true;
    }

    void RegisterStorm(ThekalFight& fight, Creature* spirit, uint32 now, uint32 warnMs)
    {
        Creature* thekal = fight.Thekal();
        if (_storm.zone)
            Mechanic::Cancel(thekal, _storm.zone);
        uint32 const end = _storm.startMs + ZgThekal::Tune::kBlessingMs;
        uint32 const left = end > now + warnMs ? end - now - warnMs : ZgThekal::Tune::kBladestormTickMs;
        float const r = BladestormRadius(true, now - _storm.startMs);
        float const pct = ZgThekal::Tune::kBladestormPct;
        MechanicRef ref = Mechanic::Zone(thekal, BossMechanics::Shapes::Circle(BossMechanics::Anchor(spirit), r),
            Ms(warnMs));
        ref.Persistent(Ms(left), Ms(ZgThekal::Tune::kBladestormTickMs)).Damage(pct).TankDamage(pct)
            .Spell(SPELL_BLADESTORM_HIT).Rider(SPELL_BLADESTORM_WOUND).Color(BossMechanics::Color::Red)
            .Tag(TAG_BLADESTORM);
        ref.OnHit(OnHit([](TigersHardMode&, ThekalFight&, Creature* boss, Unit* hit)
        {
            boss->CastSpell(hit, SPELL_REND, true);
        }));
        _storm.zone = ref.Handle();
        fight.Track(_storm.zone);
    }

    void UpdateStorm(ThekalFight& fight, uint32 now)
    {
        if (!_storm.active)
            return;
        Creature* spirit = fight.Thekal()->GetMap()->GetCreature(_storm.guid);
        if (!spirit || !spirit->IsAlive() || now >= _storm.startMs + ZgThekal::Tune::kBlessingMs)
        {
            StopStorm(fight, spirit ? "end" : "gone");
            return;
        }
        uint32 const step = (now - _storm.startMs) / 1000;
        if (step != _storm.step && now >= _storm.startMs + ZgThekal::Tune::kBladestormWarnMs)
        {
            _storm.step = step;
            RegisterStorm(fight, spirit, now, 0);
        }
        if (now < _storm.nextMoveMs)
            return;
        _storm.nextMoveMs = now + 500;
        // Ruling 90: at the farthest player, at 30% speed (none excluded: the heroic's storm).
        Player* target = nullptr;
        float best = -1.f;
        for (Player* p : fight.FightPlayers())
            if (spirit->GetExactDist2d(p) > best)
            {
                best = spirit->GetExactDist2d(p);
                target = p;
            }
        if (!target)
            return;
        float const speed = spirit->GetSpeed(MOVE_RUN) * float(BladestormWalkPct(true)) / 100.f;
        spirit->GetMotionMaster()->MovePoint(0, target->GetPosition(), FORCED_MOVEMENT_NONE, speed);
    }

    void StopStorm(ThekalFight& fight, char const* why)
    {
        if (!_storm.active)
            return;
        Creature* thekal = fight.Thekal();
        if (_storm.zone)
            Mechanic::Cancel(thekal, _storm.zone);
        if (Creature* spirit = thekal->GetMap()->GetCreature(_storm.guid))
        {
            spirit->RemoveAurasDueToSpell(SPELL_BLADESTORM_STATE);
            spirit->StopMoving();
        }
        _storm = StormRun();
        fight.FightLog("hm-spirit-storm-end", Acore::StringFormat("why={}", why));
    }

    // Lor'Khan's spirit: Prayer of Healing on the three tigers (8 s, kick it), the heroic Smite volley meanwhile. No
    // shield: the spirit takes no damage, so a shield would gate nothing (D4's heroic spirit, its question 5).
    bool StartSpiritPrayer(ThekalFight& fight, uint32 now)
    {
        if (_prayer.active)
            return false;
        Creature* spirit = RaiseSpirit(fight, NPC_SPIRIT_LORKHAN, MEMBER_LORKHAN);
        if (!spirit)
            return false;
        spirit->CastSpell(spirit, SPELL_PRAYER_OF_HEALING, false);
        Spell const* cast = spirit->FindCurrentSpellBySpellId(SPELL_PRAYER_OF_HEALING);
        _prayer = PrayerRun();
        _prayer.active = true;
        _prayer.guid = spirit->GetGUID();
        _prayer.startMs = now;
        _prayer.castMs = cast ? uint32(std::max(0, cast->GetCastTime())) : ZgThekal::Tune::kPrayerCastMs;
        _prayer.nextVolleyMs = now + ZgThekal::Tune::kSmiteVolleyEveryMs;
        fight.FightLog("hm-spirit-prayer", Acore::StringFormat("cast={}ms {}", _prayer.castMs, Bars(fight)));
        return true;
    }

    void UpdatePrayer(ThekalFight& fight, uint32 now)
    {
        if (!_prayer.active)
            return;
        Creature* spirit = fight.Thekal()->GetMap()->GetCreature(_prayer.guid);
        if (!spirit || !spirit->IsAlive())
        {
            EndPrayer(fight, nullptr, "gone");
            return;
        }
        bool const casting = spirit->FindCurrentSpellBySpellId(SPELL_PRAYER_OF_HEALING) != nullptr;
        if (casting && now >= _prayer.nextVolleyMs)
        {
            _prayer.nextVolleyMs = NextDue(_prayer.nextVolleyMs, ZgThekal::Tune::kSmiteVolleyEveryMs, now);
            std::vector<Player*> const hit = PickRandom(fight.FightPlayers(),
                fight.Targets(ZgThekal::Tune::kSmiteVolleyPer));
            for (Player* p : hit)
                spirit->CastSpell(p, SPELL_SMITE_VOLLEY, true);
            fight.FightLog("hm-smite-volley", Acore::StringFormat("n={} targets={}", hit.size(), Names(hit)));
        }
        if (!casting && now > _prayer.startMs + 500)
            EndPrayer(fight, spirit, HM::CastFinished(now, _prayer.startMs, _prayer.castMs) ? "cast" : "kicked");
        else if (now > _prayer.startMs + _prayer.castMs + 1500)
            EndPrayer(fight, spirit, "lost");
    }

    void EndPrayer(ThekalFight& fight, Creature* spirit, char const* why)
    {
        _prayer.active = false;
        bool const success = std::string(why) == "cast";
        if (std::string(why) == "kicked")
            ++_prayersKicked;
        uint32 healed = 0;
        if (success && spirit)
            for (uint8 i = 0; i < MEMBER_COUNT; ++i)
            {
                if (!Standing(fight, Member(i)))
                    continue;
                Creature* t = fight.Body(Member(i));
                int32 const amount = int32(uint64(t->GetMaxHealth()) * ZgThekal::Tune::kPrayerHealPct / 100);
                spirit->CastCustomSpell(t, SPELL_PRAYER_HEAL, &amount, nullptr, nullptr, true);
                ++healed;
            }
        fight.FightLog("hm-spirit-prayer-end", Acore::StringFormat("why={} healed={} {}", why, healed, Bars(fight)));
    }

    // ---- callbacks: they capture the map and Thekal's guid only (the registry never holds a Unit*) ------------------

    template <typename Fn>
    std::function<void(Unit*)> OnHit(Fn fn)
    {
        Map* map = _map;
        ObjectGuid const guid = _thekal;
        return [map, guid, fn](Unit* hit)
        {
            Creature* thekal = map && hit ? map->GetCreature(guid) : nullptr;
            ThekalFight* fight = FightOf(thekal);
            if (TigersHardMode* hm = fight ? dynamic_cast<TigersHardMode*>(fight->ActiveHardMode()) : nullptr)
                fn(*hm, *fight, thekal, hit);
        };
    }

    template <typename Fn>
    std::function<void(BossMechanics::ResolveResult const&)> OnResolve(Fn fn)
    {
        Map* map = _map;
        ObjectGuid const guid = _thekal;
        return [map, guid, fn](BossMechanics::ResolveResult const& r)
        {
            Creature* thekal = map ? map->GetCreature(guid) : nullptr;
            ThekalFight* fight = FightOf(thekal);
            if (TigersHardMode* hm = fight ? dynamic_cast<TigersHardMode*>(fight->ActiveHardMode()) : nullptr)
                fn(*hm, *fight, thekal, r);
        };
    }

    // ================================================================================================================
    // State
    // ================================================================================================================

    Map* _map = nullptr;
    ObjectGuid _thekal;
    Stage _stage = Stage::PhaseOne;
    uint32 _standAtMs = 0;
    uint32 _formAtMs = 0;
    bool _stood = false;
    OathBook _oath;
    bool _furyOn = false;
    bool _hardEnraged = false;
    // Thekal
    uint32 _nextPounceMs = 0;
    uint32 _nextPunchMs = 0;
    uint32 _nextMaulMs = 0;
    uint32 _nextRoarMs = 0;
    uint32 _nextFrenzyMs = 0;
    bool _enraged = false;
    ObjectGuid _maulHolder;
    uint32 _maulsOnHolder = 0;
    std::vector<PounceRun> _pounces;
    // Lor'Khan
    uint32 _nextLickMs = 0;
    uint32 _nextBloodlettingMs = 0;
    CastWatch _lick;
    MechanicHandle _parkLorkhan;
    uint32 _parkRenewMs = 0;
    // Zath
    uint32 _nextScentMs = 0;
    ScentRun _scent;
    // the spirits
    uint32 _nextSpiritMs = 0;
    uint32 _spiritTurn = 0;
    StormRun _storm;
    PrayerRun _prayer;
    // counters (the end line)
    uint32 _roars = 0;
    uint32 _pouncesMade = 0;
    uint32 _punches = 0;
    uint32 _mauls = 0;
    uint32 _swaps = 0;
    uint32 _licks = 0;
    uint32 _licksKicked = 0;
    uint32 _bloodlettings = 0;
    uint32 _scents = 0;
    uint32 _spirits = 0;
    uint32 _prayersKicked = 0;
};

namespace
{
    TigersHardMode* HardModeOf(Creature* thekal, ThekalFight** fightOut)
    {
        ThekalFight* fight = FightOf(thekal);
        if (fightOut)
            *fightOut = fight;
        return fight ? dynamic_cast<TigersHardMode*>(fight->ActiveHardMode()) : nullptr;
    }

    // All three tigers down together: the zealots die, then Thekal (by an event on him: nothing of the hard mode's
    // pull runs after his death, which ends the fight and frees it).
    void FinishTheOath(Creature* thekal)
    {
        ThekalFight* fight = nullptr;
        TigersHardMode* hm = HardModeOf(thekal, &fight);
        if (!hm || !fight || !hm->KillPending() || !thekal->IsAlive())
            return;
        Player* killer = hm->KillZealotsAndPickKiller(*fight);
        hm = nullptr;
        fight = nullptr;
        Unit::Kill(killer, thekal);
    }
}

// -------------------------------------------------------------------------------------------------------------------
// `.dbtest zg thekalhm ...`
// -------------------------------------------------------------------------------------------------------------------

namespace
{
    // The names `fire` takes.
    constexpr std::array<char const*, 11> kFireNames = { { "pounce", "punch", "maul", "roar", "lick", "bloodletting",
        "scent", "spiritthekal", "spiritlorkhan", "spiritzath", "enrage" } };

    TigersHardMode* FindHardMode(ChatHandler* handler, ThekalFight** fight)
    {
        Creature* boss = ZgTest::FindBoss(handler, NPC_THEKAL);
        if (!boss)
            return nullptr;
        TigersHardMode* hm = HardModeOf(boss, fight);
        if (!hm)
            handler->SendErrorMessage("{}", "Thekal: no hard mode fight running (arm it with `.dbtest zg hardmode "
                "thekal on` on heroic, then pull).");
        return hm;
    }

    bool HandleInfo(ChatHandler* handler)
    {
        InstanceScript* instance = ZgTest::GmInstance(handler);
        if (!instance)
            return false;
        uint32 const boss = HM::kBossSlot;
        handler->PSendSysMessage("{}: boss {}, pull latch {}, kill slot {} {}; aspects in force {}",
            kBossNames[HM::kKillSlot], DungeonTest::StateName(ZulGurubKit::SlotState(instance, boss)),
            instance->GetData(PullArmedData(boss)), HM::kKillSlot,
            DungeonTest::StateName(ZulGurubKit::SlotState(instance, HM::kKillSlot)),
            ZulGurubKit::AspectCount(instance));
        return true;
    }

    bool HandleState(ChatHandler* handler)
    {
        ThekalFight* fight = nullptr;
        TigersHardMode* hm = FindHardMode(handler, &fight);
        if (!hm)
            return false;
        handler->PSendSysMessage("Thekal hard mode: {}", hm->TestState(*fight));
        return true;
    }

    // `fire <mechanic>`: phase 2 (the tigers up) except `enrage`; the selected player is the target where it takes one.
    bool HandleFire(ChatHandler* handler, std::string what)
    {
        if (std::find_if(kFireNames.begin(), kFireNames.end(), [&what](char const* n) { return what == n; })
            == kFireNames.end())
        {
            std::string names;
            for (char const* n : kFireNames)
                names += std::string(names.empty() ? "" : ", ") + n;
            handler->SendErrorMessage("Thekal hard mode: unknown mechanic '{}' ({}).", what, names);
            return false;
        }
        ThekalFight* fight = nullptr;
        TigersHardMode* hm = FindHardMode(handler, &fight);
        if (!hm)
            return false;
        Player* who = handler->GetSession() ? handler->getSelectedPlayer() : nullptr;
        if (!hm->FireNow(*fight, what, who))
        {
            handler->SendErrorMessage("Thekal hard mode: {} refused (phase 2 only, its tiger standing, nobody to "
                "target, or already running).", what);
            return false;
        }
        handler->PSendSysMessage("Thekal hard mode: {} fired.", what);
        return true;
    }

    // `fall <thekal|lorkhan|zath>`: that tiger falls now (the phase 2 oath).
    bool HandleFall(ChatHandler* handler, std::string member)
    {
        ThekalFight* fight = nullptr;
        TigersHardMode* hm = FindHardMode(handler, &fight);
        if (!hm)
            return false;
        for (uint8 i = 0; i < MEMBER_COUNT; ++i)
            if (member == kMemberKeys[i])
            {
                if (!hm->TestFall(*fight, Member(i)))
                    break;
                handler->PSendSysMessage("Thekal hard mode: {} falls.", member);
                return true;
            }
        handler->SendErrorMessage("Thekal hard mode: fall {} refused (thekal, lorkhan or zath; phase 2, standing).",
            member);
        return false;
    }

    ChatCommandTable const& ThekalHardModeTestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info",  HandleInfo,  SEC_GAMEMASTER, Console::No },
            { "state", HandleState, SEC_GAMEMASTER, Console::No },
            { "fire",  HandleFire,  SEC_GAMEMASTER, Console::No },
            { "fall",  HandleFall,  SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_zg_thekal_hard_mode()
{
    RegisterThekalHardMode([](Creature* boss) { return std::make_unique<TigersHardMode>(boss); });
    ZgTest::RegisterBoss(HM::kKey, ThekalHardModeTestCommands());
}
