/*
 * mod-dungeon-bosses, Zul'Gurub D9: Jin'do the Hexxer (11380), "The Great Show" (SPEC "## Jin'do the Hexxer", JD1-JD8,
 * rulings 120-127; HANDOFF section 3.7.9, 3.5 rules 1-40, 3.8 (NM 9), section 7 #21 A, section 10). Normal and heroic,
 * no hard mode. Replaces the stock boss_jindo, npc_shade_of_jindo, npc_healing_ward and npc_brain_wash_totem (they stay
 * registered for the stock entries; the rework summons its own units). Bound by apps/dbc-tools
 * source/npcs/zul_gurub/jindo.py once BIND_WAVE_2 flips (W2-SETUP, with kWave2Bound). Pure rules and every number:
 * JindoLogic.h.
 *
 * The show runs on a 60 s program from the pull (JindoLogic.h kProgram):
 *   JD1 Delusions   1 carrier per 20 at the pull: the curse aura (detects invisibility type 2, the unseen) and the
 *                   bag item 70990, whose use (SPELL_PASS) hands both to a friend within 30 yd. The carrier burns 3% a
 *                   second, 1% more each second held (heroic 2%), from 3% again with each new carrier. It cannot be
 *                   removed; a carrier who dies, leaves or is charmed passes it to the nearest player
 *   JD2 Shades      5 s: 1 per 10 (heroic 1 per 5) rise unseen 12-30 yd from him and Shadow Shock random players of
 *                   the fight (15% every 2 s each); a carrier within 10 yd shows them to everyone
 *   JD3 Shell game  20 s: five wards (heroic nine), one real (heals him 1% of his health every 3 s, heroic 2%) with a
 *                   glow only the carrier sees (an unseen stalker), the rest false: a false ward's death is a 1.5 s
 *                   swell, then an 8 yd burst for 30% (heroic 60%). Heroic: they change places once 5 s later
 *   JD4 Hex         10, 30, 50 s: his tank turns frog until the Delusions reach them (heroic: and 1 per 10 more); the
 *                   other tank takes him (the bots' taunt swap event)
 *   JD5 Volunteers  35 s: 1 per 5 (tanks never; heroic: the carriers always) land in the pit (section 7 #21 A: z 78);
 *                   one Sacrificed Troll each (8,000; heroic unseen); the Blood Ritual, 4% a second (heroic 6%) to the
 *                   raid while one lives; the walk back is 74 yd
 *   JD6 Vanish      50 s: unseen, passive, 12-30 yd away; a carrier within 10 yd shows him; back at 60 either way
 *   JD7 Whammies    50, 52, 54 s: 1 per 3 (heroic 1 per 2) Circles 6 yd on random players' spots, 2 s, 40% (heroic
 *                   60%), Shrunk (damage dealt -50% for 10 s)
 *   JD8 Brain Wash  from 5:00 every 20 s (heroic 15 s): a totem charms 1 per 10 (heroic 1 per 5) plus one more than the
 *                   last; tanks and carriers last; the totem cannot be attacked; the charm holds until the fight ends
 *
 * Boss data: taunt swap on Hex; kill order the real ward, the shown Shades, the volunteers' trolls (theirs only),
 * charmed players below him; the false wards ignored; the Delusions' pass (PassEntry::WithItem: frogs first, the burn,
 * 8 s held); the carrier's Spots (an unseen Shade, the vanished Jin'do). No interrupts, no dispels. Every firing logs
 * one INFO line "zg jindo <mechanic> ..." (module.dungeonbosses); `.dbtest zg jindo ...` fires one on demand.
 */

#include "ArenaGuard.h"
#include "BossMechanics.h"
#include "Chat.h"
#include "ChatCommand.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "DungeonKitArena.h"
#include "DungeonKitFields.h"
#include "DungeonKitRaid.h"
#include "InstanceScript.h"
#include "Item.h"
#include "JindoLogic.h"
#include "Map.h"
#include "MotionMaster.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "Random.h"
#include "ScriptedCreature.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "SpellScript.h"
#include "SpellScriptLoader.h"
#include "StringFormat.h"
#include "TemporarySummon.h"
#include "WorldSession.h"
#include "ZulGurubKit.h"
#include "ZulGurubRework.h"
#include "ZulGurubTestCommand.h"
#include <algorithm>
#include <limits>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

using namespace Acore::ChatCommands;
using namespace ZulGurubRework;
using namespace ZgJindo;
using BossCondition = BossMechanics::Condition;
using BossMechanics::MechanicHandle;
using BossMechanics::PassEntry;
using BossMechanics::PassTrigger;

namespace
{
    // The raid's loot (WP L-2): max(1, floor(held / 5)) distinct items of this pool at OnKill, the Normal pool or the
    // Heroic pool (reference_loot_template; apps/dbc-tools/source/items/zul_gurub_loot.py).
    uint32 constexpr kLootListNormal = 1700918;
    uint32 constexpr kLootListHeroic = 1700919;

    Milliseconds Ms(uint32 ms)
    {
        return Milliseconds(ms);
    }

    Spot SpotOf(Position const& p)
    {
        return { p.GetPositionX(), p.GetPositionY() };
    }

    std::string At(Position const& p)
    {
        return Acore::StringFormat("({:.1f}, {:.1f})", p.GetPositionX(), p.GetPositionY());
    }

    bool LivePlayer(Player const* p)
    {
        return p && p->IsInWorld() && p->IsAlive() && !p->IsGameMaster();
    }

    // A charmed player of this fight (the Brain Wash, or any charm a creature holds).
    bool Charmed(Player const* p)
    {
        return p && (p->IsCharmed() || p->HasAura(SPELL_BRAIN_WASH));
    }

    bool IsCarrier(Unit const* u)
    {
        return u && u->HasAura(SPELL_DELUSIONS);
    }

    // The player behind a hit (a pet's owner too): a carrier may hit what it alone sees.
    bool HitByCarrier(Unit* attacker)
    {
        Player* p = attacker ? attacker->GetCharmerOrOwnerPlayerOrPlayerItself() : nullptr;
        return IsCarrier(p);
    }

    // Room for the item: already in the bags, or a free slot (the Father Flame rule; a full bag cannot catch).
    bool DelusionsRoom(Player const* p)
    {
        if (!p)
            return false;
        if (p->HasItemCount(kItemDelusions, 1))
            return true;
        ItemPosCountVec dest;
        return p->CanStoreNewItem(NULL_BAG, NULL_SLOT, dest, kItemDelusions, 1) == EQUIP_ERR_OK;
    }

    void StripDelusions(Player* p)
    {
        if (!p)
            return;
        p->RemoveAurasDueToSpell(SPELL_DELUSIONS);
        if (p->HasItemCount(kItemDelusions, 1))
            p->DestroyItemCount(kItemDelusions, 9, true);
    }

    // The plateau (NM 9) as the kit's arena: the box with the plateau's height band.
    DungeonKit::Arena PlateauArena()
    {
        std::vector<DungeonKit::Vec2> points = {
            { kPlateauMinX, kPlateauMinY }, { kPlateauMaxX, kPlateauMinY },
            { kPlateauMaxX, kPlateauMaxY }, { kPlateauMinX, kPlateauMaxY },
        };
        return DungeonKit::Arena(DungeonKit::ArenaRegion::Polygon(std::move(points), kPlateauZMin, kPlateauZMax));
    }

    DungeonKit::Arena const& Plateau()
    {
        static DungeonKit::Arena const arena = PlateauArena();
        return arena;
    }

    bool OnPlateau(WorldObject const* o)
    {
        return o && InPlateau(o->GetPositionX(), o->GetPositionY(), o->GetPositionZ());
    }
}

struct boss_jindo_rework;

namespace
{
    boss_jindo_rework* JindoOf(WorldObject const* obj);
}

struct boss_jindo_rework : public DungeonKit::RaidBossAI
{
    explicit boss_jindo_rework(Creature* creature) : RaidBossAI(creature, kSlot, MakeSpec())
    {
        DungeonKit::ArenaGuardOptions options = DungeonKit::LeashPreset(std::string(kLogDungeon) + " jindo arena");
        _arena.Configure(PlateauArena(), options);
    }

    static DungeonKit::RaidBossSpec MakeSpec()
    {
        DungeonKit::RaidBossSpec spec;
        spec.dungeon = kLogDungeon;
        spec.key = kKey;
        spec.healthPerPlayer = Tune::kHealthPerPlayer;
        spec.heroicHealthPerPlayer = Tune::kHeroicHealthPerPlayer;
        // The players' auras of the fight (stripped map-wide at its end by the frame); the item goes in OnFightEnd.
        spec.fightAuras = { SPELL_DELUSIONS, SPELL_HEX, SPELL_SHRUNK, SPELL_BRAIN_WASH };
        return spec;
    }

    static boss_jindo_rework* Of(Unit* unit)
    {
        Creature* c = unit ? unit->ToCreature() : nullptr;
        if (!c || c->GetEntry() != kEntry || !c->IsAIEnabled)
            return nullptr;
        return dynamic_cast<boss_jindo_rework*>(c->AI());
    }

    // Jin'do of `obj`'s instance (his slot's guid), fighting or not; nullptr when he is not on the map.
    static boss_jindo_rework* OfInstance(WorldObject const* obj)
    {
        InstanceScript* instance = obj ? ZulGurubKit::ZgInstance(obj) : nullptr;
        if (!instance)
            return nullptr;
        return Of(ObjectAccessor::GetCreature(*obj, instance->GetGuidData(kSlot)));
    }

    // ---- the players of the fight (rule 14) -------------------------------------------------------------------------

