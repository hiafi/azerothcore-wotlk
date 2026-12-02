/*
 * mod-dungeon-bosses, Uldaman D7: Grimlok (4854) and his basilisk (301244), the end of section 2, normal and heroic.
 * Build spec: docs/dungeons/uldaman-rework.md "## Grimlok" (GK0-GK6, Build spec 2067), rulings 8, 24 and 36; handoff
 * section 3.5 row D7, rules 1-47 and the kick and dispel table, sections 3.6, 3.8 (the warren), 3.9 row 8, section 7
 * #9 A, #10 A, #11 A, #24 A, #25 A, #26 (g) A, #28 A, section 10. Replaces SmartAI 4854 rows 0-6 (dropped by
 * rev_grimlok_uldaman.sql: Lightning Bolt 9532, Chain Bolt 8292, Shrink 11892 and Tremor Totem 8143 are no longer
 * cast, Bloodlust 6742 gave way to the slice's copy; lines 0 and 1 are said here). The basilisk on guid 27529 is its
 * own entry 301244 with this file's AI (the three trash basilisks 4863 keep their stock SmartAI, s7 #26 (g) A). Bound
 * by apps/dbc-tools source/npcs/uldaman/grimlok.py; numbers in GrimlokLogic.h, health in UldamanRework.h Health; the
 * texts in the rev.
 *
 *   GK0        The basilisk's melee: stock on normal; heroic about 10% of the tank row a swing (WP-H, HANDOFF s10
 *              decision 4 B). Tanked with him by one tank (s7 #11 A): it fixates on his victim (R-2-S2B M2), so the
 *              tank's drag takes both. Not a kill target; it turns to jade (dies) when he dies, and returns after a
 *              wipe.
 *   GK1        Totem Fields: from 6 s, every 20 s (heroic 18 s): a 1.5 s Physical bar named by its field and an emote,
 *              then a totem at his feet with an 8 yd field: Stoneskin (-50% damage taken), Windfury (+30% attack and
 *              cast speed), Healing Spring (1% of max health a second), Magma (Fire, 8% / 12% a second, players only).
 *              Every field but Magma works on everyone inside, him and his pet too. Normal: one at a time, never the
 *              same twice in a row. Bots: each helpful field is a tank-only zone (the tank leaves, the bosses follow:
 *              the drag), Windfury also a Stack for the ranged and the healer (BM-U's roles), Magma a zone for all.
 *              After each plant ends he starts no new bar for 2 s (the drag window, HANDOFF s10 decision 3 B).
 *   GK2        Jade Spines: every 3 s the basilisk spends in a field but Magma, a stack (+10% damage done, +3% size),
 *              up to 5 (heroic 8), lasting, not purgeable; reasserted every second (rule 25).
 *   GK3        Chain Bolt: from 4 s, every 8 s (heroic 6 s): a 2.5 s Nature bar at a random player (the tank
 *              included), the interrupt reward (s7 #9 A); a 10 yd Spread on the target at the cast start; landed, it
 *              strikes the target and jumps to 2 more within 10 yd, 15% (heroic 25%) each.
 *   GK4        Earthen Spikes: from 8 s, every 12 s (heroic 9 s): a 2 s Physical bar and the yell; 5 yd circles under 2
 *              (heroic 3) players (the tank included), 30% (heroic 45%) Nature and Weakened.
 *   GK5        Bloodlust at 40%: Magic, +30% haste, 30 s on him and the basilisk (a purge reward, s7 #10 A).
 *   GK6        Linked Totems (heroic): every plant is two totems, a helpful one at his feet (never the same twice in a
 *              row) and a Magma totem thrown at a random player's spot (2 s, a 6 yd landing, 45% and Weakened; a 6 yd
 *              field); each lasts 36 s, at most four standing (ruling 26: the oldest goes first). Every living totem
 *              links to every other by a 2 yd arc (15% a second, Nature): 1, 3, 6 arcs. Magma totems lead the
 *              ranged bots' kill order (melee stay on him: the field is 6 yd); the helpful ones (and every totem on
 *              normal) wait for a human call (3 s targeted, 10% human damage, or the skull).
 *
 * Every firing logs one INFO line "uldaman-build grimlok <mechanic> ..."; `.dbtest uldaman grimlok <mechanic>` fires
 * one (plant, stoneskin, windfury, healing, magma, chain, spikes, bloodlust, throw, break, spine) and `state` prints
 * the clocks, the totems and the arcs.
 */

#include "ArenaGuard.h"
#include "BossMechanics.h"
#include "Chat.h"
#include "Containers.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "DungeonKitFields.h"
#include "GrimlokLogic.h"
#include "Group.h"
#include "InstanceScript.h"
#include "Map.h"
#include "MechanicDescriptor.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "ScriptedCreature.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "StringFormat.h"
#include "TemporarySummon.h"
#include "UldamanKit.h"
#include "UldamanRework.h"
#include "UldamanTestCommand.h"
#include "WorldSession.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <optional>
#include <string>
#include <vector>

using namespace Acore::ChatCommands;
using namespace UldamanRework;
using namespace UldamanGrimlok;
using BossMechanics::MechanicHandle;
using BossMechanics::MechanicRef;

namespace
{
    char constexpr kKey[] = "grimlok";

    // Registered once bound (R-1-FW m-4): grimlok.py binds 4854 (and declares 301240-301245) in the same change.
    bool constexpr kBound = true;

    // V (_visuals.py): the field rings that are creature displays on a look stalker. Stoneskin: DISPLAY_EARTH_DISC =
    // GK_RING_STONESKIN; Healing Spring: SHIPPED_WATER_DISC_DISPLAY = GK_RING_HEALING (Zul'Farrak's water disc, its
    // own scale 1.67). Windfury is the BM white disc (its Stack); Magma is a State look (SPELL_MAGMA_LOOK*).
    uint32 constexpr kEarthDiscDisplay = 90872;
    uint32 constexpr kWaterDiscDisplay = 90830;
    float constexpr kWaterDiscScale = 1.67f;

    // The oldest transient handles (long resolved) are dropped past this; the fields and arcs are held apart.
    std::size_t constexpr kLiveHandleCap = 48;
    uint32 constexpr kNever = std::numeric_limits<uint32>::max();
    // A cold load or a wipe: the basilisk is checked (and returned) this long after his reset, out of combat.
    uint32 constexpr kRestoreDelayMs = 3000;
    // Raid target icon 7 is the skull (Group::GetTargetIcon), the icon the bots read first.
    uint8 constexpr kSkullIcon = 7;

    Milliseconds Ms(uint32 ms)
    {
        return Milliseconds(ms);
    }

    void LogGk(char const* mechanic, std::string const& detail = {})
    {
        DungeonKit::LogMechanic(kLogDungeon, kKey, mechanic, detail);
    }

    bool CountsAsPlayer(Player const* player)
    {
        return player && player->IsInWorld() && player->IsAlive() && !player->IsGameMaster();
    }

    std::string Until(uint32 at, uint32 now)
    {
        if (at == kNever)
            return "never";
        return at > now ? std::to_string(at - now) : std::string("0");
    }

    // A playerbot session is built without a socket (the Gnomeregan console's and Ironaya's rule).
    bool IsBotPlayer(Player const* player)
    {
        WorldSession* session = player ? player->GetSession() : nullptr;
        return !session || session->IsSocketClosed();
    }

    // What the humans have on a totem now (ruling 16's tools, SP "Bots": a skull mark or "attack"): a human targets it
    // (the "attack" command needs it targeted), a human group's skull is on it.
    struct HumanMarks
    {
        bool targeted = false;
        bool skull = false;
    };

    HumanMarks HumanMarksOn(Unit const* unit)
    {
        HumanMarks out;
        if (!unit || !unit->IsInWorld())
            return out;
        ObjectGuid const guid = unit->GetGUID();
        for (auto const& ref : unit->GetMap()->GetPlayers())
        {
            Player* p = ref.GetSource();
            if (!p || !p->IsInWorld() || IsBotPlayer(p))
                continue;
            if (p->GetTarget() == guid)
                out.targeted = true;
            if (Group const* group = p->GetGroup())
                if (group->GetTargetIcon(kSkullIcon) == guid)
                    out.skull = true;
        }
        return out;
    }

    // The totem's own read (kDataHumanCalled): a call that counts (HumanCallCounts, R-2-S2B m5), latched by the totem's
    // AI, or the skull now. Reads the unit only (the descriptor's Custom condition: no captures).
    uint32 constexpr kDataHumanCalled = 1;

