/*
 * mod-dungeon-bosses, Sunken Temple D4: Jammal'an the Prophet (5710) and Ogom the Wretched (5711), "The Prophet and
 * the Wretched". Build spec docs/dungeons/sunken-temple-rework.md (S:926-1117, Build spec S:1089), handoff section 3.5
 * D4 digest; the pure half is JammalanOgomLogic.h (tests/sunk_jammalan_ogom_test.cpp).
 *
 *   slot      SLOT_JAMMALAN (3) for both; DONE at the SECOND death only (rule 149, section 7 #5 A): the first death
 *             skips BossAI's DONE and its corpse is lootless (loot mode 0 on the lethal hit; the loot is filled
 *             before JustDied, rule 1), so the credit (the instance's spell 224500 at DONE) and the list land on the
 *             second body, whichever it is. ScriptNames boss_jammalan_rework, boss_ogom_rework (bound by
 *             source/npcs/sunken_temple/jammalan_ogom.py)
 *   numbers   SunkenTempleRework::Health::kJammalanOgomEach / kJammalanOgomSurvivor (section 3.6); every other number
 *             is JammalanOgomLogic.h Tune
 *   spells    kSpellsJammalan 223860-223888 (of 223860-223959); no creatures (302145-302149 unused)
 *   arena     ArenaFor(SLOT_JAMMALAN) (S0's LairArena): the lair less a pocket round the kept packs P030, P032, P038
 *             (NM 5.5, R-1 GA-m11); every registry shape stays inside FloorBounds(SLOT_JAMMALAN), the same three boxes
 *             (rule 12, GA-M4)
 *
 * The fight. Both stay in the lair and are pulled together (either pulls the other; either's evade evades both, and
 * a wipe brings a dead one back). Stage 1, each on his own health:
 *   Jammal'an: Smite (a 2 s kickable bar on the tank every 12 s), Holy Nova (a 6 yd circle under a random player, the
 *     tank included, 2 s warning, then 12 s of bursts every 2 s), Holy Fire (a Magic DoT on two players / heroic
 *     everyone every 15 s).
 *   Ogom: Shadow Bolt (a 2 s kickable bar on a random player every 4 s, the kick a reward), Agonizing Weakness (a
 *     curse on a random player every 15 s).
 * The first death: the survivor casts Draining... / Eating... at the corpse (4 s, not interruptible), then rises to
 * the survivor's health, full, and runs his stage 2 cycle:
 *   Jammal'an (25 s): Holy Nova at 3 and 15, Shadow Sermon: Pain at 6 (three players / heroic everyone), Psychic
 *     Scream at 12 (a 2.5 s bar; everyone but the tank still within 15 yd is feared 2 s), Mass Penance at 20 (a 3 s
 *     channel, 10% / 15% to everyone a second).
 *   Ogom (20 s): Holy Strike at 2 (the tank: weapon damage as Holy and 50% more Holy taken for 30 s), Consecration at
 *     5 (10 yd under him for 60 s: the drag-out), Divine Storm at 12 (a 2 s bar, everyone pulled onto a ring round
 *     him inside the lair, then 30% / 40%), and with the Storm's hit Hammers of Justice (two players, the tank
 *     included, stunned 2 s where the Storm dropped them, Magic; ruling #11 A).
 *   Heroic: the survivor also keeps both stage 1 lists (Smite stays Jammal'an's; Ogom gains the 12 s Holy Nova), and
 *     Devoured: each player death heals him 10% and adds 20% damage, no design cap (rule 148).
 *
 * The encounter's registry owner is the "lead" (JammalanOgom::LeadOf): Jammal'an while he lives, else Ogom, so the
 * bots' one described encounter holds both bosses' data. Bots (Describe): Ogom first unless the humans pick Jammal'an
 * (the lead watches the humans' damage on each, tag 1475, and edits the descriptor); kick Smite, then Shadow Bolt;
 * dispel Hammers (urgent), Sermon, Holy Fire, then the curse.
 */

#include "ArenaGuard.h"
#include "BossMechanics.h"
#include "Chat.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "DungeonKitBarLatch.h"
#include "DungeonKitFields.h"
#include "DungeonKitFlex.h"
#include "DungeonKitLedger.h"
#include "DungeonKitNormalHealth.h"
#include "InstanceScript.h"
#include "JammalanOgomLogic.h"
#include "Map.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "ScriptedCreature.h"
#include "Spell.h"
#include "SpellAuraEffects.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "StringFormat.h"
#include "SunkenTempleRework.h"
#include "SunkenTempleShared.h"
#include "SunkenTempleTestCommand.h"
#include "ThreatManager.h"
#include <algorithm>
#include <cmath>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

using namespace Acore::ChatCommands;
using namespace SunkenTempleRework;
using namespace JammalanOgom;
using BossMechanics::MechanicHandle;
using DungeonKit::IsHeroicMap;

namespace
{
    Milliseconds Ms(uint64 ms)
    {
        return Milliseconds(ms);
    }

    bool CountsAsPlayer(Player const* player)
    {
        return player && player->IsInWorld() && player->IsAlive() && !player->IsGameMaster();
    }

    bool Channeling(Unit const* unit, uint32 spellId)
    {
        Spell const* spell = unit ? unit->GetCurrentSpell(CURRENT_CHANNELED_SPELL) : nullptr;
        return spell && spell->GetSpellInfo() && spell->GetSpellInfo()->Id == spellId;
    }

    // Mass Penance is a channel (the bar latch does not cover channels): the script keeps its pulses. Cast with
    // TRIGGERED_IGNORE_GCD so a kick's school lockout on Smite never refuses it (the Celebras precedent).
    TriggerCastFlags constexpr kChannelCastFlags = TRIGGERED_IGNORE_GCD;

    // The bars (rule 86, KT-ST: every bar uses the latch). Smite is the kick; Shadow Bolt's kick is a reward; the
    // Scream, the Storm and the devouring are not kickable.
    constexpr DungeonKit::BarSpec kSmiteBar{ .spell = SPELL_SMITE_BAR, .tag = TAG_SMITE, .name = "smite",
        .kickable = true };
    constexpr DungeonKit::BarSpec kBoltBar{ .spell = SPELL_BOLT_BAR, .tag = TAG_SCRIPTED, .name = "shadow-bolt",
        .kickable = true };
    constexpr DungeonKit::BarSpec kScreamBar{ .spell = SPELL_SCREAM_BAR, .tag = TAG_SCREAM, .name = "scream",
        .kickable = false };
    constexpr DungeonKit::BarSpec kStormBar{ .spell = SPELL_STORM_BAR, .tag = TAG_STORM, .name = "divine-storm",
        .kickable = false };
    constexpr DungeonKit::BarSpec kDrainBar{ .spell = SPELL_DRAINING, .tag = 0, .name = "draining",
        .kickable = false };
    constexpr DungeonKit::BarSpec kEatBar{ .spell = SPELL_EATING, .tag = 0, .name = "eating", .kickable = false };

    enum JammalanTexts : uint8
    {
        YELL_AGGRO = 0,             // "The Soulflayer comes!" (the pull, and a player's death)
        YELL_JOIN = 1,              // "Join us!" (Draining...)
        EMOTE_DRAIN = 2,            // "%s tears the soul from Ogom's body!"
        EMOTE_PENANCE = 3,          // "%s begins a Mass Penance!"
        YELL_LOW = 4,               // "Hakkar shall live again!" (10%)
    };