    // Alive, not a GM, on the plateau, not charmed: the raid as it stands.
    std::vector<Player*> FightPlayers() const
    {
        std::vector<Player*> out;
        for (auto const& ref : me->GetMap()->GetPlayers())
        {
            Player* p = ref.GetSource();
            if (!LivePlayer(p) || !OnPlateau(p) || Charmed(p))
                continue;
            out.push_back(p);
        }
        return out;
    }

    // In the pit: a volunteer not yet back, or anyone standing there.
    bool InThePit(Player const* p) const
    {
        if (!p)
            return false;
        auto it = _f.volunteers.find(p->GetGUID());
        if (it != _f.volunteers.end() && !it->second.back)
            return true;
        return InPit(p->GetPositionX(), p->GetPositionY());
    }

    // The fight's players a raid-wide pick may take (rule 14: never one in the pit).
    std::vector<Player*> PickablePlayers() const
    {
        std::vector<Player*> out;
        for (Player* p : FightPlayers())
            if (!InThePit(p))
                out.push_back(p);
        return out;
    }

    static void ShuffleInPlace(std::vector<Player*>& v)
    {
        for (std::size_t i = v.size(); i > 1; --i)
            std::swap(v[i - 1], v[urand(0, uint32(i - 1))]);
    }

    bool IsTank(Player* p) const
    {
        return p && (p->HasTankSpec() || p == me->GetVictim());
    }

    Candidate CandidateOf(Player* p) const
    {
        Candidate c;
        c.key = p->GetGUID().GetRawValue();
        c.tank = IsTank(p);
        c.carrier = IsCarrier(p);
        c.frog = p->HasAura(SPELL_HEX);
        c.room = DelusionsRoom(p);
        return c;
    }

    std::vector<Candidate> Candidates(std::vector<Player*> players) const
    {
        ShuffleInPlace(players);
        std::vector<Candidate> out;
        for (Player* p : players)
            out.push_back(CandidateOf(p));
        return out;
    }

    Player* PlayerByRaw(uint64 raw) const
    {
        for (auto const& ref : me->GetMap()->GetPlayers())
            if (Player* p = ref.GetSource())
                if (p->GetGUID().GetRawValue() == raw)
                    return p;
        return nullptr;
    }

    std::vector<Player*> Carriers() const
    {
        std::vector<Player*> out;
        for (auto const& [guid, c] : _f.carriers)
            if (Player* p = ObjectAccessor::GetPlayer(*me, guid))
                if (p->IsAlive() && p->IsInMap(me))
                    out.push_back(p);
        return out;
    }

    bool InFinale() const { return _f.vanished; }

    // ---- JD1 the Delusions ------------------------------------------------------------------------------------------

    // `p` carries the curse now: the aura, the item, a fresh burn; a frog is freed (JD4).
    void GiveDelusions(Player* p, char const* why, Player const* from = nullptr)
    {
        if (!p)
            return;
        if (!p->HasAura(SPELL_DELUSIONS))
            me->AddAura(SPELL_DELUSIONS, p);
        bool item = p->HasItemCount(kItemDelusions, 1);
        if (!item && DelusionsRoom(p))
            item = p->AddItem(kItemDelusions, 1);
        Carrier& c = _f.carriers[p->GetGUID()];
        c = Carrier{};
        c.lastPos = p->GetPosition();
        bool const frog = p->HasAura(SPELL_HEX);
        if (frog)
        {
            p->RemoveAurasDueToSpell(SPELL_HEX);
            ++_f.frogsFreed;
        }
        Talk(TEXT_PASS, p);
        ++_f.passes;
        _f.descriptorDirty = true;
        Log("delusions", Acore::StringFormat("{} to={} from={} item={} frog={} at={} carriers={}", why, p->GetName(),
            from ? from->GetName() : std::string("-"), item ? 1 : 0, frog ? 1 : 0, At(p->GetPosition()),
            _f.carriers.size()));
    }

    // The pass spell (SPELL_PASS, the item's use) landed on `catcher` (spell_zg_jindo_pass): queued, moved on the
    // next update (DrainPasses). The spell is instant and reads its cast item after the hit, so the thrower's item
    // must outlive the handler (R-W2-B B1).
    void QueuePass(Player* thrower, Player* catcher)
    {
        if (!thrower || !catcher)
        {
            Log("pass-void", Acore::StringFormat("thrower={} catcher={}", thrower ? thrower->GetName() : "none",
                catcher ? catcher->GetName() : "none"));
            return;
        }
        if (!_f.passQueue.Push(thrower->GetGUID().GetRawValue(), catcher->GetGUID().GetRawValue()))
            Log("pass-refused", Acore::StringFormat("{} -> {} (a pass already moving one of them)",
                thrower->GetName(), catcher->GetName()));
    }

    // Every update, before anything else: the passes that landed since the last one.
    void DrainPasses()
    {
        if (_f.passQueue.Empty())
            return;
        for (PassQueue::Pass const& pass : _f.passQueue.Take())
            PassLanded(ObjectAccessor::GetPlayer(*me, ObjectGuid(pass.thrower)),
                ObjectAccessor::GetPlayer(*me, ObjectGuid(pass.catcher)));
    }

    // A queued pass: the curse and the item move from `thrower` to `catcher` (never inside the pass spell).
    void PassLanded(Player* thrower, Player* catcher)
    {
        if (!thrower || !catcher || !_f.carriers.count(thrower->GetGUID()) || !InFight())
        {
            Log("pass-void", Acore::StringFormat("thrower={} catcher={}", thrower ? thrower->GetName() : "none",
                catcher ? catcher->GetName() : "none"));
            return;
        }
        if (!CatchOk(catcher))
        {
            Log("pass-refused", Acore::StringFormat("{} -> {} (dead, charmed, carrying or bags full)",
                thrower->GetName(), catcher->GetName()));
            return;
        }
        uint32 const held = _f.carriers[thrower->GetGUID()].ticks;
        _f.carriers.erase(thrower->GetGUID());
        StripDelusions(thrower);
        Log("pass", Acore::StringFormat("{} -> {} dist={:.1f} held={}s", thrower->GetName(), catcher->GetName(),
            thrower->GetDistance(catcher), held));
        GiveDelusions(catcher, "pass", thrower);
    }

    bool CatchOk(Player const* p) const
    {
        return LivePlayer(p) && !Charmed(p) && !IsCarrier(p) && DelusionsRoom(p) && p->IsInMap(me);
    }

    // A carrier is gone (dead, away, charmed): the curse jumps to the nearest player of the fight (from where they
    // last stood); with no room in any bag, the aura alone moves (logged).
    void JumpDelusions(ObjectGuid from, Position const& at, char const* why)
    {
        _f.carriers.erase(from);
        if (Player* old = ObjectAccessor::GetPlayer(*me, from))
            StripDelusions(old);
        Player* best = nullptr;
        Player* bestNoRoom = nullptr;
        float bestYd = std::numeric_limits<float>::max();
        float bestNoRoomYd = std::numeric_limits<float>::max();
        for (Player* p : FightPlayers())
        {
            if (IsCarrier(p) || p->GetGUID() == from)
                continue;
            float const d = p->GetExactDist(&at);
            if (DelusionsRoom(p) && d < bestYd)
            {
                best = p;
                bestYd = d;
            }
            if (d < bestNoRoomYd)
            {
                bestNoRoom = p;
                bestNoRoomYd = d;
            }
        }
        Player* to = best ? best : bestNoRoom;
        if (!to)
        {
            Log("delusions-lost", Acore::StringFormat("why={} (nobody left)", why));
            return;
        }
        GiveDelusions(to, why);
    }

    // Every 250 ms: each carrier is still there and still cursed (it cannot be removed: put back).
    void PollCarriers()
    {
        std::vector<std::pair<ObjectGuid, Position>> gone;
        std::vector<char const*> whys;
        for (auto& [guid, c] : _f.carriers)
        {
            Player* p = ObjectAccessor::GetPlayer(*me, guid);
            char const* why = nullptr;
            if (!p || !p->IsInWorld() || !p->IsInMap(me))
                why = "carrier-left";
            else if (!p->IsAlive())
                why = "carrier-died";
            else if (Charmed(p))
                why = "carrier-charmed";
            if (why)
            {
                gone.emplace_back(guid, c.lastPos);
                whys.push_back(why);
                continue;
            }
            c.lastPos = p->GetPosition();
            if (!p->HasAura(SPELL_DELUSIONS))
            {
                me->AddAura(SPELL_DELUSIONS, p);
                Log("delusions-restored", p->GetName());
            }
            // A carrier cursed with full bags gets the item as soon as it fits (R-W2-B M2: without it they cannot
            // pass); until then a notice every few seconds.
            if (!p->HasItemCount(kItemDelusions, 1))
            {
                if (DelusionsRoom(p) && p->AddItem(kItemDelusions, 1))
                    Log("delusions-item", Acore::StringFormat("{} (bags had room again)", p->GetName()));
                else if (FightMs() >= c.roomNoticeAt)
                {
                    c.roomNoticeAt = FightMs() + Tune::kRoomNoticeMs;
                    ChatHandler(p->GetSession()).SendNotification(std::string_view(
                        "Make room in your bags for the Delusions of Jin'do, or you cannot pass them."));
                }
            }
        }
        for (std::size_t i = 0; i < gone.size(); ++i)
            JumpDelusions(gone[i].first, gone[i].second, whys[i]);
        // Nobody carries (a pull from off the plateau, or a jump that found nobody): the pull's curse again (m2).
        std::vector<Player*> const pickable = _f.carriers.empty() ? PickablePlayers() : std::vector<Player*>{};
        if (RecurseDue(_f.carriers.size(), !_f.passQueue.Empty(), pickable.size()))
        {
            std::vector<uint64> const picks = PickCarriers(Candidates(pickable), CarrierCount(Clamped()));
            for (uint64 raw : picks)
                if (Player* p = PlayerByRaw(raw))
                    GiveDelusions(p, "recurse");
        }
    }