    bool HumanCalled(Unit const* unit)
    {
        Creature const* totem = unit ? unit->ToCreature() : nullptr;
        if (!totem || !totem->IsInWorld())
            return false;
        if (totem->IsAIEnabled && totem->AI() && totem->AI()->GetData(kDataHumanCalled))
            return true;
        return HumanMarksOn(unit).skull;
    }

    // Grimlok's basilisk by its spawn (RB-3), any state; the nearest of its entry as a fallback.
    Creature* BasiliskOn(Creature const* from)
    {
        if (!from || !from->FindMap())
            return nullptr;
        auto const range = from->GetMap()->GetCreatureBySpawnIdStore().equal_range(kBasiliskSpawnId);
        for (auto it = range.first; it != range.second; ++it)
            if (it->second && it->second->GetEntry() == NPC_GRIMLOKS_BASILISK)
                return it->second;
        return from->FindNearestCreature(NPC_GRIMLOKS_BASILISK, 80.f, false);
    }

    Creature* KingOf(Creature const* from)
    {
        if (!from || !from->FindMap())
            return nullptr;
        if (InstanceScript* instance = from->GetInstanceScript())
            if (Creature* king = from->GetMap()->GetCreature(instance->GetGuidData(kGuidBossBase + BOSS_GRIMLOK)))
                return king;
        return from->FindNearestCreature(NPC_GRIMLOK, 80.f, false);
    }
}

// Grimlok's basilisk 301244 (guid 27529): tanked with him, fed by his fields, his evade's partner (rule 42).
struct npc_uldaman_grimloks_basilisk : public ScriptedAI
{
    explicit npc_uldaman_grimloks_basilisk(Creature* creature) : ScriptedAI(creature) { }

    void Reset() override
    {
        for (uint32 spell : { uint32(SPELL_JADE_SPINES), uint32(SPELL_BLOODLUST), uint32(SPELL_FIELD_STONESKIN),
            uint32(SPELL_FIELD_WINDFURY), uint32(SPELL_FIELD_HEALING) })
            me->RemoveAurasDueToSpell(spell);
        _deadWithKingChecked = false;
        _sentHome = false;      // R-2-S2B m4: a wipe's SendHome never carries into the next pull
        _followPollMs = 0;
        _followed.Clear();
    }

    // Pulled first: the king joins (one encounter, rule 42).
    void JustEngagedWith(Unit* who) override
    {
        Creature* king = KingOf(me);
        if (king && king->IsAlive() && !king->IsInCombat() && king->IsAIEnabled)
        {
            DoZoneInCombat(king, 40.f);
            if (who && king->CanHaveThreatList() && king->IsValidAttackTarget(who))
                king->GetThreatMgr().AddThreat(who, 1.f, nullptr, true, true);
            LogGk("basilisk-pull", Acore::StringFormat("who={}", who ? who->GetName() : "-"));
        }
    }

    // RB-26, rule 42: its evade ends the attempt for both; the king's evade sends it home (SendHome).
    void EnterEvadeMode(EvadeReason why) override
    {
        if (!_inWipe)
        {
            Creature* king = KingOf(me);
            if (king && king->IsAlive() && king->IsInCombat() && king->IsAIEnabled)
            {
                LogGk("basilisk-evade", Acore::StringFormat("reason={}", uint32(why)));
                _sentHome = false;      // R-2-S2B m4: only a SendHome from this call counts below
                king->AI()->EnterEvadeMode(why);
                if (_sentHome)
                {
                    _sentHome = false;
                    return;
                }
            }
        }
        ScriptedAI::EnterEvadeMode(why);
    }

    void SendHome(EvadeReason why)
    {
        _inWipe = true;
        ScriptedAI::EnterEvadeMode(why);
        _inWipe = false;
        _sentHome = true;
    }

    void UpdateAI(uint32 diff) override
    {
        UldamanRework::NoAssist(me);    // LESSONS L1: no stray assistance call pulls the warren's troggs
        if (!me->IsInCombat() && !_deadWithKingChecked)
        {
            _deadWithKingChecked = true;
            // A basilisk standing after its king's kill (a GM respawn) goes to jade with him.
            if (SlotState(me->GetInstanceScript(), BOSS_GRIMLOK) == DONE)
            {
                LogGk("basilisk-late-jade", "the king is dead");
                me->KillSelf();
                return;
            }
        }
        FollowKing(diff);
        if (!UpdateVictim())
            return;
        DoMeleeAttackIfReady();
    }

private:
    // R-2-S2B M2 (s7 #11 A, "tanked with Grimlok"): while the king fights it fixates on his victim (at the top of its
    // threat), so heal threat or a ranged pull never turns it, and the tank's drag takes both. Polled every 250 ms.
    void FollowKing(uint32 diff)
    {
        _followPollMs += diff;
        if (_followPollMs < kFollowPollMs)
            return;
        _followPollMs = 0;
        if (!me->IsInCombat() || !me->CanHaveThreatList())
            return;
        Creature* king = KingOf(me);
        Unit* target = king && king->IsAlive() && king->IsInCombat() ? king->GetVictim() : nullptr;
        if (!target || !me->IsValidAttackTarget(target))
        {
            if (me->GetThreatMgr().GetFixateTarget())
                me->GetThreatMgr().ClearFixate();
            _followed.Clear();
            return;
        }
        if (me->GetThreatMgr().GetFixateTarget() == target)
            return;
        me->GetThreatMgr().AddThreat(target, 0.f, nullptr, true, true);
        me->GetThreatMgr().MatchUnitThreatToHighestThreat(target);
        me->GetThreatMgr().FixateTarget(target);
        if (me->GetVictim() != target)
            AttackStart(target);
        if (_followed != target->GetGUID())
        {
            _followed = target->GetGUID();
            LogGk("basilisk-follow", Acore::StringFormat("target={}", target->GetName()));
        }
    }

    static uint32 constexpr kFollowPollMs = 250;
    bool _inWipe = false;
    bool _sentHome = false;
    bool _deadWithKingChecked = false;
    uint32 _followPollMs = 0;
    ObjectGuid _followed;
};

// The four totems 301240-301243: attackable, never move, never attack (SP Build spec); their king runs their fields.
struct npc_uldaman_grimlok_totem : public ScriptedAI
{
    explicit npc_uldaman_grimlok_totem(Creature* creature) : ScriptedAI(creature) { }

    void Reset() override
    {
        me->SetReactState(REACT_PASSIVE);
        me->SetControlled(true, UNIT_STATE_ROOT);
    }

    void AttackStart(Unit* /*who*/) override { }
    void MoveInLineOfSight(Unit* /*who*/) override { }

    // R-2-S2B m5: the damage humans (and their pets) deal it, toward the call (HumanCallCounts).
    void DamageTaken(Unit* attacker, uint32& damage, DamageEffectType /*type*/, SpellSchoolMask /*mask*/) override
    {
        if (!attacker || !damage)
            return;
        Player* player = attacker->GetCharmerOrOwnerPlayerOrPlayerItself();
        if (player && !IsBotPlayer(player))
            _humanDamage += std::min<uint32>(damage, me->GetHealth());
    }

    void UpdateAI(uint32 diff) override
    {
        if (!me->HasUnitState(UNIT_STATE_ROOT))
            me->SetControlled(true, UNIT_STATE_ROOT);
        if (_called)
            return;
        _pollMs += diff;
        if (_pollMs < Tune::kHumanCallPollMs)
            return;
        uint32 const step = _pollMs;
        _pollMs = 0;
        HumanMarks const marks = HumanMarksOn(me);
        _targetRunMs = marks.targeted ? _targetRunMs + step : 0;    // a tab-target and away starts over
        if (HumanCallCounts(_humanDamage, me->GetMaxHealth(), _targetRunMs, marks.skull))
        {
            _called = true;
            LogGk("totem-called", Acore::StringFormat("entry={} human-damage={} target-run={}ms skull={}",
                me->GetEntry(), _humanDamage, _targetRunMs, marks.skull ? 1 : 0));
        }
    }

    uint32 GetData(uint32 id) const override
    {
        return id == kDataHumanCalled && _called ? 1 : 0;
    }

private:
    uint32 _pollMs = 0;
    uint32 _targetRunMs = 0;
    uint32 _humanDamage = 0;
    bool _called = false;
};

