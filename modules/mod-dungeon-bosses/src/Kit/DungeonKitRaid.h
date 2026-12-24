/*
 * mod-dungeon-bosses, the shared dungeon kit (Zul'Gurub WP KT-R, HANDOFF section 3.2.1): the instanced raid boss
 * frame. A RaidBossAI is a BossAI (instance boss state, summons, boundaries) registered through
 * RegisterDungeonReworkCreatureAI, carrying what the T1 world bosses' OpenWorldBossAI proved (LS Z8, Z81): final engine
 * hooks in one order, the boss's own hooks, the raid count, health per player, the test knobs, the pull, cycle and
 * kill lines and the raid loot. The pure rules are DungeonKitRaidLogic.h; the helpers a raid boss also uses are
 * DungeonKitSpirit.h (spirit form), DungeonKitRaidUnits.h (moving vehicle, seen only near, power-bar meter) and
 * DungeonKitLoot.h (AddLoot, LootChest).
 *
 * Per fight (section 7 #6 A, #1 B, #11 A; section 3.5 rules 1, 4, 11, 12, 32, 39, 40):
 *   count     RaidCount::ReadMap at the pull: non-GM players on the instance map, alive or dead, bots in; held for the
 *             fight (no growth: a raid instance refuses entry during an encounter). A `.dbtest <x> count <n>` override
 *             replaces the read for one pull.
 *   health    HealthPerPlayer() x Clamp(held) (10..40), percent kept, at the pull; times the test scale
 *   targets   Targets(k) = max(1, round(Clamp(held) / k)), re-read per cast
 *   loot      LootCount() = max(1, floor(held / 5)), the held count UNclamped (everyone in the instance is bound to the
 *             kill, so everyone counts); loot rights stay stock (the corpse's group loot, the chest's recipient group)
 *   bits      the hard mode loot bit at the pull when heroic and IsHardModePull() (never in JustDied)
 *   end       OnFightEnd (the boss's own undo) -> the fight's auras stripped from every player on the map -> summons
 *             despawned -> the live-fight record closed -> BM's encounter ended at its next tick (DeferEndEncounter, so
 *             OnKill can still read the ledger) -> count, knobs and latches cleared. One order for reset, evade, wipe,
 *             GM and kill (RB-1).
 *
 * Lines (module.dungeonbosses, "<dungeon> <boss> <mechanic> <detail>"):
 *   pull      "pull count=<held> read=<map read> health=<max> heroic=<0|1> hardmode=<0|1> aspects=<n|-> scale=<pct>
 *             test=<0|1> loot=<n>[ <PullDetail()>]"
 *   evade     "evade reason=<wipe|evade|gm|reset> time=<s> count=<held> hp=<pct>"
 *   kill      "kill time=<s> count=<held> loot=<LootCount()> added=<items added in OnKill> chests=<n>[ <KillDetail()>]"
 *   cycle     LogCycle(mech, detail): "<mech> <detail> hp=<pct>" (LS Z62: raid DPS from the log)
 *
 * A win without a death (Molten Core KT-MC, F5: Majordomo submits). Win() ends the running fight as a kill while the
 * boss lives, in the death path's order: OnKill (LootChest, never AddLoot: there is no corpse), FrameKilled, the kill
 * line (with "win=1"), the frame's end (FightEnd::Kill: OnFightEnd, auras, summons, the live record, BM's encounter at
 * its next tick), combat off, the slot DONE and saved, OnWon. From then on the AI is out of the frame for good: it
 * never engages, evades home or resets its slot again (a stock Reset would set a DONE slot back to NOT_STARTED), and
 * UpdateAI only runs UpdateIdle. What he does next (a faction, a gossip, a walk) is OnWon's.
 *
 * Frame hooks (Frame*, KT-MC): for a dungeon's own frame between this class and its bosses (McRaidBossAI); a boss file
 * never overrides them. They do nothing here.
 *
 * A boss file (the whole contract):
 *
 *     struct boss_jeklik_rework : public DungeonKit::RaidBossAI
 *     {
 *         explicit boss_jeklik_rework(Creature* c) : RaidBossAI(c, DATA_JEKLIK, JeklikSpec()) { }
 *         bool IsHardModePull() const override { return instance && instance->GetData(DATA_OFFERING_JEKLIK); }
 *         uint32 HealthPerPlayer() const override { return HardMode() ? kHmHealth : RaidBossAI::HealthPerPlayer(); }
 *         void OnPull(Unit* who) override { ... }                        // timers, BM BeginEncounter, descriptor
 *         void OnBeat() override { ... }                                 // the 1 s beat
 *         void UpdateFight(uint32 diff) override { ...; DoMeleeAttackIfReady(); }
 *         void OnFightEnd(DungeonKit::Raid::FightEnd why) override { ... }   // undo this boss's own state (RB-1)
 *         void OnKill(Unit* killer) override { AddLoot(kListRef); }     // the allowed loot add (rule 1)
 *     };
 *     void AddSC_boss_jeklik_rework() { RegisterDungeonReworkCreatureAI(boss_jeklik_rework, kInstanceScriptName); }
 *
 * Test knobs (`.dbtest <x> health <pct>` / `count <n>`, S0's shell; RaidTest below): armed per instance, taken by the
 * next pull of any raid boss in it and logged on its pull line, cleared when that fight ends; refused while a fight
 * runs; lapsing after 10 min unused (LS Z1: never a real raid's pull); never stored in a template row. Adds follow
 * the scale: ApplyAddHealth (the boss's own) or RaidTest::AddHealthFor (an add another AI owns).
 *
 * Threads: each instance map updates on its own thread; the live-fight book and the knobs are behind one mutex.
 */