    // Every second: the item in no bag but a carrier's (R-W2-B m3: a carrier who logged out came back with it; a
    // jump could not strip an offline player). Runs in the boss's update, never inside the pass spell.
    void SweepStrayItems()
    {
        for (auto const& ref : me->GetMap()->GetPlayers())
        {
            Player* p = ref.GetSource();
            if (!p || !p->IsInWorld() || _f.carriers.count(p->GetGUID()) || !p->HasItemCount(kItemDelusions, 1))
                continue;
            p->DestroyItemCount(kItemDelusions, 9, true);
            Log("delusions-stray", Acore::StringFormat("{} held the item without the curse: taken", p->GetName()));
        }
    }

    // Every second: each carrier's burn (a custom value: the reference row x the tick's percent; heroic grows faster).
    void BurnCarriers()
    {
        for (auto& [guid, c] : _f.carriers)
        {
            Player* p = ObjectAccessor::GetPlayer(*me, guid);
            if (!p || !p->IsAlive())
                continue;
            ++c.ticks;
            uint32 const pct = BurnPct(Heroic(), c.ticks);
            int32 const flat = int32(DungeonKit::RefFlatOn(me, p, float(pct)));
            if (flat > 0)
                me->CastCustomSpell(SPELL_BURN, SPELLVALUE_BASE_POINT0, flat, p, true);
        }
    }

    // The pull: 1 carrier per 20, non-tanks first.
    void CurseAtPull()
    {
        std::vector<uint64> picks = PickCarriers(Candidates(PickablePlayers()), CarrierCount(Clamped()));
        for (uint64 raw : picks)
            if (Player* p = PlayerByRaw(raw))
                GiveDelusions(p, "pull");
    }

    // ---- the unseen (one invisibility type the curse detects; a carrier within 10 yd shows it to everyone) ----------

    struct Unseen
    {
        ObjectGuid guid;
        DungeonKit::Raid::RevealRule rule;
        DungeonKit::Raid::RevealLatch latch;
    };

    void Hide(Creature* c, DungeonKit::Raid::RevealRule const& rule)
    {
        if (!c)
            return;
        c->AddAura(SPELL_UNSEEN, c);
        for (Unseen& u : _f.unseen)
            if (u.guid == c->GetGUID())
            {
                u.rule = rule;
                u.latch.Force(false);
                return;
            }
        _f.unseen.push_back(Unseen{ c->GetGUID(), rule, {} });
    }

    bool IsUnseen(ObjectGuid guid) const
    {
        for (Unseen const& u : _f.unseen)
            if (u.guid == guid)
                return !u.latch.Shown();
        return false;
    }

    void Show(Creature* c, Player* by)
    {
        c->RemoveAurasDueToSpell(SPELL_UNSEEN);
        c->CastSpell(c, SPELL_SHOWN_LOOK, true);
        if (c == me)
        {
            _f.vanishShown = true;
            Talk(TEXT_SHOWN);
            Cancel(_f.vanishSpot);
            LogCycle("shown", Acore::StringFormat("by={} after={}ms", by ? by->GetName() : std::string("-"),
                FightMs() - _f.vanishAt));
        }
        else
            Log("shown", Acore::StringFormat("unit={} by={}", c->GetName(), by ? by->GetName() : std::string("-")));
    }

    void UpdateSight(uint32 diff)
    {
        _f.sightMs += diff;
        if (_f.sightMs < Tune::kSightPollMs)
            return;
        uint32 const dt = _f.sightMs;
        _f.sightMs = 0;
        std::vector<Player*> const carriers = Carriers();
        for (auto it = _f.unseen.begin(); it != _f.unseen.end();)
        {
            Creature* c = it->guid == me->GetGUID() ? me : me->GetMap()->GetCreature(it->guid);
            if (!c || !c->IsAlive())
            {
                it = _f.unseen.erase(it);
                continue;
            }
            Player* by = nullptr;
            for (Player* p : carriers)
                if (c->GetExactDist(p) <= it->rule.radiusYd)
                {
                    by = p;
                    break;
                }
            DungeonKit::Raid::RevealLatch::Step const step = it->latch.Update(by != nullptr, dt, it->rule);
            if (step == DungeonKit::Raid::RevealLatch::Step::Shown)
                Show(c, by);
            else if (step == DungeonKit::Raid::RevealLatch::Step::Hidden)
            {
                c->AddAura(SPELL_UNSEEN, c);
                Log("hidden", c->GetName());
            }
            ++it;
        }
    }

    // A unit the curse alone sees takes no damage but from a carrier (RB-4).
    bool DamageFiltered(Unit* victim, Unit* attacker) const
    {
        return victim && IsUnseen(victim->GetGUID()) && !HitByCarrier(attacker);
    }

    // ---- JD2 the Shades ---------------------------------------------------------------------------------------------

    std::optional<Position> FloorSpotNear(Position const& near, float minYd, float maxYd,
        std::vector<DungeonKit::Vec2> const& away, float apartYd) const
    {
        DungeonKit::FloorSpotRules rules;
        rules.near = { near.GetPositionX(), near.GetPositionY() };
        rules.minRange = minYd;
        rules.maxRange = maxYd;
        rules.avoid.push_back({ { kStructureCenter.x, kStructureCenter.y }, kStructureAvoidYd });
        rules.awayFrom = away;
        rules.minFromAway = apartYd;
        DungeonKit::FloorProbe probe;
        probe.z = near.GetPositionZ();
        probe.zBand = kFloorBandYd;
        probe.reachable = true;
        return DungeonKit::PickFloorSpot(me, &Plateau(), rules, probe);
    }

    uint32 LiveOf(std::vector<ObjectGuid> const& guids) const
    {
        uint32 n = 0;
        for (ObjectGuid const& g : guids)
            if (Creature* c = me->GetMap()->GetCreature(g))
                if (c->IsAlive())
                    ++n;
        return n;
    }

    bool RaiseShades()
    {
        uint32 const n = ShadesToRaise(Clamped(), Heroic(), LiveOf(_f.shades));
        std::vector<DungeonKit::Vec2> taken;
        for (ObjectGuid const& g : _f.shades)
            if (Creature* c = me->GetMap()->GetCreature(g))
                if (c->IsAlive())
                    taken.push_back({ c->GetPositionX(), c->GetPositionY() });
        uint32 raised = 0;
        for (uint32 i = 0; i < n; ++i)
        {
            std::optional<Position> at = FloorSpotNear(me->GetPosition(), Tune::kShadeMinYd, Tune::kShadeMaxYd, taken,
                Tune::kShadeApartYd);
            if (!at)
                continue;
            if (me->SummonCreature(NPC_SHADE, *at, TEMPSUMMON_MANUAL_DESPAWN))
            {
                taken.push_back({ at->GetPositionX(), at->GetPositionY() });
                ++raised;
            }
        }
        Talk(TEXT_SHADES);
        LogCycle("shades", Acore::StringFormat("raised={} of={} live={} cap={}", raised,
            ShadeCount(Clamped(), Heroic()), LiveOf(_f.shades), ShadeCap(Clamped(), Heroic())));
        return raised > 0;
    }

    // Every second: each Shade's Shadow Shock, every 2 s from its rise, on a random player of the fight (rule 14).
    void ShockFromShades()
    {
        std::vector<Player*> pool = PickablePlayers();
        if (pool.empty())
            return;
        for (ObjectGuid const& g : _f.shades)
        {
            Creature* c = me->GetMap()->GetCreature(g);
            if (!c || !c->IsAlive())
                continue;
            uint32& next = _f.shockAt[g];
            uint32 const now = FightMs();
            if (now < next)
                continue;
            next = now + Tune::kShadowShockEveryMs;
            Player* target = pool[urand(0, uint32(pool.size() - 1))];
            c->CastSpell(target, SPELL_SHADOW_SHOCK, true);
            ++_f.shocks;
        }
    }

    // ---- JD3 the shell game -----------------------------------------------------------------------------------------

    struct Ward
    {
        ObjectGuid guid;
        uint32 game = 0;
        bool real = false;
        uint32 burstAt = 0;         // a false ward swelling: the fight ms of its burst
        MechanicHandle burst;
        ObjectGuid glow;            // the real ward's unseen glow stalker
    };

    Ward* WardOf(ObjectGuid guid)
    {
        for (Ward& w : _f.wards)
            if (w.guid == guid)
                return &w;
        return nullptr;
    }