// Grimlok 4854
struct boss_grimlok_rework : public BossAI
{
    explicit boss_grimlok_rework(Creature* creature)
        : BossAI(creature, BOSS_GRIMLOK), _arena(GrimlokArena(), LeashOptions(kKey)), _room(GrimlokArena()),
        _bounds(GrimlokFloorBounds())
    {
    }

    void Reset() override
    {
        Cleanup("reset");
        _Reset();
        _restoreAt = kRestoreDelayMs;   // out of combat: the basilisk check (a wipe or a cold load)
        _restoreClock = 0;
    }

    void JustEngagedWith(Unit* who) override
    {
        BossAI::JustEngagedWith(who);
        if (!me->IsEngaged())
            return;     // BossAI evaded

        Cleanup("pull");    // a `.dbtest` mechanic out of combat may have left something behind
        _heroic = DungeonKit::IsHeroicMap(me);
        _engaged = true;
        _restoreAt = kNever;
        _plantAt = Tune::kPlantFirstMs;
        _chainAt = Tune::kChainFirstMs;
        _spikesAt = Tune::kSpikesFirstMs;
        _fieldPollAt = Tune::kFieldPollMs;
        _healAt = Tune::kHealingTickMs;
        _spineReassertAt = Tune::kSpineReassertMs;

        Talk(SAY_AGGRO);
        OnBossPull(me, kKey);
        BossMechanics::EncounterOptions options;
        options.bossStateId = BOSS_GRIMLOK;
        Mechanic::BeginEncounter(me, options);
        Creature* basilisk = Basilisk();
        if (basilisk && basilisk->IsAlive())
        {
            Mechanic::TrackUnit(me, basilisk);
            if (!basilisk->IsInCombat())
            {
                DoZoneInCombat(basilisk, 40.f);
                if (who && basilisk->CanHaveThreatList() && basilisk->IsValidAttackTarget(who))
                    basilisk->GetThreatMgr().AddThreat(who, 1.f, nullptr, true, true);
            }
        }
        Describe();
        _arena.Engage(me);
        LogGk("engage", Acore::StringFormat("heroic={} who={} basilisk={}", _heroic ? 1 : 0, who ? who->GetName() : "-",
            basilisk ? (basilisk->IsAlive() ? "alive" : "dead") : "missing"));
    }

    void EnterEvadeMode(EvadeReason why) override
    {
        LogGk("evade", Acore::StringFormat("reason={} plants={} broken={} spines={}", uint32(why), _plants, _broken,
            _spines));
        Cleanup("evade");
        BossAI::EnterEvadeMode(why);
        // Rule 42: the basilisk goes home with him.
        if (Creature* basilisk = Basilisk())
            if (basilisk->IsAlive() && basilisk->IsInCombat() && basilisk->IsAIEnabled)
                if (auto* ai = dynamic_cast<npc_uldaman_grimloks_basilisk*>(basilisk->AI()))
                    ai->SendHome(why);
    }

    void JustDied(Unit* killer) override
    {
        Talk(SAY_DEATH);
        LogGk("death", Acore::StringFormat("killer={} plants={} broken={} throws={} spines={} chains={} kicked={} "
            "spikes={} bloodlust={} healed-king={}", killer ? killer->GetName() : "-", _plants, _broken, _throwsMade,
            _spines, _chains, _kicks, _spikeCasts, _bloodlust ? 1 : 0, _healedKing));
        BossAI::JustDied(killer);
        Cleanup("death");
        // GK0: the basilisk turns to jade with its king.
        if (Creature* basilisk = Basilisk())
            if (basilisk->IsAlive())
            {
                basilisk->KillSelf();
                LogGk("basilisk-jade");
            }
    }

    void KilledUnit(Unit* victim) override
    {
        if (victim && victim->IsPlayer() && _now >= _killLineAt)
        {
            Talk(SAY_KILL);
            _killLineAt = _now + Tune::kKillLineCooldownMs;
        }
    }

    // His kit units (the totems, the look stalkers) are tracked for the cleanup and kept passive: no zone in combat
    // (BossAI's default would put them in it, and the bots would take them for targets).
    void JustSummoned(Creature* summon) override
    {
        summons.Summon(summon);
        summon->SetReactState(REACT_PASSIVE);
    }

    void DoAction(int32 action) override
    {
        if (!_engaged)
            return;
        switch (action)
        {
            case ACTION_TEST_PLANT:
                _plantAt = _now;
                break;
            case ACTION_TEST_STONESKIN:
                _forcedField = TotemField::Stoneskin;
                _plantAt = _now;
                break;
            case ACTION_TEST_WINDFURY:
                _forcedField = TotemField::Windfury;
                _plantAt = _now;
                break;
            case ACTION_TEST_HEALING:
                _forcedField = TotemField::Healing;
                _plantAt = _now;
                break;
            case ACTION_TEST_MAGMA:
                if (_heroic)
                    StartThrow("test");
                else
                {
                    _forcedField = TotemField::Magma;
                    _plantAt = _now;
                }
                break;
            case ACTION_TEST_CHAIN:
                _chainAt = _now;
                break;
            case ACTION_TEST_SPIKES:
                _spikesAt = _now;
                break;
            case ACTION_TEST_BLOODLUST:
                Bloodlust("test");
                break;
            case ACTION_TEST_THROW:
                StartThrow("test");
                break;
            case ACTION_TEST_BREAK:
                if (!_totems.empty())
                    if (Creature* totem = TotemUnit(_totems.front()))
                        if (totem->IsAlive())
                            totem->KillSelf();
                break;
            case ACTION_TEST_SPINE:
                AddSpines(1, "test");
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
            case DATA_TEST_PLANTS:
                return _plants;
            case DATA_TEST_TOTEMS:
                return uint32(_totems.size());
            case DATA_TEST_ARCS:
                return uint32(_arcs.size());
            case DATA_TEST_SPINES:
                return _spines;
            case DATA_TEST_KICKS:
                return _kicks;
            default:
                return 0;
        }
    }

    // `.dbtest uldaman grimlok state`.
    std::string DescribeState() const
    {
        std::string totems;
        for (Totem const& t : _totems)
            totems += Acore::StringFormat(" {}#{}({:.0f},{:.0f} r{:.0f} ends {})", kFieldNames[IndexOf(t.type)],
                t.serial, t.at.GetPositionX(), t.at.GetPositionY(), t.radius, Until(t.endsAt, _now));
        return Acore::StringFormat("engaged={} heroic={} now={} | plant in {} chain in {} spikes in {} | bar={} | "
            "totems{} | arcs={} throws={} | plants={} broken={} spines={} chains={} kicked={} spikes={} bloodlust={}",
            _engaged ? 1 : 0, _heroic ? 1 : 0, _now, Until(_plantAt, _now), Until(_chainAt, _now),
            Until(_spikesAt, _now), BarName(_bar.bar), totems.empty() ? std::string(" none") : totems, _arcs.size(),
            _throws.size(), _plants, _broken, _spines, _chains, _kicks, _spikeCasts, _bloodlust ? 1 : 0);
    }

    void UpdateAI(uint32 diff) override
    {
        UldamanRework::NoAssist(me);    // rule 29, LESSONS L1: every tick, before UpdateVictim
        if (!me->IsInCombat() && _restoreAt != kNever)
        {
            _restoreClock += diff;
            if (_restoreClock >= _restoreAt)
            {
                _restoreAt = kNever;
                RestoreBasilisk();
            }
        }
        if (!UpdateVictim())
            return;
        if (!_arena.Update(me, diff))
            return;     // off his warren, or nobody in it for 10 s: evading
        if (!_engaged)
            return;

        // The fight clock, the totems, the throws and the looks move every tick, cast or not (L8).
        _now += diff;
        UpdateTotems();
        UpdateThrows();
        UpdateEruptions();
        CheckBar();
        if (BloodlustDue(me->GetHealthPct(), _bloodlust))
            Bloodlust("timer");
        if (me->HasUnitState(UNIT_STATE_CASTING) || _bar.bar != Bar::None)
            return;
        if (InDragWindow(_now, _plantEndedAt))
        {
            DoMeleeAttackIfReady();     // decision 3 B: the drag window, no new bar (the beats keep cadence)
            return;
        }

        switch (NextBar(_now >= _plantAt, _now >= _spikesAt, _now >= _chainAt))
        {
            case Bar::Plant:
                TryPlant();
                break;
            case Bar::Spikes:
                TrySpikes();
                break;
            case Bar::Chain:
                TryChain();
                break;
            default:
                break;
        }
        if (!me->HasUnitState(UNIT_STATE_CASTING))
            DoMeleeAttackIfReady();
    }