#ifndef MOD_DUNGEON_BOSSES_KIT_DUNGEON_KIT_RAID_H
#define MOD_DUNGEON_BOSSES_KIT_DUNGEON_KIT_RAID_H

#include "Define.h"
#include "DungeonKitLoot.h"
#include "DungeonKitRaidCount.h"
#include "DungeonKitRaidLogic.h"
#include "ScriptedCreature.h"
#include <optional>
#include <string>
#include <vector>

class Creature;
class Map;
class Player;
class Unit;

namespace DungeonKit
{
    // What a boss hands the frame.
    struct RaidBossSpec
    {
        char const* dungeon = "zg";             // the lines' dungeon key (LogMechanic)
        char const* key = "";                   // the boss key ("jeklik")
        uint32 healthPerPlayer = 0;             // normal; 0: health untouched (the template's)
        uint32 heroicHealthPerPlayer = 0;       // heroic; 0: as normal
        std::vector<uint32> fightAuras;         // stripped from every player on the map when the fight ends
        bool hardModeLoot = true;               // the hard mode loot bit at the pull of a hard mode fight (rule 32)
    };

    class RaidBossAI : public BossAI
    {
    public:
        static constexpr uint32 kBeatMs = 1000;

        RaidBossAI(Creature* creature, uint32 bossId, RaidBossSpec spec);
        ~RaidBossAI() override;

        // ---- engine hooks: final, the frame's order. A boss uses the hooks below. ----
        void Reset() final;                                     // ends an open fight (reset), BossAI reset, OnReset
        void JustEngagedWith(Unit* who) final;                  // BossAI engage (IN_PROGRESS, zone), StartFight, OnPull
        void EnterEvadeMode(EvadeReason why = EVADE_REASON_OTHER) final;   // evade line, EndFight, BossAI evade
        void JustDied(Unit* killer) final;                      // OnKill (loot), kill line, EndFight, BossAI death
        void UpdateAI(uint32 diff) final;                       // UpdateVictim, the 1 s beat, UpdateFight
        void JustSummoned(Creature* summon) final;              // summons (+ zone in combat), OnSummoned
        void SummonedCreatureDespawn(Creature* summon) final;   // summons, OnSummonDespawned

        // ---- GM and test (`.dbtest <x> pull`, DC) ----
        // Pulls now: `who`, else the nearest living non-GM player on the map. Nothing in a fight, dead or evading.
        void PullNow(Player* who = nullptr);
        // Ends an open fight now as a GM end (evade line reason=gm, then the stock evade).
        void GmEvade();