    bool PlantWards()
    {
        // At most two games' worth stand: the oldest go first (rule 26).
        uint32 live = 0;
        for (Ward const& w : _f.wards)
            if (Creature* c = me->GetMap()->GetCreature(w.guid))
                if (c->IsAlive() && !w.burstAt)
                    ++live;
        uint32 retire = WardsToRetire(Heroic(), live);
        for (Ward& w : _f.wards)
        {
            if (!retire)
                break;
            Creature* c = me->GetMap()->GetCreature(w.guid);
            if (!c || !c->IsAlive() || w.burstAt)
                continue;
            DespawnGlow(w);
            c->DespawnOrUnsummon();
            --retire;
        }
        PruneWards();

        ++_f.game;
        uint32 const n = WardCount(Heroic());
        std::vector<DungeonKit::Vec2> taken;
        std::vector<Creature*> planted;
        for (uint32 i = 0; i < n; ++i)
        {
            std::optional<Position> at = FloorSpotNear(me->GetPosition(), Tune::kWardMinYd, Tune::kWardMaxYd, taken,
                Tune::kWardApartYd);
            if (!at)
                continue;
            Creature* c = me->SummonCreature(NPC_WARD, *at, TEMPSUMMON_MANUAL_DESPAWN);
            if (!c)
                continue;
            taken.push_back({ at->GetPositionX(), at->GetPositionY() });
            Ward w;
            w.guid = c->GetGUID();
            w.game = _f.game;
            _f.wards.push_back(w);
            c->CastSpell(c, SPELL_WARD_PLANT_LOOK, true);
            planted.push_back(c);
        }
        // One of the planted wards is the real one, at random; only the carrier sees its glow.
        if (!planted.empty())
        {
            Creature* real = planted[urand(0, uint32(planted.size() - 1))];
            if (Ward* w = WardOf(real->GetGUID()))
            {
                w->real = true;
                GlowOn(*w, real);
            }
        }
        Talk(Heroic() ? TEXT_WARDS_HEROIC : TEXT_WARDS);
        _f.descriptorDirty = true;
        LogCycle("wards", Acore::StringFormat("game={} planted={} of={} real={}", _f.game, planted.size(), n,
            HasRealWard() ? 1 : 0));
        return !planted.empty();
    }

    bool HasRealWard() const
    {
        for (Ward const& w : _f.wards)
            if (w.real && w.game == _f.game)
                return true;
        return false;
    }

    // The real ward's glow: an unseen stalker on it (a real ward of an older game keeps its own).
    void GlowOn(Ward& w, Creature* ward)
    {
        DespawnGlow(w);
        Creature* glow = me->SummonCreature(NPC_GLOW, ward->GetPosition(), TEMPSUMMON_MANUAL_DESPAWN);
        if (!glow)
            return;
        glow->AddAura(SPELL_UNSEEN, glow);
        glow->CastSpell(glow, SPELL_WARD_GLOW, true);
        w.glow = glow->GetGUID();
    }

    void DespawnGlow(Ward& w)
    {
        if (Creature* g = me->GetMap()->GetCreature(w.glow))
            g->DespawnOrUnsummon();
        w.glow.Clear();
    }

    void PruneWards()
    {
        _f.wards.erase(std::remove_if(_f.wards.begin(), _f.wards.end(), [this](Ward const& w)
        {
            Creature* c = me->GetMap()->GetCreature(w.guid);
            return !c || !c->IsAlive();
        }), _f.wards.end());
    }

    // Heroic: 5 s after they rise, this game's wards change places once (the real one never stays put).
    bool ShuffleWardsNow()
    {
        std::vector<Ward*> game;
        for (Ward& w : _f.wards)
            if (w.game == _f.game && !w.burstAt)
                if (Creature* c = me->GetMap()->GetCreature(w.guid))
                    if (c->IsAlive())
                        game.push_back(&w);
        if (game.size() < 2)
            return false;
        uint32 real = uint32(game.size());
        std::vector<Position> spots;
        for (uint32 i = 0; i < game.size(); ++i)
        {
            spots.push_back(me->GetMap()->GetCreature(game[i]->guid)->GetPosition());
            if (game[i]->real)
                real = i;
        }
        std::vector<uint32> const to = ShuffleWards(uint32(game.size()), real, []() { return float(rand_norm()); });
        for (uint32 i = 0; i < game.size(); ++i)
        {
            Creature* c = me->GetMap()->GetCreature(game[i]->guid);
            Position const& p = spots[to[i]];
            c->CastSpell(c, SPELL_WARD_SHUFFLE_LOOK, true);
            c->NearTeleportTo(p.GetPositionX(), p.GetPositionY(), p.GetPositionZ(), p.GetOrientation());
            if (Creature* glow = me->GetMap()->GetCreature(game[i]->glow))
                glow->NearTeleportTo(p.GetPositionX(), p.GetPositionY(), p.GetPositionZ(), p.GetOrientation());
        }
        LogCycle("ward-shuffle", Acore::StringFormat("game={} wards={}", _f.game, game.size()));
        return true;
    }

    // A false ward took a lethal hit (npc_zg_jindo_ward): it holds at 1 health, swells 1.5 s and bursts (8 yd).
    void WardLethal(Creature* ward)
    {
        Ward* w = WardOf(ward->GetGUID());
        if (!w || w->real || w->burstAt || !InFight())
            return;
        w->burstAt = FightMs() + Tune::kWardSwellMs;
        ward->SetUnitFlag(UNIT_FLAG_NON_ATTACKABLE);
        ward->CastSpell(ward, SPELL_WARD_SWELL, true);
        float const pct = WardBurstPct(Heroic());
        w->burst = Mechanic::Circle(me, ward->GetPosition(), Tune::kWardBurstYd, Ms(Tune::kWardSwellMs))
            .Damage(pct).TankDamage(pct).Spell(SPELL_WARD_BURST_HIT).Tag(TAG_WARD_BURST);
        Log("ward-swell", Acore::StringFormat("at={} burst={:.0f}%", At(ward->GetPosition()), pct));
    }

    // A ward died (npc_zg_jindo_ward JustDied): the real one takes its glow with it.
    void WardDied(Creature* ward)
    {
        Ward* w = WardOf(ward->GetGUID());
        if (!w)
            return;
        if (w->real)
        {
            DespawnGlow(*w);
            ++_f.realKilled;
            LogCycle("ward-real-down", Acore::StringFormat("game={}", w->game));
        }
        else
            ++_f.falseBurst;
        _f.descriptorDirty = true;
    }

    // Every tick: a swelling false ward bursts on time.
    void UpdateSwells()
    {
        uint32 const now = FightMs();
        for (Ward& w : _f.wards)
        {
            if (!w.burstAt || now < w.burstAt)
                continue;
            w.burstAt = std::numeric_limits<uint32>::max();
            if (Creature* c = me->GetMap()->GetCreature(w.guid))
                if (c->IsAlive())
                {
                    c->CastSpell(c, SPELL_WARD_BURST_LOOK, true);
                    Unit::Kill(me, c);
                    Log("ward-burst", At(c->GetPosition()));
                }
        }
    }

    // Every second: each real ward heals him 1% of his health every 3 s (heroic 2%).
    void HealFromWards()
    {
        uint32 const now = FightMs();
        for (Ward const& w : _f.wards)
        {
            if (!w.real)
                continue;
            Creature* c = me->GetMap()->GetCreature(w.guid);
            if (!c || !c->IsAlive())
                continue;
            uint32& next = _f.healAt[w.guid];
            if (!next)
                next = now + Tune::kWardHealEveryMs;
            if (now < next)
                continue;
            next = now + Tune::kWardHealEveryMs;
            int32 const amount = int32(uint64(me->GetMaxHealth()) * WardHealPct(Heroic()) / 100);
            SpellCastResult result = c->CastCustomSpell(SPELL_WARD_HEAL, SPELLVALUE_BASE_POINT0, amount, me, true);
            // Unseen in the finale (216123, type 2) the ward cannot target him (R-W2-B m1): he takes the heal himself,
            // the ward still its source.
            if (result != SPELL_CAST_OK)
                result = me->CastCustomSpell(SPELL_WARD_HEAL, SPELLVALUE_BASE_POINT0, amount, me, true, nullptr,
                    nullptr, c->GetGUID());
            if (result == SPELL_CAST_OK)
                ++_f.heals;
            else
                Log("ward-heal-failed", Acore::StringFormat("result={}", uint32(result)));
        }
    }

    // ---- JD4 Hex ----------------------------------------------------------------------------------------------------

    bool Hex()
    {
        Player* tank = me->GetVictim() ? me->GetVictim()->ToPlayer() : nullptr;
        if (!tank)
            if (Unit* top = SelectTarget(SelectTargetMethod::MaxThreat, 0))
                tank = top->ToPlayer();
        uint32 frogs = 0;
        bool swap = false;
        if (tank && !IsCarrier(tank) && !tank->HasAura(SPELL_HEX) && !Charmed(tank))
        {
            me->CastSpell(tank, SPELL_HEX, true);
            Talk(TEXT_HEX, tank);
            swap = Mechanic::TauntSwapNow(me);
            ++frogs;
        }
        else if (tank)
        {
            // His tank is still a frog (R-W2-B M1): the swap event again, or the other bot tank never takes him.
            if (SwapOffFrog(tank == me->GetVictim(), tank->HasAura(SPELL_HEX), _f.vanished))
                swap = Mechanic::TauntSwapNow(me);
            Log("hex-seen-through", Acore::StringFormat("tank={} carrier={} frog={}", tank->GetName(),
                IsCarrier(tank) ? 1 : 0, tank->HasAura(SPELL_HEX) ? 1 : 0));
        }
        for (uint64 raw : PickHexExtra(Candidates(PickablePlayers()), HexExtraCount(Clamped(), Heroic())))
            if (Player* p = PlayerByRaw(raw))
            {
                me->CastSpell(p, SPELL_HEX, true);
                Talk(TEXT_HEX, p);
                ++frogs;
            }
        ++_f.hexes;
        LogCycle("hex", Acore::StringFormat("tank={} frogs={} swap_event={}", tank ? tank->GetName() : "none",
            frogs, swap ? 1 : 0));
        return frogs > 0;
    }

    // ---- JD5 the volunteers -----------------------------------------------------------------------------------------

    struct Volunteer
    {
        bool back = false;
        uint32 sentAt = 0;
        MechanicHandle spot;
    };