    // A bar finished: its mechanic lands.
    void OnSpellCast(SpellInfo const* spell) override
    {
        BossAI::OnSpellCast(spell);
        if (!spell || !_engaged || _bar.bar == Bar::None || spell->Id != _bar.spell)
            return;
        FinishBar();
    }

    // Chain Bolt kicked is the reward (nothing lands); the Physical bars cannot be interrupted, and if one fails anyway
    // (a death, a charm) its markers go (rule 15) and a plant is tried again in a second.
    void OnSpellFailed(SpellInfo const* spell) override
    {
        BossAI::OnSpellFailed(spell);
        if (!spell || !_engaged || _bar.bar == Bar::None || spell->Id != _bar.spell || !me->IsAlive())
            return;     // a death interrupts the bar before JustDied: no kick counted on the corpse
        if (_bar.bar == Bar::Chain)
        {
            // R-2-S2B n3: a kick only while its target still stands (one dead mid-cast is a fizzle, not a kick).
            Player* target = _bar.target ? ObjectAccessor::GetPlayer(*me, _bar.target) : nullptr;
            if (target && target->IsAlive())
            {
                ++_kicks;
                LogGk("chain-kicked", Acore::StringFormat("target={} kicked={}", _bar.targetName, _kicks));
            }
            else
                LogGk("chain-failed", Acore::StringFormat("target={} (gone before the bar ended)", _bar.targetName));
        }
        else
        {
            LogGk("bar-failed", Acore::StringFormat("bar={}", BarName(_bar.bar)));
            if (_bar.bar == Bar::Plant)
                _plantAt = _now + Tune::kBarRetryMs;
        }
        EndBar(true);
    }

private:
    struct Totem
    {
        uint32 serial = 0;
        ObjectGuid guid;
        TotemField type = TotemField::Stoneskin;
        Position at;
        float radius = Tune::kFieldYd;
        bool thrown = false;
        uint32 endsAt = kNever;
        MechanicHandle zone;        // the tank-only field (helpful) or the Magma zone (everyone)
        MechanicHandle stack;       // Windfury's Stack (the ranged and the healer)
        ObjectGuid look;
    };

    struct ArcLink
    {
        uint32 a = 0;
        uint32 b = 0;
        MechanicHandle zone;
        ObjectGuid look;
    };

    struct Throw
    {
        ObjectGuid stalker;
        Position spot;
        uint32 lobAt = 0;
        uint32 landAt = 0;
        bool lobbed = false;
    };

    struct Eruption
    {
        ObjectGuid stalker;
        uint32 at = 0;
    };

    struct BarState
    {
        Bar bar = Bar::None;
        uint32 spell = 0;
        uint32 startedAt = 0;
        TotemField field = TotemField::Stoneskin;
        Position spot;
        ObjectGuid target;
        std::string targetName;
        std::vector<Position> spots;
        std::vector<MechanicHandle> handles;
    };

    static char const* BarName(Bar bar)
    {
        switch (bar)
        {
            case Bar::Plant:
                return "plant";
            case Bar::Spikes:
                return "spikes";
            case Bar::Chain:
                return "chain";
            default:
                return "none";
        }
    }

    // ---- picks ---------------------------------------------------------------------------------------------------

    // The players of the fight: alive, not GMs, in combat with him, in his warren (rule 5: a corpse runner the combat
    // pulse pulled in is never picked or struck).
    std::vector<Player*> FightPlayers() const
    {
        std::vector<Player*> out;
        for (auto const& ref : me->GetMap()->GetPlayers())
        {
            Player* player = ref.GetSource();
            if (CountsAsPlayer(player) && me->IsInCombatWith(player)
                && _room.Contains(DungeonKit::PlaneOf(player), player->GetPositionZ()))
                out.push_back(player);
        }
        return out;
    }

    Creature* Basilisk() const
    {
        return BasiliskOn(me);
    }

    // Everyone a field works on: the fight's players, the king and his living basilisk (SP: "troggs and players").
    std::vector<Unit*> FieldUnits() const
    {
        std::vector<Unit*> out;
        for (Player* p : FightPlayers())
            out.push_back(p);
        out.push_back(me);
        if (Creature* basilisk = Basilisk())
            if (basilisk->IsAlive() && basilisk->IsInWorld())
                out.push_back(basilisk);
        return out;
    }

    static bool Inside(Totem const& t, Unit const* u)
    {
        return InField(Vec2{ t.at.GetPositionX(), t.at.GetPositionY() }, t.at.GetPositionZ(), t.radius,
            DungeonKit::PlaneOf(u), u->GetPositionZ());
    }

    Creature* TotemUnit(Totem const& t) const
    {
        return t.guid ? me->GetMap()->GetCreature(t.guid) : nullptr;
    }

    // ---- the basilisk's return (rule 42, RB-20, RB-30) --------------------------------------------------------------

    // Out of combat after a wipe or a cold load: a dead basilisk is returned (its object if it is still there, else by
    // its spawn id; the respawn queue skips a spawn that already stands). Never once he is DONE (it died with him).
    void RestoreBasilisk()
    {
        if (!me->IsAlive() || SlotState(instance, BOSS_GRIMLOK) == DONE)
            return;
        Creature* basilisk = Basilisk();
        if (basilisk && basilisk->IsAlive())
            return;
        if (basilisk)
        {
            basilisk->Respawn(true);
            LogGk("basilisk-restore", "route=object");
        }
        else
        {
            me->GetMap()->ForceCreatureRespawn(kBasiliskSpawnId);
            LogGk("basilisk-restore", Acore::StringFormat("route=spawn spawn={}", kBasiliskSpawnId));
        }
    }

    // ---- the bars ------------------------------------------------------------------------------------------------

    void TryPlant()
    {
        if (!StartPlant())
        {
            _plantAt = _now + Tune::kBarRetryMs;
            return;
        }
        _plantAt = NextDue(_plantAt, Tune::kPlantEveryMs(_heroic), _now);
    }

    void TrySpikes()
    {
        if (!StartSpikes())
        {
            _spikesAt = _now + Tune::kBarRetryMs;
            return;
        }
        _spikesAt = NextDue(_spikesAt, Tune::kSpikesEveryMs(_heroic), _now);
    }

    void TryChain()
    {
        if (!StartChain())
        {
            _chainAt = _now + Tune::kBarRetryMs;   // a Nature lockout or a silence: again in a second (rule 15)
            return;
        }
        _chainAt = NextDue(_chainAt, Tune::kChainEveryMs(_heroic), _now);
        Mechanic::NoteNextCastIn(me, SPELL_CHAIN_BOLT, Ms(_chainAt - _now));
    }

    // Casts `spell` (not triggered: a lockout or silence refuses it, rule 15) and opens the bar.
    bool OpenBar(Bar bar, uint32 spell, Unit* target)
    {
        SpellCastResult const result = me->CastSpell(target ? target : me, spell, false);
        if (result != SPELL_CAST_OK)
        {
            LogGk("bar-refused", Acore::StringFormat("bar={} result={}", BarName(bar), uint32(result)));
            return false;
        }
        _bar = BarState();
        _bar.bar = bar;
        _bar.spell = spell;
        _bar.startedAt = _now;
        return true;
    }

    void FinishBar()
    {
        switch (_bar.bar)
        {
            case Bar::Plant:
                FinishPlant();
                break;
            case Bar::Spikes:
                FinishSpikes();
                break;
            case Bar::Chain:
                FinishChain();
                break;
            default:
                break;
        }
        EndBar(false);
    }

    // Cancelled (a kick, a lost bar, the cleanup) the bar's markers go; finished they resolve on their own and are only
    // kept for the cleanup.
    void EndBar(bool cancel)
    {
        for (MechanicHandle const& h : _bar.handles)
        {
            if (cancel)
                Mechanic::Cancel(me, h);
            else
                Track(h);
        }
        _bar = BarState();
    }