        // ---- the end without a death (F5; header comment) ----
        // Ends the running fight as won, the boss alive. `credit` is handed to OnKill (who landed the last blow; may be
        // null). False: no fight runs, he is dead, or he has already won.
        bool Win(Unit* credit = nullptr);
        bool Won() const { return _won; }

        // ---- the fight (all 0 / false out of a fight unless noted) ----
        RaidBossSpec const& Spec() const { return _spec; }
        bool InFight() const { return _inFight; }
        uint32 Held() const { return _count.Held(); }               // unclamped
        uint32 Read() const { return _read; }                       // the map read at the pull (before an override)
        uint32 Clamped() const { return _count.Clamped(); }         // 10..40 (10 out of a fight)
        // 1 per k of the clamped held count, round half up, minimum 1 (rule 11: re-read per cast).
        uint32 Targets(uint32 perK) const { return _count.Targets(perK); }
        // Loot items: max(1, floor(held / 5)) on the unclamped held count (section 7 #1 B, #6 A).
        uint32 LootCount() const { return _count.Loot(); }
        bool Heroic() const { return _heroic; }                     // the map's difficulty (kept after the fight)
        bool HardMode() const { return _hardMode; }                 // heroic and IsHardModePull() at the pull
        Raid::TestKnobs const& Knobs() const { return _knobs; }    // the knobs this fight took
        uint32 HealthScalePct() const { return _knobs.healthPct; }
        // The max health per player in force: HealthPerPlayer() x the test scale.
        uint32 PerPlayerHealth() const;
        // An add's health at the test scale (full health x scale, percent kept); nothing for 0.
        void ApplyAddHealth(Creature* add, uint32 fullHealth) const;
        uint32 FightMs() const;                                     // since the pull
        uint32 PullCount() const { return _pulls; }
        std::optional<Raid::FightEnd> LastEnd() const { return _lastEnd; }
        // One line for `.dbtest <x> state`.
        std::string StateLine() const;

        // ---- lines ----
        void Log(char const* mechanic, std::string const& detail = {}) const;
        // `mechanic` with the boss's health percent appended (LS Z62): every cycle line.
        void LogCycle(char const* mechanic, std::string const& detail = {}) const;

        // ---- loot, from OnKill only (rule 1: the one allowed add after the engine filled the corpse) ----
        // `count` 0 = LootCount(). Every item added is counted on the kill line.
        RaidLoot AddLoot(uint32 listRef, Draw draw = Draw::Distinct, uint32 count = 0);
        RaidLoot AddLootItems(std::vector<uint32> const& pool, Draw draw, uint32 count = 0, char const* label = "");
        RaidLoot LootChest(uint32 goEntry, std::vector<LootDraw> const& draws, uint32 lifeSec = 7200,
            Position const* at = nullptr);

    protected:
        // ---- hooks for the boss ----
        virtual void OnReset() { }
        // After the frame is up: count and health set, knobs taken, loot bit set, the pull line written.
        virtual void OnPull(Unit* /*who*/) { }
        // Once per fight, first thing at its end (reset, evade, wipe, GM, kill): undo the boss's own auras, markers,
        // units, vehicles, registry handles, ghosts, meters, timers and latches (rule 4). The frame undoes its own
        // after it.
        virtual void OnFightEnd(Raid::FightEnd /*why*/) { }
        // Each update in combat, after the beat. The default runs BossAI's events and scheduler and swings.
        virtual void UpdateFight(uint32 diff);
        // Each update out of combat.
        virtual void UpdateIdle(uint32 /*diff*/) { }
        // The 1 s beat in combat.
        virtual void OnBeat() { }
        // In JustDied before the kill line and the frame's end: the loot adds (AddLoot, LootChest), the title, kill
        // credit work. The BM ledger is still readable.
        virtual void OnKill(Unit* /*killer*/) { }
        virtual void OnSummoned(Creature* /*summon*/) { }
        virtual void OnSummonDespawned(Creature* /*summon*/) { }
        // A summon joins the fight (DoZoneInCombat) while the boss is engaged. Stalkers, vehicles and markers say no.
        virtual bool ZoneSummon(Creature* /*summon*/) const { return true; }
        // Health per player at the pull before the test scale: the spec's heroic or normal value. A hard mode boss
        // overrides it (HardMode() is set before it is read).
        virtual uint32 HealthPerPlayer() const;
        // Read once at the pull (instance data: the offering armed). The frame ANDs it with heroic (hard modes are
        // heroic only, Df-8).
        virtual bool IsHardModePull() const { return false; }
        // Hakkar: the aspects freed, printed on the pull line (-1: "-").
        virtual int32 PullAspects() const { return -1; }
        virtual std::string PullDetail() const { return {}; }
        virtual std::string KillDetail() const { return {}; }
        // PullNow's attack on `who` (never null). The default attacks.
        virtual void PullTarget(Player* who);
        // Extra auras to strip from every player on the map at the fight's end (beside spec.fightAuras).
        virtual void FightAuras(std::vector<uint32>& /*spells*/) const { }
        // After Win(): the slot is DONE and saved, combat is off, the boss lives.
        virtual void OnWon() { }