    bool SendVolunteers()
    {
        std::vector<uint64> const picks = PickVolunteers(Candidates(PickablePlayers()), VolunteerCount(Clamped()),
            Heroic());
        if (picks.empty())
            return false;
        Talk(TEXT_VOLUNTEERS);
        uint32 i = 0;
        uint32 const n = uint32(picks.size());
        Spot const landing{ kPitLanding.x, kPitLanding.y };
        Spot const center{ kPitCenter.x, kPitCenter.y };
        float const start = frand(0.f, 6.2831853f);
        for (uint64 raw : picks)
        {
            Player* p = PlayerByRaw(raw);
            if (!p)
                continue;
            me->CastSpell(p, SPELL_BANISH_LOOK, true);
            Spot const to = RingSpot(landing, kPitLandingRingYd, i, n, start);
            p->NearTeleportTo(to.x, to.y, kPitLanding.z, kPitLanding.o);
            Volunteer& v = _f.volunteers[p->GetGUID()];
            v = Volunteer{};
            v.sentAt = FightMs();
            Spot const t = RingSpot(center, kPitTrollRingYd, i, n, start);
            Position const trollAt(t.x, t.y, kPitLanding.z, 0.f);
            if (Creature* troll = me->SummonCreature(NPC_TROLL, trollAt, TEMPSUMMON_MANUAL_DESPAWN))
            {
                troll->SetFacingToObject(p);
                if (troll->IsAIEnabled)
                    troll->AI()->AttackStart(p);
            }
            ++i;
        }
        if (!me->GetMap()->GetCreature(_f.pitStalker))
        {
            Position const at(kPitCenter.x, kPitCenter.y, kPitLanding.z, 0.f);
            if (Creature* s = me->SummonCreature(NPC_PIT_STALKER, at, TEMPSUMMON_MANUAL_DESPAWN))
            {
                _f.pitStalker = s->GetGUID();
                s->CastSpell(me, SPELL_RITUAL_BEAM, true);
            }
        }
        _f.ritual = true;
        _f.descriptorDirty = true;
        ++_f.volunteerRounds;
        LogCycle("volunteers", Acore::StringFormat("sent={} of={} heroic_carriers={}", i, VolunteerCount(Clamped()),
            Heroic() ? 1 : 0));
        return true;
    }

    uint32 LiveTrolls() const
    {
        return LiveOf(_f.trolls);
    }

    // Every second: the Blood Ritual while a troll lives; the walk back once they are all down.
    void UpdateRitual()
    {
        if (!_f.ritual)
            return;
        if (LiveTrolls())
        {
            for (Player* p : FightPlayers())
                me->CastSpell(p, SPELL_BLOOD_RITUAL, true);
            ++_f.ritualTicks;
            return;
        }
        _f.ritual = false;
        _f.ritualEndedAt = FightMs();
        if (Creature* s = me->GetMap()->GetCreature(_f.pitStalker))
            s->DespawnOrUnsummon();
        _f.pitStalker.Clear();
        _f.descriptorDirty = true;
        // The bots' walk back: a Spot 12 yd from him toward the pit (NoTelegraph: the humans know the way).
        Position const back = ReturnSpot();
        for (auto& [guid, v] : _f.volunteers)
        {
            Player* p = ObjectAccessor::GetPlayer(*me, guid);
            if (v.back || !LivePlayer(p))
                continue;
            std::unordered_map<ObjectGuid, Position> spots{ { guid, back } };
            v.spot = Mechanic::Spot(me, spots, Ms(Tune::kReturnSpotWarnMs), 10.f).NoTelegraph().Tag(TAG_RETURN);
            Track(v.spot);
        }
        LogCycle("ritual-end", Acore::StringFormat("ticks={} volunteers={}", _f.ritualTicks, _f.volunteers.size()));
    }

    Position ReturnSpot() const
    {
        float const dx = kPitCenter.x - me->GetPositionX();
        float const dy = kPitCenter.y - me->GetPositionY();
        float const len = std::max(0.1f, std::hypot(dx, dy));
        float const k = std::min(Tune::kReturnSpotYd, len) / len;
        return Position(me->GetPositionX() + dx * k, me->GetPositionY() + dy * k, me->GetPositionZ(), 0.f);
    }

    // Every second: a volunteer is back within 40 yd of him, or 30 s after the trolls died (rule 14).
    void UpdateVolunteers()
    {
        uint32 const now = FightMs();
        for (auto it = _f.volunteers.begin(); it != _f.volunteers.end();)
        {
            Player* p = ObjectAccessor::GetPlayer(*me, it->first);
            if (!p || !p->IsInMap(me))
            {
                it = _f.volunteers.erase(it);
                continue;
            }
            Volunteer& v = it->second;
            if (!v.back && (me->GetExactDist2d(p) <= Tune::kBackYd
                || (!_f.ritual && _f.ritualEndedAt && now >= _f.ritualEndedAt + Tune::kBackAfterMs)))
            {
                v.back = true;
                Log("volunteer-back", Acore::StringFormat("{} after={}s", p->GetName(), (now - v.sentAt) / 1000));
            }
            ++it;
        }
    }

    // ---- JD6 the vanishing act, JD7 the Bag of Whammies -------------------------------------------------------------

    bool StartFinale()
    {
        if (_f.vanished)
            return false;
        Talk(TEXT_FINALE);
        me->CastSpell(me, SPELL_VANISH_LOOK, true);
        me->AttackStop();
        me->SetReactState(REACT_PASSIVE);
        me->GetMotionMaster()->Clear();
        me->StopMoving();
        Position const from = me->GetPosition();
        std::vector<DungeonKit::Vec2> away;
        for (Player* p : Carriers())
            away.push_back({ p->GetPositionX(), p->GetPositionY() });
        std::optional<Position> to = FloorSpotNear(from, Tune::kVanishMinYd, Tune::kVanishMaxYd, away,
            Tune::kVanishFromCarrierYd);
        if (to && VanishSpotOk(SpotOf(from), SpotOf(*to)))
            me->NearTeleportTo(to->GetPositionX(), to->GetPositionY(), to->GetPositionZ(), from.GetOrientation());
        Hide(me, DungeonKit::Raid::RevealRule{ Tune::kShownYd, 0, true });
        _f.vanished = true;
        _f.vanishShown = false;
        _f.vanishAt = FightMs();
        ++_f.finales;
        LogCycle("finale", Acore::StringFormat("from={} to={} moved={}", At(from), At(me->GetPosition()),
            to ? 1 : 0));
        Volley();
        return true;
    }

    // One volley: 1 per 3 (heroic 1 per 2) Circles on random players' spots of the fight (rule 14), 2 s, Shrunk.
    bool Volley()
    {
        std::vector<Player*> pool = PickablePlayers();
        ShuffleInPlace(pool);
        uint32 const n = std::min<uint32>(WhammyCount(Clamped(), Heroic()), uint32(pool.size()));
        float const pct = WhammyPct(Heroic());
        for (uint32 i = 0; i < n; ++i)
        {
            MechanicHandle h = Mechanic::Circle(me, pool[i]->GetPosition(), Tune::kWhammyYd, Ms(Tune::kWhammyWarnMs))
                .Damage(pct).TankDamage(pct).Spell(SPELL_WHAMMY_HIT).Rider(SPELL_SHRUNK).Tag(TAG_WHAMMY);
            Track(h);
        }
        ++_f.volleys;
        LogCycle("whammies", Acore::StringFormat("volley={} n={} pct={:.0f}", _f.volleys, n, pct));
        return n > 0;
    }

    // The program's end: he steps back into view whatever happened, and fights again.
    void EndFinale()
    {
        if (!_f.vanished)
            return;
        _f.vanished = false;
        Cancel(_f.vanishSpot);
        bool const wasShown = _f.vanishShown;
        for (auto it = _f.unseen.begin(); it != _f.unseen.end(); ++it)
            if (it->guid == me->GetGUID())
            {
                _f.unseen.erase(it);
                break;
            }
        me->RemoveAurasDueToSpell(SPELL_UNSEEN);
        if (!wasShown)
            me->CastSpell(me, SPELL_SHOWN_LOOK, true);
        me->SetReactState(REACT_AGGRESSIVE);
        if (Unit* top = SelectTarget(SelectTargetMethod::MaxThreat, 0))
            AttackStart(top);
        // Back on a frog (the 50 s Hex fell in the vanish's tick, so its swap event lapsed: R-W2-B M1): the other tank
        // takes him now.
        Unit* victim = me->GetVictim();
        bool swap = false;
        if (SwapOffFrog(victim != nullptr, victim && victim->HasAura(SPELL_HEX), _f.vanished))
            swap = Mechanic::TauntSwapNow(me);
        LogCycle("finale-end", Acore::StringFormat("shown={} on_frog_swap={}", wasShown ? 1 : 0, swap ? 1 : 0));
    }

    // ---- JD8 the Brain Wash Totem -----------------------------------------------------------------------------------

    bool PlantTotem()
    {
        uint32 const index = _f.totems;
        std::optional<Position> at = FloorSpotNear(me->GetPosition(), Tune::kTotemMinYd, Tune::kTotemMaxYd, {}, 0.f);
        Creature* totem = me->SummonCreature(NPC_TOTEM, at ? *at : me->GetPosition(), TEMPSUMMON_MANUAL_DESPAWN);
        if (totem)
            totem->CastSpell(totem, SPELL_TOTEM_LOOK, true);
        std::vector<Player*> pool = PickablePlayers();
        uint32 const n = BrainWashCount(Clamped(), Heroic(), index);
        std::vector<uint64> const picks = PickBrainWash(Candidates(pool), n);
        uint32 charmed = 0;
        for (uint64 raw : picks)
        {
            Player* p = PlayerByRaw(raw);
            if (!p)
                continue;
            if (totem)
                totem->CastSpell(p, SPELL_BRAIN_WASH_LOOK, true);
            me->CastSpell(p, SPELL_BRAIN_WASH, true);
            if (p->IsCharmed())
                ++charmed;
            else
                Log("brain-wash-failed", p->GetName());
        }
        Talk(TEXT_BRAIN_WASH);
        ++_f.totems;
        _f.charmedTotal += charmed;
        _f.descriptorDirty = true;
        LogCycle("brain-wash", Acore::StringFormat("totem={} charmed={} of={} total={} left={}", index + 1, charmed,
            n, _f.charmedTotal, pool.size() - charmed));
        return true;
    }