    // A bar gone with neither callback (LESSONS A.2 #5): its markers go, nothing lands.
    void CheckBar()
    {
        if (_bar.bar == Bar::None || me->FindCurrentSpellBySpellId(_bar.spell)
            || _now < _bar.startedAt + CastMsOf(_bar.bar) + Tune::kBarLostGraceMs)
            return;
        LogGk("bar-lost", Acore::StringFormat("bar={}", BarName(_bar.bar)));
        if (_bar.bar == Bar::Plant)
            _plantAt = _now + Tune::kBarRetryMs;
        EndBar(true);
    }

    // ---- GK1 Totem Fields -------------------------------------------------------------------------------------------

    bool StartPlant()
    {
        TotemField const field = _forcedField ? *_forcedField : PickField(_heroic, _lastField, urand(0, 0xFFFF));
        _forcedField.reset();
        Position const spot = me->GetPosition();
        if (!OpenBar(Bar::Plant, kPlantSpells[IndexOf(field)], nullptr))
            return false;
        _bar.field = field;
        _bar.spot = spot;
        Talk(kFieldEmotes[IndexOf(field)]);     // the read: the bar and the emote name the field
        LogGk("plant-cast", Acore::StringFormat("field={} at=({:.1f},{:.1f})", kFieldNames[IndexOf(field)],
            spot.GetPositionX(), spot.GetPositionY()));
        return true;
    }

    // The totem stands at his feet (where the bar began: he does not move while casting); normal: the one before goes.
    // Heroic: it lasts 36 s, and a Magma totem is thrown beside it.
    void FinishPlant()
    {
        TotemField const field = _bar.field;
        Position const spot = _bar.spot;
        if (!_heroic)
            RemoveAllTotems("replaced");
        AddTotem(field, spot, false, _heroic ? Tune::kHeroicTotemLifeMs : 0);
        _lastField = field;
        ++_plants;
        _plantEndedAt = _now;   // decision 3 B: the drag window opens (no new bar for Tune::kPlantDragMs)
        if (_heroic)
            StartThrow("plant");
    }

    // One totem and its field: the registry zones the bots read, the look, and (heroic) its arcs to every other.
    void AddTotem(TotemField field, Position const& at, bool thrown, uint32 lifeMs)
    {
        // Ruling 26 (R-2-S2B m1): heroic stands at most four (a late plant's pair would overlap the next one's); the
        // oldest goes first. Normal: a technical ceiling only (`.dbtest` throws).
        for (uint32 over = TotemsOverCap(_totems.size(), _heroic); over && !_totems.empty(); --over)
        {
            if (!_heroic && !_ceilingLogged)
            {
                LogGk("totem-ceiling", Acore::StringFormat("ceiling={} (a safety net, never a design cap)",
                    Tune::kTotemCeiling));
                _ceilingLogged = true;
            }
            RemoveTotem(0, _heroic ? "cap" : "ceiling");
        }
        TempSummon* unit = me->SummonCreature(kTotemEntries[IndexOf(field)], at, TEMPSUMMON_MANUAL_DESPAWN);
        if (!unit)
        {
            LogGk("totem-refused", Acore::StringFormat("field={} the summon failed", kFieldNames[IndexOf(field)]));
            return;
        }
        Mechanic::TrackUnit(me, unit);
        Totem t;
        t.serial = ++_totemSerial;
        t.guid = unit->GetGUID();
        t.type = field;
        t.at = unit->GetPosition();
        t.radius = FieldRadius(thrown);
        t.thrown = thrown;
        t.endsAt = lifeMs ? _now + lifeMs : kNever;
        uint32 const safety = lifeMs ? lifeMs : Tune::kFieldSafetyMs;
        BossMechanics::Anchor const anchor(t.at);
        if (field == TotemField::Magma)
        {
            float const pct = Tune::kMagmaPct(_heroic);
            MechanicRef ref = Mechanic::Circle(me, anchor, t.radius, Ms(Tune::kFieldWarnMs));
            ref.Persistent(Ms(safety), Ms(Tune::kMagmaTickMs)).Damage(pct).TankDamage(pct).School(SPELL_SCHOOL_FIRE)
                .Spell(SPELL_MAGMA_TICK).NoFillTimer().Within(_bounds).Tag(TAG_MAGMA);
            t.zone = ref.Handle();
        }
        else
        {
            // The drag (s7 #11 A): a tank-only zone with no damage; the tank leaves it and both bosses follow him.
            BossMechanics::Eligibility tankOnly;
            tankOnly.roles = BossMechanics::Role::Tank;
            {
                MechanicRef ref = Mechanic::Circle(me, anchor, t.radius, Ms(Tune::kFieldWarnMs));
                ref.Persistent(Ms(safety), Ms(Tune::kMagmaTickMs)).Eligible(tankOnly).NoTelegraph().Within(_bounds)
                    .Tag(TAG_FIELD);
                t.zone = ref.Handle();
            }
            if (field == TotemField::Windfury)
            {
                // BM-U F41: the ranged damage dealers and the healer step in (the white disc is its ring).
                BossMechanics::Eligibility rangedHeal;
                rangedHeal.roles = BossMechanics::Role::Healer | BossMechanics::Role::Ranged;
                MechanicRef ref = Mechanic::Stack(me, anchor, t.radius, Ms(Tune::kFieldWarnMs));
                ref.Persistent(Ms(safety), Ms(Tune::kMagmaTickMs)).Eligible(rangedHeal)
                    .Color(BossMechanics::Color::White).Within(_bounds).Tag(TAG_WINDFURY);
                t.stack = ref.Handle();
            }
        }
        t.look = SpawnFieldLook(field, t.at, thrown);
        _totems.push_back(t);
        uint32 const linked = _heroic ? LinkArcs(_totems.back()) : 0;
        LogGk("totem", Acore::StringFormat("field={} serial={} at=({:.1f},{:.1f}) r={:.0f} life_ms={} thrown={} "
            "standing={} arcs+={} arcs={}", kFieldNames[IndexOf(field)], t.serial, t.at.GetPositionX(),
            t.at.GetPositionY(), t.radius, lifeMs, thrown ? 1 : 0, _totems.size(), linked, _arcs.size()));
    }

    // The field's ring: the earth disc (Stoneskin) and the water disc (Healing Spring) on a look stalker, the magma
    // floor (Magma) as a State on one; Windfury draws its Stack's white disc and needs none.
    ObjectGuid SpawnFieldLook(TotemField field, Position const& at, bool thrown)
    {
        if (field == TotemField::Windfury)
            return ObjectGuid::Empty;
        TempSummon* look = me->SummonCreature(NPC_TOTEM_FIELD_LOOK, at, TEMPSUMMON_MANUAL_DESPAWN);
        if (!look)
            return ObjectGuid::Empty;
        switch (field)
        {
            case TotemField::Stoneskin:
                look->SetDisplayId(kEarthDiscDisplay, Tune::kFieldDiscScale);   // rule 4: one call
                break;
            case TotemField::Healing:
                look->SetDisplayId(kWaterDiscDisplay, kWaterDiscScale);
                break;
            default:
                look->CastSpell(look, thrown ? SPELL_MAGMA_LOOK_SMALL : SPELL_MAGMA_LOOK, true);
                break;
        }
        return look->GetGUID();
    }

    // GK6 (heroic): an arc from every other living totem to `t` (ruling 36: every pair, no design cap).
    uint32 LinkArcs(Totem const& t)
    {
        Creature* tUnit = TotemUnit(t);
        if (!tUnit)
            return 0;
        uint32 made = 0;
        for (Totem const& other : _totems)
        {
            if (other.serial == t.serial)
                continue;
            Creature* oUnit = TotemUnit(other);
            if (!oUnit || !oUnit->IsAlive())
                continue;
            ArcLink arc;
            arc.a = other.serial;
            arc.b = t.serial;
            {
                MechanicRef ref = Mechanic::Line(me, BossMechanics::Anchor(other.at), BossMechanics::Anchor(t.at),
                    Tune::kArcWidthYd, Ms(Tune::kArcWarnMs));
                ref.Persistent(Ms(Tune::kFieldSafetyMs), Ms(Tune::kArcTickMs)).Damage(Tune::kArcPct)
                    .TankDamage(Tune::kArcPct).School(SPELL_SCHOOL_NATURE).Spell(SPELL_ARC_HIT).NoFillTimer()
                    .Within(_bounds).Tag(TAG_ARC);
                arc.zone = ref.Handle();
            }
            if (TempSummon* look = me->SummonCreature(NPC_TOTEM_FIELD_LOOK, other.at, TEMPSUMMON_MANUAL_DESPAWN))
            {
                look->CastSpell(tUnit, SPELL_ARC_LOOK, true);
                arc.look = look->GetGUID();
            }
            _arcs.push_back(arc);
            ++made;
        }
        return made;
    }