    enum OgomTexts : uint8
    {
        EMOTE_EAT = 0,              // "%s falls upon the Prophet's body and begins to eat!"
        YELL_EAT = 1,               // "His light... mine now. Mine!"
        EMOTE_STORM = 2,            // "%s raises a Divine Storm!"
        YELL_STILL_HUNGRY = 3,      // "Still... hungry..." (his death as the survivor)
    };
}

// The casts a test can fire (`.dbtest sunk jammalan <name>`).
enum class JoCast : uint8
{
    Smite,
    Nova,
    HolyFire,
    Bolt,
    Weakness,
    Sermon,
    Scream,
    Penance,
    HolyStrike,
    Consecration,
    Storm,
    Hammers,
};

// Both bosses run this AI (boss_jammalan_rework and boss_ogom_rework below set which one).
struct JammalanOgomAI : public BossAI
{
    JammalanOgomAI(Creature* creature, bool jammalan)
        : BossAI(creature, SLOT_JAMMALAN), _jammalan(jammalan), _arena(ArenaFor(SLOT_JAMMALAN), LeashOptions(kKey)),
          _room(ArenaFor(SLOT_JAMMALAN)), _bounds(FloorBounds(SLOT_JAMMALAN))
    {
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Encounter
    // ----------------------------------------------------------------------------------------------------------------
    void Reset() override
    {
        _Reset();
        Cleanup();
        ClearPlayerAuras();
        RestoreHealth();
        if (me->IsAlive())
            me->SetFullHealth();    // rule 47 (RB-71)
        // GA-m10 (RB-2, rule 7): a server restart after the first death leaves the partner's corpse gone (86400 s
        // respawn); a living boss out of combat brings it back unless the pair is DONE.
        if (me->IsAlive() && !me->IsEngaged())
            RespawnPartnerIfDead();
    }

    void JustEngagedWith(Unit* who) override
    {
        BossAI::JustEngagedWith(who);
        if (!me->IsEngaged())
            return;     // BossAI evaded

        Cleanup();      // a `.dbtest` firing out of combat may have left something behind
        RestoreHealth();
        _baseHealth = me->GetCreateHealth();
        _heroic = IsHeroicMap(me);
        _fightMs = 0;
        _summaryLogged = false;
        ArmKit();

        // The pair is one encounter: either pulls the other.
        Creature* partner = Partner();
        if (partner && partner->IsAlive() && !partner->IsEngaged() && who)
            partner->EngageWithTarget(who);

        if (IsLead())
            BeginAsLead();
        _arena.Engage(me);
        if (_jammalan)
            Talk(YELL_AGGRO);
        OnBossPull(me, kKey);
        Log("pull", Acore::StringFormat("boss={} heroic={} lead={} partner={} players={}", Name(), _heroic ? 1 : 0,
            IsLead() ? 1 : 0, partner && partner->IsAlive() ? 1 : 0, FightPlayers().size()));
    }

    void EnterEvadeMode(EvadeReason why) override
    {
        LogSummaryOnce("evade");
        Cleanup();
        ClearPlayerAuras();
        BossAI::EnterEvadeMode(why);
        RestoreHealth();
        if (me->IsAlive())
            me->SetFullHealth();    // rule 47 (RB-71)
        // Either's evade evades both (the partner checks we are no longer engaged, so it never comes back here).
        if (!_evadingPartner)
        {
            _evadingPartner = true;
            Creature* partner = Partner();
            if (partner && partner->IsAlive() && partner->IsEngaged() && partner->IsAIEnabled)
                partner->AI()->EnterEvadeMode(why);
            _evadingPartner = false;
        }
        RespawnPartnerIfDead();
    }

    void JustDied(Unit* killer) override
    {
        LogFiring(me, kKey, "death", uint32(_fightMs), Acore::StringFormat("boss={} killer={} stage={}", Name(),
            killer ? killer->GetName() : "none", _stage2 ? 2 : 1));
        LogSummaryOnce("death");
        Cleanup();
        // Slot 3 goes DONE at the SECOND death only (rule 149): the first one leaves the encounter running and hands
        // the fight to the survivor (the devouring).
        if (PartnerAlive())
        {
            DungeonKit::LogMechanic(kLogDungeon, kKey, "first-death", me->GetName());
            if (JammalanOgomAI* other = PartnerAI())
                other->OnPartnerDied(me);
            return;
        }
        if (!_jammalan)
            Talk(YELL_STILL_HUNGRY);
        BossAI::JustDied(killer);
    }

    void DamageTaken(Unit* attacker, uint32& damage, DamageEffectType type, SpellSchoolMask mask) override
    {
        BossAI::DamageTaken(attacker, damage, type, mask);
        // The kill pick reads the humans' damage only (bots follow, never lead).
        if (attacker && damage)
        {
            Player* player = attacker->GetCharmerOrOwnerPlayerOrPlayerItself();
            if (player && !IsBotPlayer(player))
                _humanHits.Record(attacker, damage);
        }
        // The first corpse is lootless: its loot mode goes to 0 on the lethal hit (the loot is filled in Unit::Kill,
        // before JustDied; rule 1). _Reset's ResetLootMode restores it on the respawn.
        if (damage >= me->GetHealth() && PartnerAlive())
            me->SetLootMode(0);
        if (_jammalan && !_lowYelled && me->IsAlive() && damage < me->GetHealth() &&
            me->GetHealthPct() - float(damage) * 100.f / float(std::max<uint32>(me->GetMaxHealth(), 1)) <=
            Tune::kLowYellPct)
        {
            _lowYelled = true;
            Talk(YELL_LOW);
        }
    }

    void KilledUnit(Unit* victim) override
    {
        Player* player = victim ? victim->ToPlayer() : nullptr;
        if (!player)
            return;
        if (_jammalan && (_lastKillYellMs == 0 || _fightMs >= _lastKillYellMs + Tune::kKillYellCooldownMs))
        {
            _lastKillYellMs = std::max<uint64>(_fightMs, 1);
            Talk(YELL_AGGRO);
        }
        if (_heroic && _stage2)
            AddDevoured(player->GetName());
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

    void UpdateAI(uint32 diff) override
    {
        SunkenTempleRework::NoAssist(me);   // rule 29, LESSONS L1: every tick, before UpdateVictim
        if (!UpdateVictim())
            return;
        _fightMs += diff;
        if (!_arena.Update(me, diff))
            return;     // off the arena, or nobody on it for 10 s: evading

        if (auto r = _bars.Check(me))
            OnBarEnded(*r);
        UpdatePick();
        UpdatePenance();
        UpdateStorm();
        if (_devouring)
        {
            if (_fightMs >= _devourEndMs)
                EndDevour();
            else
                return;     // the devouring: he does nothing else (he can be hit throughout)
        }

        RunInstants();
        if (!_bars.Busy(me))
            RunBars();
        if (!_bars.Busy(me))
            DoMeleeAttackIfReady();
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The partner's death (called by the partner's JustDied while this one lives)
    // ----------------------------------------------------------------------------------------------------------------
    void OnPartnerDied(Creature* corpse)
    {
        me->ResetLootMode();    // GA-n6: the survivor carries the loot (a lethal-looking hit that did not kill)
        if (!me->IsAlive() || !me->IsEngaged() || _stage2 || _devouring)
            return;

        if (_bars.Armed() || me->IsNonMeleeSpellCast(false))
            _bars.Cancel(me);
        me->InterruptNonMeleeSpells(false);
        EndPenance("devour");
        _stormHitAt.reset();
        if (!_jammalan)
            BeginAsLead();      // Jammal'an's encounter ended with him: Ogom owns the fight now

        DungeonKit::BarSpec const& bar = _jammalan ? kDrainBar : kEatBar;
        DungeonKit::BarStart const start = _bars.Start(me, corpse, bar);
        if (_jammalan)
        {
            Talk(YELL_JOIN);
            Talk(EMOTE_DRAIN);
        }
        else
        {
            Talk(EMOTE_EAT);
            Talk(YELL_EAT);
        }
        _devouring = true;
        _devourEndMs = _fightMs + Tune::kDevourCastMs;
        Log(_jammalan ? "draining" : "eating", Acore::StringFormat("cast={}", start == DungeonKit::BarStart::Started ?
            "started" : "refused (timer only)"));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // `.dbtest sunk jammalan`
    // ----------------------------------------------------------------------------------------------------------------
    std::string TestFire(JoCast cast)
    {
        if (!me->IsEngaged())
            return Acore::StringFormat("{} is not in combat: pull the pair first.", Name());
        if (_devouring)
            return Acore::StringFormat("{} is devouring: wait 4 s.", Name());
        if (IsBarCast(cast) && _bars.Busy(me))
            return Acore::StringFormat("{} is casting: try again in a moment.", Name());
        Fire(cast, "test");
        return "";
    }

    std::string TestKillPartner()
    {
        Creature* partner = Partner();
        if (!partner || !partner->IsAlive())
            return "the partner is already dead.";
        if (!me->IsEngaged())
            return Acore::StringFormat("{} is not in combat: pull the pair first.", Name());
        Unit::DealDamage(me, partner, partner->GetHealth(), nullptr, DIRECT_DAMAGE, SPELL_SCHOOL_MASK_NORMAL, nullptr,
            false, false, nullptr, true);
        return "";
    }

    std::string TestDevoured()
    {
        if (!_stage2)
            return "Devoured runs in stage 2 only: kill the partner first.";
        AddDevoured("test");
        return "";
    }

    std::string TestPick()
    {
        if (!IsLead())
            return "only the lead (Jammal'an while he lives) holds the pick.";
        SetPick(_pick == Pick::Ogom ? Pick::Jammalan : Pick::Ogom, "test");
        return "";
    }

    std::string TestState()
    {
        Kit const kit = KitFor(_jammalan, _stage2, _heroic);
        return Acore::StringFormat("{}: t={}s heroic={} lead={} stage={} devouring={} health={}/{} pick={} devoured={} "
            "humans={} kit[smite={} nova={} fire={} bolt={} weakness={} jcycle={} ocycle={}] smites={} kicked={} "
            "novas={} fires={} bolts={} bolts-kicked={} weakness={} sermons={} screams={} penances={} pulses={} "
            "strikes={} consecrations={} storms={} hammers={}", Name(), _fightMs / 1000, _heroic ? 1 : 0,
            IsLead() ? 1 : 0, _stage2 ? 2 : 1, _devouring ? 1 : 0, me->GetHealth(), me->GetMaxHealth(), PickName(_pick),
            _devoured, HumanDamage(), kit.smite ? 1 : 0, kit.nova ? 1 : 0, kit.holyFire ? 1 : 0, kit.bolt ? 1 : 0,
            kit.weakness ? 1 : 0, kit.jamCycle ? 1 : 0, kit.ogomCycle ? 1 : 0, _smites, _smitesKicked, _novas, _fires,
            _bolts, _boltsKicked, _weaknesses, _sermons, _screams, _penances, _penancePulsesDone, _strikes,
            _consecrations, _storms, _hammers);
    }

    bool IsJammalan() const { return _jammalan; }

    // The humans' damage on this boss in the pick window.
    uint64 HumanDamage()
    {
        uint64 total = 0;
        for (auto const& entry : _humanHits.Ranking())
            total += entry.second;
        return total;
    }

private:
    struct Clock
    {
        bool on = false;
        uint64 at = 0;
        uint32 every = 0;
    };

    char const* Name() const { return _jammalan ? "jammalan" : "ogom"; }

    void Log(char const* what, std::string const& detail) const
    {
        LogFiring(me, kKey, what, uint32(_fightMs), Acore::StringFormat("boss={} {}", Name(), detail));
    }

    Creature* Partner() const
    {
        if (!instance)
            return nullptr;
        return instance->GetCreature(_jammalan ? kGuidOgom : kGuidBossBase + SLOT_JAMMALAN);
    }

    bool PartnerAlive() const
    {
        Creature const* other = Partner();
        return other && other->IsAlive();
    }

    JammalanOgomAI* PartnerAI() const
    {
        Creature* other = Partner();
        return other && other->IsAIEnabled ? dynamic_cast<JammalanOgomAI*>(other->AI()) : nullptr;
    }

    // The encounter's registry owner: Jammal'an while he lives, else Ogom (LeadOf).
    bool IsLead() const
    {
        bool const partnerAlive = PartnerAlive();
        Lead const lead = _jammalan ? LeadOf(me->IsAlive(), partnerAlive) : LeadOf(partnerAlive, me->IsAlive());
        return lead == (_jammalan ? Lead::Jammalan : Lead::Ogom);
    }

    Unit* Owner() const
    {
        if (IsLead())
            return me;
        Creature* other = Partner();
        return other && other->IsAlive() ? other : me;
    }

    void BeginAsLead()
    {
        BossMechanics::EncounterOptions options;
        options.bossStateId = SLOT_JAMMALAN;
        Mechanic::BeginEncounter(me, options);
        Describe();
        if (Creature* partner = Partner(); partner && partner->IsAlive())
            Mechanic::TrackUnit(me, partner);
    }

    // The bots: the kill pick (Ogom first by default), kick Smite then Shadow Bolt, dispel Hammers (urgent), Sermon,
    // Holy Fire, then the curse.
    void Describe()
    {
        BossMechanics::Descriptor d;
        WriteTargets(d);
        d.interrupts.emplace_back(kEntryJammalan, uint32(SPELL_SMITE_BAR), Tune::kKickSmite, Ms(Tune::kSmiteEveryMs));
        d.interrupts.emplace_back(kEntryOgom, uint32(SPELL_BOLT_BAR), Tune::kKickBolt, Ms(Tune::kBoltEveryMs));
        if (_heroic)    // the heroic survivor Jammal'an also bolts
            d.interrupts.emplace_back(kEntryJammalan, uint32(SPELL_BOLT_BAR), Tune::kKickBolt, Ms(Tune::kBoltEveryMs));
        d.dispels.emplace_back(uint32(SPELL_HAMMER), Tune::kDispelHammer, true);
        d.dispels.emplace_back(uint32(SPELL_SERMON), Tune::kDispelSermon);
        d.dispels.emplace_back(uint32(SPELL_SERMON_H), Tune::kDispelSermon);
        d.dispels.emplace_back(uint32(SPELL_HOLY_FIRE), Tune::kDispelHolyFire);
        d.dispels.emplace_back(uint32(SPELL_WEAKNESS), Tune::kDispelWeakness);
        Mechanic::Describe(me, std::move(d));
    }

    void WriteTargets(BossMechanics::Descriptor& d) const
    {
        d.targets.erase(std::remove_if(d.targets.begin(), d.targets.end(), [](BossMechanics::TargetEntry const& e)
        {
            return e.entry == kEntryJammalan || e.entry == kEntryOgom;
        }), d.targets.end());
        bool const ogomFirst = _pick == Pick::Ogom;
        d.targets.emplace_back(kEntryOgom, ogomFirst ? Tune::kKillFirst : Tune::kKillSecond, BossMechanics::Who::Dps);
        d.targets.emplace_back(kEntryJammalan, ogomFirst ? Tune::kKillSecond : Tune::kKillFirst,
            BossMechanics::Who::Dps);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The kill pick (tag 1475): the lead reads the humans' damage on both every second while both live
    // ----------------------------------------------------------------------------------------------------------------
    void UpdatePick()
    {
        if (!IsLead() || !PartnerAlive() || _fightMs < _pickCheckAt)
            return;
        _pickCheckAt = _fightMs + Tune::kPickCheckMs;
        JammalanOgomAI* other = PartnerAI();
        if (!other)
            return;
        uint64 const mine = HumanDamage();
        uint64 const theirs = other->HumanDamage();
        uint64 const onJammalan = _jammalan ? mine : theirs;
        uint64 const onOgom = _jammalan ? theirs : mine;
        Pick const next = NextPick(_pick, onJammalan, onOgom);
        if (next != _pick)
            SetPick(next, Acore::StringFormat("humans jammalan={} ogom={}", onJammalan, onOgom));
    }

    void SetPick(Pick pick, std::string const& why)
    {
        _pick = pick;
        ++_pickChanges;
        Mechanic::EditDescriptor(me, [this](BossMechanics::Descriptor& d) { WriteTargets(d); });
        Log("kill-pick", Acore::StringFormat("first={} tag={} {}", PickName(pick), uint32(TAG_KILL_ORDER), why));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The kits
    // ----------------------------------------------------------------------------------------------------------------
    void ArmKit()
    {
        Kit const kit = KitFor(_jammalan, _stage2, _heroic);
        _smite = { kit.smite, _fightMs + Tune::kSmiteFirstMs, Tune::kSmiteEveryMs };
        _nova = { kit.nova, _fightMs + Tune::kNovaFirstMs, Tune::kNovaEveryMs };
        _holyFire = { kit.holyFire, _fightMs + Tune::kHolyFireFirstMs, Tune::kHolyFireEveryMs };
        _bolt = { kit.bolt, _fightMs + Tune::kBoltFirstMs, Tune::kBoltEveryMs };
        _weakness = { kit.weakness, _fightMs + Tune::kWeaknessFirstMs, Tune::kWeaknessEveryMs };
        _cycle.clear();
        if (kit.jamCycle)
        {
            for (uint32 at : Tune::kJamNovaAtMs)
                _cycle.push_back({ JoCast::Nova, { true, _fightMs + at, Tune::kJamCycleMs } });
            _cycle.push_back({ JoCast::Sermon, { true, _fightMs + Tune::kSermonAtMs, Tune::kJamCycleMs } });
            _cycle.push_back({ JoCast::Scream, { true, _fightMs + Tune::kScreamAtMs, Tune::kJamCycleMs } });
            _cycle.push_back({ JoCast::Penance, { true, _fightMs + Tune::kPenanceAtMs, Tune::kJamCycleMs } });
        }
        if (kit.ogomCycle)
        {
            _cycle.push_back({ JoCast::HolyStrike, { true, _fightMs + Tune::kHolyStrikeAtMs, Tune::kOgomCycleMs } });
            _cycle.push_back({ JoCast::Consecration, { true, _fightMs + Tune::kConsecrationAtMs,
                Tune::kOgomCycleMs } });
            _cycle.push_back({ JoCast::Storm, { true, _fightMs + Tune::kStormAtMs, Tune::kOgomCycleMs } });
            // Hammers ride the Storm's hit (UpdateStorm), no clock of their own (ruling #11 A).
        }
    }

    static bool IsBarCast(JoCast cast)
    {
        return cast == JoCast::Smite || cast == JoCast::Bolt || cast == JoCast::Scream || cast == JoCast::Storm ||
            cast == JoCast::Penance;
    }

    // The casts with no bar (they never wait on one).
    void RunInstants()
    {
        if (Due(_nova))
            Fire(JoCast::Nova, "timer");
        if (Due(_holyFire))
            Fire(JoCast::HolyFire, "timer");
        if (Due(_weakness))
            Fire(JoCast::Weakness, "timer");
        for (CycleCast& c : _cycle)
            if (!IsBarCast(c.cast) && Due(c.clock))
                Fire(c.cast, "cycle");
    }

    // The bars, one at a time, the cycle's first (Penance, Scream, Storm), then Smite, then Shadow Bolt. A bar that
    // does not start tries again after the latch's retry.
    void RunBars()
    {
        for (CycleCast& c : _cycle)
        {
            if (!IsBarCast(c.cast) || !c.clock.on || _fightMs < c.clock.at)
                continue;
            if (StartBarCast(c.cast))
                c.clock.at += c.clock.every;
            else
                c.clock.at = _fightMs + DungeonKit::BarLatch::RetryMs(kScreamBar);
            return;
        }
        if (_smite.on && _fightMs >= _smite.at)
        {
            _smite.at = StartBarCast(JoCast::Smite) ? _smite.at + _smite.every
                : _fightMs + DungeonKit::BarLatch::RetryMs(kSmiteBar);
            return;
        }
        if (_bolt.on && _fightMs >= _bolt.at)
            _bolt.at = StartBarCast(JoCast::Bolt) ? _bolt.at + _bolt.every
                : _fightMs + DungeonKit::BarLatch::RetryMs(kBoltBar);
    }

    // Due now: the clock moves one period on.
    bool Due(Clock& clock)
    {
        if (!clock.on || _fightMs < clock.at)
            return false;
        clock.at += clock.every;
        if (clock.at <= _fightMs)       // a long stall (the devouring): no burst of catch-up casts
            clock.at = _fightMs + clock.every;
        return true;
    }

    void Fire(JoCast cast, char const* why)
    {
        switch (cast)
        {
            case JoCast::Nova: HolyNova(why); break;
            case JoCast::HolyFire: HolyFire(why); break;
            case JoCast::Weakness: Weakness(why); break;
            case JoCast::Sermon: Sermon(why); break;
            case JoCast::HolyStrike: HolyStrike(why); break;
            case JoCast::Consecration: Consecration(why); break;
            case JoCast::Hammers: Hammers(why); break;
            case JoCast::Smite:
            case JoCast::Bolt:
            case JoCast::Scream:
            case JoCast::Penance:
            case JoCast::Storm:
                StartBarCast(cast);
                break;
        }
    }

    bool StartBarCast(JoCast cast)
    {
        switch (cast)
        {
            case JoCast::Smite: return StartSmite();
            case JoCast::Bolt: return StartBolt();
            case JoCast::Scream: return StartScream();
            case JoCast::Penance: return StartPenance();
            case JoCast::Storm: return StartStorm();
            default: return false;
        }
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Stage 1: Smite, Holy Nova, Holy Fire (Jammal'an); Shadow Bolt, Agonizing Weakness (Ogom)
    // ----------------------------------------------------------------------------------------------------------------
    bool StartSmite()
    {
        Unit* victim = me->GetVictim();
        return victim && _bars.Start(me, victim, kSmiteBar) == DungeonKit::BarStart::Started;
    }

    bool StartBolt()
    {
        Player* target = RandomPlayer(me);
        return target && _bars.Start(me, target, kBoltBar) == DungeonKit::BarStart::Started;
    }

    void OnBarEnded(DungeonKit::BarResult const& r)
    {
        Unit* target = r.target ? ObjectAccessor::GetUnit(*me, ObjectGuid(r.target)) : nullptr;
        switch (r.spell)
        {
            case SPELL_SMITE_BAR:
                if (r.CountsAsKick())
                {
                    ++_smitesKicked;
                    Log("smite-kicked", "");
                }
                else if (r.Landed() && target && target->IsAlive())
                {
                    ++_smites;
                    HitOne(target, Tune::kSmitePct(_heroic), SPELL_SCHOOL_HOLY, SPELL_SMITE_HIT, TAG_SMITE);
                    Log("smite", Acore::StringFormat("target={} tag={}", target->GetName(), uint32(TAG_SMITE)));
                }
                break;
            case SPELL_BOLT_BAR:
                if (r.CountsAsKick())
                {
                    ++_boltsKicked;
                    Log("bolt-kicked", "");
                }
                else if (r.Landed() && target && target->IsAlive())
                {
                    ++_bolts;
                    HitOne(target, Tune::kBoltPct, SPELL_SCHOOL_SHADOW, SPELL_BOLT_HIT, TAG_SCRIPTED);
                }
                break;
            case SPELL_SCREAM_BAR:
                if (r.Landed())
                {
                    me->CastSpell(me, SPELL_SCREAM_RING, true);
                    Log("scream", Acore::StringFormat("tag={}", uint32(TAG_SCREAM)));
                }
                else
                {
                    CancelTracked(_screamRun);      // the bar died: no fear
                    Log("scream-lost", "");
                }
                break;
            case SPELL_STORM_BAR:
                if (r.Landed())
                    StormLands();
                else
                    Log("storm-lost", "");
                break;
            default:
                break;      // the devouring ends on its own timer
        }
    }

    // A single registry hit on `target` (the tank row on the tank), scaled by Devoured.
    void HitOne(Unit* target, float pct, uint8 school, uint32 spellId, uint32 tag)
    {
        DungeonKit::RegistryHitSpec spec;
        spec.pct = DevouredPct(pct, _devoured);
        spec.tankPct = spec.pct;
        spec.school = school;
        spec.spellId = spellId;
        spec.weakened = false;
        spec.tag = tag;
        Track(DungeonKit::RegistryHit(Owner(), GuidSet{ target->GetGUID() }, spec));
    }

    void HitEveryone(float pct, uint8 school, uint32 spellId, uint32 tag, std::function<void(Unit*)> onHit = {})
    {
        DungeonKit::RegistryHitSpec spec;
        spec.pct = DevouredPct(pct, _devoured);
        spec.tankPct = spec.pct;
        spec.school = school;
        spec.spellId = spellId;
        spec.weakened = false;
        spec.tag = tag;
        spec.onHit = std::move(onHit);
        Track(DungeonKit::RegistryHit(Owner(), FightGuids(), spec));
    }

    // Holy Nova: a 6 yd circle under a random player (the tank included), 2 s, Weakened; then 12 s of bursts.
    void HolyNova(char const* why)
    {
        Player* target = RandomPlayer(me);
        if (!target)
            return;
        Position const spot = target->GetPosition();
        DungeonKit::ImpactSpec impact;
        impact.shape = BossMechanics::Shapes::Circle(BossMechanics::Anchor(spot), Tune::kNovaRadiusYd);
        impact.warn = Ms(Tune::kNovaWarnMs);
        impact.pct = DevouredPct(Tune::kNovaPct(_heroic), _devoured);
        impact.tankPct = impact.pct;
        impact.school = SPELL_SCHOOL_HOLY;
        impact.spellId = SPELL_NOVA_HIT;
        impact.weakened = true;
        impact.tag = TAG_HOLY_NOVA;
        DungeonKit::LingerSpec linger;
        linger.duration = Ms(Tune::kNovaLingerMs);
        linger.tick = Ms(Tune::kNovaTickMs);
        linger.pct = DevouredPct(Tune::kNovaBurstPct, _devoured);
        linger.school = SPELL_SCHOOL_HOLY;
        linger.spellId = SPELL_NOVA_BURST;
        linger.slow = true;
        linger.tag = TAG_HOLY_NOVA;
        linger.bounds = _bounds;
        BossMechanics::MechanicRef ref = DungeonKit::ImpactThenLinger(Owner(), impact, linger);
        if (ref.IsValid())
            ref.Within(_bounds);
        Track(ref.Handle());
        me->CastSpell(spot.GetPositionX(), spot.GetPositionY(), spot.GetPositionZ(), SPELL_NOVA_ZONE, true);
        ++_novas;
        Log("holy-nova", Acore::StringFormat("why={} target={} tag={}", why, target->GetName(),
            uint32(TAG_HOLY_NOVA)));
    }

    // Holy Fire: two random players (the tank included) / heroic everyone.
    void HolyFire(char const* why)
    {
        std::vector<Player*> targets = _heroic ? FightPlayers() : Picks(Tune::kHolyFireTargets);
        for (Player* p : targets)
            CastDot(p, SPELL_HOLY_FIRE);
        ++_fires;
        Log("holy-fire", Acore::StringFormat("why={} targets={} tag={}", why, targets.size(), uint32(TAG_DISPELS)));
    }

    // Agonizing Weakness: a random player.
    void Weakness(char const* why)
    {
        Player* target = RandomPlayer(me);
        if (!target)
            return;
        CastDot(target, SPELL_WEAKNESS);
        ++_weaknesses;
        Log("weakness", Acore::StringFormat("why={} target={}", why, target->GetName()));
    }

    // A DoT of this fight on `target`, its ticks grown by Devoured (the refflat periodic ignores caster modifiers).
    void CastDot(Unit* target, uint32 spellId)
    {
        if (!target || !target->IsAlive())
            return;
        me->CastSpell(target, spellId, true);
        if (!_devoured)
            return;
        if (Aura* aura = target->GetAura(spellId, me->GetGUID()))
            for (uint8 i = 0; i < MAX_SPELL_EFFECTS; ++i)
                if (AuraEffect* effect = aura->GetEffect(i))
                    if (effect->GetAuraType() == SPELL_AURA_PERIODIC_DAMAGE)
                        effect->ChangeAmount(DevouredAmount(effect->GetAmount(), _devoured));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Stage 2, Jammal'an: Holy Nova (above), Shadow Sermon: Pain, Psychic Scream, Mass Penance
    // ----------------------------------------------------------------------------------------------------------------
    void Sermon(char const* why)
    {
        std::vector<Player*> targets = _heroic ? FightPlayers() : Picks(Tune::kSermonTargets);
        uint32 const spellId = _heroic ? uint32(SPELL_SERMON_H) : uint32(SPELL_SERMON);
        for (Player* p : targets)
            CastDot(p, spellId);
        ++_sermons;
        Log("sermon", Acore::StringFormat("why={} targets={} tag={}", why, targets.size(), uint32(TAG_DISPELS)));
    }

    // Psychic Scream: a 2.5 s bar; at its end everyone but the tank still within 15 yd of him is feared 2 s.
    bool StartScream()
    {
        GuidSet out;
        Unit const* tank = me->GetVictim();
        for (Player* p : FightPlayers())
            if (p != tank)
                out.insert(p->GetGUID());
        if (!out.empty())
        {
            BossMechanics::MechanicRef ref = Mechanic::RunOut(Owner(), nullptr, Tune::kScreamRadiusYd,
                Ms(Tune::kScreamCastMs));
            ref.Targets(out).From(BossMechanics::MeasuredFrom::Owner).Rider(SPELL_SCREAM_FEAR).Within(_bounds)
                .Tag(TAG_SCREAM);
            _screamRun = { Owner()->GetGUID(), ref.Handle() };
            Track(ref.Handle());
        }
        if (_bars.Start(me, nullptr, kScreamBar) != DungeonKit::BarStart::Started)
        {
            CancelTracked(_screamRun);
            return false;
        }
        ++_screams;
        return true;
    }

    // Mass Penance: a 3 s channel, a pulse on everyone each second (the third with the channel's end).
    bool StartPenance()
    {
        if (me->CastSpell(me, SPELL_PENANCE, kChannelCastFlags) != SPELL_CAST_OK)
            return false;
        Talk(EMOTE_PENANCE);
        _penanceActive = true;
        _penancePulse = 0;
        _penanceNextMs = _fightMs + Tune::kPenancePulseMs;
        ++_penances;
        Log("penance", "");
        return true;
    }

    void UpdatePenance()
    {
        if (!_penanceActive || _fightMs < _penanceNextMs)
            return;
        bool const last = _penancePulse + 1 >= Tune::kPenancePulses;
        if (!Channeling(me, SPELL_PENANCE) && !last)
        {
            EndPenance("stopped");
            return;
        }
        ++_penancePulse;
        ++_penancePulsesDone;
        for (Player* p : FightPlayers())
            me->CastSpell(p, SPELL_PENANCE_BOLT, true);
        HitEveryone(Tune::kPenancePct(_heroic), SPELL_SCHOOL_HOLY, SPELL_PENANCE_HIT, TAG_SCRIPTED,
            [hits = _penanceHits](Unit* /*hit*/) { ++*hits; });
        if (last)
            EndPenance("");
        else
            _penanceNextMs += Tune::kPenancePulseMs;
    }

    void EndPenance(char const* why)
    {
        if (!_penanceActive)
            return;
        _penanceActive = false;
        if (why && *why)
            Log("penance-end", Acore::StringFormat("why={} pulses={}", why, _penancePulse));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Stage 2, Ogom: Holy Strike, Consecration, Divine Storm, Hammers of Justice
    // ----------------------------------------------------------------------------------------------------------------
    void HolyStrike(char const* why)
    {
        Unit* victim = me->GetVictim();
        if (!victim)
            return;
        me->CastSpell(victim, SPELL_HOLY_STRIKE, true);
        ++_strikes;
        Log("holy-strike", Acore::StringFormat("why={} target={}", why, victim->GetName()));
    }

    // Consecration: 10 yd under him for 60 s (the tank's drag-out); the tank row on the tank.
    void Consecration(char const* why)
    {
        Position const spot = me->GetPosition();
        BossMechanics::MechanicRef ref = Mechanic::Circle(Owner(), BossMechanics::Anchor(spot),
            Tune::kConsecrationRadiusYd, Ms(Tune::kConsecrationWarnMs));
        ref.Damage(DevouredPct(Tune::kConsecrationPct(_heroic), _devoured))
            .TankDamage(DevouredPct(Tune::kConsecrationTankPct(_heroic), _devoured))
            .School(SPELL_SCHOOL_HOLY).Spell(SPELL_CONSECRATION_HIT)
            .Persistent(Ms(Tune::kConsecrationMs), Ms(Tune::kConsecrationTickMs))
            .Rider(DungeonKit::SPELL_KIT_STANDING_IN_IT).Crossable().Within(_bounds).Tag(TAG_CONSECRATION);
        Track(ref.Handle());
        me->CastSpell(spot.GetPositionX(), spot.GetPositionY(), spot.GetPositionZ(), SPELL_CONSECRATION_ZONE, true);
        ++_consecrations;
        Log("consecration", Acore::StringFormat("why={} tag={}", why, uint32(TAG_CONSECRATION)));
    }

    // Divine Storm: a 2 s bar and the emote; at its end everyone is pulled onto a ring round him, then hit.
    bool StartStorm()
    {
        if (_bars.Start(me, nullptr, kStormBar) != DungeonKit::BarStart::Started)
            return false;
        Talk(EMOTE_STORM);
        ++_storms;
        return true;
    }

    void StormLands()
    {
        std::vector<Player*> const players = FightPlayers();
        uint32 const n = uint32(players.size());
        uint32 onBoss = 0;
        for (uint32 i = 0; i < n; ++i)
        {
            // GA-m8: the ring point when the lair holds it, else his own spot (never off the floor or into a wall).
            auto const [at, z] = StormLanding(_room, DungeonKit::PlaneOf(me), me->GetPositionZ(), StormBearing(i, n));
            if (at.x == me->GetPositionX() && at.y == me->GetPositionY())
                ++onBoss;
            GripTo(players[i], Position(at.x, at.y, z), Tune::kStormFlightMs);
        }
        me->CastSpell(me, SPELL_STORM_LOOK, true);
        _stormHitAt = _fightMs + Tune::kStormHitDelayMs;
        Log("divine-storm", Acore::StringFormat("pulled={} on-boss={} tag={}", n, onBoss, uint32(TAG_STORM)));
    }

    void UpdateStorm()
    {
        if (!_stormHitAt || _fightMs < *_stormHitAt)
            return;
        _stormHitAt.reset();
        HitEveryone(Tune::kStormPct(_heroic), SPELL_SCHOOL_HOLY, SPELL_STORM_HIT, TAG_STORM);
        Hammers("storm");       // ruling #11 A: where the Storm dropped them
    }

    // Hammers of Justice: two random players, the tank included, stunned 2 s (Magic).
    void Hammers(char const* why)
    {
        std::vector<Player*> const targets = Picks(Tune::kHammerTargets);
        for (Player* p : targets)
            me->CastSpell(p, SPELL_HAMMER, true);
        ++_hammers;
        Log("hammers", Acore::StringFormat("why={} targets={} tag={}", why, targets.size(), uint32(TAG_DISPELS)));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The devouring and Devoured
    // ----------------------------------------------------------------------------------------------------------------
    void EndDevour()
    {
        _devouring = false;
        if (_bars.Armed())
            _bars.Cancel(me);
        _stage2 = true;
        DungeonKit::Flex::SetHealth(me, DungeonKit::NormalBossHealth(Tune::kSurvivorHealth(_heroic), _heroic), true);
        me->CastSpell(me, _jammalan ? uint32(SPELL_SHADOWFORM) : uint32(SPELL_OGOM_LIGHT), true);
        ArmKit();
        Log("stage-2", Acore::StringFormat("health={}", me->GetMaxHealth()));
    }

    void AddDevoured(std::string const& who)
    {
        uint32 const next = DevouredStacksAfter(_devoured);
        if (next == _devoured)
        {
            if (!_ceilingLogged)
            {
                _ceilingLogged = true;
                Log("devoured-ceiling", Acore::StringFormat("stacks={} (RB-121)", _devoured));
            }
            return;
        }
        _devoured = next;
        me->CastSpell(me, SPELL_DEVOURED, true);
        me->ModifyHealth(int32(me->CountPctFromMaxHealth(int32(Tune::kDevouredHealPct))));
        Log("devoured", Acore::StringFormat("player={} stacks={} tag={}", who, _devoured, uint32(TAG_DEVOURED)));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Helpers
    // ----------------------------------------------------------------------------------------------------------------
    std::vector<Player*> FightPlayers() const
    {
        std::vector<Player*> out;
        for (ThreatReference const* ref : me->GetThreatMgr().GetUnsortedThreatList())
        {
            Unit* unit = ref->GetVictim();
            Player* player = unit ? unit->ToPlayer() : nullptr;
            if (CountsAsPlayer(player) && player->IsInMap(me))
                out.push_back(player);
        }
        return out;
    }

    GuidSet FightGuids() const
    {
        GuidSet out;
        for (Player* p : FightPlayers())
            out.insert(p->GetGUID());
        return out;
    }

    // `n` different random players, the tank included (rule 16).
    std::vector<Player*> Picks(uint32 n)
    {
        return DungeonKit::PickPlayers(me, RandomPlayerRule(), n);
    }

    struct Tracked
    {
        ObjectGuid owner;
        MechanicHandle handle;
    };

    void Track(MechanicHandle handle)
    {
        if (handle)
            _live.push_back({ Owner()->GetGUID(), handle });
    }

    void CancelTracked(Tracked& t)
    {
        if (!t.handle)
            return;
        if (Unit* owner = ObjectAccessor::GetUnit(*me, t.owner))
            Mechanic::Cancel(owner, t.handle);
        t = {};
    }

    // GA-m7 (RB-1, rule 6): an evade or a reset takes his auras off the players (by his guid) and his ground looks
    // (the Consecrations and the Nova's, dynamic objects a caster keeps until death).
    void ClearPlayerAuras()
    {
        if (!me->IsInWorld())
            return;
        static constexpr uint32 kPlayerAuras[] = { SPELL_HOLY_FIRE, SPELL_SERMON, SPELL_SERMON_H, SPELL_WEAKNESS,
            SPELL_HOLY_STRIKE, SPELL_HAMMER, SPELL_SCREAM_FEAR };
        for (MapReference const& ref : me->GetMap()->GetPlayers())
            if (Player* p = ref.GetSource())
                for (uint32 spell : kPlayerAuras)
                    p->RemoveAurasDueToSpell(spell, me->GetGUID());
        me->RemoveAllDynObjects();
    }

    // A wipe brings a dead partner back (its corpse respawns; one already removed is forced). Never after DONE.
    void RespawnPartnerIfDead()
    {
        Map* map = me->GetMap();
        if (!map || !instance || instance->GetBossState(SLOT_JAMMALAN) == DONE)
            return;
        uint32 const spawnId = _jammalan ? kSpawnOgom : kSpawnJammalan;
        bool found = false;
        auto const range = map->GetCreatureBySpawnIdStore().equal_range(spawnId);
        for (auto it = range.first; it != range.second; ++it)
        {
            found = true;
            if (it->second && !it->second->IsAlive())
            {
                it->second->Respawn(true);
                DungeonKit::LogMechanic(kLogDungeon, kKey, "partner-respawn", Acore::StringFormat("spawn={}",
                    spawnId));
            }
        }
        if (!found && map->GetCreatureRespawnTime(spawnId))
            map->ForceCreatureRespawn(spawnId);
    }

    // After a stage 2 pull the survivor goes back to his own health.
    void RestoreHealth()
    {
        me->RemoveAurasDueToSpell(SPELL_SHADOWFORM);
        me->RemoveAurasDueToSpell(SPELL_OGOM_LIGHT);
        me->RemoveAurasDueToSpell(SPELL_DEVOURED);
        if (_stage2 && _baseHealth && me->IsAlive())
            DungeonKit::Flex::SetHealth(me, _baseHealth, true);
        _stage2 = false;
    }

    void LogSummaryOnce(char const* end)
    {
        if (_summaryLogged || _fightMs == 0)
            return;
        _summaryLogged = true;
        LogSummary(me, kKey, Acore::StringFormat("boss={} end={} t={} stage={} smites={} smites-kicked={} novas={} "
            "holy-fire={} bolts={} bolts-kicked={} weakness={} sermons={} screams={} penances={} "
            "penance-pulses={} penance-hits={} holy-strikes={} consecrations={} storms={} hammers={} devoured={} "
            "pick={} pick-changes={}", Name(), end, _fightMs / 1000, _stage2 ? 2 : 1, _smites, _smitesKicked, _novas,
            _fires, _bolts, _boltsKicked, _weaknesses, _sermons, _screams, _penances, _penancePulsesDone,
            *_penanceHits, _strikes, _consecrations, _storms, _hammers, _devoured, PickName(_pick), _pickChanges));
    }

    // RB-1: every aura, shape, latch and clock of a pull, in one place (reset, evade, death, a new pull).
    void Cleanup()
    {
        if (me->IsAlive())
            _bars.Cancel(me);
        _bars.Reset();
        for (Tracked& t : _live)
            CancelTracked(t);
        _live.clear();
        _screamRun = {};
        _penanceActive = false;
        _penancePulse = 0;
        _penanceNextMs = 0;
        _stormHitAt.reset();
        _devouring = false;
        _devourEndMs = 0;
        _devoured = 0;
        _ceilingLogged = false;
        _lowYelled = false;
        _lastKillYellMs = 0;
        _pick = Pick::Ogom;
        _pickCheckAt = 0;
        _pickChanges = 0;
        _humanHits.Clear();
        _smite = _nova = _holyFire = _bolt = _weakness = {};
        _cycle.clear();
        _smites = _smitesKicked = _novas = _fires = _bolts = _boltsKicked = _weaknesses = 0;
        _sermons = _screams = _penances = _penancePulsesDone = _strikes = _consecrations = _storms = _hammers = 0;
        _penanceHits = std::make_shared<uint32>(0);
        _arena.Reset();
    }

    struct CycleCast
    {
        JoCast cast;
        Clock clock;
    };

    bool const _jammalan;
    DungeonKit::ArenaGuard _arena;
    Arena const _room;                                  // the lair (S0's LairArena): the Storm's landings
    BossMechanics::SpotBounds const _bounds;            // the bots' hard bounds, the same boxes (rule 12)
    DungeonKit::BarLatch _bars{ kLogDungeon, kKey };
    DungeonKit::DamageLedger _humanHits{ Milliseconds(Tune::kPickWindowMs) };
    std::vector<Tracked> _live;
    Tracked _screamRun;
    uint64 _fightMs = 0;                    // ms since the pull: every timer of the fight
    bool _heroic = false;
    bool _stage2 = false;
    bool _devouring = false;
    uint64 _devourEndMs = 0;
    uint32 _baseHealth = 0;
    bool _evadingPartner = false;
    bool _summaryLogged = false;

    Clock _smite;
    Clock _nova;
    Clock _holyFire;
    Clock _bolt;
    Clock _weakness;
    std::vector<CycleCast> _cycle;

    bool _penanceActive = false;
    uint32 _penancePulse = 0;
    uint64 _penanceNextMs = 0;
    std::optional<uint64> _stormHitAt;

    uint32 _devoured = 0;
    bool _ceilingLogged = false;
    bool _lowYelled = false;
    uint64 _lastKillYellMs = 0;

    Pick _pick = Pick::Ogom;
    uint64 _pickCheckAt = 0;
    uint32 _pickChanges = 0;

    uint32 _smites = 0;
    uint32 _smitesKicked = 0;
    uint32 _novas = 0;
    uint32 _fires = 0;
    uint32 _bolts = 0;
    uint32 _boltsKicked = 0;
    uint32 _weaknesses = 0;
    uint32 _sermons = 0;
    uint32 _screams = 0;
    uint32 _penances = 0;
    uint32 _penancePulsesDone = 0;
    std::shared_ptr<uint32> _penanceHits = std::make_shared<uint32>(0);    // players hit; a resolve may outlive this
    uint32 _strikes = 0;
    uint32 _consecrations = 0;
    uint32 _storms = 0;
    uint32 _hammers = 0;
};

struct boss_jammalan_rework : public JammalanOgomAI
{
    explicit boss_jammalan_rework(Creature* creature) : JammalanOgomAI(creature, true) { }

    void UpdateAI(uint32 diff) override
    {
        SunkenTempleRework::NoAssist(me);   // rule 29 (tests/sunk_test.cpp checks every boss struct)
        JammalanOgomAI::UpdateAI(diff);
    }
};

struct boss_ogom_rework : public JammalanOgomAI
{
    explicit boss_ogom_rework(Creature* creature) : JammalanOgomAI(creature, false) { }

    void UpdateAI(uint32 diff) override
    {
        SunkenTempleRework::NoAssist(me);   // rule 29 (tests/sunk_test.cpp checks every boss struct)
        JammalanOgomAI::UpdateAI(diff);
    }
};

// ---------------------------------------------------------------------------------------------------------------------
// `.dbtest sunk jammalan <subcommand>`
// ---------------------------------------------------------------------------------------------------------------------

namespace
{
    JammalanOgomAI* BossAIOf(ChatHandler* handler, uint32 entry)
    {
        Creature* boss = SunkenTempleTest::FindBoss(handler, entry);
        if (!boss)
            return nullptr;
        auto* ai = boss->IsAIEnabled ? dynamic_cast<JammalanOgomAI*>(boss->AI()) : nullptr;
        if (!ai)
            handler->PSendSysMessage("{} is not running its rework script.", boss->GetName());
        return ai;
    }

    bool Report(ChatHandler* handler, JammalanOgomAI* ai, std::string const& error, char const* what)
    {
        if (!ai)
            return false;
        if (!error.empty())
        {
            handler->SendSysMessage(error);
            return false;
        }
        handler->PSendSysMessage("{} fired. {}", what, ai->TestState());
        return true;
    }

    bool Fire(ChatHandler* handler, uint32 entry, JoCast cast, char const* what)
    {
        JammalanOgomAI* ai = BossAIOf(handler, entry);
        return Report(handler, ai, ai ? ai->TestFire(cast) : "", what);
    }

    bool HandleInfo(ChatHandler* handler)
    {
        bool const jammalan = SunkenTempleTest::ShowBossInfo(handler, kEntryJammalan, SLOT_JAMMALAN);
        bool const ogom = SunkenTempleTest::ShowBossInfo(handler, kEntryOgom, SLOT_JAMMALAN);
        return jammalan || ogom;
    }

    bool HandleState(ChatHandler* handler)
    {
        bool any = false;
        for (uint32 entry : { kEntryJammalan, kEntryOgom })
            if (JammalanOgomAI* ai = BossAIOf(handler, entry))
            {
                handler->SendSysMessage(ai->TestState());
                any = true;
            }
        return any;
    }

    bool HandleSmite(ChatHandler* handler) { return Fire(handler, kEntryJammalan, JoCast::Smite, "smite"); }
    bool HandleNova(ChatHandler* handler) { return Fire(handler, kEntryJammalan, JoCast::Nova, "holy nova"); }
    bool HandleFire(ChatHandler* handler) { return Fire(handler, kEntryJammalan, JoCast::HolyFire, "holy fire"); }
    bool HandleSermon(ChatHandler* handler) { return Fire(handler, kEntryJammalan, JoCast::Sermon, "sermon"); }
    bool HandleScream(ChatHandler* handler) { return Fire(handler, kEntryJammalan, JoCast::Scream, "scream"); }
    bool HandlePenance(ChatHandler* handler) { return Fire(handler, kEntryJammalan, JoCast::Penance, "penance"); }
    bool HandleBolt(ChatHandler* handler) { return Fire(handler, kEntryOgom, JoCast::Bolt, "shadow bolt"); }
    bool HandleWeakness(ChatHandler* handler) { return Fire(handler, kEntryOgom, JoCast::Weakness, "weakness"); }
    bool HandleStrike(ChatHandler* handler) { return Fire(handler, kEntryOgom, JoCast::HolyStrike, "holy strike"); }
    bool HandleConsecration(ChatHandler* handler)
    {
        return Fire(handler, kEntryOgom, JoCast::Consecration, "consecration");
    }
    bool HandleStorm(ChatHandler* handler) { return Fire(handler, kEntryOgom, JoCast::Storm, "divine storm"); }
    bool HandleHammers(ChatHandler* handler) { return Fire(handler, kEntryOgom, JoCast::Hammers, "hammers"); }

    // `killogom` / `killjammalan`: the named one dies (the other devours).
    bool HandleKillOgom(ChatHandler* handler)
    {
        JammalanOgomAI* ai = BossAIOf(handler, kEntryJammalan);
        return Report(handler, ai, ai ? ai->TestKillPartner() : "", "kill ogom");
    }

    bool HandleKillJammalan(ChatHandler* handler)
    {
        JammalanOgomAI* ai = BossAIOf(handler, kEntryOgom);
        return Report(handler, ai, ai ? ai->TestKillPartner() : "", "kill jammalan");
    }

    // `devoured`: a heroic Devoured stack on the living survivor.
    bool HandleDevoured(ChatHandler* handler)
    {
        for (uint32 entry : { kEntryJammalan, kEntryOgom })
        {
            Creature* boss = SunkenTempleTest::FindBoss(handler, entry);
            if (!boss || !boss->IsAlive())
                continue;
            JammalanOgomAI* ai = BossAIOf(handler, entry);
            return Report(handler, ai, ai ? ai->TestDevoured() : "", "devoured");
        }
        return false;
    }

    // `pick`: flip the kill pick (the lead's descriptor).
    bool HandlePick(ChatHandler* handler)
    {
        JammalanOgomAI* ai = BossAIOf(handler, kEntryJammalan);
        return Report(handler, ai, ai ? ai->TestPick() : "", "pick");
    }

    ChatCommandTable const& TestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info", HandleInfo, SEC_GAMEMASTER, Console::No },
            { "state", HandleState, SEC_GAMEMASTER, Console::No },
            { "smite", HandleSmite, SEC_GAMEMASTER, Console::No },
            { "nova", HandleNova, SEC_GAMEMASTER, Console::No },
            { "holyfire", HandleFire, SEC_GAMEMASTER, Console::No },
            { "sermon", HandleSermon, SEC_GAMEMASTER, Console::No },
            { "scream", HandleScream, SEC_GAMEMASTER, Console::No },
            { "penance", HandlePenance, SEC_GAMEMASTER, Console::No },
            { "bolt", HandleBolt, SEC_GAMEMASTER, Console::No },
            { "weakness", HandleWeakness, SEC_GAMEMASTER, Console::No },
            { "strike", HandleStrike, SEC_GAMEMASTER, Console::No },
            { "consecration", HandleConsecration, SEC_GAMEMASTER, Console::No },
            { "storm", HandleStorm, SEC_GAMEMASTER, Console::No },
            { "hammers", HandleHammers, SEC_GAMEMASTER, Console::No },
            { "killogom", HandleKillOgom, SEC_GAMEMASTER, Console::No },
            { "killjammalan", HandleKillJammalan, SEC_GAMEMASTER, Console::No },
            { "devoured", HandleDevoured, SEC_GAMEMASTER, Console::No },
            { "pick", HandlePick, SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_boss_jammalan_ogom_rework()
{
    RegisterDungeonReworkCreatureAI(boss_jammalan_rework, SunkenTempleRework::kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(boss_ogom_rework, SunkenTempleRework::kInstanceScriptName);
    SunkenTempleTest::RegisterBoss(kKey, TestCommands());
}