    // Every second: the next totem on time; every living player of the fight charmed: they die (the wipe).
    void UpdateBrainWash()
    {
        if (FightMs() >= BrainWashAt(_f.totems, Heroic()))
            PlantTotem();
        if (!_f.totems)
            return;
        bool free = false;
        std::vector<Player*> charmed;
        for (auto const& ref : me->GetMap()->GetPlayers())
        {
            Player* p = ref.GetSource();
            if (!LivePlayer(p) || !OnPlateau(p))
                continue;
            if (Charmed(p))
                charmed.push_back(p);
            else
                free = true;
        }
        if (free || charmed.empty())
            return;
        Log("all-charmed", Acore::StringFormat("players={}", charmed.size()));
        for (Player* p : charmed)
        {
            p->RemoveAurasDueToSpell(SPELL_BRAIN_WASH);
            Unit::Kill(me, p);
        }
    }

    // ---- the carrier's jobs (the bots: "the script names the spot") -------------------------------------------------

    void Cancel(MechanicHandle& h)
    {
        if (h)
            Mechanic::Cancel(me, h);
        h = {};
    }

    void Track(MechanicHandle h)
    {
        if (h)
            _f.tracked.push_back(h);
    }

    // Every second: each carrier's Spot: the vanished Jin'do first, then the nearest unseen Shade; none otherwise.
    void UpdateCarrierJobs()
    {
        uint32 const now = FightMs();
        std::vector<Player*> const carriers = Carriers();
        std::vector<ObjectGuid> claimed;
        for (Player* p : carriers)
        {
            Carrier& c = _f.carriers[p->GetGUID()];
            Creature* target = nullptr;
            uint32 tag = 0;
            if (_f.vanished && !_f.vanishShown)
            {
                target = me;
                tag = TAG_VANISH_SPOT;
            }
            else if (!InThePit(p))
            {
                float best = std::numeric_limits<float>::max();
                for (ObjectGuid const& g : _f.shades)
                {
                    if (!IsUnseen(g) || std::find(claimed.begin(), claimed.end(), g) != claimed.end())
                        continue;
                    Creature* s = me->GetMap()->GetCreature(g);
                    if (!s || !s->IsAlive())
                        continue;
                    float const d = p->GetExactDist(s);
                    if (d < best)
                    {
                        best = d;
                        target = s;
                    }
                }
                if (target)
                {
                    tag = TAG_SHADE_SPOT;
                    claimed.push_back(target->GetGUID());
                }
            }
            ObjectGuid const want = target ? target->GetGUID() : ObjectGuid::Empty;
            if (want == c.jobUnit && (!want || now < c.jobUntil))
                continue;
            Cancel(c.job);
            c.jobUnit = want;
            c.jobUntil = 0;
            if (!target)
                continue;
            std::unordered_map<ObjectGuid, Position> spots{ { p->GetGUID(), target->GetPosition() } };
            c.job = Mechanic::Spot(me, spots, Ms(Tune::kBotPassAfterMs / 2), Tune::kShownYd - 3.f).NoTelegraph()
                .Tag(tag);
            c.jobUntil = now + Tune::kBotPassAfterMs / 2;
            if (target == me)
                _f.vanishSpot = c.job;
        }
    }

    // ---- boss data --------------------------------------------------------------------------------------------------

    void Describe()
    {
        _f.descriptorDirty = false;
        BossMechanics::Descriptor d;
        d.tauntSwaps.emplace_back(kEntry, SPELL_HEX, uint8(0));
        for (Ward const& w : _f.wards)
        {
            if (w.real)
                d.targets.push_back(BossMechanics::TargetEntry::ForUnit(w.guid.GetRawValue(), 3));
            else
                d.ignores.push_back(BossMechanics::IgnoreEntry::ForUnit(w.guid.GetRawValue()));
        }
        d.targets.emplace_back(NPC_SHADE, int8(2), BossMechanics::Who::Dps, BossCondition::LacksAura(SPELL_UNSEEN));
        for (auto const& [guid, v] : _f.volunteers)
            if (!v.back)
            {
                BossMechanics::TargetEntry troll(NPC_TROLL, 4, BossMechanics::Who::Any,
                    BossCondition::LacksAura(SPELL_UNSEEN));
                troll.OnlyFor(guid.GetRawValue());
                d.targets.push_back(std::move(troll));
            }
        d.hostilePlayerAuras = { SPELL_BRAIN_WASH };
        d.targets.push_back(BossMechanics::TargetEntry::HostilePlayers(-1));
        d.ignores.emplace_back(NPC_TOTEM);

        PassEntry pass = PassEntry::WithItem(SPELL_DELUSIONS, kItemDelusions, Tune::kPassRangeYd);
        pass.CatchWhen(BossCondition::AllOf({ BossCondition::LacksAura(SPELL_BRAIN_WASH),
                BossCondition::LacksAura(SPELL_DELUSIONS), BossCondition::Custom([](Unit const* u)
            {
                Player const* p = u ? u->ToPlayer() : nullptr;
                return p && !p->IsCharmed() && DelusionsRoom(p);
            }) }))
            .Prefer(BossCondition::HasAura(SPELL_HEX))
            .When(PassTrigger::CatcherWhen(BossCondition::HasAura(SPELL_HEX)))
            .When(PassTrigger::HolderWhen(BossCondition::BelowPct(Tune::kBotPassBelowPct)))
            .When(PassTrigger::HeldFor(Ms(Tune::kBotPassAfterMs)))
            .Flight(Ms(Tune::kPassFlightMs))
            .ReadyCatchers(1)
            .Room(kPlateauMinX, kPlateauMinY, kPlateauMaxX, kPlateauMaxY);
        d.passes.push_back(std::move(pass));
        Mechanic::Describe(me, std::move(d));
    }

    // ---- `.dbtest zg jindo` -----------------------------------------------------------------------------------------

    bool TestShades() { return InFight() && RaiseShades(); }
    bool TestWards() { return InFight() && PlantWards(); }
    bool TestShuffle() { return InFight() && Heroic() && ShuffleWardsNow(); }
    bool TestHex() { return InFight() && Hex(); }
    bool TestVolunteers() { return InFight() && SendVolunteers(); }
    bool TestFinale() { return InFight() && StartFinale(); }
    bool TestTotem() { return InFight() && PlantTotem(); }

    bool TestCurse(Player* p)
    {
        if (!InFight() || !LivePlayer(p) || IsCarrier(p))
            return false;
        GiveDelusions(p, "gm");
        return true;
    }

    void PrintState(ChatHandler* handler)
    {
        handler->PSendSysMessage("{}", StateLine());
        ProgramClock const c = ClockAt(FightMs());
        handler->PSendSysMessage("jindo program={} at={}s next_beat={} vanished={} shown={}", c.program, c.ms / 1000,
            _f.nextBeat < kProgram.size() ? BeatName(kProgram[_f.nextBeat].beat) : "end", _f.vanished ? 1 : 0,
            _f.vanishShown ? 1 : 0);
        std::string carriers;
        for (Player* p : Carriers())
            carriers += Acore::StringFormat("{}({}s) ", p->GetName(), _f.carriers[p->GetGUID()].ticks);
        handler->PSendSysMessage("jindo carriers: {}passes={} frogs_freed={}", carriers, _f.passes, _f.frogsFreed);
        handler->PSendSysMessage("jindo shades={} live={} wards={} game={} real_down={} bursts={} trolls={} "
            "ritual={} totems={} charmed={} unseen={}", _f.shades.size(), LiveOf(_f.shades), _f.wards.size(),
            _f.game, _f.realKilled, _f.falseBurst, LiveTrolls(), _f.ritual ? 1 : 0, _f.totems, _f.charmedTotal,
            _f.unseen.size());
    }

    void OnShadeOrTrollAttacked(Unit* victim, Unit* attacker, uint32& damage)
    {
        if (InFight() && DamageFiltered(victim, attacker))
            damage = 0;
    }

    void TrollDied()
    {
        _f.descriptorDirty = true;
    }

protected:
    void OnReset() override
    {
        me->RemoveAurasDueToSpell(SPELL_UNSEEN);
        me->SetReactState(REACT_AGGRESSIVE);
    }

    void OnPull(Unit* /*who*/) override
    {
        _f = FightState{};
        _arena.Engage(me);
        Talk(TEXT_PULL);
        CurseAtPull();
        Describe();
        bool const heroic = Heroic();
        Log("plan", Acore::StringFormat("carriers={} shades={} (cap {}) wards={} volunteers={} whammies={} "
            "hex_extra={} brain_wash_at={}s every={}s first={} all_by_totem={}", CarrierCount(Clamped()),
            ShadeCount(Clamped(), heroic), ShadeCap(Clamped(), heroic), WardCount(heroic), VolunteerCount(Clamped()),
            WhammyCount(Clamped(), heroic), HexExtraCount(Clamped(), heroic), Tune::kBrainWashFromMs / 1000,
            BrainWashEveryMs(heroic) / 1000, BrainWashCount(Clamped(), heroic, 0),
            BrainWashAllAt(Clamped(), heroic, Clamped()) + 1));
    }