    void Despawn(ObjectGuid guid)
    {
        if (!guid)
            return;
        if (Creature* c = me->GetMap()->GetCreature(guid))
            c->DespawnOrUnsummon();
    }

    // A totem goes (broken, expired, replaced, the cleanup): its zones, its look, its arcs and its body.
    void RemoveTotem(std::size_t i, char const* why)
    {
        if (i >= _totems.size())
            return;
        Totem const t = _totems[i];
        _totems.erase(_totems.begin() + static_cast<std::ptrdiff_t>(i));
        if (t.zone)
            Mechanic::Cancel(me, t.zone);
        if (t.stack)
            Mechanic::Cancel(me, t.stack);
        Despawn(t.look);
        uint32 dropped = 0;
        for (auto it = _arcs.begin(); it != _arcs.end();)
        {
            if (it->a != t.serial && it->b != t.serial)
            {
                ++it;
                continue;
            }
            if (it->zone)
                Mechanic::Cancel(me, it->zone);
            Despawn(it->look);
            it = _arcs.erase(it);
            ++dropped;
        }
        Despawn(t.guid);
        LogGk("totem-gone", Acore::StringFormat("field={} serial={} why={} arcs-={} standing={} arcs={}",
            kFieldNames[IndexOf(t.type)], t.serial, why, dropped, _totems.size(), _arcs.size()));
    }

    void RemoveAllTotems(char const* why)
    {
        while (!_totems.empty())
            RemoveTotem(0, why);
    }

    // Breaks and expiries, then the field auras (every poll), the springs' heals and the spines' count.
    void UpdateTotems()
    {
        for (std::size_t i = 0; i < _totems.size();)
        {
            Totem const& t = _totems[i];
            Creature* unit = TotemUnit(t);
            if (!unit || !unit->IsAlive())
            {
                ++_broken;
                RemoveTotem(i, "broken");
                continue;
            }
            if (t.endsAt != kNever && _now >= t.endsAt)
            {
                RemoveTotem(i, "expired");
                continue;
            }
            ++i;
        }
        if (_now >= _fieldPollAt)
        {
            _fieldPollAt = _now + Tune::kFieldPollMs;
            ApplyFields();
        }
        if (_now >= _healAt)
        {
            _healAt = _now + Tune::kHealingTickMs;
            HealSprings();
        }
        if (_now >= _spineReassertAt)
        {
            _spineReassertAt = _now + Tune::kSpineReassertMs;
            ReassertSpines();
        }
    }

    // Every helpful field keeps its aura on everyone inside (each lasts a little over two polls); the basilisk's time
    // in any of them feeds the spines (GK2).
    void ApplyFields()
    {
        std::vector<Unit*> const units = FieldUnits();
        Creature* basilisk = Basilisk();
        bool fed = false;
        for (Totem const& t : _totems)
        {
            uint32 const aura = kFieldAuras[IndexOf(t.type)];
            Creature* totem = aura ? TotemUnit(t) : nullptr;
            if (!totem)
                continue;
            for (Unit* u : units)
            {
                if (!Inside(t, u))
                    continue;
                totem->CastSpell(u, aura, true);
                if (u == basilisk && FeedsSpines(t.type))
                    fed = true;
            }
        }
        if (basilisk && basilisk->IsAlive())
        {
            uint32 const add = AccrueSpines(_spineAccMs, Tune::kFieldPollMs, fed, _spines, Tune::kSpineMax(_heroic));
            if (add)
                AddSpines(add, "field");
        }
    }

    // Healing Spring: 1% of each unit's own max health a second, him and his pet included (HealBySpell: the totem is
    // the healer, the heal is the slice's spell for the combat log).
    void HealSprings()
    {
        SpellInfo const* info = sSpellMgr->GetSpellInfo(SPELL_HEALING_SPRING);
        if (!info)
            return;
        std::vector<Unit*> units;
        for (Totem const& t : _totems)
        {
            if (t.type != TotemField::Healing)
                continue;
            Creature* totem = TotemUnit(t);
            if (!totem)
                continue;
            if (units.empty())
                units = FieldUnits();
            for (Unit* u : units)
            {
                if (!Inside(t, u) || u->GetHealth() >= u->GetMaxHealth())
                    continue;
                uint32 const amount = PctOf(u->GetMaxHealth(), Tune::kHealingPctPerSec);
                HealInfo heal(totem, u, amount, info, SPELL_SCHOOL_MASK_NATURE);
                totem->HealBySpell(heal);
                if (u == me)
                    _healedKing += amount;
            }
        }
    }

    // ---- GK2 Jade Spines --------------------------------------------------------------------------------------------

    void AddSpines(uint32 add, char const* why)
    {
        Creature* basilisk = Basilisk();
        if (!basilisk || !basilisk->IsAlive() || !add)
            return;
        uint32 const max = Tune::kSpineMax(_heroic);
        uint32 const before = _spines;
        _spines = std::min(max, _spines + add);
        ReassertSpines();
        LogGk("spine", Acore::StringFormat("why={} spines={}->{} max={}", why, before, _spines, max));
    }

    // Rule 25: the count is put back every second and on every change (a recalculation would reset it).
    void ReassertSpines()
    {
        if (!_spines)
            return;
        Creature* basilisk = Basilisk();
        if (!basilisk || !basilisk->IsAlive())
            return;
        uint32 const have = DungeonKit::Stacks(basilisk, SPELL_JADE_SPINES);
        if (have != _spines)
            DungeonKit::AddStacks(basilisk, SPELL_JADE_SPINES, int32(_spines) - int32(have), basilisk,
                Tune::kSpineMax(_heroic));
    }

    // ---- GK3 Chain Bolt ---------------------------------------------------------------------------------------------

    bool StartChain()
    {
        std::vector<Player*> const players = FightPlayers();
        if (players.empty())
            return false;
        Player* target = Acore::Containers::SelectRandomContainerElement(players);
        if (!OpenBar(Bar::Chain, SPELL_CHAIN_BOLT, target))
            return false;
        _bar.target = target->GetGUID();
        _bar.targetName = target->GetName();
        // The bots spread from the target for the jumps while the bar runs (no damage of its own: the script strikes).
        // With no damage, rider, Weakened or onHit it is telegraph-only (Registry::CastsSpell): its resolve posts no
        // failure, so tag 97 is posted once per player, by the jump that strikes them (S2B n4).
        {
            MechanicRef ref = Mechanic::Spread(me, Tune::kChainJumpYd, Ms(Tune::kChainCastMs));
            ref.Targets(GuidSet{ target->GetGUID() }).Within(_bounds).Tag(TAG_CHAIN_SPREAD);
            if (ref.Handle())
                _bar.handles.push_back(ref.Handle());
        }
        ++_chains;
        LogGk("chain-bolt", Acore::StringFormat("count={} target={} tank={}", _chains, _bar.targetName,
            target == me->GetVictim() ? 1 : 0));
        return true;
    }

    // Landed: the target, then up to two jumps within 10 yd of the last one struck, 15% (heroic 25%) each.
    void FinishChain()
    {
        Unit* first = _bar.target ? ObjectAccessor::GetUnit(*me, _bar.target) : nullptr;
        Player* target = first ? first->ToPlayer() : nullptr;
        if (!CountsAsPlayer(target))
        {
            LogGk("chain-bolt-fizzled", Acore::StringFormat("target={} (gone before the bar ended)", _bar.targetName));
            return;
        }
        std::vector<Player*> players{ target };
        for (Player* p : FightPlayers())
            if (p != target)
                players.push_back(p);
        std::vector<Vec2> points;
        points.reserve(players.size());
        for (Player* p : players)
            points.push_back(DungeonKit::PlaneOf(p));
        std::vector<std::size_t> const order = ChainOrder(points, 0);
        float const pct = Tune::kChainPct(_heroic);
        std::string names;
        for (std::size_t i = 0; i < order.size(); ++i)
        {
            Player* struck = players[order[i]];
            DungeonKit::RegistryHitSpec spec;
            spec.pct = pct;
            spec.tankPct = pct;
            spec.school = SPELL_SCHOOL_NATURE;
            spec.spellId = SPELL_CHAIN_BOLT_HIT;
            spec.weakened = false;      // SP: Weakened only on the spikes and the heroic landing
            spec.tag = i == 0 ? TAG_CHAIN_BOLT : TAG_CHAIN_SPREAD;
            Track(DungeonKit::RegistryHit(me, GuidSet{ struck->GetGUID() }, spec));
            names += Acore::StringFormat(" {}", struck->GetName());
        }
        LogGk("chain-bolt-landed", Acore::StringFormat("target={} jumps={} pct={:.0f}:{}", _bar.targetName,
            order.empty() ? 0 : order.size() - 1, pct, names));
    }