        // ---- hooks for a dungeon's own frame (KT-MC; not for a boss file) ----
        virtual void FrameTick(uint32 /*diff*/) { }                 // every update, first of all (before UpdateVictim)
        virtual void FramePulled(Unit* /*who*/) { }                 // right after OnPull
        virtual void FrameUpdate(uint32 /*diff*/) { }               // each update in the fight, before UpdateFight
        virtual void FrameEnding(Raid::FightEnd /*why*/) { }        // first thing at a fight's end, before OnFightEnd
        virtual void FrameKilled(Unit* /*killer*/) { }              // right after OnKill, the slot not DONE yet

    private:
        void StartFight(Unit* who);
        // The kill part a death and a win share: OnKill, FrameKilled, the kill line, EndFight.
        void FinishKill(Unit* killer, bool win);
        void EndFight(Raid::FightEnd reason);
        void StripFightAuras();
        bool AnyLivingPlayer() const;
        void NoteLoot(RaidLoot const& loot);

        RaidBossSpec _spec;
        uint64 _instanceKey = 0;
        ObjectGuid _guid;
        RaidCount::Hold _count;
        uint32 _read = 0;
        Raid::TestKnobs _knobs;
        bool _inFight = false;
        bool _heroic = false;
        bool _hardMode = false;
        bool _gmEnd = false;
        bool _won = false;
        uint32 _beatMs = 0;
        uint64 _fightStartMs = 0;
        uint32 _pulls = 0;
        uint32 _lootAdded = 0;
        uint32 _chests = 0;
        std::optional<Raid::FightEnd> _lastEnd;
    };

    // `c`'s AI as a raid boss frame, nullptr when it is not one.
    RaidBossAI* RaidAIOf(Creature* c);
    RaidBossAI const* RaidAIOf(Creature const* c);

    // The test knobs and the live fight of an instance (S0's `.dbtest <x> health|count|state`, DC's runs).
    namespace RaidTest
    {
        // The instance key (map id << 32 | instance id); 0 for null.
        uint64 KeyOf(Map const* map);
        // `health <pct>` (1..100; 100 clears) and `count <n>` (0..80; 0 clears): armed for the next pull in this
        // instance, lapsing after 10 min unused (LS Z1); refused while a raid boss fight runs in it. One WARN line
        // each (a test knob is never silent).
        Raid::ArmResult ArmHealth(Map const* map, uint32 pct);
        Raid::ArmResult ArmCount(Map const* map, uint32 count);
        Raid::TestKnobs Armed(Map const* map);
        bool FightOpen(Map const* map);
        std::optional<Raid::LiveFight> Live(Map const* map);
        // `fullHealth` x the live fight's test scale (an add owned by another AI; full health out of a fight).
        uint32 AddHealthFor(Map const* map, uint32 fullHealth);
        // `.dbtest <x> state` lines: the armed knobs and the live fight.
        std::vector<std::string> Describe(Map const* map);
        // The instance unloaded (AllMapScript OnDestroyInstance, AddSC_dungeon_kit_raid): its knobs and records go.
        void Forget(Map const* map);
    }
}

#endif