    void OnFightEnd(DungeonKit::Raid::FightEnd why) override
    {
        for (MechanicHandle h : _f.tracked)
            Mechanic::Cancel(me, h);
        for (auto& [guid, c] : _f.carriers)
            Cancel(c.job);
        for (Ward& w : _f.wards)
            Cancel(w.burst);
        // The curse's item from every bag on the map (the frame strips the auras: fightAuras).
        for (auto const& ref : me->GetMap()->GetPlayers())
            if (Player* p = ref.GetSource())
                if (p->HasItemCount(kItemDelusions, 1))
                    p->DestroyItemCount(kItemDelusions, 9, true);
        me->RemoveAurasDueToSpell(SPELL_UNSEEN);
        me->SetReactState(REACT_AGGRESSIVE);
        _arena.Reset();
        Log("end", Acore::StringFormat("why={} programs={} passes={} frogs_freed={} hexes={} shocks={} games={} "
            "real_down={} bursts={} heals={} volunteer_rounds={} ritual_ticks={} finales={} volleys={} totems={} "
            "charmed={}", DungeonKit::Raid::FightEndName(why), _f.program, _f.passes, _f.frogsFreed, _f.hexes,
            _f.shocks, _f.game, _f.realKilled, _f.falseBurst, _f.heals, _f.volunteerRounds, _f.ritualTicks,
            _f.finales, _f.volleys, _f.totems, _f.charmedTotal));
        _f = FightState{};
    }

    void OnKill(Unit* /*killer*/) override
    {
        Talk(TEXT_DEATH);
        // His list (the Idol and the side rolls are the lootid's own rows); rule 1: loot adds only here.
        AddLoot(RaidBossAI::Heroic() ? kLootListHeroic : kLootListNormal);  // rule 1: the one allowed loot add
    }

    std::string PullDetail() const override
    {
        return Acore::StringFormat("carriers={} shades={} wards={}", CarrierCount(Clamped()),
            ShadeCount(Clamped(), RaidBossAI::Heroic()), WardCount(RaidBossAI::Heroic()));
    }

    std::string KillDetail() const override
    {
        return Acore::StringFormat("programs={} passes={} real_down={} totems={} charmed={}", _f.program, _f.passes,
            _f.realKilled, _f.totems, _f.charmedTotal);
    }

    // Shades and wards fight with the raid in combat (the bots' targets); trolls fight only their volunteers; the
    // totem and the stalkers stay out of it.
    bool ZoneSummon(Creature* summon) const override
    {
        return summon && (summon->GetEntry() == NPC_SHADE || summon->GetEntry() == NPC_WARD);
    }

    void OnSummoned(Creature* summon) override
    {
        if (!summon || !InFight())
            return;
        switch (summon->GetEntry())
        {
            case NPC_SHADE:
                ApplyAddHealth(summon, Tune::kShadeHealth);
                _f.shades.push_back(summon->GetGUID());
                _f.shockAt[summon->GetGUID()] = FightMs() + Tune::kShadowShockEveryMs;
                Hide(summon, DungeonKit::Raid::RevealRule{ Tune::kShownYd, Tune::kShownGraceMs, false });
                break;
            case NPC_WARD:
                ApplyAddHealth(summon, Tune::kWardHealth);
                break;
            case NPC_TROLL:
                ApplyAddHealth(summon, Tune::kTrollHealth);
                _f.trolls.push_back(summon->GetGUID());
                if (Heroic())
                    Hide(summon, DungeonKit::Raid::RevealRule{ Tune::kShownYd, Tune::kShownGraceMs, false });
                break;
            default:
                break;
        }
    }

    void DamageTaken(Unit* attacker, uint32& damage, DamageEffectType type, SpellSchoolMask mask) override
    {
        RaidBossAI::DamageTaken(attacker, damage, type, mask);
        // JD6: unshown in the vanishing act, nothing reaches him but a carrier's hit (RB-4).
        if (InFight() && _f.vanished && !_f.vanishShown && !HitByCarrier(attacker))
            damage = 0;
    }

    void OnBeat() override
    {
        SweepStrayItems();
        BurnCarriers();
        ShockFromShades();
        HealFromWards();
        UpdateRitual();
        UpdateVolunteers();
        UpdateBrainWash();
        UpdateCarrierJobs();
        if (_f.descriptorDirty)
            Describe();
    }

    void UpdateFight(uint32 diff) override
    {
        if (!_arena.Update(me, diff))
            return;
        DrainPasses();
        _f.pollMs += diff;
        if (_f.pollMs >= Tune::kSightPollMs)
        {
            _f.pollMs = 0;
            PollCarriers();
        }
        UpdateSight(diff);
        UpdateSwells();
        UpdateProgram();
        if (!_f.vanished)
            DoMeleeAttackIfReady();
    }

private:
    // The program's beats on the fight clock (one index a program; a beat fires once, in order).
    void UpdateProgram()
    {
        ProgramClock const c = ClockAt(FightMs());
        if (c.program != _f.program)
        {
            EndFinale();
            _f.program = c.program;
            _f.nextBeat = 0;
            LogCycle("program", Acore::StringFormat("n={}", c.program + 1));
        }
        while (_f.nextBeat < kProgram.size() && kProgram[_f.nextBeat].atMs <= c.ms)
        {
            ProgramBeat const& b = kProgram[_f.nextBeat++];
            if (b.heroicOnly && !Heroic())
                continue;
            switch (b.beat)
            {
                case Beat::Shades: RaiseShades(); break;
                case Beat::Hex: Hex(); break;
                case Beat::Wards: PlantWards(); break;
                case Beat::Shuffle: ShuffleWardsNow(); break;
                case Beat::Volunteers: SendVolunteers(); break;
                case Beat::Finale: StartFinale(); break;
                case Beat::Volley: if (_f.vanished) Volley(); break;
            }
        }
    }

    struct Carrier
    {
        uint32 ticks = 0;           // seconds held (the burn's step)
        Position lastPos;
        MechanicHandle job;         // the bots' Spot
        ObjectGuid jobUnit;
        uint32 jobUntil = 0;
        uint32 roomNoticeAt = 0;    // full bags: the next "make room" notice
    };

    struct FightState
    {
        uint32 program = 0;
        std::size_t nextBeat = 0;
        uint32 pollMs = 0;
        uint32 sightMs = 0;
        bool descriptorDirty = false;
        std::unordered_map<ObjectGuid, Carrier> carriers;
        PassQueue passQueue;        // passes landed, moved on the next update (B1)
        std::vector<Unseen> unseen;
        std::vector<ObjectGuid> shades;
        std::unordered_map<ObjectGuid, uint32> shockAt;
        std::vector<Ward> wards;
        std::unordered_map<ObjectGuid, uint32> healAt;
        uint32 game = 0;
        std::unordered_map<ObjectGuid, Volunteer> volunteers;
        std::vector<ObjectGuid> trolls;
        ObjectGuid pitStalker;
        bool ritual = false;
        uint32 ritualEndedAt = 0;
        bool vanished = false;
        bool vanishShown = false;
        uint32 vanishAt = 0;
        MechanicHandle vanishSpot;
        uint32 totems = 0;
        std::vector<MechanicHandle> tracked;
        // counters for the lines
        uint32 passes = 0;
        uint32 frogsFreed = 0;
        uint32 hexes = 0;
        uint32 shocks = 0;
        uint32 realKilled = 0;
        uint32 falseBurst = 0;
        uint32 heals = 0;
        uint32 volunteerRounds = 0;
        uint32 ritualTicks = 0;
        uint32 finales = 0;
        uint32 volleys = 0;
        uint32 charmedTotal = 0;
    };

    FightState _f;
    DungeonKit::ArenaGuard _arena;
};

namespace
{
    boss_jindo_rework* JindoOf(WorldObject const* obj)
    {
        boss_jindo_rework* ai = boss_jindo_rework::OfInstance(obj);
        return ai && ai->InFight() ? ai : nullptr;
    }
}

// Shade of Jin'do 301481 (JD2): unseen until a carrier comes within 10 yd; stands where it rose and does nothing on
// its own (the boss casts its shocks); a carrier alone hits it unseen.
struct npc_zg_jindo_shade : public ScriptedAI
{
    explicit npc_zg_jindo_shade(Creature* creature) : ScriptedAI(creature) { }

    void Reset() override
    {
        me->SetReactState(REACT_PASSIVE);
        me->SetControlled(true, UNIT_STATE_ROOT);
    }

    void AttackStart(Unit* /*who*/) override { }
    void MoveInLineOfSight(Unit* /*who*/) override { }
    void EnterEvadeMode(EvadeReason /*why*/) override { }

    void DamageTaken(Unit* attacker, uint32& damage, DamageEffectType /*type*/, SpellSchoolMask /*mask*/) override
    {
        if (boss_jindo_rework* boss = JindoOf(me))
            boss->OnShadeOrTrollAttacked(me, attacker, damage);
    }

    void UpdateAI(uint32 /*diff*/) override { }
};

// Powerful Healing Ward 301482 (JD3): the real one and the false look the same; the boss knows which is which. A false
// ward never dies at once: it holds at 1 health, swells and bursts (the boss's WardLethal).
struct npc_zg_jindo_ward : public ScriptedAI
{
    explicit npc_zg_jindo_ward(Creature* creature) : ScriptedAI(creature) { }

    void Reset() override
    {
        me->SetReactState(REACT_PASSIVE);
        me->SetControlled(true, UNIT_STATE_ROOT);
    }

    void AttackStart(Unit* /*who*/) override { }
    void MoveInLineOfSight(Unit* /*who*/) override { }
    void EnterEvadeMode(EvadeReason /*why*/) override { }