    // ---- GK4 Earthen Spikes -----------------------------------------------------------------------------------------

    bool StartSpikes()
    {
        std::vector<Player*> players = FightPlayers();
        if (players.empty())
            return false;
        if (!OpenBar(Bar::Spikes, SPELL_EARTHEN_SPIKES, nullptr))
            return false;
        Acore::Containers::RandomShuffle(players);
        uint32 const count = SpikesCount(_heroic, uint32(players.size()));
        float const pct = Tune::kSpikesPct(_heroic);
        std::string names;
        for (uint32 n = 0; n < count; ++n)
        {
            Position const at = players[n]->GetPosition();   // the spot, never the player (LESSONS: point anchors)
            MechanicRef ref = Mechanic::Circle(me, BossMechanics::Anchor(at), Tune::kSpikesYd,
                Ms(Tune::kSpikesCastMs));
            ref.Damage(pct).TankDamage(pct).School(SPELL_SCHOOL_NATURE).Spell(SPELL_EARTHEN_SPIKES_HIT).Weakened()
                .Within(_bounds).Tag(TAG_SPIKES);
            if (ref.Handle())
                _bar.handles.push_back(ref.Handle());
            _bar.spots.push_back(at);
            names += Acore::StringFormat(" {}", players[n]->GetName());
        }
        ++_spikeCasts;
        Talk(SAY_SPIKES);
        LogGk("spikes", Acore::StringFormat("cast={} count={} pct={:.0f}:{}", _spikeCasts, count, pct, names));
        return true;
    }

    // The circles resolve on their own (the registry, at the bar's end); the eruptions are the look.
    void FinishSpikes()
    {
        for (Position const& at : _bar.spots)
            if (TempSummon* look = me->SummonCreature(NPC_TOTEM_FIELD_LOOK, at, TEMPSUMMON_TIMED_DESPAWN,
                Tune::kEruptLookMs))
                _eruptions.push_back(Eruption{ look->GetGUID(), _now });
    }

    void UpdateEruptions()
    {
        for (auto it = _eruptions.begin(); it != _eruptions.end();)
        {
            if (_now < it->at)
            {
                ++it;
                continue;
            }
            if (Creature* look = me->GetMap()->GetCreature(it->stalker))
                look->CastSpell(look, SPELL_SPIKES_ERUPT, true);
            it = _eruptions.erase(it);
        }
    }

    // ---- GK5 Bloodlust ----------------------------------------------------------------------------------------------

    void Bloodlust(char const* why)
    {
        _bloodlust = true;
        me->CastSpell(me, SPELL_BLOODLUST, true);   // triggered: no bar, no lockout can refuse it
        Creature* basilisk = Basilisk();
        bool const pet = basilisk && basilisk->IsAlive() && basilisk->IsInWorld();
        if (pet)
            basilisk->CastSpell(basilisk, SPELL_BLOODLUST, true);
        Talk(SAY_BLOODLUST);
        LogGk("bloodlust", Acore::StringFormat("why={} health_pct={:.1f} basilisk={}", why, me->GetHealthPct(),
            pet ? 1 : 0));
    }

    // ---- GK6 the thrown Magma totem (heroic) ------------------------------------------------------------------------

    void StartThrow(char const* why)
    {
        std::vector<Player*> const players = FightPlayers();
        if (players.empty())
            return;
        Player* target = Acore::Containers::SelectRandomContainerElement(players);
        Position const spot = target->GetPosition();
        {
            MechanicRef ref = Mechanic::Circle(me, BossMechanics::Anchor(spot), Tune::kThrownMagmaYd,
                Ms(Tune::kMagmaFlightMs));
            ref.Damage(Tune::kMagmaLandingPct).TankDamage(Tune::kMagmaLandingPct).School(SPELL_SCHOOL_FIRE)
                .Spell(SPELL_MAGMA_LANDING).Weakened().Within(_bounds).Tag(TAG_MAGMA_THROW);
            Track(ref.Handle());
        }
        Throw toss;
        toss.spot = spot;
        toss.landAt = _now + Tune::kMagmaFlightMs;
        uint32 const delay = LobDelayMs(me->GetExactDist2d(spot.GetPositionX(), spot.GetPositionY()));
        toss.lobAt = _now + delay;
        if (TempSummon* stalker = me->SummonCreature(NPC_TOTEM_FIELD_LOOK, spot, TEMPSUMMON_TIMED_DESPAWN,
            Tune::kLobStalkerMs))
            toss.stalker = stalker->GetGUID();
        _throws.push_back(toss);
        ++_throwsMade;
        Talk(EMOTE_MAGMA_THROW, target);
        LogGk("magma-throw", Acore::StringFormat("why={} target={} tank={} at=({:.1f},{:.1f}) lob_delay_ms={}", why,
            target->GetName(), target == me->GetVictim() ? 1 : 0, spot.GetPositionX(), spot.GetPositionY(), delay));
    }

    // The lob leaves so it lands with its circle (look only: the circle owns the hit); landed, the totem stands.
    void UpdateThrows()
    {
        for (auto it = _throws.begin(); it != _throws.end();)
        {
            if (!it->lobbed && _now >= it->lobAt)
            {
                it->lobbed = true;
                if (Creature* stalker = it->stalker ? me->GetMap()->GetCreature(it->stalker) : nullptr)
                    me->CastSpell(stalker, SPELL_MAGMA_LOB, true);
            }
            if (_now < it->landAt)
            {
                ++it;
                continue;
            }
            Position const spot = it->spot;
            it = _throws.erase(it);
            AddTotem(TotemField::Magma, spot, true, Tune::kHeroicTotemLifeMs);
        }
    }

    // ---- descriptor, bookkeeping, cleanup --------------------------------------------------------------------------

    // Boss data (SP "Boss data"; the kick and dispel table; s7 #10 A, #11 A): Chain Bolt is the kick; Bloodlust the
    // purge on both; heroic Magma totems lead the ranged bots' kill order (above him, 0); the helpful totems (and every
    // totem on normal) are left alone until a human calls one (HumanCalled); the damage dealers and the healer leave
    // the basilisk to the tank.
    void Describe()
    {
        BossMechanics::Descriptor d;
        d.interrupts.emplace_back(0u, uint32(SPELL_CHAIN_BOLT), Tune::kChainKickPriority,
            Ms(Tune::kChainEveryMs(_heroic)));
        d.purges.emplace_back(uint32(NPC_GRIMLOK), uint32(SPELL_BLOODLUST), Tune::kBloodlustPurgePriority);
        d.purges.emplace_back(uint32(NPC_GRIMLOKS_BASILISK), uint32(SPELL_BLOODLUST), Tune::kBloodlustPurgePriority);
        // R-2-S2B m3: the ranged only (the thrown field is 6 yd, melee reach on the totem 5 yd: melee would stand in
        // it); the melee stay on him (SP Roles: "never in Magma").
        if (_heroic)
            d.targets.emplace_back(uint32(NPC_MAGMA_TOTEM), int8(1), BossMechanics::Who::Ranged);
        for (std::size_t i = 0; i < kFieldCount; ++i)
        {
            if (_heroic && !IsHelpful(static_cast<TotemField>(i)))
                continue;
            d.ignores.push_back(BossMechanics::IgnoreEntry(kTotemEntries[i], BossMechanics::Condition::Custom(
                [](Unit const* unit) { return !HumanCalled(unit); })));
        }
        d.ignores.push_back(BossMechanics::IgnoreEntry(NPC_GRIMLOKS_BASILISK).For(BossMechanics::Who::Dps));
        d.ignores.push_back(BossMechanics::IgnoreEntry(NPC_GRIMLOKS_BASILISK).For(BossMechanics::Who::Healer));
        Mechanic::Describe(me, std::move(d));
    }

    void Track(MechanicHandle handle)
    {
        if (!handle)
            return;
        if (_live.size() >= kLiveHandleCap)
            _live.erase(_live.begin());
        _live.push_back(handle);
    }

    // RB-1: everything of the pull, in one place: the bar and its markers, every totem with its zones, look and arcs,
    // the throws, the eruptions, the transient handles, his summons, the field auras, Bloodlust and the spines on him,
    // the basilisk and the players, the clocks and counters, the leash.
    void Cleanup(char const* why)
    {
        bool const casting = _bar.bar != Bar::None;
        EndBar(true);
        if (casting && me->IsAlive())
            me->InterruptNonMeleeSpells(false);
        RemoveAllTotems(why);
        for (MechanicHandle const& handle : _live)
            Mechanic::Cancel(me, handle);
        _live.clear();
        _throws.clear();
        _eruptions.clear();
        summons.DespawnAll();
        uint32 cleared = 0;
        auto strip = [&cleared](Unit* u)
        {
            for (uint32 spell : { uint32(SPELL_FIELD_STONESKIN), uint32(SPELL_FIELD_WINDFURY),
                uint32(SPELL_FIELD_HEALING), uint32(SPELL_BLOODLUST), uint32(SPELL_JADE_SPINES) })
                if (u->HasAura(spell))
                {
                    u->RemoveAurasDueToSpell(spell);
                    ++cleared;
                }
        };
        strip(me);
        if (Creature* basilisk = Basilisk())
            strip(basilisk);
        if (Map* map = me->FindMap())
            for (auto const& ref : map->GetPlayers())
                if (Player* player = ref.GetSource())
                    strip(player);
        bool const was = _engaged;
        _engaged = false;
        _now = 0;
        _plantAt = 0;
        _chainAt = 0;
        _spikesAt = 0;
        _fieldPollAt = 0;
        _healAt = 0;
        _spineReassertAt = 0;
        _killLineAt = 0;
        _spineAccMs = 0;
        _spines = 0;
        _lastField.reset();
        _forcedField.reset();
        _plantEndedAt.reset();
        _bloodlust = false;
        _ceilingLogged = false;
        _plants = 0;
        _broken = 0;
        _throwsMade = 0;
        _chains = 0;
        _kicks = 0;
        _spikeCasts = 0;
        _healedKing = 0;
        _arena.Reset();
        if (was || cleared)
            LogGk("cleanup", Acore::StringFormat("why={} auras-cleared={}", why, cleared));
    }

    DungeonKit::ArenaGuard _arena;
    Arena _room;
    BossMechanics::SpotBounds _bounds;
    BarState _bar;
    std::vector<Totem> _totems;
    std::vector<ArcLink> _arcs;
    std::vector<Throw> _throws;
    std::vector<Eruption> _eruptions;
    std::vector<MechanicHandle> _live;
    std::optional<TotemField> _lastField;
    std::optional<TotemField> _forcedField;
    std::optional<uint32> _plantEndedAt;    // the last plant's end (the drag window)
    uint32 _now = 0;            // the fight clock
    uint32 _plantAt = 0;
    uint32 _chainAt = 0;
    uint32 _spikesAt = 0;
    uint32 _fieldPollAt = 0;
    uint32 _healAt = 0;
    uint32 _spineReassertAt = 0;
    uint32 _killLineAt = 0;
    uint32 _restoreAt = kRestoreDelayMs;
    uint32 _restoreClock = 0;
    uint32 _spineAccMs = 0;
    uint32 _spines = 0;
    uint32 _totemSerial = 0;    // never reset: an arc of a cleared pull never matches a new totem
    uint32 _plants = 0;
    uint32 _broken = 0;
    uint32 _throwsMade = 0;
    uint32 _chains = 0;
    uint32 _kicks = 0;
    uint32 _spikeCasts = 0;
    uint64 _healedKing = 0;
    bool _bloodlust = false;
    bool _ceilingLogged = false;
    bool _heroic = false;
    bool _engaged = false;
};

namespace
{
    boss_grimlok_rework* GrimlokAI(ChatHandler* handler)
    {
        Creature* boss = UldamanTest::FindBoss(handler, NPC_GRIMLOK);
        if (!boss)
            return nullptr;
        auto* ai = boss->IsAIEnabled ? dynamic_cast<boss_grimlok_rework*>(boss->AI()) : nullptr;
        if (!ai)
            handler->SendErrorMessage("Grimlok does not run boss_grimlok_rework.");
        return ai;
    }

    bool Fire(ChatHandler* handler, int32 action, char const* what)
    {
        boss_grimlok_rework* ai = GrimlokAI(handler);
        if (!ai)
            return false;
        if (!ai->GetData(DATA_TEST_ENGAGED))
        {
            handler->SendErrorMessage("Grimlok is not in combat: pull him first.");
            return false;
        }
        ai->DoAction(action);
        handler->PSendSysMessage("grimlok {}: fired. {}", what, ai->DescribeState());
        return true;
    }

    bool HandleInfo(ChatHandler* handler)
    {
        return UldamanTest::ShowBossInfo(handler, NPC_GRIMLOK, BOSS_GRIMLOK);
    }

    bool HandleState(ChatHandler* handler)
    {
        boss_grimlok_rework* ai = GrimlokAI(handler);
        if (!ai)
            return false;
        handler->PSendSysMessage("grimlok: {}", ai->DescribeState());
        return true;
    }

    bool HandlePlant(ChatHandler* handler) { return Fire(handler, ACTION_TEST_PLANT, "plant"); }
    bool HandleStoneskin(ChatHandler* handler) { return Fire(handler, ACTION_TEST_STONESKIN, "stoneskin"); }
    bool HandleWindfury(ChatHandler* handler) { return Fire(handler, ACTION_TEST_WINDFURY, "windfury"); }
    bool HandleHealing(ChatHandler* handler) { return Fire(handler, ACTION_TEST_HEALING, "healing"); }
    bool HandleMagma(ChatHandler* handler) { return Fire(handler, ACTION_TEST_MAGMA, "magma"); }
    bool HandleChain(ChatHandler* handler) { return Fire(handler, ACTION_TEST_CHAIN, "chain"); }
    bool HandleSpikes(ChatHandler* handler) { return Fire(handler, ACTION_TEST_SPIKES, "spikes"); }
    bool HandleBloodlust(ChatHandler* handler) { return Fire(handler, ACTION_TEST_BLOODLUST, "bloodlust"); }
    bool HandleThrow(ChatHandler* handler) { return Fire(handler, ACTION_TEST_THROW, "throw"); }
    bool HandleBreak(ChatHandler* handler) { return Fire(handler, ACTION_TEST_BREAK, "break"); }
    bool HandleSpine(ChatHandler* handler) { return Fire(handler, ACTION_TEST_SPINE, "spine"); }

    ChatCommandTable const& TestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info",      HandleInfo,      SEC_GAMEMASTER, Console::No },
            { "state",     HandleState,     SEC_GAMEMASTER, Console::No },
            { "plant",     HandlePlant,     SEC_GAMEMASTER, Console::No },
            { "stoneskin", HandleStoneskin, SEC_GAMEMASTER, Console::No },
            { "windfury",  HandleWindfury,  SEC_GAMEMASTER, Console::No },
            { "healing",   HandleHealing,   SEC_GAMEMASTER, Console::No },
            { "magma",     HandleMagma,     SEC_GAMEMASTER, Console::No },
            { "chain",     HandleChain,     SEC_GAMEMASTER, Console::No },
            { "spikes",    HandleSpikes,    SEC_GAMEMASTER, Console::No },
            { "bloodlust", HandleBloodlust, SEC_GAMEMASTER, Console::No },
            { "throw",     HandleThrow,     SEC_GAMEMASTER, Console::No },
            { "break",     HandleBreak,     SEC_GAMEMASTER, Console::No },
            { "spine",     HandleSpine,     SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_boss_grimlok_rework()
{
    if (kBound)
    {
        RegisterDungeonReworkCreatureAI(boss_grimlok_rework, UldamanRework::kInstanceScriptName);
        RegisterDungeonReworkCreatureAI(npc_uldaman_grimloks_basilisk, UldamanRework::kInstanceScriptName);
        RegisterDungeonReworkCreatureAI(npc_uldaman_grimlok_totem, UldamanRework::kInstanceScriptName);
    }
    UldamanTest::RegisterBoss("grimlok", TestCommands());
}