    void DamageTaken(Unit* attacker, uint32& damage, DamageEffectType /*type*/, SpellSchoolMask /*mask*/) override
    {
        if (attacker == me || damage < me->GetHealth())
            return;
        boss_jindo_rework* boss = JindoOf(me);
        if (!boss)
            return;
        boss->WardLethal(me);
        if (me->HasUnitFlag(UNIT_FLAG_NON_ATTACKABLE))
            damage = me->GetHealth() > 1 ? me->GetHealth() - 1 : 0;
    }

    void JustDied(Unit* /*killer*/) override
    {
        if (boss_jindo_rework* boss = boss_jindo_rework::OfInstance(me))
            boss->WardDied(me);
    }

    void UpdateAI(uint32 /*diff*/) override { }
};

// Sacrificed Troll 301484 (JD5): fights the volunteers in the pit and never leaves it (a troll farther than 35 yd from
// the pit's center goes home); heroic: unseen until a carrier comes within 10 yd.
struct npc_zg_jindo_troll : public ScriptedAI
{
    explicit npc_zg_jindo_troll(Creature* creature) : ScriptedAI(creature) { }

    void Reset() override
    {
        _checkMs = 0;
    }

    void MoveInLineOfSight(Unit* /*who*/) override { }

    void DamageTaken(Unit* attacker, uint32& damage, DamageEffectType /*type*/, SpellSchoolMask /*mask*/) override
    {
        if (boss_jindo_rework* boss = JindoOf(me))
            boss->OnShadeOrTrollAttacked(me, attacker, damage);
    }

    void JustDied(Unit* /*killer*/) override
    {
        if (boss_jindo_rework* boss = boss_jindo_rework::OfInstance(me))
            boss->TrollDied();
    }

    // The nearest living player in the pit (charmed ones aside).
    Player* PitPlayer() const
    {
        Player* best = nullptr;
        float bestYd = std::numeric_limits<float>::max();
        for (auto const& ref : me->GetMap()->GetPlayers())
        {
            Player* p = ref.GetSource();
            if (!LivePlayer(p) || Charmed(p) || !InPit(p->GetPositionX(), p->GetPositionY()))
                continue;
            float const d = me->GetExactDist(p);
            if (d < bestYd)
            {
                best = p;
                bestYd = d;
            }
        }
        return best;
    }

    void UpdateAI(uint32 diff) override
    {
        _checkMs += diff;
        if (_checkMs >= 1000)
        {
            _checkMs = 0;
            Unit* victim = me->GetVictim();
            bool const strayed = me->GetExactDist2d(kPitCenter.x, kPitCenter.y) > kTrollLeashYd;
            if (strayed || !victim || !victim->IsAlive()
                || !InPit(victim->GetPositionX(), victim->GetPositionY()))
            {
                if (Player* p = strayed ? nullptr : PitPlayer())
                    AttackStart(p);
                else if (!me->IsInEvadeMode())
                {
                    me->AttackStop();
                    me->GetMotionMaster()->MovePoint(1, me->GetHomePosition());
                }
            }
        }
        if (me->GetVictim())
            DoMeleeAttackIfReady();
    }

private:
    uint32 _checkMs = 0;
};

// JD1: item 70990's use (SPELL_PASS): only the carrier (CasterAuraSpell), only to a living, free, uncursed player
// with room in their bags (CheckCast; "bags full" to the thrower); on landing the boss moves the curse.
class spell_zg_jindo_pass : public SpellScript
{
    PrepareSpellScript(spell_zg_jindo_pass);

    SpellCastResult CheckCast()
    {
        Unit* caster = GetCaster();
        Unit* target = GetExplTargetUnit();
        Player* catcher = target ? target->ToPlayer() : nullptr;
        if (!catcher || catcher == caster || !catcher->IsAlive() || Charmed(catcher) || IsCarrier(catcher))
            return SPELL_FAILED_BAD_TARGETS;
        if (!JindoOf(caster))
            return SPELL_FAILED_NOT_READY;
        if (!DelusionsRoom(catcher))
        {
            if (Player* thrower = caster ? caster->ToPlayer() : nullptr)
                ChatHandler(thrower->GetSession()).SendNotification(
                    std::string_view(Acore::StringFormat("{}'s bags are full.", catcher->GetName())));
            return SPELL_FAILED_DONT_REPORT;
        }
        return SPELL_CAST_OK;
    }

    void HandleLanding(SpellEffIndex /*effIndex*/)
    {
        Player* thrower = GetCaster() ? GetCaster()->ToPlayer() : nullptr;
        Player* catcher = GetHitUnit() ? GetHitUnit()->ToPlayer() : nullptr;
        // Queued, never moved here: the spell still reads the thrower's item after this handler (R-W2-B B1).
        if (boss_jindo_rework* boss = JindoOf(GetCaster()))
            boss->QueuePass(thrower, catcher);
    }

    void Register() override
    {
        OnCheckCast += SpellCheckCastFn(spell_zg_jindo_pass::CheckCast);
        OnEffectHitTarget += SpellEffectFn(spell_zg_jindo_pass::HandleLanding, EFFECT_0, SPELL_EFFECT_DUMMY);
    }
};

// ---- `.dbtest zg jindo <subcommand>` ------------------------------------------------------------------------------

namespace
{
    boss_jindo_rework* FindAI(ChatHandler* handler)
    {
        Creature* boss = ZgTest::FindBoss(handler, kEntry);
        boss_jindo_rework* ai = boss_jindo_rework::Of(boss);
        if (boss && !ai)
            handler->SendErrorMessage("jindo: not on boss_jindo_rework (wave 2 unbound?)");
        return ai;
    }

    bool FireMech(ChatHandler* handler, bool (boss_jindo_rework::*fire)(), char const* what)
    {
        boss_jindo_rework* ai = FindAI(handler);
        if (!ai)
            return false;
        if (!(ai->*fire)())
        {
            handler->SendErrorMessage("jindo {}: refused (not fighting, nothing to do, or heroic only)", what);
            return false;
        }
        handler->PSendSysMessage("jindo {}: fired", what);
        return true;
    }

    bool HandleInfo(ChatHandler* handler)
    {
        return ZgTest::ShowBossInfo(handler, kEntry, kSlot);
    }

    bool HandleState(ChatHandler* handler)
    {
        boss_jindo_rework* ai = FindAI(handler);
        if (!ai)
            return false;
        ai->PrintState(handler);
        return true;
    }

    // `curse`: the selected player (else the GM's nearest player of the fight) becomes a carrier.
    bool HandleCurse(ChatHandler* handler)
    {
        boss_jindo_rework* ai = FindAI(handler);
        if (!ai)
            return false;
        Player* p = handler->getSelectedPlayer();
        if (!p || p->IsGameMaster())
        {
            std::vector<Player*> const players = ai->FightPlayers();
            Player* gm = handler->GetSession() ? handler->GetSession()->GetPlayer() : nullptr;
            float best = std::numeric_limits<float>::max();
            p = nullptr;
            for (Player* q : players)
                if (gm && gm->GetExactDist(q) < best && !IsCarrier(q))
                {
                    best = gm->GetExactDist(q);
                    p = q;
                }
        }
        if (!p || !ai->TestCurse(p))
        {
            handler->SendErrorMessage("jindo curse: refused (in a fight; a living player who does not carry it)");
            return false;
        }
        handler->PSendSysMessage("jindo curse: {} carries the Delusions", p->GetName());
        return true;
    }

    bool HandleShades(ChatHandler* handler) { return FireMech(handler, &boss_jindo_rework::TestShades, "shades"); }
    bool HandleWards(ChatHandler* handler) { return FireMech(handler, &boss_jindo_rework::TestWards, "wards"); }
    bool HandleShuffle(ChatHandler* handler) { return FireMech(handler, &boss_jindo_rework::TestShuffle, "shuffle"); }
    bool HandleHex(ChatHandler* handler) { return FireMech(handler, &boss_jindo_rework::TestHex, "hex"); }
    bool HandleFinale(ChatHandler* handler) { return FireMech(handler, &boss_jindo_rework::TestFinale, "finale"); }
    bool HandleTotem(ChatHandler* handler) { return FireMech(handler, &boss_jindo_rework::TestTotem, "totem"); }

    bool HandleVolunteers(ChatHandler* handler)
    {
        return FireMech(handler, &boss_jindo_rework::TestVolunteers, "volunteers");
    }

    ChatCommandTable const& JindoTestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info", HandleInfo, SEC_GAMEMASTER, Console::No },
            { "state", HandleState, SEC_GAMEMASTER, Console::No },
            { "curse", HandleCurse, SEC_GAMEMASTER, Console::No },
            { "shades", HandleShades, SEC_GAMEMASTER, Console::No },
            { "wards", HandleWards, SEC_GAMEMASTER, Console::No },
            { "shuffle", HandleShuffle, SEC_GAMEMASTER, Console::No },
            { "hex", HandleHex, SEC_GAMEMASTER, Console::No },
            { "volunteers", HandleVolunteers, SEC_GAMEMASTER, Console::No },
            { "finale", HandleFinale, SEC_GAMEMASTER, Console::No },
            { "totem", HandleTotem, SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_boss_jindo_rework()
{
    if (kWave2Bound)
        RegisterDungeonReworkCreatureAI(boss_jindo_rework, ZulGurubRework::kInstanceScriptName);
    // Its own units and the pass: new entries and a new spell, harmless while the stock boss still runs.
    RegisterDungeonReworkCreatureAI(npc_zg_jindo_shade, ZulGurubRework::kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(npc_zg_jindo_ward, ZulGurubRework::kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(npc_zg_jindo_troll, ZulGurubRework::kInstanceScriptName);
    RegisterSpellScript(spell_zg_jindo_pass);
    ZgTest::RegisterBoss(kKey, JindoTestCommands());
}
